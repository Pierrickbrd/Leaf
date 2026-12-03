//! Which libraries are open, with which key, for whom. Memory only.
//!
//! A key is held here while a library is open and written nowhere: not in the index, not in a
//! log, not in a file beside it. A restart closes everything, which is the point — the common
//! library opens again when a device that has an envelope next speaks, a personal one when its
//! owner types the password.
//!
//! **A session is `(device, profile)`.** A personal library opened on one device opens nothing on
//! another, and a device that switches profile leaves the personal library of the one it left.
//! The key itself is shared between the sessions of one library (one `Arc`), and is overwritten
//! when the last session lets go of it.

use std::collections::HashMap;
use std::sync::{Arc, Mutex};

use super::keys::MasterKey;

/// What one session is, and when it last did anything.
#[derive(Debug, Clone, PartialEq, Eq, Hash)]
struct Seat {
    device: String,
    profile: String,
}

struct Held {
    key: Arc<MasterKey>,
    /// `None` for the common library, which every device with an envelope reads: its being open
    /// is the server's, not a person's. For a personal one, who holds it open, and since when
    /// each last asked for it (milliseconds, the caller's clock).
    seats: Option<HashMap<Seat, i64>>,
}

#[derive(Default)]
pub struct Vault {
    held: Mutex<HashMap<String, Held>>,
}

impl Vault {
    pub fn new() -> Self {
        Vault::default()
    }

    fn held(&self) -> std::sync::MutexGuard<'_, HashMap<String, Held>> {
        // A poisoned lock means a thread died holding keys; the keys are still only keys.
        self.held
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
    }

    /// The common library, open for as long as the server runs. A second call is a no-op: the key
    /// that is held is already the right one.
    pub fn open_common(&self, id: &str, key: MasterKey) {
        self.held().entry(id.to_string()).or_insert(Held {
            key: Arc::new(key),
            seats: None,
        });
    }

    /// A personal library, opened for `device` as `profile`. If another session already holds it
    /// open, that key is kept and this one's dropped (and overwritten).
    pub fn open_personal(&self, id: &str, key: MasterKey, device: &str, profile: &str, now: i64) {
        let seat = Seat {
            device: device.to_string(),
            profile: profile.to_string(),
        };
        let mut held = self.held();
        let entry = held.entry(id.to_string()).or_insert(Held {
            key: Arc::new(key),
            seats: Some(HashMap::new()),
        });
        if let Some(seats) = entry.seats.as_mut() {
            seats.insert(seat, now);
        }
    }

    /// Whether the library is open for anybody.
    pub fn is_open(&self, id: &str) -> bool {
        self.held().contains_key(id)
    }

    /// Whether this session may read the library: the common one if it is open, a personal one if
    /// this device, as this profile, opened it. Marks the session as used.
    pub fn key_for(
        &self,
        id: &str,
        device: &str,
        profile: &str,
        now: i64,
    ) -> Option<Arc<MasterKey>> {
        let mut held = self.held();
        let entry = held.get_mut(id)?;
        match entry.seats.as_mut() {
            None => Some(entry.key.clone()),
            Some(seats) => {
                let seat = Seat {
                    device: device.to_string(),
                    profile: profile.to_string(),
                };
                let last = seats.get_mut(&seat)?;
                *last = now;
                Some(entry.key.clone())
            }
        }
    }

    /// The key of an open personal library, whoever holds it: for the server's own work of
    /// bringing the library up when a session has just opened it. Never for answering a request —
    /// that is [`Vault::key_for`], which asks who is asking.
    pub fn any_key(&self, id: &str) -> Option<Arc<MasterKey>> {
        self.held().get(id).map(|h| Arc::clone(&h.key))
    }

    /// One session closed; the library with it if it was the last.
    pub fn close_personal(&self, id: &str, device: &str, profile: &str) {
        let mut held = self.held();
        let Some(entry) = held.get_mut(id) else {
            return;
        };
        if let Some(seats) = entry.seats.as_mut() {
            seats.retain(|seat, _| !(seat.device == device && seat.profile == profile));
            if seats.is_empty() {
                held.remove(id);
            }
        }
    }

    /// A device switched profile, or went: whatever personal library it held open as another
    /// profile is closed. `keep` is the profile it is now.
    pub fn switched(&self, device: &str, keep: Option<&str>) {
        self.drop_seats(|seat| seat.device == device && Some(seat.profile.as_str()) != keep);
    }

    /// Every session of a device, closed: the device was revoked, or quit.
    pub fn close_device(&self, device: &str) {
        self.switched(device, None);
    }

    /// A personal library closed for everyone: it was deleted.
    pub fn close_library(&self, id: &str) {
        self.held().remove(id);
    }

    /// The sessions that have done nothing since `now − idle` closed, and the libraries nobody
    /// holds any more with them. Returns how many sessions went.
    pub fn sweep(&self, now: i64, idle: i64) -> usize {
        let mut gone = 0;
        let mut held = self.held();
        for entry in held.values_mut() {
            if let Some(seats) = entry.seats.as_mut() {
                let before = seats.len();
                seats.retain(|_, last| now - *last < idle);
                gone += before - seats.len();
            }
        }
        held.retain(|_, entry| entry.seats.as_ref().is_none_or(|s| !s.is_empty()));
        gone
    }

    fn drop_seats(&self, drop_it: impl Fn(&Seat) -> bool) {
        let mut held = self.held();
        for entry in held.values_mut() {
            if let Some(seats) = entry.seats.as_mut() {
                seats.retain(|seat, _| !drop_it(seat));
            }
        }
        held.retain(|_, entry| entry.seats.as_ref().is_none_or(|s| !s.is_empty()));
    }

    /// Every personal library that is open, and how many sessions hold it: for a count in a log
    /// that never says whose.
    pub fn open_personal_count(&self) -> usize {
        self.held().values().filter(|h| h.seats.is_some()).count()
    }
}
