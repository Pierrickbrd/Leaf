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
use std::sync::atomic::{AtomicU64, Ordering};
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

/// The most that may wait in memory for one mounted library, across every file arriving into it.
/// Each library has a budget of its own: one household member's import filling it must not be
/// what refuses another's.
pub const PARTIALS_LIMIT: u64 = 2 * 1024 * 1024 * 1024;

/// The most that may wait in memory for every mounted library together: the server's memory is
/// one, whoever the budgets are shared out to.
pub const PARTIALS_TOTAL: u64 = 2 * PARTIALS_LIMIT;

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

/// A path no disk has, drawn at random: where a library will be mounted once it is open.
///
/// For a library whose scanner, importer and routes are built before its key is there — the
/// common one, sealed — so that what is built on the path does not have to be built again when
/// the library opens. Until something is mounted at it, every call below answers as for a path
/// that does not exist.
pub fn reserve() -> io::Result<PathBuf> {
    let mut random = [0u8; 8];
    getrandom::fill(&mut random).map_err(|e| io::Error::other(e.to_string()))?;
    let name: String = random.iter().map(|b| format!("{b:02x}")).collect();
    Ok(PathBuf::from(format!("/\u{1}sealed-{name}")))
}

/// Mounts `store` at a fresh path that is no place on a disk.
pub fn mount(store: Arc<Store>) -> io::Result<Mount> {
    Ok(mount_at(reserve()?, store))
}

/// Mounts `store` at `root`, a path from [`reserve`].
pub fn mount_at(root: PathBuf, store: Arc<Store>) -> Mount {
    mounts()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .insert(root.clone(), store);
    Mount { root }
}

/// The path a mounted library is at, for a path inside it.
fn mount_root(path: &Path) -> Option<PathBuf> {
    mounts()
        .read()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .keys()
        .find(|root| path.starts_with(root))
        .cloned()
}

/// Whether `path` is written under a mount point. On Windows a path rebuilt from its parts —
/// `normalise`, `join` — begins `\\u{1}`, and was opened on the disk as a name it refuses.
fn sentinel(path: &Path) -> bool {
    let text = path.to_string_lossy();
    text.starts_with("/\u{1}") || (cfg!(windows) && text.starts_with("\\\u{1}"))
}

/// The store a path is in, and the logical path inside it (`""` for the mount itself).
fn resolve(path: &Path) -> Option<(Arc<Store>, String)> {
    // A path not starting with the sentinel is nearly every path: no lock is taken for it.
    if !sentinel(path) {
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

/// A file being made: on a disk, the file itself; in a sealed library, its bytes in memory until
/// [`Created::commit`] seals them under the path. Nothing of it is written anywhere in the clear.
pub enum Created {
    Disk(File),
    Sealed {
        store: Arc<Store>,
        logical: String,
        buffer: io::Cursor<Vec<u8>>,
        /// What the buffer holds, counted against [`BUFFERED_LIMIT`] and given back when the file
        /// is sealed or let go of.
        charge: Charge,
    },
}

/// The bytes of every file being made in a sealed library, all of them at once. A write that
/// would take it past [`BUFFERED_LIMIT`] fails, as a chunked upload does at `PARTIALS_LIMIT`:
/// without it, a handful of volumes being rewritten at the same time is memory with no ceiling.
static BUFFERED: AtomicU64 = AtomicU64::new(0);

/// As much as the sealed files being made may hold in memory together.
pub const BUFFERED_LIMIT: u64 = PARTIALS_LIMIT;

/// A share of [`BUFFERED`], returned when it is dropped.
#[derive(Default)]
pub struct Charge(u64);

impl Charge {
    /// Takes `more` bytes of the budget, or says no and takes nothing.
    fn grow(&mut self, more: u64) -> io::Result<()> {
        let mut seen = BUFFERED.load(Ordering::Relaxed);
        loop {
            if seen.saturating_add(more) > BUFFERED_LIMIT {
                return Err(io::Error::other("too many files are being written at once"));
            }
            match BUFFERED.compare_exchange_weak(
                seen,
                seen + more,
                Ordering::AcqRel,
                Ordering::Relaxed,
            ) {
                Ok(_) => {
                    self.0 += more;
                    return Ok(());
                }
                Err(now) => seen = now,
            }
        }
    }
}

impl Drop for Charge {
    fn drop(&mut self) {
        BUFFERED.fetch_sub(self.0, Ordering::AcqRel);
    }
}

impl Created {
    /// The file is whole: sealed into its library and listed, if that is where it was made. A
    /// file on a disk is already where it was made.
    pub fn commit(self) -> io::Result<()> {
        match self {
            Created::Disk(_) => Ok(()),
            Created::Sealed {
                store,
                logical,
                buffer,
                charge: _held_until_sealed,
            } => store
                .put(
                    &logical,
                    &mut io::Cursor::new(buffer.into_inner()),
                    now_ms(),
                )
                .map(|_| ())
                .map_err(|e| io::Error::other(e.to_string())),
        }
    }
}

impl io::Write for Created {
    fn write(&mut self, bytes: &[u8]) -> io::Result<usize> {
        match self {
            Created::Disk(file) => file.write(bytes),
            Created::Sealed { buffer, charge, .. } => {
                let before = buffer.get_ref().len();
                let end = (buffer.position() as usize).saturating_add(bytes.len());
                if end > before {
                    charge.grow((end - before) as u64)?;
                }
                buffer.write(bytes)
            }
        }
    }

    fn flush(&mut self) -> io::Result<()> {
        match self {
            Created::Disk(file) => file.flush(),
            Created::Sealed { buffer, .. } => buffer.flush(),
        }
    }
}

impl io::Seek for Created {
    fn seek(&mut self, to: io::SeekFrom) -> io::Result<u64> {
        match self {
            Created::Disk(file) => file.seek(to),
            Created::Sealed { buffer, .. } => buffer.seek(to),
        }
    }
}

/// Makes a file to be written, truncating one that is there: `File::create` for a path on a
/// disk, a buffer to be sealed for a path in a sealed library.
pub fn create(path: impl AsRef<Path>) -> io::Result<Created> {
    let path = path.as_ref();
    match resolve(path) {
        None => Ok(Created::Disk(File::create(path)?)),
        Some((store, logical)) => Ok(Created::Sealed {
            store,
            logical,
            buffer: io::Cursor::new(Vec::new()),
            charge: Charge::default(),
        }),
    }
}

/// A whole file written where it is named, replacing one that is there: `std::fs::write`, or the
/// bytes sealed into the library the path is in. Not atomic on a disk; `store::files::write_whole`
/// is the one for a file somebody may be reading.
pub fn write(path: impl AsRef<Path>, bytes: impl AsRef<[u8]>) -> io::Result<()> {
    let path = path.as_ref();
    match write_mounted(path, bytes.as_ref()) {
        Some(done) => done,
        None => std::fs::write(path, bytes),
    }
}

/// A copy of a file, wherever each of the two is: disk to disk, a disk into a sealed library, one
/// sealed library into another, never a sealed file out onto a disk (that is an export, and it
/// has its own door). Returns the bytes copied.
pub fn copy(from: impl AsRef<Path>, to: impl AsRef<Path>) -> io::Result<u64> {
    let (from, to) = (from.as_ref(), to.as_ref());
    match (resolve(from), resolve(to)) {
        (None, None) => std::fs::copy(from, to),
        (_, Some((store, target))) => {
            let mut source = open(from)?;
            let item = store
                .put(&target, &mut source, now_ms())
                .map_err(|e| io::Error::other(e.to_string()))?;
            Ok(item.size)
        }
        (Some(_), None) => Err(io::Error::other(
            "a sealed file is not copied out onto a disk this way",
        )),
    }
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
            // A folder is only the paths of the files under it: moving one is moving them all,
            // in a single write of the directory.
            let moved = if a.get(&source).is_none() && a.is_folder(&source) {
                a.rename_folder(&source, &target)
            } else {
                a.rename(&source, &target)
            };
            match moved.map_err(|e| io::Error::other(e.to_string()))? {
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

/// A file moved over the one that is there, as `rename` does on a disk: how a file is rewritten,
/// made beside the old one and then taking its name. Inside one sealed library the directory
/// changes in one write; between a sealed library and a disk it is no move, as for [`rename`].
pub fn replace(from: impl AsRef<Path>, to: impl AsRef<Path>) -> io::Result<()> {
    let from = from.as_ref();
    let to = to.as_ref();
    match (resolve(from), resolve(to)) {
        (None, None) => std::fs::rename(from, to),
        (Some((a, source)), Some((b, target))) if Arc::ptr_eq(&a, &b) => {
            match a
                .replace(&source, &target)
                .map_err(|e| io::Error::other(e.to_string()))?
            {
                Ok(()) => Ok(()),
                Err(_) => Err(not_found()),
            }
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
    write_at_within(path, from, body, PARTIALS_LIMIT, PARTIALS_TOTAL)
}

/// [`write_at`] with the two ceilings given: what may wait for the library `path` is in, and what
/// may wait for all of them.
pub fn write_at_within(
    path: impl AsRef<Path>,
    from: u64,
    body: &[u8],
    per_mount: u64,
    total: u64,
) -> Option<io::Result<u64>> {
    let path = path.as_ref();
    resolve(path)?;
    let mount = mount_root(path)?;
    let mut held = partials()
        .write()
        .unwrap_or_else(std::sync::PoisonError::into_inner);
    // What waits in memory is bounded, whoever sends it: files arriving into sealed libraries
    // are held until they are whole, and a client that starts many and finishes none must not
    // be able to fill the server's memory — nor the budget of a library that is not its own.
    let (mut here, mut elsewhere) = (0u64, 0u64);
    for (held_path, bytes) in held.iter().filter(|(p, _)| p.as_path() != path) {
        if held_path.starts_with(&mount) {
            here += bytes.len() as u64;
        } else {
            elsewhere += bytes.len() as u64;
        }
    }
    let after = from.min(held.get(path).map_or(0, |b| b.len() as u64)) + body.len() as u64;
    if here + after > per_mount || here + elsewhere + after > total {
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

/// Whether two paths that both exist are one file or folder: on a disk that ignores case —
/// Windows' — `Bleach` and `BLEACH` are, and renaming one to the other changes only its case.
/// A sealed library tells case apart, as Linux does.
pub fn same_place(a: impl AsRef<Path>, b: impl AsRef<Path>) -> bool {
    let (a, b) = (a.as_ref(), b.as_ref());
    if a == b {
        return true;
    }
    if resolve(a).is_some() || resolve(b).is_some() {
        return false;
    }
    matches!((std::fs::canonicalize(a), std::fs::canonicalize(b)), (Ok(x), Ok(y)) if x == y)
}

/// The path made absolute against the working folder. A sealed library's path is left as it
/// is: on Windows `/\u{1}sealed-…` has a root and no drive, and was given the current one,
/// after which nothing recognised it as sealed and it was opened on the disk.
pub fn absolute(path: impl AsRef<Path>) -> PathBuf {
    let path = path.as_ref();
    if sentinel(path) {
        return path.to_path_buf();
    }
    std::path::absolute(path).unwrap_or_else(|_| path.to_path_buf())
}

/// A file's bytes written down. A sealed file is sealed whole before it is listed: nothing to do.
pub fn sync_file(path: impl AsRef<Path>) -> io::Result<()> {
    let path = path.as_ref();
    if resolve(path).is_some() {
        return Ok(());
    }
    // Windows flushes only through a handle that may write (`FlushFileBuffers`): opened to
    // read, every import commit was refused « Access is denied ».
    #[cfg(windows)]
    let file = std::fs::OpenOptions::new().write(true).open(path)?;
    #[cfg(not(windows))]
    let file = File::open(path)?;
    file.sync_data()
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

#[cfg(test)]
mod tests {
    use super::*;

    /// A volume being rewritten is held whole in memory until it is sealed, so the files being
    /// made together have one ceiling, and the share a file held goes back when it is let go of.
    #[test]
    fn files_being_made_in_a_sealed_library_share_one_ceiling_that_is_given_back() {
        let mut first = Charge::default();
        first.grow(BUFFERED_LIMIT - 10).unwrap();

        let mut second = Charge::default();
        assert!(second.grow(11).is_err(), "past the ceiling together");
        second.grow(10).unwrap();

        drop(first);
        let mut third = Charge::default();
        third.grow(BUFFERED_LIMIT - 10).unwrap();
        drop((second, third));
        assert_eq!(BUFFERED.load(Ordering::Relaxed), 0);
    }
}
