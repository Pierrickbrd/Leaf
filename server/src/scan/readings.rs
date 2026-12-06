//! What a sealed library's archives said the last time they were read, kept so that an archive that
//! has not changed is not opened again.
//!
//! A personal library's index is in memory and is rebuilt from its files at every opening. The
//! rebuild opens every archive to read its table of contents and the head of every member, and in a
//! sealed store each of those reads decrypts a block: 3.3 seconds for 300 volumes of 100 pages
//! *when nothing had changed*, against 0.2 seconds for the same files in the clear — and linear, so
//! a library of two thousand volumes made its owner wait most of half a minute at each unlock.
//!
//! The answer is already known, since an archive that is the same size and carries the same date
//! says the same thing (the rule the scanner applies to the common library's rows). So what a read
//! found — the pages with their sizes and dimensions, the sidecars, the names that repeat — is
//! written beside the library, sealed with its key, and the next opening asks it before it asks the
//! archive. Anything it does not hold, or holds for another size or date, is read as before.
//!
//! **A cache and never a source.** It is derived and always replaceable: absent, unreadable, written
//! by another version of the server or damaged, it is ignored and the library is read in full. A
//! sidecar that is not text is not kept at all, so what comes back is what was read.

use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::sync::Mutex;

use serde::{Deserialize, Serialize};

use crate::archive::cbz::{ArchivePage, Content};

/// Its name in the library's second store.
pub const FILE: &str = "readings.json";

/// One archive as it was read: `(name, media type, size, dimensions)` for each page, in reading order.
type PageRecord = (String, String, Option<u64>, Option<(u32, u32)>);

#[derive(Serialize, Deserialize, Clone)]
struct Reading {
    size: i64,
    modified_ms: i64,
    pages: Vec<PageRecord>,
    sidecars: Vec<(String, String)>,
    duplicates: Vec<String>,
}

#[derive(Serialize, Deserialize)]
struct Written {
    /// The server that wrote it: what is derived from an archive may change from one version to the next.
    version: String,
    files: HashMap<String, Reading>,
}

#[derive(Default)]
struct Held {
    files: HashMap<String, Reading>,
    /// What this session asked for, so that what has left the library is dropped when it is saved.
    seen: HashSet<String>,
    changed: bool,
}

/// The readings of one library, keyed by where each archive stands under `root`.
pub struct Readings {
    root: PathBuf,
    held: Mutex<Held>,
}

impl Readings {
    pub fn new(root: &Path) -> Self {
        Readings {
            root: root.to_path_buf(),
            held: Mutex::default(),
        }
    }

    /// What [`Readings::to_bytes`] wrote, or nothing at all when it cannot be trusted.
    pub fn load(root: &Path, bytes: &[u8]) -> Self {
        let this = Readings::new(root);
        if let Ok(written) = serde_json::from_slice::<Written>(bytes) {
            if written.version == env!("CARGO_PKG_VERSION") {
                this.lock().files = written.files;
            }
        }
        this
    }

    fn lock(&self) -> std::sync::MutexGuard<'_, Held> {
        self.held
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
    }

    fn key(&self, file: &Path) -> Option<String> {
        file.strip_prefix(&self.root)
            .ok()
            .map(|p| p.to_string_lossy().to_string())
    }

    /// What was read of `file` when it was this size and this old, if it was.
    pub fn recall(&self, file: &Path, size: i64, modified_ms: i64) -> Option<Content> {
        let key = self.key(file)?;
        let mut held = self.lock();
        let found = held.files.get(&key)?;
        if found.size != size || found.modified_ms != modified_ms {
            return None;
        }
        let content = Content {
            pages: found
                .pages
                .iter()
                .map(|(name, media_type, size, dimension)| ArchivePage {
                    name: name.clone(),
                    media_type: media_type.clone(),
                    size: *size,
                    dimension: *dimension,
                })
                .collect(),
            sidecars: found
                .sidecars
                .iter()
                .map(|(name, text)| (name.clone(), text.clone().into_bytes()))
                .collect(),
            duplicate_names: found.duplicates.clone(),
        };
        held.seen.insert(key);
        Some(content)
    }

    /// Keeps what was just read of `file`, unless some of it is not text.
    pub fn remember(&self, file: &Path, size: i64, modified_ms: i64, content: &Content) {
        let Some(key) = self.key(file) else { return };
        let mut sidecars = Vec::with_capacity(content.sidecars.len());
        for (name, bytes) in &content.sidecars {
            let Ok(text) = std::str::from_utf8(bytes) else {
                return;
            };
            sidecars.push((name.clone(), text.to_string()));
        }
        let reading = Reading {
            size,
            modified_ms,
            pages: content
                .pages
                .iter()
                .map(|p| (p.name.clone(), p.media_type.clone(), p.size, p.dimension))
                .collect(),
            sidecars,
            duplicates: content.duplicate_names.clone(),
        };
        let mut held = self.lock();
        held.files.insert(key.clone(), reading);
        held.seen.insert(key);
        held.changed = true;
    }

    /// Whether there is something to write that is not already written.
    pub fn changed(&self) -> bool {
        self.lock().changed
    }

    /// The bytes to seal, with only what this session saw: an archive that has gone leaves with it.
    /// `None` when nothing has changed since the last write.
    pub fn to_bytes(&self, prune: bool) -> Option<Vec<u8>> {
        let mut held = self.lock();
        if !held.changed {
            return None;
        }
        if prune {
            let seen = held.seen.clone();
            held.files.retain(|key, _| seen.contains(key));
        }
        let written = Written {
            version: env!("CARGO_PKG_VERSION").to_string(),
            files: held.files.clone(),
        };
        held.changed = false;
        serde_json::to_vec(&written).ok()
    }

    /// An attempt to write failed: what was to be written is still to be.
    pub fn unwritten(&self) {
        self.lock().changed = true;
    }
}
