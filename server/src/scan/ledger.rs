//! Which identifier each volume of a folder has, kept in the folder.
//!
//! A volume is a file, and nothing is written into a file to name it: an identifier stamped into
//! each archive would reopen and rewrite thousands of them. Until now a new volume drew its
//! identifier and the index alone remembered it — so an index lost, or rebuilt at every opening
//! as a personal library's is, gave every volume another one, and whatever a client or a reading
//! position held of the old one answered nothing.
//!
//! So the folder keeps them, as it keeps its own (`identity`): `volumes.json` beside the archives,
//! `{ "Tome 1.cbz": { "id": …, "size": … } }`. A `mv` of the folder carries it, a sealed library
//! seals it with the rest, and the index is a cache that can be thrown away.
//!
//! **Consulted only when the index has no answer.** A row that already holds the file keeps the
//! identifier it has; the ledger takes it from there, which is how a library indexed before the
//! ledger existed fills it without a single identifier changing. **A drawn identifier is never
//! derived from the name**: a volume renamed, and another put under the old name, would be given
//! the same identifier, and a name is the one thing that does not say which volume this is.

use std::collections::{BTreeMap, HashSet};
use std::path::{Path, PathBuf};

use serde::{Deserialize, Serialize};

fn well_formed(id: &str) -> bool {
    id.len() == 16
        && id
            .bytes()
            .all(|b| b.is_ascii_hexdigit() && !b.is_ascii_uppercase())
}

pub const FILE: &str = "volumes.json";
const VERSION: u32 = 1;

#[derive(Serialize, Deserialize, Clone, PartialEq, Eq, Debug)]
struct Row {
    id: String,
    size: i64,
}

#[derive(Serialize, Deserialize, Default)]
struct Document {
    #[serde(default)]
    leaf: u32,
    #[serde(default)]
    volumes: BTreeMap<String, Row>,
}

#[derive(Default)]
pub struct Ledger {
    volumes: BTreeMap<String, Row>,
    before: BTreeMap<String, Row>,
}

impl Ledger {
    /// What `folder` keeps, with the volumes renamed since followed to their new name. Absent,
    /// unreadable or of a version this server does not know: empty, and never overwritten while
    /// it is unreadable (see [`Ledger::save`]).
    pub fn load(folder: &Path, files: &[PathBuf]) -> (Ledger, Option<String>) {
        let (volumes, trouble) = match crate::store::vfs::read(folder.join(FILE)) {
            Ok(bytes) if bytes.is_empty() => (BTreeMap::new(), None),
            Ok(bytes) => match serde_json::from_slice::<Document>(&bytes) {
                Ok(d) if d.leaf <= VERSION => {
                    // Written by a server, edited by anyone: an identifier is sixteen hex digits.
                    let mut volumes = d.volumes;
                    volumes.retain(|_, r| well_formed(&r.id));
                    (volumes, None)
                }
                Ok(_) => (
                    BTreeMap::new(),
                    Some("is of a version this server does not know".to_string()),
                ),
                Err(e) => (BTreeMap::new(), Some(format!("is not readable: {e}"))),
            },
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => (BTreeMap::new(), None),
            Err(e) => (BTreeMap::new(), Some(format!("could not be read: {e}"))),
        };
        let mut ledger = Ledger {
            before: volumes.clone(),
            volumes,
        };
        ledger.follow_renames(files);
        (ledger, trouble)
    }

    /// A volume that is not under its name any more, and a file with no name here, of the one same
    /// size and alone in being so on both sides: the same volume, renamed. Two of a size are left
    /// alone — an identifier given to the wrong volume is worse than one drawn anew.
    ///
    /// "Not under its name" is a name no longer listed, or a name now holding a file of another
    /// size while a file with no name here weighs what that volume weighed: renamed, and another
    /// put under the old name. A file of the same name and another size, with no such file beside
    /// it, is the same volume rewritten, and keeps its identifier.
    fn follow_renames(&mut self, files: &[PathBuf]) {
        let listed: BTreeMap<String, i64> = files
            .iter()
            .filter_map(|f| {
                let name = f.file_name()?.to_string_lossy().to_string();
                let size = crate::store::vfs::metadata(f).ok()?.len() as i64;
                Some((name, size))
            })
            .collect();
        let arrived: Vec<i64> = listed
            .iter()
            .filter(|(n, _)| !self.volumes.contains_key(*n))
            .map(|(_, s)| *s)
            .collect();
        let displaced = |name: &str, row: &Row| match listed.get(name) {
            None => true,
            Some(size) => *size != row.size && arrived.contains(&row.size),
        };
        let gone: Vec<(String, i64)> = self
            .volumes
            .iter()
            .filter(|(n, r)| displaced(n, r))
            .map(|(n, r)| (n.clone(), r.size))
            .collect();
        for (old, size) in &gone {
            let same_gone = gone.iter().filter(|(_, s)| s == size).count();
            let same_new = arrived.iter().filter(|s| *s == size).count();
            if same_gone != 1 || same_new != 1 {
                continue;
            }
            let Some((new, _)) = listed
                .iter()
                .find(|(n, s)| *s == size && !self.volumes.contains_key(*n))
            else {
                continue;
            };
            if let Some(row) = self.volumes.remove(old) {
                self.volumes.insert(new.clone(), row);
            }
        }
    }

    /// The identifier this folder remembers for a file of this name, when it is not the one
    /// `taken` already gives to another volume.
    pub fn suggest(&self, name: &str, taken: &HashSet<String>) -> Option<String> {
        self.volumes
            .get(name)
            .map(|r| r.id.clone())
            .filter(|id| !taken.contains(id))
    }

    /// What the scan decided: this file is this volume. The identifier is dropped from any other
    /// name that still carried it — a volume has one.
    pub fn note(&mut self, name: &str, id: &str, size: i64) {
        self.volumes.retain(|n, r| n == name || r.id != id);
        self.volumes.insert(
            name.to_string(),
            Row {
                id: id.to_string(),
                size,
            },
        );
    }

    /// Writes the ledger when it changed. Names that are not listed any more stay: a file put
    /// back under its name is the volume it was, and a disk half-mounted must not wipe what it
    /// does not show.
    pub fn save(&self, folder: &Path) -> std::io::Result<bool> {
        if self.volumes == self.before {
            return Ok(false);
        }
        let bytes = serde_json::to_vec_pretty(&Document {
            leaf: VERSION,
            volumes: self.volumes.clone(),
        })
        .map_err(std::io::Error::other)?;
        crate::store::files::write_whole(&folder.join(FILE), &bytes)?;
        Ok(true)
    }
}
