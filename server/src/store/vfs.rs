//! Where a path leads: the disk, or a library kept sealed.
//!
//! The scanner, the archive reader and the page server were written against `std::fs`, and a
//! personal library has no folders on a disk to be walked: its files are objects behind a sealed
//! directory (`crypto::objects`). Rather than thread a "source" through every function that
//! takes a path — the scanner alone has dozens — a sealed library is **mounted** at a path that
//! cannot exist on a disk, and the handful of calls that touch the file system ask here first.
//! A path under a mount is answered from its store; any other is `std::fs`, exactly as before.
//!
//! The mount point begins with a control character (`\u{1}`), which no one names a folder, and
//! is drawn at random for each mount, so a request cannot name a path into one either: it holds
//! ids the index gave it, never a path.
//!
//! A mount is let go of when its guard is dropped. Nothing here is written to a disk.

use std::collections::HashMap;
use std::fs::File;
use std::io::{self, Read, Seek};
use std::path::{Path, PathBuf};
use std::sync::{Arc, RwLock};
use std::time::{Duration, SystemTime, UNIX_EPOCH};

use crate::crypto::objects::Store;

/// Anything a reader of volumes can ask of a file.
pub trait ReadSeek: Read + Seek + Send {}
impl<T: Read + Seek + Send> ReadSeek for T {}

/// What the scanner asks of a file's metadata.
pub struct Meta {
    len: u64,
    modified: SystemTime,
    is_dir: bool,
    /// Where the file lives, as a disk says it: the device and the inode. A sealed file has no
    /// device, and its "inode" is the name of its object, so that a link made by copying has an
    /// identity of its own and is told from the original by its bytes, as it is on a disk.
    dev: u64,
    ino: u64,
}

/// The same four questions `std::fs::Metadata` answers, so that a call site changes its name and
/// nothing else.
impl Meta {
    pub fn len(&self) -> u64 {
        self.len
    }

    pub fn is_empty(&self) -> bool {
        self.len == 0
    }

    pub fn modified(&self) -> io::Result<SystemTime> {
        Ok(self.modified)
    }

    /// The date of the last write, in milliseconds since the epoch, 0 when it is not known.
    pub fn modified_ms(&self) -> i64 {
        self.modified
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_millis() as i64)
            .unwrap_or(0)
    }

    pub fn dev(&self) -> u64 {
        self.dev
    }

    pub fn ino(&self) -> u64 {
        self.ino
    }

    pub fn is_dir(&self) -> bool {
        self.is_dir
    }

    pub fn is_file(&self) -> bool {
        !self.is_dir
    }
}

fn mounts() -> &'static RwLock<HashMap<PathBuf, Arc<Store>>> {
    static MOUNTS: std::sync::OnceLock<RwLock<HashMap<PathBuf, Arc<Store>>>> =
        std::sync::OnceLock::new();
    MOUNTS.get_or_init(|| RwLock::new(HashMap::new()))
}

/// Files still being received into a mounted library, by full path: the bytes so far, in memory.
///
/// A sealed object cannot be appended to — its last block signs itself as the last — and a file
/// arriving in chunks must not touch a disk in the clear. So what has arrived is held here, and
/// sealed into its library the moment [`finish_partial`] is told it is whole. Held in memory, a
/// file in flight is lost with the server: the client asks where to resume and is told 0.
fn partials() -> &'static RwLock<HashMap<PathBuf, Vec<u8>>> {
    static PARTIALS: std::sync::OnceLock<RwLock<HashMap<PathBuf, Vec<u8>>>> =
        std::sync::OnceLock::new();
    PARTIALS.get_or_init(|| RwLock::new(HashMap::new()))
}

/// The most that may wait in memory, across every file arriving into a sealed library.
pub const PARTIALS_LIMIT: u64 = 2 * 1024 * 1024 * 1024;

/// A sealed library, reachable as paths under `root` until this is dropped.
pub struct Mount {
    root: PathBuf,
}

impl Mount {
    /// The path the library's files are under. Handed to the scanner as its root.
    pub fn root(&self) -> &Path {
        &self.root
    }
}

impl Drop for Mount {
    fn drop(&mut self) {
        mounts()
            .write()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .remove(&self.root);
        // What was still arriving into it goes with it.
        partials()
            .write()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .retain(|path, _| !path.starts_with(&self.root));
    }
}

/// Mounts `store` at a fresh path that is no place on a disk.
pub fn mount(store: Arc<Store>) -> io::Result<Mount> {
    let mut random = [0u8; 8];
    getrandom::fill(&mut random).map_err(|e| io::Error::other(e.to_string()))?;
    let name: String = random.iter().map(|b| format!("{b:02x}")).collect();
    let root = PathBuf::from(format!("/\u{1}sealed-{name}"));
    mounts()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .insert(root.clone(), store);
    Ok(Mount { root })
}

/// The store a path is in, and the logical path inside it (`""` for the mount itself).
fn resolve(path: &Path) -> Option<(Arc<Store>, String)> {
    // A path not starting with the sentinel is nearly every path: no lock is taken for it.
    if !path.to_string_lossy().starts_with("/\u{1}") {
        return None;
    }
    let mounts = mounts()
        .read()
        .unwrap_or_else(std::sync::PoisonError::into_inner);
    for (root, store) in mounts.iter() {
        if let Ok(rest) = path.strip_prefix(root) {
            let logical = rest
                .components()
                .map(|c| c.as_os_str().to_string_lossy().to_string())
                .collect::<Vec<_>>()
                .join("/");
            return Some((Arc::clone(store), logical));
        }
    }
    None
}

fn not_found() -> io::Error {
    io::Error::from(io::ErrorKind::NotFound)
}

/// What is directly inside a folder: the full paths, each once.
pub fn read_dir(folder: impl AsRef<Path>) -> io::Result<Vec<PathBuf>> {
    let folder = folder.as_ref();
    let Some((store, logical)) = resolve(folder) else {
        return Ok(std::fs::read_dir(folder)?
            .flatten()
            .map(|e| e.path())
            .collect());
    };
    if !logical.is_empty() && !store.is_folder(&logical) {
        return Err(not_found());
    }
    Ok(store
        .children(&logical)
        .into_iter()
        .map(|(name, _)| folder.join(name))
        .collect())
}

pub fn metadata(path: impl AsRef<Path>) -> io::Result<Meta> {
    let path = path.as_ref();
    let Some((store, logical)) = resolve(path) else {
        let meta = std::fs::metadata(path)?;
        #[cfg(unix)]
        let (dev, ino) = {
            use std::os::unix::fs::MetadataExt;
            (meta.dev(), meta.ino())
        };
        #[cfg(not(unix))]
        let (dev, ino) = (0, 0);
        return Ok(Meta {
            len: meta.len(),
            modified: meta.modified()?,
            is_dir: meta.is_dir(),
            dev,
            ino,
        });
    };
    if let Some(bytes) = partials()
        .read()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .get(path)
    {
        return Ok(Meta {
            len: bytes.len() as u64,
            modified: SystemTime::now(),
            is_dir: false,
            dev: 0,
            ino: name_hash(&logical),
        });
    }
    if let Some(item) = store.get(&logical) {
        return Ok(Meta {
            len: item.size,
            modified: UNIX_EPOCH + Duration::from_millis(item.modified.max(0) as u64),
            is_dir: false,
            dev: 0,
            ino: name_hash(&item.object),
        });
    }
    if logical.is_empty() || store.is_folder(&logical) {
        return Ok(Meta {
            len: 0,
            modified: UNIX_EPOCH,
            is_dir: true,
            dev: 0,
            ino: name_hash(&logical),
        });
    }
    Err(not_found())
}

fn name_hash(name: &str) -> u64 {
    use std::hash::{Hash, Hasher};
    let mut hasher = std::collections::hash_map::DefaultHasher::new();
    name.hash(&mut hasher);
    hasher.finish()
}

pub fn is_dir(path: impl AsRef<Path>) -> bool {
    metadata(path).is_ok_and(|m| m.is_dir())
}

pub fn is_file(path: impl AsRef<Path>) -> bool {
    metadata(path).is_ok_and(|m| m.is_file())
}

pub fn exists(path: impl AsRef<Path>) -> bool {
    let path = path.as_ref();
    metadata(path).is_ok()
}

/// The whole file. For sidecars and the like, never a volume.
pub fn read(path: impl AsRef<Path>) -> io::Result<Vec<u8>> {
    let path = path.as_ref();
    let Some((store, logical)) = resolve(path) else {
        return std::fs::read(path);
    };
    let mut opened = store.open_read(&logical).map_err(|_| not_found())?;
    let mut bytes = Vec::new();
    opened.read_to_end(&mut bytes)?;
    Ok(bytes)
}

/// The file, to be read and sought in.
pub fn open(path: impl AsRef<Path>) -> io::Result<Box<dyn ReadSeek>> {
    let path = path.as_ref();
    let Some((store, logical)) = resolve(path) else {
        return Ok(Box::new(File::open(path)?));
    };
    let opened = store.open_read(&logical).map_err(|_| not_found())?;
    Ok(Box::new(opened))
}

/// Writes a whole file into a mounted library; `None` when `path` is not under a mount and the
/// caller writes it to the disk as it always did. Sealed and listed, or not written at all.
pub fn write_mounted(path: &Path, bytes: &[u8]) -> Option<io::Result<()>> {
    let (store, logical) = resolve(path)?;
    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as i64)
        .unwrap_or(0);
    Some(
        store
            .put(&logical, &mut io::Cursor::new(bytes), now)
            .map(|_| ())
            .map_err(|e| io::Error::other(e.to_string())),
    )
}

fn now_ms() -> i64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as i64)
        .unwrap_or(0)
}

/// Folders of a sealed library exist only as the paths of its files: there is nothing to make.
pub fn create_dir_all(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    if resolve(path).is_some() {
        return Ok(());
    }
    std::fs::create_dir_all(path)
}

pub fn remove_file(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    let Some((store, logical)) = resolve(path) else {
        return std::fs::remove_file(path);
    };
    let had_partial = partials()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .remove(path)
        .is_some();
    let removed = store
        .remove(&logical)
        .map_err(|e| io::Error::other(e.to_string()))?;
    if removed || had_partial {
        Ok(())
    } else {
        Err(not_found())
    }
}

/// A folder and everything under it. A folder that holds nothing is nothing, so this never
/// fails for want of one, as `remove_dir_all` does on a disk only when it is not there at all.
pub fn remove_dir_all(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    let Some((store, logical)) = resolve(path) else {
        return std::fs::remove_dir_all(path);
    };
    let under = format!("{logical}/");
    partials()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .retain(|held, _| !held.starts_with(path));
    for (name, _) in store.list() {
        if logical.is_empty() || name.starts_with(&under) {
            store
                .remove(&name)
                .map_err(|e| io::Error::other(e.to_string()))?;
        }
    }
    Ok(())
}

/// Moves a file inside one sealed library. Across a mount boundary, or from a mount to a disk,
/// is a copy and a removal, which the caller asks for by those names.
pub fn rename(from: impl AsRef<Path>, to: impl AsRef<Path>) -> io::Result<()> {
    let from = from.as_ref();
    let to = to.as_ref();
    match (resolve(from), resolve(to)) {
        (None, None) => std::fs::rename(from, to),
        (Some((a, source)), Some((b, target))) if Arc::ptr_eq(&a, &b) => {
            match a
                .rename(&source, &target)
                .map_err(|e| io::Error::other(e.to_string()))?
            {
                Ok(()) => Ok(()),
                Err(crate::crypto::objects::RenameRefusal::NoSuchFile) => Err(not_found()),
                Err(crate::crypto::objects::RenameRefusal::TargetExists) => {
                    Err(io::Error::from(io::ErrorKind::AlreadyExists))
                }
            }
        }
        // From one sealed library to another — a received file leaving its staging for the
        // library it was sent to: copied, and then it is gone from where it was.
        (Some(_), Some(_)) => {
            link(from, to)?;
            remove_file(from)
        }
        _ => Err(io::Error::other(
            "a file does not move between a sealed library and a disk by renaming",
        )),
    }
}

/// The file under another path, kept where it was: `hard_link` on a disk, a copy of the sealed
/// bytes in a library (an object is named for its content's key, so two lines cannot share one).
pub fn link(from: impl AsRef<Path>, to: impl AsRef<Path>) -> io::Result<()> {
    let from = from.as_ref();
    let to = to.as_ref();
    let Some((store, target)) = resolve(to) else {
        return std::fs::hard_link(from, to);
    };
    if exists(to) {
        return Err(io::Error::from(io::ErrorKind::AlreadyExists));
    }
    let mut source = open(from)?;
    store
        .put(&target, &mut source, now_ms())
        .map(|_| ())
        .map_err(|e| io::Error::other(e.to_string()))
}

/// Writes `body` at byte `from` of a file arriving into a mounted library; `None` when `path`
/// is not under a mount. The file is not in the library until [`finish_partial`]. `from` past
/// what has arrived is refused, and `0` starts the file again.
pub fn write_at(path: impl AsRef<Path>, from: u64, body: &[u8]) -> Option<io::Result<u64>> {
    let path = path.as_ref();
    resolve(path)?;
    let mut held = partials()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner);
    // What waits in memory is bounded as a whole, whoever sends it: files arriving into
    // sealed libraries are held until they are whole, and a client that starts many and
    // finishes none must not be able to fill the server's memory.
    let others: u64 = held
        .iter()
        .filter(|(held_path, _)| held_path.as_path() != path)
        .map(|(_, bytes)| bytes.len() as u64)
        .sum();
    let after = from.min(held.get(path).map_or(0, |b| b.len() as u64)) + body.len() as u64;
    if others + after > PARTIALS_LIMIT {
        return Some(Err(io::Error::other(
            "too much is waiting to be sealed: finish or abandon an import first",
        )));
    }
    let bytes = held.entry(path.to_path_buf()).or_default();
    if from == 0 {
        bytes.clear();
    }
    if from > bytes.len() as u64 {
        return Some(Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "a write past the end of what has arrived",
        )));
    }
    bytes.truncate(from as usize);
    bytes.extend_from_slice(body);
    Some(Ok(bytes.len() as u64))
}

/// Seals what has arrived at `path` into its library, as the file. `None` when `path` is not
/// under a mount; an error when nothing is arriving there.
pub fn finish_partial(path: impl AsRef<Path>) -> Option<io::Result<()>> {
    let path = path.as_ref();
    let (store, logical) = resolve(path)?;
    let Some(bytes) = partials()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .remove(path)
    else {
        return Some(Err(not_found()));
    };
    Some(
        store
            .put(&logical, &mut io::Cursor::new(bytes), now_ms())
            .map(|_| ())
            .map_err(|e| io::Error::other(e.to_string())),
    )
}

/// A folder's own entries written down, where there is a disk to write them to.
pub fn sync_folder(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    if resolve(path).is_some() {
        return Ok(());
    }
    #[cfg(unix)]
    File::open(path)?.sync_all()?;
    #[cfg(not(unix))]
    let _ = path;
    Ok(())
}

/// A file's bytes written down. A sealed file is sealed whole before it is listed: nothing to do.
pub fn sync_file(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    if resolve(path).is_some() {
        return Ok(());
    }
    File::open(path)?.sync_data()
}

/// The path with its links resolved. A sealed library holds no links: the path is its own.
pub fn canonicalize(path: impl AsRef<Path>) -> io::Result<PathBuf> {
    let path = path.as_ref();
    if resolve(path).is_some() {
        return Ok(path.to_path_buf());
    }
    std::fs::canonicalize(path)
}

/// Whether the path is itself a link, not what it points at. Never, in a sealed library.
pub fn is_symlink(path: impl AsRef<Path>) -> bool {
    let path = path.as_ref();
    resolve(path).is_none()
        && std::fs::symlink_metadata(path).is_ok_and(|m| m.file_type().is_symlink())
}

/// Whether `path` is inside a sealed library rather than on a disk.
pub fn is_mounted(path: impl AsRef<Path>) -> bool {
    resolve(path.as_ref()).is_some()
}
