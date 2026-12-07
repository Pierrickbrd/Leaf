//! The libraries, who may have a personal one, and the envelopes that keep their keys.
//!
//! There is one **common** library (id `common`), which everyone with a device reads, and at most
//! one **personal** library a profile (id `personal:<profile>`). Nothing here opens anything: this
//! is the *table* — which libraries exist, whose, in what colour, and what envelopes they have.
//! Opening is `crypto::vault`'s, and it is memory only.
//!
//! **Who may have one** is a function of the profile alone, so that the door and the tests ask
//! the same question: whoever may import, and is not restricted. The right is not a fourth box;
//! importing is the reason to have somewhere of one's own. A profile that loses the right keeps
//! the library, which is *suspended* — locked and untouched — until the right comes back or
//! the principal deletes it, which is a separate, confirmed gesture.

use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::Arc;

use anyhow::Result;
use rusqlite::{params, Row};

use super::db::Db;
use super::profiles::{Kind as ProfileKind, Profile};
use crate::crypto::keys::{Envelope, Kind};
use crate::crypto::objects::Anchor;

pub const COMMON: &str = "common";

/// The id of a profile's personal library.
pub fn personal_id(profile_id: &str) -> String {
    format!("personal:{profile_id}")
}

/// Whether this profile may have a personal library: it may import, and it is not restricted.
/// The principal always may. Pure, and the only place the rule is written.
pub fn may_have(profile: &Profile) -> bool {
    match profile.kind {
        ProfileKind::Principal => true,
        ProfileKind::Reader => profile.rights.import,
        ProfileKind::Restricted => false,
    }
}

/// A library of the table.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Library {
    pub id: String,
    /// `None` for the common library.
    pub profile_id: Option<String>,
    /// The id of a palette (`desktop/data/palettes.json`); `None` for the common library, which
    /// keeps the interface's own accent.
    pub color: Option<String>,
    pub created_at: i64,
}

/// How far the common library is into being sealed (`library encrypt`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Phase {
    /// Files in the clear, as every library began.
    Clear,
    /// Begun and not finished: some files are objects, the clear tree is still the truth. The
    /// server does not start on it; the same command resumes it.
    Sealing,
    /// Every object read back and compared. From here the objects are the library.
    Sealed,
}

impl Phase {
    pub fn text(self) -> &'static str {
        match self {
            Phase::Clear => "clear",
            Phase::Sealing => "sealing",
            Phase::Sealed => "sealed",
        }
    }

    fn parse(text: &str) -> Phase {
        match text {
            "sealing" => Phase::Sealing,
            "sealed" => Phase::Sealed,
            _ => Phase::Clear,
        }
    }
}

/// What a profile has of a personal library, apart from whether it is open (that is memory).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Standing {
    /// None, and the profile may not have one: the interface does not hear of it.
    Unavailable,
    /// None yet, and the profile may make one.
    Absent,
    /// One, and the profile may use it.
    Held,
    /// One, and the profile may no longer use it: kept, locked, until the right returns.
    Suspended,
}

#[derive(Debug, PartialEq, Eq)]
pub enum Refusal {
    /// The profile may not have a personal library.
    NotEntitled,
    /// It has one already.
    AlreadyHasOne,
    /// There is no such library.
    NoSuchLibrary,
}

#[derive(Clone)]
pub struct Libraries {
    db: Arc<Db>,
}

/// The row of a library, as the anchor of its sealed directory.
struct Held {
    libraries: Libraries,
    id: String,
    /// The highest generation not yet written to the index, and whether a thread is on it.
    pending: Arc<Pending>,
}

#[derive(Default)]
struct Pending {
    /// Nought when there is nothing to write: a generation starts at one.
    generation: AtomicU64,
    running: AtomicBool,
}

impl Anchor for Held {
    fn seen(&self) -> Result<u64> {
        self.libraries.generation(&self.id)
    }

    /// On a thread of its own: a directory is written from wherever a file is, a scan's
    /// transaction included, and the index has one writer. Waiting for it there would wait for
    /// the very transaction that is writing. The value only goes up, so the order the threads
    /// finish in does not matter.
    ///
    /// **One thread at a time, and the highest generation it was given.** A thread for each
    /// generation made sealing a library of sixty thousand files start sixty thousand of them, each
    /// to wait for the writer in turn to raise a number the last of them raised past anyway.
    fn keep(&self, generation: u64) {
        self.pending
            .generation
            .fetch_max(generation, Ordering::AcqRel);
        if self.pending.running.swap(true, Ordering::AcqRel) {
            return;
        }
        let (libraries, id, pending) = (
            self.libraries.clone(),
            self.id.clone(),
            Arc::clone(&self.pending),
        );
        std::thread::spawn(move || loop {
            let next = pending.generation.swap(0, Ordering::AcqRel);
            if next != 0 {
                if let Err(error) = libraries.raise_generation(&id, next) {
                    tracing::warn!(
                        "the generation of a sealed library could not be kept: {error:#}"
                    );
                }
                continue;
            }
            pending.running.store(false, Ordering::Release);
            // A generation given between the swap above and this release saw the thread running
            // and left: take it back up unless another thread already has.
            if pending.generation.load(Ordering::Acquire) == 0
                || pending.running.swap(true, Ordering::AcqRel)
            {
                break;
            }
        });
    }
}

fn library_row(r: &Row) -> rusqlite::Result<Library> {
    Ok(Library {
        id: r.get(0)?,
        profile_id: r.get(1)?,
        color: r.get(2)?,
        created_at: r.get(3)?,
    })
}

fn envelope_row(r: &Row) -> rusqlite::Result<Option<Envelope>> {
    let kind: String = r.get(1)?;
    let nonce: Vec<u8> = r.get(5)?;
    let (Some(kind), Ok(nonce)) = (Kind::parse(&kind), <[u8; 12]>::try_from(nonce)) else {
        // A row this code did not write: not an envelope, and not worth stopping the others for.
        return Ok(None);
    };
    Ok(Some(Envelope {
        library: r.get(0)?,
        kind,
        holder: r.get(2)?,
        salt: r.get(3)?,
        params: r.get(4)?,
        nonce,
        wrapped: r.get(6)?,
    }))
}

const ENVELOPE_COLUMNS: &str = "library_id, kind, holder, salt, params, nonce, wrapped";

impl Libraries {
    pub fn new(db: Arc<Db>) -> Self {
        Libraries { db }
    }

    /// What `profile` has of a personal library.
    pub fn standing(&self, profile: &Profile) -> Result<Standing> {
        let has = self.personal_of(&profile.id)?.is_some();
        Ok(match (has, may_have(profile)) {
            (false, false) => Standing::Unavailable,
            (false, true) => Standing::Absent,
            (true, true) => Standing::Held,
            (true, false) => Standing::Suspended,
        })
    }

    pub fn get(&self, id: &str) -> Result<Option<Library>> {
        self.db.read(|cx| {
            cx.query_one(
                "SELECT id, profile_id, color, created_at FROM library WHERE id = ?1",
                [id],
                library_row,
            )
        })
    }

    /// Where the common library is: `Clear` for a server that has never been asked.
    pub fn common_phase(&self) -> Result<Phase> {
        let phase: Option<String> = self.db.read(|cx| {
            cx.query_one("SELECT phase FROM library WHERE id = ?1", [COMMON], |r| {
                r.get(0)
            })
        })?;
        Ok(phase.map_or(Phase::Clear, |p| Phase::parse(&p)))
    }

    /// Moves the common library to `phase`, writing its row if the server has never asked for it.
    pub fn set_common_phase(&self, phase: Phase, now: i64) -> Result<()> {
        self.common(now)?;
        self.db.write(|cx| {
            cx.execute(
                "UPDATE library SET phase = ?2 WHERE id = ?1",
                params![COMMON, phase.text()],
            )
        })?;
        Ok(())
    }

    /// The highest generation of the library's sealed directory ever written: `0` until one is.
    pub fn generation(&self, id: &str) -> Result<u64> {
        let seen: Option<i64> = self.db.read(|cx| {
            cx.query_one("SELECT generation FROM library WHERE id = ?1", [id], |r| {
                r.get(0)
            })
        })?;
        Ok(seen.map_or(0, |g| u64::try_from(g).unwrap_or(0)))
    }

    /// Remembers `generation` if it is higher than the one held.
    fn raise_generation(&self, id: &str, generation: u64) -> Result<()> {
        let generation = i64::try_from(generation)?;
        self.db.write(|cx| {
            cx.execute(
                "UPDATE library SET generation = ?2 WHERE id = ?1 AND generation < ?2",
                params![id, generation],
            )
        })?;
        Ok(())
    }

    /// Forgets what was seen of a library's directory, for the one case where a new tree takes
    /// the place of the old one on purpose: the key rotated, every file sealed again.
    pub fn forget_generation(&self, id: &str) -> Result<()> {
        self.db
            .write(|cx| cx.execute("UPDATE library SET generation = 0 WHERE id = ?1", [id]))?;
        Ok(())
    }

    /// What the sealed directory of library `id` is compared with when its folder is opened.
    pub fn anchor(&self, id: &str) -> Arc<dyn Anchor> {
        Arc::new(Held {
            pending: Arc::default(),
            libraries: self.clone(),
            id: id.to_string(),
        })
    }

    pub fn personal_of(&self, profile_id: &str) -> Result<Option<Library>> {
        self.get(&personal_id(profile_id))
    }

    /// The common library's row, written the first time it is asked for: it is there from the
    /// day the server is, and a table that had to be seeded by hand would be one more thing to
    /// forget.
    pub fn common(&self, now: i64) -> Result<Library> {
        self.db.write(|cx| {
            cx.execute(
                "INSERT OR IGNORE INTO library (id, profile_id, color, created_at)
                 VALUES (?1, NULL, NULL, ?2)",
                params![COMMON, now],
            )
        })?;
        Ok(self.get(COMMON)?.expect("just written"))
    }

    /// A personal library for `profile`, with the envelopes that open it, in one transaction:
    /// never a library nobody can open, nor envelopes of a library that is not there.
    pub fn create_personal(
        &self,
        profile: &Profile,
        color: &str,
        envelopes: &[Envelope],
        now: i64,
    ) -> Result<Result<Library, Refusal>> {
        if !may_have(profile) {
            return Ok(Err(Refusal::NotEntitled));
        }
        let id = personal_id(&profile.id);
        let outcome = self.db.write(|cx| {
            let taken: Option<i64> =
                cx.query_one("SELECT 1 FROM library WHERE id = ?1", [&id], |r| r.get(0))?;
            if taken.is_some() {
                return Ok(Err(Refusal::AlreadyHasOne));
            }
            cx.execute(
                "INSERT INTO library (id, profile_id, color, created_at) VALUES (?1, ?2, ?3, ?4)",
                params![id, profile.id, color, now],
            )?;
            for envelope in envelopes {
                insert_envelope(cx, envelope)?;
            }
            Ok(Ok(()))
        })?;
        Ok(outcome.map(|()| Library {
            id,
            profile_id: Some(profile.id.clone()),
            color: Some(color.to_string()),
            created_at: now,
        }))
    }

    pub fn set_color(&self, id: &str, color: &str) -> Result<Result<(), Refusal>> {
        let changed = self.db.write(|cx| {
            cx.execute(
                "UPDATE library SET color = ?1 WHERE id = ?2 AND profile_id IS NOT NULL",
                params![color, id],
            )
        })?;
        Ok(if changed == 0 {
            Err(Refusal::NoSuchLibrary)
        } else {
            Ok(())
        })
    }

    /// Every envelope of a library, in no order.
    pub fn envelopes(&self, library_id: &str) -> Result<Vec<Envelope>> {
        let rows = self.db.read(|cx| {
            cx.query(
                &format!("SELECT {ENVELOPE_COLUMNS} FROM envelope WHERE library_id = ?1"),
                [library_id],
                envelope_row,
            )
        })?;
        Ok(rows.into_iter().flatten().collect())
    }

    /// One envelope, put in place of the one of the same kind and holder: a changed password, a
    /// recovery key drawn anew, a device that came back.
    pub fn put_envelope(&self, envelope: &Envelope) -> Result<Result<(), Refusal>> {
        self.db.write(|cx| {
            let there: Option<i64> = cx.query_one(
                "SELECT 1 FROM library WHERE id = ?1",
                [&envelope.library],
                |r| r.get(0),
            )?;
            if there.is_none() {
                return Ok(Err(Refusal::NoSuchLibrary));
            }
            insert_envelope(cx, envelope)?;
            Ok(Ok(()))
        })
    }

    /// Several envelopes put in place together: a recovery that changes the password and draws a
    /// new recovery key must never leave one of the two changed and the other not.
    pub fn put_envelopes(&self, envelopes: &[Envelope]) -> Result<Result<(), Refusal>> {
        self.db.write(|cx| {
            for envelope in envelopes {
                let there: Option<i64> = cx.query_one(
                    "SELECT 1 FROM library WHERE id = ?1",
                    [&envelope.library],
                    |r| r.get(0),
                )?;
                if there.is_none() {
                    return Ok(Err(Refusal::NoSuchLibrary));
                }
                insert_envelope(cx, envelope)?;
            }
            Ok(Ok(()))
        })
    }

    /// Every envelope of a library replaced by `envelopes`, in one transaction: the library's key
    /// changed, so no envelope that opened the old one may outlive it, and none of the new may be
    /// missing.
    pub fn replace_envelopes(&self, library_id: &str, envelopes: &[Envelope]) -> Result<()> {
        self.db.write(|cx| {
            cx.execute("DELETE FROM envelope WHERE library_id = ?1", [library_id])?;
            for envelope in envelopes {
                insert_envelope(cx, envelope)?;
            }
            Ok(())
        })
    }

    /// The envelope of a device that is no more: its key is not a way in any longer.
    pub fn forget_device(&self, device_id: &str) -> Result<usize> {
        self.db.write(|cx| {
            cx.execute(
                "DELETE FROM envelope WHERE kind = 'device' AND holder = ?1",
                [device_id],
            )
        })
    }

    /// A personal library and its envelopes, gone. The row only: the files are the caller's,
    /// and are removed first, so that a failure leaves the library whole.
    pub fn delete_personal(&self, profile_id: &str) -> Result<Result<(), Refusal>> {
        let deleted = self.db.write(|cx| {
            cx.execute(
                "DELETE FROM library WHERE id = ?1 AND profile_id IS NOT NULL",
                [personal_id(profile_id)],
            )
        })?;
        Ok(if deleted == 0 {
            Err(Refusal::NoSuchLibrary)
        } else {
            Ok(())
        })
    }
}

fn insert_envelope(cx: &super::db::Cx, e: &Envelope) -> Result<()> {
    cx.execute(
        "INSERT OR REPLACE INTO envelope (library_id, kind, holder, salt, params, nonce, wrapped)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)",
        params![
            e.library,
            e.kind.text(),
            e.holder,
            e.salt,
            e.params,
            &e.nonce[..],
            e.wrapped
        ],
    )?;
    Ok(())
}
