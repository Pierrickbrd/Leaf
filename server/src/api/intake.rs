//! The everyday path: one file at a time.
//!
//! The desktop is only a workbench — you pull a volume down, retouch it, send it back, and
//! the file says for itself what it belongs to. **Nothing is filed without your say-so**: the
//! server proposes a destination and waits.
//!
//! The proposal carries how sure it is and why, so a client can decide whether to ask. Four
//! answers, and the difference between them is the whole point: a file that names an entry
//! of this library is a round trip, a file that names a work is a new volume, a file that
//! names nothing is a question.

use std::collections::HashSet;
use std::path::{Path, PathBuf};

use anyhow::Result;
use serde::{Deserialize, Serialize};

use crate::api::bulk_import::{checksum, BadOffset, ReceiveError};
use crate::api::records::{read_entry_json, Records};
use crate::api::reimport::free_name_among;
use crate::api::{absent, invalid};
use crate::metadata::sidecars::EntryJson;
use crate::store::Db;

/// How sure the server is about the file just handed to it.
#[derive(Debug, Clone, Copy, Serialize, PartialEq, Eq)]
pub enum Confidence {
    /// One series matches and the number is free.
    #[serde(rename = "CERTAIN")]
    Certain,
    /// An entry already occupies that place: this is probably a replacement.
    #[serde(rename = "REPLACEMENT")]
    Replacement,
    /// Several series match — the client has to ask.
    #[serde(rename = "AMBIGUOUS")]
    Ambiguous,
    /// Nothing matches: the file does not say where it comes from.
    #[serde(rename = "UNKNOWN")]
    Unknown,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct SeriesCandidate {
    pub series_id: String,
    pub name: String,
}

#[derive(Debug, Clone, Default, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct FileReading {
    #[serde(skip_serializing_if = "Option::is_none")]
    pub work: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub edition: Option<String>,
    #[serde(rename = "type", skip_serializing_if = "Option::is_none")]
    pub kind: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
    #[serde(skip_serializing_if = "is_zero")]
    pub chapter_count: usize,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Proposal {
    pub received: String,
    pub name: String,
    pub size: u64,
    pub read: FileReading,
    pub confidence: Confidence,
    pub reason: String,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub candidates: Vec<SeriesCandidate>,
    /// The entry this file would replace, if any.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub replaces: Option<String>,
    /// What the file says about itself that does not hold together.
    ///
    /// The same reading a scan does, run on the file in your hand rather than on a library
    /// you are not looking at. A scan reports it into a list nobody reads until something
    /// is already wrong; here it arrives at the one moment a person is looking straight at
    /// the file and can still say no.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub concerns: Vec<String>,
}

#[derive(Debug, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct FileRequest {
    pub series_id: String,
    #[serde(default)]
    pub replaces_entry_id: Option<String>,
    /// What to do when a file of that name is already in the series.
    ///
    /// Absent means "ask me", and asking is what the server does: it refuses and describes
    /// what it found. A name is not an identity, and the one thing that must never happen
    /// quietly is a volume being written over.
    #[serde(default)]
    pub on_collision: Option<OnCollision>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Deserialize, Serialize)]
pub enum OnCollision {
    /// Write over the file already there.
    #[serde(rename = "REPLACE")]
    Replace,
    /// Keep both. The arriving one is filed under a free name.
    #[serde(rename = "RENAME")]
    Rename,
}

/// A file of that name is already in the series, and nobody has said which one wins.
///
/// Carries what each of the two says about itself, so the question put to a person is about
/// the volumes rather than about the file names — which is the only level at which it can
/// be answered.
#[derive(Debug, Clone, Serialize, thiserror::Error)]
#[serde(rename_all = "camelCase")]
#[error("a file named \"{would_become}\" is already there")]
pub struct Collision {
    /// The file already at that name.
    pub path: String,
    /// The entry it is, when the index knows it. Absent for a file dropped into the folder
    /// and not yet scanned.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_id: Option<String>,
    /// What the file already there says about itself.
    pub occupies: FileReading,
    /// What the arriving one says.
    pub arriving: FileReading,
    /// Whether the two describe the same volume — see [`same_volume`]. True is the case
    /// where REPLACE is the sensible answer; false is where RENAME is.
    pub same_volume: bool,
    /// The declared fields the two agree on, **`title` included**.
    ///
    /// The title cannot identify — a volume corrected locally to fix its title and then
    /// brought back is the same volume, and treating it as another would file a duplicate.
    /// But two files that agree on nothing except their title agreeing exactly is worth
    /// seeing before deciding, so it is reported rather than judged.
    pub agrees: Vec<String>,
    /// The same bytes on both sides. Settles it: whatever the sidecars say, there is
    /// nothing to lose by replacing and nothing to gain by keeping two.
    pub identical: bool,
    /// The name it would take under RENAME.
    pub would_become: String,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Filed {
    pub entry_id: String,
    pub path: String,
    pub replacement: bool,
    /// Filed under a name of its own because that one was taken.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub renamed: bool,
    /// Filled in when the declared count moved, or should have.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub note: Option<String>,
}

/// How a staged file got here, which decides what abandoning it costs.
///
/// Written into the folder's own name, so it survives a restart without a file beside the
/// one being staged — and `file` finds that one by looking for the only file there is.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
pub enum Origin {
    /// Sent over the wire. Whoever sent it still has it.
    #[serde(rename = "UPLOAD")]
    Upload,
    /// Taken from the shared folder, and taken *out* of it: with `consume`, which is the
    /// default, this staged copy is the only one left.
    #[serde(rename = "DROP")]
    Drop,
}

impl Origin {
    fn prefix(self) -> &'static str {
        match self {
            Origin::Upload => "rcv_",
            Origin::Drop => "drp_",
        }
    }

    /// `starts_with` and not `&id[..4]`: an id is bytes until something has looked at it, and
    /// slicing four bytes off `é€` lands in the middle of a character and panics — before the
    /// line that would have refused the id for not being ASCII ever runs. `DELETE /intake/é€`
    /// took the handler's task down with it and dropped the connection.
    fn of(id: &str) -> Option<Origin> {
        if id.starts_with(Origin::Upload.prefix()) {
            return Some(Origin::Upload);
        }
        if id.starts_with(Origin::Drop.prefix()) {
            return Some(Origin::Drop);
        }
        None
    }
}

/// A file waiting for a decision, and what is known about it without opening it.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Waiting {
    pub id: String,
    pub name: String,
    pub size: u64,
    /// When it last changed, in milliseconds. What matters is how long it has sat there.
    pub last_touched_at: i64,
    pub origin: Origin,
    /// True when this is the only copy: it was consumed from the shared folder, so
    /// abandoning it does not send you back to a file you still have.
    pub only_copy: bool,
    /// How many bytes are actually here. Equal to `size` for a file that arrived whole;
    /// less for one whose place was reserved by a pre-flight and whose transfer stopped.
    ///
    /// Without it a list cannot tell a file waiting for a *decision* from one waiting for
    /// its *bytes*, and since the pre-flight both of those live here.
    pub received: u64,
}

/// A place held for a file, and where the server thinks it will go — before a byte moves.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Reserved {
    pub id: String,
    pub proposal: Proposal,
}

/// What the server holds of one reserved file.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Staged {
    pub id: String,
    pub name: String,
    pub size: u64,
    pub received: u64,
}

/// The size a pre-flight announced, kept beside the file it describes.
///
/// One number, and it earns its place twice: a listing can say whether a file is waiting
/// for a decision or still waiting for its bytes, and a confirmation can be refused for a
/// volume that is not all here. Half a volume installed is worse than none, because
/// nothing afterwards would tell you.
const ANNOUNCED: &str = ".leaf-announced";

/// The file a staging folder is holding — never the note beside it.
fn staged_file(folder: &Path) -> Option<PathBuf> {
    crate::store::vfs::read_dir(folder)
        .ok()?
        .into_iter()
        .find(|p| {
            crate::store::vfs::is_file(p)
                && p.file_name()
                    .is_some_and(|n| n != std::ffi::OsStr::new(ANNOUNCED))
        })
}

/// What the pre-flight said the whole file would weigh, when one was made.
fn announced_size(folder: &Path) -> Option<u64> {
    String::from_utf8(crate::store::vfs::read(folder.join(ANNOUNCED)).ok()?)
        .ok()?
        .trim()
        .parse()
        .ok()
}

/// How many reserved places may wait at once: the number of imports that may be open, for the
/// same reason — each is one a person can see in `GET /intake` and abandon.
pub const MAX_RESERVED: usize = 100;

/// Where a confirmed file lands.
struct Chosen {
    target: PathBuf,
    /// Writes over a file that was there, however it was decided.
    replacement: bool,
    /// Takes another name because its own was taken.
    renamed: bool,
}

pub struct Intake {
    received: PathBuf,
    db: std::sync::Arc<Db>,
}

/// Where a series lives, and what it says about its own length.
pub struct Series {
    path: PathBuf,
    status: Option<String>,
    volume_count: Option<i32>,
    edition_name: Option<String>,
    work_name: String,
    /// The title and universe the rename engine names volumes from, which are not always the
    /// folder's name: a volume is called the same whichever door it came through.
    naming_title: String,
    universe_name: Option<String>,
    /// How many editions the work holds: the edition is only said in a name when there is
    /// another to tell it from.
    editions: i64,
}

impl Intake {
    pub fn new(inbox: &Path, db: std::sync::Arc<Db>) -> Self {
        Intake {
            received: inbox.join("received"),
            db,
        }
    }

    /// Staging for a file that arrived over the wire.
    pub fn staging_for(&self, name: &str) -> Result<Staging> {
        self.staging_from(name, Origin::Upload)
    }

    /// Where a file being taken in should be written, and how it got here.
    ///
    /// Public so the local drop can put a file there by renaming rather than by sending its
    /// bytes through the loopback.
    ///
    /// The folder is cleared when the returned value is dropped, unless [`Staging::keep`]
    /// says otherwise. See [`Staging`] for why that is a destructor and not an `if`.
    pub fn staging_from(&self, name: &str, origin: Origin) -> Result<Staging> {
        let plain = Path::new(name)
            .file_name()
            .map(|n| n.to_string_lossy().to_string())
            .unwrap_or_default();
        // Only the emptiness, because `file_name` has already taken every path component
        // off: what is left holds no separator, and `Path::new("..").file_name()` is `None`
        // rather than `".."`. The `..` this used to also refuse was therefore never a
        // climb out of the folder — it was `Tome 1..cbz`, a name somebody is allowed to
        // have. A refusal that can only ever be wrong is worse than no refusal: it teaches
        // the reader that the guard works.
        if plain.trim().is_empty() {
            return Err(invalid(format!("invalid file name: {name}")));
        }
        let folder = self
            .received
            .join(format!("{}{}", origin.prefix(), token()));
        crate::store::vfs::create_dir_all(&folder)?;
        Ok(Staging {
            file: folder.join(plain),
            keep: false,
        })
    }

    /// Holds a place for a file and says where it would go, before a byte has moved.
    ///
    /// The whole point of the import's first phase: the reader sees the destination, and
    /// the question, while it still costs nothing to change their mind. What comes in is
    /// what the client could read cheaply — the name, the size, and the `entry.json` it
    /// found inside the archive.
    ///
    /// No `concerns` here. They need the page count, which needs the file, and the file is
    /// exactly what has not arrived. They are filled when it does.
    pub fn reserve(&self, name: &str, size: u64, sidecar: Option<&[u8]>) -> Result<Reserved> {
        // Places are made by anyone who may import, announce nothing to anyone and are never
        // swept: with no count they were as many as the caller cared to ask for, each one an
        // empty folder in the library's own filesystem, and with no look at the room left a
        // file larger than the disk was reserved, received for hours and refused at the end.
        let held = crate::store::vfs::read_dir(&self.received)
            .into_iter()
            .flatten()
            .filter(|folder| {
                folder
                    .file_name()
                    .is_some_and(|n| n.to_string_lossy().starts_with(Origin::Upload.prefix()))
            })
            .count();
        if held >= MAX_RESERVED {
            return Err(invalid(format!(
                "{held} files are already waiting for a decision: file or abandon some before sending another"
            )));
        }
        if !crate::store::vfs::is_mounted(&self.received)
            && crate::private::free_bytes(&self.received).is_ok_and(|room| size > room)
        {
            return Err(invalid(format!(
                "there is not enough room for {name} ({size} bytes) on the library's disk"
            )));
        }
        let staging = self.staging_for(name)?;
        let folder = staging
            .path()
            .parent()
            .ok_or_else(|| invalid("staging without a folder"))?
            .to_path_buf();
        // Created empty and at once: the place is held from this moment, so `/intake`
        // shows it and an interrupted transfer has something to resume against.
        crate::store::vfs::write(staging.path(), [])?;
        crate::store::vfs::write(folder.join(ANNOUNCED), size.to_string())?;

        let id = folder
            .file_name()
            .unwrap_or_default()
            .to_string_lossy()
            .to_string();
        let read: Option<EntryJson> = sidecar.and_then(crate::metadata::sidecars::read);
        let plain = staging
            .path()
            .file_name()
            .unwrap_or_default()
            .to_string_lossy()
            .to_string();
        let proposal = self.propose(
            &id,
            &plain,
            size,
            reading_of(read.as_ref()),
            read.as_ref().and_then(|r| r.id.clone()).as_deref(),
        )?;
        staging.keep();
        Ok(Reserved { id, proposal })
    }

    /// Seals a file of a sealed library once all of it has arrived. A file received into one is
    /// held in memory while it comes (`vfs::write_at`) and is not in the library until it is
    /// whole; on a disk this does nothing, the bytes were already in a file.
    pub fn seal_if_whole(&self, id: &str) -> Result<()> {
        let Some(folder) = self.received_folder(id)? else {
            return Ok(());
        };
        let Some(file) = staged_file(&folder) else {
            return Ok(());
        };
        if !crate::store::vfs::is_mounted(&file) {
            return Ok(());
        }
        let held = crate::store::vfs::metadata(&file)
            .map(|m| m.len())
            .unwrap_or(0);
        if announced_size(&folder).is_some_and(|announced| held >= announced) {
            // `NotFound` is a file with nothing arriving: it was sealed already.
            if let Some(Err(e)) = crate::store::vfs::finish_partial(&file) {
                if e.kind() != std::io::ErrorKind::NotFound {
                    return Err(e.into());
                }
            }
        }
        Ok(())
    }

    /// What is held of one reserved file, so a broken transfer knows where to pick up.
    pub fn staged(&self, id: &str) -> Result<Option<Staged>> {
        let Some(folder) = self.received_folder(id)? else {
            return Ok(None);
        };
        let Some(file) = staged_file(&folder) else {
            return Ok(None);
        };
        let received = crate::store::vfs::metadata(&file)
            .map(|m| m.len())
            .unwrap_or(0);
        Ok(Some(Staged {
            id: id.to_string(),
            name: file
                .file_name()
                .unwrap_or_default()
                .to_string_lossy()
                .to_string(),
            size: announced_size(&folder).unwrap_or(received),
            received,
        }))
    }

    /// Where the bytes of a reserved file are written, and from which offset.
    ///
    /// Returns the path to write into. The caller streams; this only decides where, and
    /// refuses an offset past what is held — the same answer the bulk path gives, for the
    /// same reason: a client that guesses wrong would otherwise leave a hole in the middle
    /// of a volume and nothing would ever say so.
    pub fn writing_at(
        &self,
        id: &str,
        from: u64,
    ) -> std::result::Result<(PathBuf, u64), ReceiveError> {
        let folder = self
            .received_folder(id)
            .map_err(ReceiveError::Other)?
            .ok_or_else(|| ReceiveError::Unknown(format!("unknown intake: {id}")))?;
        let file = staged_file(&folder)
            .ok_or_else(|| ReceiveError::Unknown(format!("empty intake: {id}")))?;
        let held = crate::store::vfs::metadata(&file)
            .map(|m| m.len())
            .unwrap_or(0);
        if from > held {
            return Err(ReceiveError::BadOffset(BadOffset { received: held }));
        }
        Ok((file, held))
    }

    /// Reads what a staged file says about itself and proposes where it belongs.
    pub fn propose_for(&self, file: &Path) -> Result<Proposal> {
        let id = file
            .parent()
            .and_then(std::path::Path::file_name)
            .map(|n| n.to_string_lossy().to_string())
            .unwrap_or_default();
        let read = read_entry_json(file);
        let reading = reading_of(read.as_ref());
        let size = crate::store::vfs::metadata(file)
            .map(|m| m.len())
            .unwrap_or(0);
        let name = file
            .file_name()
            .unwrap_or_default()
            .to_string_lossy()
            .to_string();
        let from_name = crate::metadata::label::parse(
            file.file_stem()
                .unwrap_or_default()
                .to_string_lossy()
                .as_ref(),
        );
        let kind = if read
            .as_ref()
            .is_some_and(|r| r.kind.eq_ignore_ascii_case("CHAPTER"))
            || from_name.label.to_lowercase().contains("chap")
        {
            "CHAPTER"
        } else {
            "VOLUME"
        };
        let concerns = crate::scan::checks::coherence(
            &name,
            read.as_ref(),
            kind,
            crate::archive::cbz::read(file, false)
                .map(|c| c.pages.len() as i32)
                .unwrap_or(0),
            from_name.number,
        );
        tracing::info!(
            file = %file.file_name().unwrap_or_default().to_string_lossy(),
            size,
            work = reading.work.as_deref().unwrap_or("none"),
            "taken in"
        );
        let mut proposal = self.propose(
            &id,
            &name,
            size,
            reading,
            read.as_ref().and_then(|r| r.id.clone()).as_deref(),
        )?;
        proposal.concerns = concerns;
        Ok(proposal)
    }

    fn propose(
        &self,
        id: &str,
        name: &str,
        size: u64,
        read: FileReading,
        announced_id: Option<&str>,
    ) -> Result<Proposal> {
        let answer = |confidence, reason: String, candidates, replaces| Proposal {
            received: id.to_string(),
            name: name.to_string(),
            size,
            read: read.clone(),
            confidence,
            reason,
            candidates,
            replaces,
            concerns: Vec::new(),
        };

        // The file carries the id of a known entry: this is a round trip.
        if let Some(announced) = announced_id {
            let known: Option<String> = self.db.read(|cx| {
                cx.query_one(
                    "SELECT edition_id FROM entry WHERE id = ?1",
                    [announced],
                    |r| r.get::<_, String>(0),
                )
            })?;
            if let Some(edition_id) = known {
                return Ok(answer(
                    Confidence::Replacement,
                    "this file came from this library: it replaces the entry it names".into(),
                    vec![self.candidate(&edition_id)?],
                    Some(announced.to_string()),
                ));
            }
        }

        let Some(work) = read
            .work
            .as_deref()
            .map(str::trim)
            .filter(|w| !w.is_empty())
        else {
            return Ok(answer(
                Confidence::Unknown,
                "the file declares no work".into(),
                self.all_series()?,
                None,
            ));
        };

        let ids: Vec<String> = self.db.read(|cx| {
            cx.query(
                "SELECT e.id FROM edition e JOIN work w ON w.id = e.work_id
                 WHERE (w.name = ?1 COLLATE NOCASE OR w.title = ?1 COLLATE NOCASE)
                   AND (?2 IS NULL OR e.name = ?2 COLLATE NOCASE)",
                rusqlite::params![work, read.edition],
                |r| r.get::<_, String>(0),
            )
        })?;
        let candidates: Vec<SeriesCandidate> = ids
            .iter()
            .map(|id| self.candidate(id))
            .collect::<Result<_>>()?;

        Ok(match candidates.len() {
            0 => answer(
                Confidence::Unknown,
                format!("no series is named \"{work}\""),
                self.all_series()?,
                None,
            ),
            1 => {
                let series_id = candidates[0].series_id.clone();
                let occupant = match read.number {
                    Some(number) => self.entry_at_number(&series_id, number)?,
                    None => None,
                };
                match occupant {
                    Some(entry) => answer(
                        Confidence::Replacement,
                        format!(
                            "number {} is already taken in \"{}\"",
                            short(read.number.unwrap_or_default()),
                            candidates[0].name
                        ),
                        candidates,
                        Some(entry),
                    ),
                    None => answer(
                        Confidence::Certain,
                        format!("work \"{work}\" recognised, number free"),
                        candidates,
                        None,
                    ),
                }
            }
            n => answer(
                Confidence::Ambiguous,
                format!("{n} editions carry that name"),
                candidates,
                None,
            ),
        })
    }

    /// Files a staged file where the client confirmed it belongs.
    ///
    /// Only here does anything move, and the move is a rename when the inbox and the library
    /// share a filesystem — which is the reason they are required to.
    pub fn file(&self, received_id: &str, request: &FileRequest) -> Result<Filed> {
        let folder = self
            .received_folder(received_id)?
            .ok_or_else(|| absent(format!("unknown intake: {received_id}")))?;
        self.seal_if_whole(received_id)?;
        let source =
            staged_file(&folder).ok_or_else(|| absent(format!("empty intake: {received_id}")))?;
        // A place reserved by a pre-flight and never filled is not a volume. Filing it
        // would install a truncated archive, and nothing afterwards would tell anyone.
        if let Some(announced) = announced_size(&folder) {
            let held = crate::store::vfs::metadata(&source)
                .map(|m| m.len())
                .unwrap_or(0);
            if held < announced {
                return Err(invalid(format!(
                    "{held} of {announced} bytes received; the file is not all here yet"
                )));
            }
        }

        let series = self.series_of(&request.series_id)?;

        let Chosen {
            target,
            replacement,
            renamed,
        } = self.chosen_target(request, &series, &source)?;

        if let Some(parent) = target.parent() {
            crate::store::vfs::create_dir_all(parent)?;
        }
        move_or_copy(&source, &target)?;
        let _ = crate::store::vfs::remove_dir_all(&folder);

        // The same derivation the scan uses, and not the hash of the path it used to be:
        // a file stamped with one identity and indexed under another is a stamp that names
        // nothing. « This file, in this edition » — see `scan::identity`.
        let entry_id = crate::scan::identity::under(
            &request.series_id,
            &target.file_name().unwrap_or_default().to_string_lossy(),
        );
        let read = read_entry_json(&target);
        let number = read.as_ref().and_then(|r| r.number);
        if let Err(e) = self.records().stamp(
            &target,
            &entry_id,
            &series.work_name,
            series.edition_name.as_deref(),
            number,
            read.as_ref().map(|r| r.kind.as_str()).unwrap_or("VOLUME"),
        ) {
            tracing::warn!(file = %target.display(), error = %e, "could not stamp on arrival");
        }

        // The volume is filed and the staging gone: a count that could not be raised is a
        // courtesy lost, not a reason to answer 500 for a file that is in the library — the
        // retry was told "unknown intake" for a folder that no longer existed.
        let mut note = self
            .adjust_count(&request.series_id, &series, number)
            .unwrap_or_else(|why| {
                tracing::warn!(?why, series = %request.series_id, "the declared count was not raised");
                None
            });
        if renamed {
            let said = format!(
                "a file of that name was already there — filed as \"{}\"",
                target.file_name().unwrap_or_default().to_string_lossy()
            );
            note = Some(match note {
                Some(existing) => format!("{said}; {existing}"),
                None => said,
            });
        }
        tracing::info!(file = %target.display(), replacement, "filed");
        Ok(Filed {
            entry_id,
            path: target.to_string_lossy().to_string(),
            replacement,
            renamed,
            note,
        })
    }

    /// What the library says of an edition and of the work it belongs to, for naming a file.
    fn series_of(&self, series_id: &str) -> Result<Series> {
        self.db
            .read(|cx| {
                cx.query_one(
                    "SELECT e.path, e.status, e.volume_count, e.name AS edition_name,
                            w.name AS work_name,
                            (SELECT COUNT(*) FROM edition x WHERE x.work_id = e.work_id),
                            COALESCE(NULLIF(TRIM(w.title), ''), w.name), u.name
                     FROM edition e JOIN work w ON w.id = e.work_id
                     LEFT JOIN universe u ON u.id = w.universe_id WHERE e.id = ?1",
                    [series_id],
                    |r| {
                        Ok(Series {
                            path: PathBuf::from(r.get::<_, String>(0)?),
                            status: r.get(1)?,
                            volume_count: r.get(2)?,
                            edition_name: r.get(3)?,
                            work_name: r.get(4)?,
                            editions: r.get(5)?,
                            naming_title: r.get(6)?,
                            universe_name: r.get(7)?,
                        })
                    },
                )
            })?
            .ok_or_else(|| absent(format!("unknown series: {series_id}")))
    }

    /// Where a confirmed file goes, and whether that writes over a file that was there or
    /// finds it another name. Refused with both files described when nobody said which wins.
    fn chosen_target(
        &self,
        request: &FileRequest,
        series: &Series,
        source: &Path,
    ) -> Result<Chosen> {
        // The entry named must belong to the series named. Otherwise a request pairing
        // series A with an entry of series B writes over B's file and stamps it as A's —
        // the same destruction the naming rule below prevents, arriving by another door.
        let previous = match &request.replaces_entry_id {
            Some(id) => Some(
                self.entry_path_within(id, &request.series_id)?
                    .ok_or_else(|| {
                        invalid(format!(
                            "entry {id} does not belong to series {}",
                            request.series_id
                        ))
                    })?,
            ),
            None => None,
        };
        // True whichever way it was decided — by naming the entry, or by answering a
        // collision with REPLACE. Both write over a file that was there, and a client that
        // reads this field is asking "did something go away", not "how did I phrase it".
        let mut replacement = previous.is_some();
        // A name is not an identity. Two different volumes can be called "Tome 1.cbz" —
        // that is what comes out of a downloads folder more often than not — so the only
        // file this ever writes over is one somebody named: the entry to replace, or the
        // occupant of a name whose collision was answered.
        let mut renamed = false;
        let target = match previous {
            Some(path) => path,
            None => {
                let wanted = canonical_target(series, source);
                let mut occupied = series.path.join(&wanted);
                // A volume is not only a name: the same number in the same edition is the
                // same place, however the file holding it was called when it was filed. A
                // library imported before names were canonical is full of such files.
                if !crate::store::vfs::exists(&occupied) {
                    let read = read_entry_json(source);
                    let chapter = read
                        .as_ref()
                        .is_some_and(|r| r.kind.eq_ignore_ascii_case("chapter"));
                    let holder = match read.and_then(|r| r.number) {
                        Some(number) if chapter => self.db.read(|cx| {
                            cx.query_one(
                                "SELECT entry_id FROM chapter WHERE edition_id = ?1 AND number = ?2",
                                rusqlite::params![request.series_id, number],
                                |r| r.get::<_, String>(0),
                            )
                        })?,
                        Some(number) => self.entry_at_number(&request.series_id, number)?,
                        None => None,
                    };
                    if let Some(held) = holder {
                        if let Some(path) = self.entry_path_within(&held, &request.series_id)? {
                            occupied = path;
                        }
                    }
                }
                match (crate::store::vfs::exists(&occupied), request.on_collision) {
                    (false, _) => occupied,
                    (true, Some(OnCollision::Replace)) => {
                        replacement = true;
                        occupied
                    }
                    (true, Some(OnCollision::Rename)) => {
                        renamed = true;
                        free_name(&series.path, &wanted)
                    }
                    // Nobody has said which one wins. Refused, with what each of the two
                    // says about itself, so the question can be put about the volumes
                    // rather than about the file names.
                    (true, None) => {
                        return Err(anyhow::Error::new(self.collision(
                            &occupied,
                            source,
                            &series.path,
                            &wanted,
                        )?))
                    }
                }
            }
        };
        Ok(Chosen {
            target,
            replacement,
            renamed,
        })
    }

    /// What the two files at one name say about themselves.
    fn collision(
        &self,
        occupied: &Path,
        arriving: &Path,
        folder: &Path,
        wanted: &str,
    ) -> Result<Collision> {
        let there = read_entry_json(occupied);
        let coming = read_entry_json(arriving);
        let entry_id = self.db.read(|cx| {
            cx.query_one(
                "SELECT id FROM entry WHERE file = ?1",
                [occupied.to_string_lossy().as_ref()],
                |r| r.get::<_, String>(0),
            )
        })?;
        Ok(Collision {
            path: occupied.to_string_lossy().to_string(),
            entry_id,
            same_volume: same_volume(there.as_ref(), coming.as_ref()),
            agrees: agreements(there.as_ref(), coming.as_ref()),
            identical: identical(occupied, arriving),
            occupies: reading_of(there.as_ref()),
            arriving: reading_of(coming.as_ref()),
            would_become: free_name(folder, wanted)
                .file_name()
                .unwrap_or_default()
                .to_string_lossy()
                .to_string(),
        })
    }

    /// A volume arriving past the declared count.
    ///
    /// An ongoing series raises its own count — you do not have to edit the record before
    /// adding the volume that just came out. A completed series asks instead: an extra
    /// volume there is probably a mistake, and quietly moving the number would hide it.
    fn adjust_count(
        &self,
        series_id: &str,
        series: &Series,
        number: Option<f64>,
    ) -> Result<Option<String>> {
        let Some(number) = number.filter(|n| n.fract() == 0.0).map(|n| n as i32) else {
            return Ok(None);
        };
        let Some(declared) = series.volume_count.filter(|d| number > *d) else {
            return Ok(None);
        };
        if series.status.as_deref() == Some("ongoing") {
            self.records().patch_series(
                series_id,
                &crate::api::records::SeriesPatch {
                    volume_count: Some(Some(number)),
                    ..Default::default()
                },
            )?;
            Ok(Some(format!(
                "ongoing series: declared count raised from {declared} to {number}"
            )))
        } else {
            Ok(Some(format!(
                "volume {number} goes past the {declared} declared, and the series is not \
                 marked ongoing — worth checking"
            )))
        }
    }

    fn records(&self) -> Records<'_> {
        Records::new(&self.db)
    }

    /// Every file staged and not yet decided on.
    ///
    /// Nothing sweeps these. A proposal that is made and never answered — you closed the
    /// window on the modal — leaves its file in the inbox for good, and the inbox is on the
    /// library's own filesystem, so those are the library's own bytes. Listing them is what
    /// makes that visible instead of a slow leak; deleting them is still yours to ask for,
    /// as everything that removes a file here is.
    pub fn waiting(&self) -> Result<Vec<Waiting>> {
        let mut out = Vec::new();
        let Ok(folders) = crate::store::vfs::read_dir(&self.received) else {
            return Ok(out);
        };
        for folder in folders {
            let id = folder
                .file_name()
                .map(|n| n.to_string_lossy().to_string())
                .unwrap_or_default();
            let Some(origin) = Origin::of(&id) else {
                continue;
            };
            let Some(file) = staged_file(&folder) else {
                continue;
            };
            // A folder abandoned between the listing and this read is gone, not a reason for
            // the whole list to fail: one `DELETE /intake/{id}` at the wrong moment answered
            // every other waiting file with a 500.
            let Ok(meta) = crate::store::vfs::metadata(&file) else {
                continue;
            };
            out.push(Waiting {
                id,
                name: file
                    .file_name()
                    .unwrap_or_default()
                    .to_string_lossy()
                    .to_string(),
                size: announced_size(&folder).unwrap_or(meta.len()),
                last_touched_at: meta.modified_ms(),
                origin,
                only_copy: origin == Origin::Drop,
                received: meta.len(),
            });
        }
        out.sort_by_key(|w| w.last_touched_at);
        Ok(out)
    }

    pub fn abandon(&self, received_id: &str) -> Result<()> {
        if let Some(folder) = self.received_folder(received_id)? {
            let _ = crate::store::vfs::remove_dir_all(folder);
        }
        Ok(())
    }

    fn candidate(&self, series_id: &str) -> Result<SeriesCandidate> {
        let found = self.db.read(|cx| {
            cx.query_one(
                "SELECT e.id, w.name AS work, e.name AS edition, u.name AS universe
                 FROM edition e JOIN work w ON w.id = e.work_id
                 LEFT JOIN universe u ON u.id = w.universe_id WHERE e.id = ?1",
                [series_id],
                candidate_of,
            )
        })?;
        Ok(found.unwrap_or_else(|| SeriesCandidate {
            series_id: series_id.to_string(),
            name: series_id.to_string(),
        }))
    }

    /// Every edition as a candidate, named as [`Intake::candidate`] names one, in one query:
    /// asked per edition it was one question for each series of the library, at the moment a
    /// file with no work named was being proposed a place.
    fn all_series(&self) -> Result<Vec<SeriesCandidate>> {
        self.db.read(|cx| {
            cx.query(
                "SELECT e.id, w.name, e.name, u.name
                 FROM edition e JOIN work w ON w.id = e.work_id
                 LEFT JOIN universe u ON u.id = w.universe_id",
                [],
                candidate_of,
            )
        })
    }

    fn entry_at_number(&self, edition_id: &str, number: f64) -> Result<Option<String>> {
        self.db.read(|cx| {
            cx.query_one(
                "SELECT id FROM entry WHERE edition_id = ?1 AND volume_number = ?2",
                rusqlite::params![edition_id, number],
                |r| r.get::<_, String>(0),
            )
        })
    }

    fn entry_path_within(&self, entry_id: &str, edition_id: &str) -> Result<Option<PathBuf>> {
        Ok(self
            .db
            .read(|cx| {
                cx.query_one(
                    "SELECT file FROM entry WHERE id = ?1 AND edition_id = ?2",
                    [entry_id, edition_id],
                    |r| r.get::<_, String>(0),
                )
            })?
            .map(PathBuf::from))
    }

    fn received_folder(&self, id: &str) -> Result<Option<PathBuf>> {
        if Origin::of(id).is_none() || !crate::api::is_plain_id(id) {
            return Err(invalid("invalid id"));
        }
        let folder = self.received.join(id);
        Ok(crate::store::vfs::exists(&folder).then_some(folder))
    }
}

/// A file on its way in, and the folder it sits in until something claims it.
///
/// Cleared by its destructor rather than by an error branch, because the branch does not
/// always run: a client that hangs up mid-upload leaves the handler's future dropped at the
/// await it was sitting on, and nothing after that point executes. Only a destructor does.
/// Without this, every interrupted transfer left a folder — and a partial volume — in the
/// inbox for good.
pub struct Staging {
    file: PathBuf,
    keep: bool,
}

impl Staging {
    pub fn path(&self) -> &Path {
        &self.file
    }

    /// The file made it all the way to a proposal: it stays until it is filed or abandoned.
    pub fn keep(mut self) -> PathBuf {
        self.keep = true;
        self.file.clone()
    }
}

impl Drop for Staging {
    fn drop(&mut self) {
        if self.keep {
            return;
        }
        if let Some(folder) = self.file.parent() {
            let _ = crate::store::vfs::remove_dir_all(folder);
            tracing::info!(file = %self.file.display(), "upload interrupted, staging cleared");
        }
    }
}

/// What a file says about itself, in the shape that crosses the wire.
fn reading_of(read: Option<&EntryJson>) -> FileReading {
    FileReading {
        work: read.and_then(|r| r.work.clone()),
        edition: read.and_then(|r| r.edition.clone()),
        kind: read.map(|r| r.kind.clone()),
        number: read.and_then(|r| r.number),
        title: read.and_then(|r| r.title.clone()),
        chapter_count: read.map(|r| r.chapters.len()).unwrap_or(0),
    }
}

/// Whether two declarations describe the same volume.
///
/// **The fields that identify, and only those**: work, edition, type, number. Not the
/// title, not the summary, not the chapter markers — those are exactly what comes back
/// changed from a round trip, and a volume that has been retouched is still that volume.
///
/// An `id` settles it outright when both carry one: that is what a download stamps on its
/// way out, and two files carrying different ids are two entries whatever else they agree
/// on.
///
/// Silence is never a match. A file that says nothing about itself cannot be shown to be
/// the same as anything, and the answer to "I cannot tell" is to keep both — not to write
/// one over the other and find out afterwards.
pub fn same_volume(a: Option<&EntryJson>, b: Option<&EntryJson>) -> bool {
    let (Some(a), Some(b)) = (a, b) else {
        return false;
    };
    if let (Some(one), Some(other)) = (&a.id, &b.id) {
        return one == other;
    }
    let named = |value: &Option<String>| {
        value
            .as_deref()
            .map(str::trim)
            .filter(|v| !v.is_empty())
            .map(str::to_lowercase)
    };
    // A work is the least a file has to name to be recognisable at all.
    let (Some(work), Some(other_work)) = (named(&a.work), named(&b.work)) else {
        return false;
    };
    if work != other_work || named(&a.edition) != named(&b.edition) || a.kind != b.kind {
        return false;
    }
    // Two unnumbered volumes in one work are a hors-série and an artbook, not one volume
    // twice.
    matches!((a.number, b.number), (Some(one), Some(other)) if one == other)
}

/// The declared fields two files agree on, named.
///
/// Reported rather than weighed. [`same_volume`] answers the question the server can
/// answer; this is what a person needs in front of them to answer the one it cannot.
fn agreements(a: Option<&EntryJson>, b: Option<&EntryJson>) -> Vec<String> {
    let (Some(a), Some(b)) = (a, b) else {
        return Vec::new();
    };
    let same = |x: &Option<String>, y: &Option<String>| {
        let fold = |v: &Option<String>| {
            v.as_deref()
                .map(str::trim)
                .filter(|s| !s.is_empty())
                .map(str::to_lowercase)
        };
        matches!((fold(x), fold(y)), (Some(one), Some(other)) if one == other)
    };
    let mut out = Vec::new();
    if same(&a.work, &b.work) {
        out.push("work".into());
    }
    if same(&a.edition, &b.edition) {
        out.push("edition".into());
    }
    if a.kind == b.kind {
        out.push("type".into());
    }
    if matches!((a.number, b.number), (Some(one), Some(other)) if one == other) {
        out.push("number".into());
    }
    if same(&a.title, &b.title) {
        out.push("title".into());
    }
    if !a.chapters.is_empty() && a.chapters.len() == b.chapters.len() {
        out.push("chapterCount".into());
    }
    out
}

/// A candidate from a row of `id, work, edition, universe`.
fn candidate_of(r: &rusqlite::Row<'_>) -> rusqlite::Result<SeriesCandidate> {
    let parts: Vec<String> = [
        r.get::<_, Option<String>>(3)?,
        Some(r.get::<_, String>(1)?),
        r.get::<_, Option<String>>(2)?,
    ]
    .into_iter()
    .flatten()
    .collect();
    Ok(SeriesCandidate {
        series_id: r.get(0)?,
        name: parts.join(" · "),
    })
}

/// Whether the two files hold the same bytes.
///
/// The size first, which settles almost every case for nothing; the contents only when the
/// sizes match. Two full reads of a volume is a second on an SSD, spent at the one moment
/// someone is about to be asked a question — which is a good moment to spend it.
fn identical(a: &Path, b: &Path) -> bool {
    let size = |p: &Path| crate::store::vfs::metadata(p).ok().map(|m| m.len());
    if size(a) != size(b) || size(a).is_none() {
        return false;
    }
    // The import's own checksum: one way of reading a file to its end, not two that could
    // come to disagree about what the same bytes hash to.
    match (checksum(a), checksum(b)) {
        (Ok(one), Ok(other)) => one == other,
        _ => false,
    }
}

/// A path in `folder` that no file occupies, starting from `wanted` — the one naming rule a
/// reimport's additions follow too, so a file sent alone and the same file in a drop are
/// filed under the same name.
fn free_name(folder: &Path, wanted: &str) -> PathBuf {
    folder.join(free_name_among(folder, wanted, &HashSet::new()))
}

/// A rename when both sides share a filesystem, a copy when they do not.
///
/// The copy is the price of getting the inbox wrong, and it is worth saying so: nine
/// gigabytes moved instantly, or nine gigabytes written twice.
///
/// A copy onto a disk is made beside the target and renamed over it, once whole and written
/// out: a full disk stopped a copy made straight onto the target half way, and left a volume
/// cut short under the name of the one it was to replace.
pub fn move_or_copy(source: &Path, target: &Path) -> Result<()> {
    use crate::store::vfs;
    if vfs::rename(source, target).is_ok() {
        return Ok(());
    }
    tracing::warn!("the inbox is not on the library's filesystem — copying instead of renaming");
    // A sealed library puts a file in whole or not at all.
    if vfs::is_mounted(target) {
        vfs::copy(source, target)?;
    } else {
        let name = target
            .file_name()
            .map(|n| n.to_string_lossy().into_owned())
            .unwrap_or_default();
        let part = target.with_file_name(format!("{name}.leaf-copy"));
        let _ = vfs::remove_file(&part);
        let copied = vfs::copy(source, &part)
            .and_then(|_| std::fs::File::open(&part)?.sync_all())
            .and_then(|()| vfs::rename(&part, target));
        if let Err(e) = copied {
            let _ = vfs::remove_file(&part);
            return Err(anyhow::Error::new(e).context(format!(
                "copying {} to {}",
                source.display(),
                target.display()
            )));
        }
        // Best effort: the file is in place and whole, and an error here would answer « not
        // done » for a file that is done — and leave the source behind, to be filed a second time.
        if let Some(folder) = target.parent() {
            if let Err(e) = vfs::sync_folder(folder) {
                tracing::warn!(folder = %folder.display(), error = %e, "the folder could not be synced");
            }
        }
    }
    let _ = vfs::remove_file(source);
    Ok(())
}

pub fn token() -> String {
    // Not a secret, but it must not collide: two uploads landing in the same folder would
    // file each other's bytes.
    // The system's source, whatever the system: `/dev/urandom` is not a path on Windows.
    let mut bytes = [0u8; 8];
    getrandom::fill(&mut bytes).expect("the system random source");
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

fn short(value: f64) -> String {
    if value.fract() == 0.0 {
        format!("{}", value as i64)
    } else {
        format!("{value}")
    }
}

fn is_zero(value: &usize) -> bool {
    *value == 0
}

/// The name a staged file is filed under: the one the library gives a volume, whichever door
/// it came through. A file that says neither a number nor a title keeps the name it had, as
/// an import does — there is nothing to build a name from.
pub fn canonical_target(series: &Series, source: &Path) -> String {
    let had = source
        .file_name()
        .unwrap_or_default()
        .to_string_lossy()
        .to_string();
    let Some(read) = read_entry_json(source) else {
        return had;
    };
    let title = read.title.as_deref().filter(|t| !t.trim().is_empty());
    if read.number.is_none() && title.is_none() {
        return had;
    }
    let file = match had.rsplit_once('.') {
        Some((stem, ext)) if ext.eq_ignore_ascii_case("zip") => format!("{stem}.cbz"),
        _ => had,
    };
    crate::store::naming::file_name(&crate::store::naming::Parts {
        universe: series.universe_name.as_deref(),
        work: &series.naming_title,
        edition: series.edition_name.as_deref(),
        editions: series.editions,
        chapter: read.kind.eq_ignore_ascii_case("chapter"),
        number: read.number,
        title,
        file: &file,
    })
}
