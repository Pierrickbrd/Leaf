//! The files of an encrypted library, on a disk that must say nothing about them.
//!
//! ```text
//! <root>/manifest.leaf          the directory: logical path → object, size, digest, date
//! <root>/objects/ab/<name>.leaf one sealed file each (`LEAFENC1`), flat under two levels
//! <root>/tmp/                   what is being written, emptied when the store opens
//! ```
//!
//! **No tree on the disk.** A folder named after a series, a file named after a volume, a
//! count of volumes per folder: each is a title or a shape. So the disk holds objects named by
//! a keyed digest of the logical path, flat, and one sealed directory that says which is which.
//! The directory is opened whole when the library is, and rewritten whole at each change.
//!
//! **The name is a keyed digest, and it is kept when the path moves.** `HKDF-Expand` under the
//! naming key is the pseudo-random function (it is HMAC-SHA256 underneath), truncated to 128
//! bits. A rename is then a line of the directory, not a file moved; and a path made again
//! after another took its object's name draws the next one, so two paths never share an object.
//!
//! **An object is written before the directory says it is there**, and the directory is replaced
//! by a rename. A crash between the two leaves an object nobody lists, which the next opening
//! removes; it never leaves a directory line with no object. The inverse mistake is guarded
//! against too: a directory that is **missing** while objects exist is a lost file, not an empty
//! library, and nothing is swept — the store refuses to open instead of deleting a library.
//!
//! **An object is bound to its line.** Each object is authenticated against itself only, so the
//! directory records the salt of its header and its size, and `open_read` checks both: an object
//! moved under another name, or an older copy of the same one put back, is refused. What this
//! cannot catch is the directory itself being put back as an older version of itself, sealed
//! and valid: that needs something outside the disk to compare with, and there is nothing.
//!
//! What a disk still says is how many objects there are and how large each is. That is the cost
//! of reading a page without opening the volume, and it is stated here and not hidden.

use std::collections::{BTreeMap, HashSet};
use std::fs::File;
use std::io::{self, Read, Seek, SeekFrom, Write};
use std::path::{Path, PathBuf};
use std::sync::Mutex;

use anyhow::{anyhow, bail, Context, Result};
use hkdf::Hkdf;
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use zeroize::Zeroizing;

use super::container::{Opener, Sealer};
use super::keys::MasterKey;
use crate::store::files::write_whole;

const MANIFEST: &str = "manifest.leaf";
const OBJECTS: &str = "objects";
const TMP: &str = "tmp";

/// One file of the library, as the directory knows it.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Item {
    /// The object's name on the disk, without its folder or extension.
    pub object: String,
    /// The plaintext size, in bytes.
    pub size: u64,
    /// SHA-256 of the plaintext, in hex: what a verified copy is compared against.
    pub digest: String,
    /// Milliseconds since the epoch, as the importer gave it.
    pub modified: i64,
    /// The salt in the object's header, in hex. The directory is sealed and the object is only
    /// authenticated against itself, so without this an object moved under another name, or an
    /// older copy of the same one put back, would open: the directory says which sealed file it
    /// means, and `open_read` checks that it is that one.
    pub salt: String,
}

#[derive(Serialize, Deserialize, Default)]
struct Directory {
    /// The format of this directory.
    v: u32,
    items: BTreeMap<String, Item>,
}

/// Why a path was not renamed.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RenameRefusal {
    NoSuchFile,
    TargetExists,
}

pub struct Store {
    root: PathBuf,
    files: Zeroizing<[u8; 32]>,
    names: Zeroizing<[u8; 32]>,
    index: Zeroizing<[u8; 32]>,
    directory: Mutex<Directory>,
    /// Held across a whole write: one writer, as many readers as ask. A personal library has one
    /// owner, and a second import queues rather than races for an object's name.
    writing: Mutex<()>,
}

/// A logical path is what the library calls a file: `/`-separated, relative, with nothing in it
/// that leaves the library or means something to a disk.
fn check_path(path: &str) -> Result<()> {
    let bad = path.is_empty()
        || path.starts_with('/')
        || path.contains('\0')
        || path.contains('\\')
        || path
            .split('/')
            .any(|part| part.is_empty() || part == "." || part == "..");
    if bad {
        bail!("not a path inside a library");
    }
    Ok(())
}

/// The salt of a sealed file, from its header, in hex.
fn header_salt(file: &mut File) -> Result<String> {
    let mut header = [0u8; 32];
    file.read_exact(&mut header)
        .context("reading the object's header")?;
    Ok(hex(&header[16..32]))
}

fn hex(bytes: &[u8]) -> String {
    use std::fmt::Write as _;
    bytes.iter().fold(String::new(), |mut out, b| {
        let _ = write!(out, "{b:02x}");
        out
    })
}

impl Store {
    /// Opens the store at `root`, which is made if it is not there. Fails if the directory is
    /// not sealed under this key, or is missing while objects are not.
    pub fn open(root: &Path, master: &MasterKey) -> Result<Store> {
        super::keysfile::private_folder(&root.join(OBJECTS))?;
        super::keysfile::private_folder(&root.join(TMP))?;
        let store = Store {
            root: root.to_path_buf(),
            files: master.files(),
            names: master.names(),
            index: master.index(),
            directory: Mutex::new(Directory::default()),
            writing: Mutex::new(()),
        };
        // What was being written when the last process died is nobody's.
        for entry in std::fs::read_dir(root.join(TMP))?.flatten() {
            let _ = std::fs::remove_file(entry.path());
        }
        let found = store.read_directory()?;
        match found {
            Some(directory) => {
                *store.lock() = directory;
                store.sweep()?;
            }
            None => {
                if store.objects_on_disk()?.is_empty() {
                    store.persist(&store.lock())?;
                } else {
                    bail!(
                        "the directory of this library is missing and its objects are not: \
                         nothing was removed, and it is not opened as an empty library"
                    );
                }
            }
        }
        Ok(store)
    }

    fn lock(&self) -> std::sync::MutexGuard<'_, Directory> {
        self.directory
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
    }

    fn read_directory(&self) -> Result<Option<Directory>> {
        let path = self.root.join(MANIFEST);
        let file = match File::open(&path) {
            Ok(file) => file,
            Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(None),
            Err(e) => return Err(e).context("opening the directory"),
        };
        let mut opened = Opener::new(file, &self.index)
            .map_err(|_| anyhow!("the directory of this library is not sealed under this key"))?;
        let mut bytes = Vec::new();
        opened
            .read_to_end(&mut bytes)
            .map_err(|_| anyhow!("the directory of this library does not open under this key"))?;
        let directory: Directory =
            serde_json::from_slice(&bytes).context("reading the directory")?;
        if directory.v != 1 {
            bail!("the directory of this library is of a format this server does not know");
        }
        Ok(Some(directory))
    }

    /// The directory, sealed and put in place by a rename.
    fn persist(&self, directory: &Directory) -> Result<()> {
        let plain = serde_json::to_vec(&Directory {
            v: 1,
            items: directory.items.clone(),
        })?;
        let mut sealer = Sealer::new(Vec::new(), &self.index)?;
        sealer.write_all(&plain)?;
        let sealed = sealer.finish()?;
        write_whole(&self.root.join(MANIFEST), &sealed).context("writing the directory")
    }

    fn object_path(&self, object: &str) -> PathBuf {
        self.root
            .join(OBJECTS)
            .join(&object[..2])
            .join(format!("{object}.leaf"))
    }

    fn objects_on_disk(&self) -> Result<Vec<PathBuf>> {
        let mut found = Vec::new();
        for folder in std::fs::read_dir(self.root.join(OBJECTS))?.flatten() {
            if !folder.path().is_dir() {
                continue;
            }
            for object in std::fs::read_dir(folder.path())?.flatten() {
                found.push(object.path());
            }
        }
        Ok(found)
    }

    /// Removes the objects the directory does not list. Returns how many went.
    pub fn sweep(&self) -> Result<usize> {
        let listed: HashSet<String> = self
            .lock()
            .items
            .values()
            .map(|i| format!("{}.leaf", i.object))
            .collect();
        let mut removed = 0;
        for path in self.objects_on_disk()? {
            let name = path
                .file_name()
                .map(|n| n.to_string_lossy().to_string())
                .unwrap_or_default();
            if !listed.contains(&name) && std::fs::remove_file(&path).is_ok() {
                removed += 1;
            }
        }
        Ok(removed)
    }

    /// What sits directly under a logical folder (`""` is the root): each name once, and whether
    /// it is a folder. A folder is whatever has a file somewhere below it — the directory lists
    /// files, and a folder none holds is not there.
    pub fn children(&self, folder: &str) -> Vec<(String, bool)> {
        let prefix = if folder.is_empty() {
            String::new()
        } else {
            format!("{folder}/")
        };
        let directory = self.lock();
        let mut found: BTreeMap<String, bool> = BTreeMap::new();
        for (path, _) in directory.items.range(prefix.clone()..) {
            let Some(rest) = path.strip_prefix(&prefix) else {
                break;
            };
            match rest.split_once('/') {
                Some((name, _)) => {
                    found.insert(name.to_string(), true);
                }
                None => {
                    found.entry(rest.to_string()).or_insert(false);
                }
            }
        }
        found.into_iter().collect()
    }

    /// Whether `folder` holds anything.
    pub fn is_folder(&self, folder: &str) -> bool {
        let prefix = format!("{folder}/");
        self.lock()
            .items
            .range(prefix.clone()..)
            .next()
            .is_some_and(|(path, _)| path.starts_with(&prefix))
    }

    /// Every file, by logical path.
    pub fn list(&self) -> Vec<(String, Item)> {
        self.lock()
            .items
            .iter()
            .map(|(path, item)| (path.clone(), item.clone()))
            .collect()
    }

    pub fn get(&self, path: &str) -> Option<Item> {
        self.lock().items.get(path).cloned()
    }

    /// The name the object of `path` gets: a keyed digest of the path, and of a counter when
    /// another path already holds that name.
    fn fresh_name(&self, path: &str, taken: &BTreeMap<String, Item>) -> String {
        for attempt in 0u32.. {
            let mut info = path.as_bytes().to_vec();
            if attempt > 0 {
                info.push(0);
                info.extend_from_slice(&attempt.to_be_bytes());
            }
            let mut out = [0u8; 16];
            Hkdf::<Sha256>::new(None, self.names.as_ref())
                .expand(&info, &mut out)
                .expect("16 bytes is a valid output length");
            let name = hex(&out);
            if !taken.values().any(|i| i.object == name) {
                return name;
            }
        }
        unreachable!("a counter that never ends finds a free name")
    }

    /// Writes `source` as the file `path`, sealed, replacing what was there. Returns what the
    /// directory now says of it.
    pub fn put(&self, path: &str, source: &mut impl Read, modified: i64) -> Result<Item> {
        check_path(path)?;
        let _writer = self
            .writing
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let (object, replaced) = {
            let directory = self.lock();
            match directory.items.get(path) {
                Some(there) => (there.object.clone(), Some(there.clone())),
                None => (self.fresh_name(path, &directory.items), None),
            }
        };

        let beside = self.root.join(TMP).join(format!("{object}.part"));
        let written = (|| -> Result<(u64, String, String)> {
            let mut sealer = Sealer::new(File::create(&beside)?, &self.files)?;
            let mut digest = Sha256::new();
            let mut size = 0u64;
            let mut buffer = vec![0u8; 64 * 1024];
            loop {
                let n = source.read(&mut buffer)?;
                if n == 0 {
                    break;
                }
                digest.update(&buffer[..n]);
                sealer.write_all(&buffer[..n])?;
                size += n as u64;
            }
            let file = sealer.finish()?;
            file.sync_all()?;
            let mut written = File::open(&beside)?;
            Ok((size, hex(&digest.finalize()), header_salt(&mut written)?))
        })();
        let (size, digest, salt) = match written {
            Ok(done) => done,
            Err(e) => {
                let _ = std::fs::remove_file(&beside);
                return Err(e);
            }
        };

        let target = self.object_path(&object);
        std::fs::create_dir_all(target.parent().expect("an object has a folder"))?;
        std::fs::rename(&beside, &target).inspect_err(|_| {
            let _ = std::fs::remove_file(&beside);
        })?;

        let item = Item {
            object,
            size,
            digest,
            modified,
            salt,
        };
        let mut directory = self.lock();
        directory.items.insert(path.to_string(), item.clone());
        if let Err(e) = self.persist(&directory) {
            // The directory on disk is the old one: say the same in memory, and take back an
            // object nothing lists.
            match replaced {
                Some(old) => directory.items.insert(path.to_string(), old),
                None => {
                    let _ = std::fs::remove_file(&target);
                    directory.items.remove(path)
                }
            };
            return Err(e);
        }
        Ok(item)
    }

    /// The file `path`, opened for reading; every block is checked as it is read.
    pub fn open_read(&self, path: &str) -> Result<Opener<File>> {
        let item = self.get(path).ok_or_else(|| anyhow!("no such file"))?;
        // One handle, checked and read: a path checked and then opened again is a path that can
        // be swapped between the two.
        let mut file = File::open(self.object_path(&item.object)).context("opening the object")?;
        if header_salt(&mut file)? != item.salt {
            bail!("the object is not the one the directory lists");
        }
        file.seek(SeekFrom::Start(0))?;
        let opened = Opener::new(file, &self.files)?;
        if opened.len() != item.size {
            bail!("the object is not the size the directory lists");
        }
        Ok(opened)
    }

    /// Removes a file. The directory forgets it first: a crash between the two leaves an object
    /// nobody lists, never a line with no object.
    pub fn remove(&self, path: &str) -> Result<bool> {
        let _writer = self
            .writing
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mut directory = self.lock();
        let Some(old) = directory.items.remove(path) else {
            return Ok(false);
        };
        if let Err(e) = self.persist(&directory) {
            directory.items.insert(path.to_string(), old);
            return Err(e);
        }
        drop(directory);
        let _ = std::fs::remove_file(self.object_path(&old.object));
        Ok(true)
    }

    /// A file under another path, taking the place of whatever file is there: what `rename`
    /// does on a disk, and the way a file is rewritten — made beside, then moved over. One write
    /// of the directory, so a cut leaves the old file or the new one, never neither.
    pub fn replace(&self, from: &str, to: &str) -> Result<Result<(), RenameRefusal>> {
        check_path(to)?;
        let _writer = self
            .writing
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mut directory = self.lock();
        let Some(item) = directory.items.remove(from) else {
            return Ok(Err(RenameRefusal::NoSuchFile));
        };
        let displaced = directory.items.insert(to.to_string(), item.clone());
        if let Err(e) = self.persist(&directory) {
            directory.items.remove(to);
            if let Some(old) = displaced {
                directory.items.insert(to.to_string(), old);
            }
            directory.items.insert(from.to_string(), item);
            return Err(e);
        }
        drop(directory);
        if let Some(old) = displaced {
            let _ = std::fs::remove_file(self.object_path(&old.object));
        }
        Ok(Ok(()))
    }

    /// A folder under another path: every line of the directory that is under it, moved in one
    /// write of the directory, so a cut leaves the folder where it was or where it is going and
    /// never half of each. As on a disk, the target may be a folder that holds nothing and may not
    /// be one that holds something.
    pub fn rename_folder(&self, from: &str, to: &str) -> Result<Result<(), RenameRefusal>> {
        check_path(to)?;
        let _writer = self
            .writing
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mut directory = self.lock();
        let under = |folder: &str| format!("{folder}/");
        let (source, target) = (under(from), under(to));
        if directory.items.contains_key(to)
            || directory.items.keys().any(|name| name.starts_with(&target))
        {
            return Ok(Err(RenameRefusal::TargetExists));
        }
        let moving: Vec<String> = directory
            .items
            .keys()
            .filter(|name| name.starts_with(&source))
            .cloned()
            .collect();
        if moving.is_empty() {
            return Ok(Err(RenameRefusal::NoSuchFile));
        }
        let before = directory.items.clone();
        for name in &moving {
            if let Some(item) = directory.items.remove(name) {
                directory
                    .items
                    .insert(format!("{target}{}", &name[source.len()..]), item);
            }
        }
        if let Err(e) = self.persist(&directory) {
            directory.items = before;
            return Err(e);
        }
        Ok(Ok(()))
    }

    /// A file under another logical path: a line of the directory, the object stays where it is.
    pub fn rename(&self, from: &str, to: &str) -> Result<Result<(), RenameRefusal>> {
        check_path(to)?;
        let _writer = self
            .writing
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mut directory = self.lock();
        if directory.items.contains_key(to) {
            return Ok(Err(RenameRefusal::TargetExists));
        }
        let Some(item) = directory.items.remove(from) else {
            return Ok(Err(RenameRefusal::NoSuchFile));
        };
        directory.items.insert(to.to_string(), item.clone());
        if let Err(e) = self.persist(&directory) {
            directory.items.remove(to);
            directory.items.insert(from.to_string(), item);
            return Err(e);
        }
        Ok(Ok(()))
    }
}
