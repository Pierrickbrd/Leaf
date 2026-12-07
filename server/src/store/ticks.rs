//! What changed in a library, said as numbers that only go up.
//!
//! A client that shows something must learn that it is no longer true without asking every few
//! seconds whether it is. Each library keeps a counter for each kind of thing a person can
//! change in it, and `GET /changes` (`api::changes`) answers when one of them has moved. A
//! counter says *that* something changed, never *what*: the client reloads what it shows for
//! that domain, so there is no second path by which a value can reach a screen and no second
//! copy of it to keep right.
//!
//! **Counted where the write is, not where the route is.** [`Db::write`](super::Db::write) is the
//! one door every change to the index goes through, and the connection's update hook says which
//! tables a transaction touched, so a route added next year that writes through it is counted
//! without anybody remembering to. A test (`tests/ticks.rs`) refuses a table of the schema that
//! names no domain: a migration that adds one fails there rather than in a screen that stays old.
//!
//! **After the commit, never before, never on a rollback.** The hook only notes; the counters
//! move when the transaction has landed, because a reader woken any earlier would reload the
//! library as it was and the screen would stay old until the next change. A transaction that
//! is undone moves nothing.
//!
//! **Reading is per profile.** What one profile has read is nothing the others are told: the
//! counter of progress is the profile's own, plus one that stands for everybody for the writes
//! that cannot say whose they are (an erased volume takes the places of every profile with it).

use std::collections::HashMap;
use std::sync::{Mutex, MutexGuard, PoisonError};

use tokio::sync::watch;

/// A thing a person can change, and a screen can show.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Domain {
    /// What the library holds: universes, works, editions, volumes, their metadata and covers.
    Catalogue,
    /// Where each profile is in what it reads, and how it reads it. Kept per profile.
    Progress,
    /// The household's profiles.
    Profiles,
    /// The devices linked to the household, and the codes waiting to link one.
    Devices,
    /// The libraries of the household: the personal ones, their colour and their state.
    Libraries,
    /// A scan or an import in progress. Not a table: said by the runner that owns it.
    Scan,
}

impl Domain {
    pub const ALL: [Domain; 6] = [
        Domain::Catalogue,
        Domain::Progress,
        Domain::Profiles,
        Domain::Devices,
        Domain::Libraries,
        Domain::Scan,
    ];

    fn bit(self) -> u8 {
        1 << (self as u8)
    }

    /// The word a client reads in the answer.
    pub fn name(self) -> &'static str {
        match self {
            Domain::Catalogue => "catalogue",
            Domain::Progress => "progress",
            Domain::Profiles => "profiles",
            Domain::Devices => "devices",
            Domain::Libraries => "libraries",
            Domain::Scan => "scan",
        }
    }
}

/// What a table of the schema is part of. `None` is for the ones nobody can see: the state
/// of a rename in the middle, a version stamp, the index SQLite keeps of its own.
///
/// Matched on the name alone, whichever database holds it: a sealed library keeps `progress` in
/// a file attached beside the index and the hook is told the table, not the file.
pub fn domain_of(table: &str) -> Option<Domain> {
    Some(match table {
        "universe" | "work" | "work_genre" | "work_author" | "work_artist" | "work_tag"
        | "entry_author" | "entry_artist" | "edition" | "arc" | "entry" | "chapter" | "page"
        | "search_ref" | "reading_order" | "reading_order_step" | "import_origin"
        | "replaced_file" | "entry_arrival" => Domain::Catalogue,
        // `search` is the full-text table; SQLite keeps its pieces in tables named after it.
        t if t == "search" || t.starts_with("search_") => Domain::Catalogue,
        "progress" | "profile_reading_choice" | "progress_orphan" | "direction_orphan" => {
            Domain::Progress
        }
        "profile" | "household" => Domain::Profiles,
        "device" | "link_code" | "closed" => Domain::Devices,
        "library" | "envelope" => Domain::Libraries,
        _ => return None,
    })
}

/// Tables that are in the schema and say nothing a screen shows. Listed so that a table is
/// never silently ignored: the test names every table as one or the other.
pub const UNSEEN: &[&str] = &["rename_plan", "rename_step", "sqlite_sequence"];

/// The counters of one library, as a client reads them.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Counts {
    pub domains: [u64; Domain::ALL.len()],
    /// Moves when a write could not say whose reading it touched: every profile reloads.
    pub everybody: u64,
    /// Moves when a profile's own reading did.
    pub profiles: HashMap<String, u64>,
}

impl Counts {
    /// Where a library's counters stand when it is opened: not at nought but at the second it is,
    /// so that a token held from before a restart never matches what the server says afterwards.
    /// From nought, a client holding `1.0.0.0.0.0` and a server that wrote the catalogue once since
    /// restarting agreed on the same token, and nothing was announced (found in the review of
    /// 6 December 2026). Every counter differs from every one the last run said, so a client
    /// reads a restart as everything having moved, which is the safe thing to read.
    fn starting() -> Self {
        let seed = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .map_or(0, |since| since.as_secs());
        Counts {
            domains: [seed; Domain::ALL.len()],
            everybody: seed,
            profiles: HashMap::new(),
        }
    }

    pub fn of(&self, domain: Domain) -> u64 {
        self.domains[domain as usize]
    }

    /// The counter of reading for one profile: its own and everybody's. Only ever goes up,
    /// since both parts do.
    pub fn reading_of(&self, profile: &str) -> u64 {
        self.everybody + self.profiles.get(profile).copied().unwrap_or(0)
    }
}

/// What the open transaction touched, noted by the hook and settled by the commit.
#[derive(Default)]
struct Pending {
    mask: u8,
    profiles: Vec<String>,
    /// The transaction said that what it writes is nothing a screen shows.
    quiet: bool,
}

/// The counters of one library, and the way to be told when one moves.
pub struct Ticks {
    pending: Mutex<Pending>,
    counts: watch::Sender<Counts>,
}

impl Default for Ticks {
    fn default() -> Self {
        Ticks {
            pending: Mutex::new(Pending::default()),
            counts: watch::channel(Counts::starting()).0,
        }
    }
}

/// A mutex's contents, whether or not a thread panicked holding it.
///
/// What each lock in this server guards is left whole by a panic — a counter, a map, a pool —
/// and refusing the next caller because of one turned a single panic into a server that could
/// never touch that state again. The line this replaces stood, with its comment, in forty-nine
/// places. A panic while noting a table leaves nothing half-done that the next transaction would
/// read: `discard` runs at the start of each.
pub fn locked<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

impl Ticks {
    /// A table was written in the open transaction.
    pub(super) fn touched(&self, table: &str) {
        if let Some(domain) = domain_of(table) {
            locked(&self.pending).mask |= domain.bit();
        }
    }

    /// The open transaction wrote the reading of `profile`: it, and no other, is told.
    pub(super) fn named(&self, profile: &str) {
        let mut pending = locked(&self.pending);
        if !pending.profiles.iter().any(|p| p == profile) {
            pending.profiles.push(profile.to_owned());
        }
    }

    /// The open transaction writes something no screen shows: the minute a device was last seen,
    /// which every request would otherwise turn into a change for every other device.
    pub(super) fn quiet(&self) {
        locked(&self.pending).quiet = true;
    }

    /// Forgets what the transaction touched: it was undone, or has not begun.
    pub(super) fn discard(&self) {
        *locked(&self.pending) = Pending::default();
    }

    /// The transaction landed: moves what it touched, once, and wakes whoever waits.
    pub(super) fn settle(&self) {
        let pending = std::mem::take(&mut *locked(&self.pending));
        // A profile named by a write that then wrote nothing (an entry not found) moves nothing.
        if pending.mask == 0 || pending.quiet {
            return;
        }
        self.counts.send_modify(|counts| {
            for domain in Domain::ALL {
                if pending.mask & domain.bit() == 0 || domain == Domain::Progress {
                    continue;
                }
                counts.domains[domain as usize] += 1;
            }
            if pending.mask & Domain::Progress.bit() != 0 {
                counts.domains[Domain::Progress as usize] += 1;
                if pending.profiles.is_empty() {
                    counts.everybody += 1;
                }
                for profile in pending.profiles {
                    *counts.profiles.entry(profile).or_insert(0) += 1;
                }
            }
        });
    }

    /// Said by whoever owns a state that is not in a table (a scan under way).
    pub fn moved(&self, domain: Domain) {
        self.counts
            .send_modify(|counts| counts.domains[domain as usize] += 1);
    }

    pub fn counts(&self) -> Counts {
        self.counts.borrow().clone()
    }

    /// For waiting on a change: `changed()` returns when any counter has moved since the last
    /// time this receiver looked.
    pub fn subscribe(&self) -> watch::Receiver<Counts> {
        self.counts.subscribe()
    }
}
