//! `GET /changes` — what has changed since the client last looked, answered as soon as it has.
//!
//! A screen that shows what another device can change has two ways to stay true: ask again every
//! few seconds, which is a request per screen per device for nothing most of the time, or ask
//! once and be answered when there is something to say. This is the second. The request is held
//! open for at most [`LONGEST_WAIT`] seconds; it comes back at once when a counter of
//! [`store::ticks`](crate::store::ticks) is already ahead of what the client holds, and after
//! a short pause when one moves while it waits — a scan writes thousands of rows and the
//! client should hear of one change, not of each.
//!
//! **Counters, not contents.** The answer says *that* the catalogue changed, never *what*: a
//! client reloads what it shows for that domain, the way it loads it the first time. There is no
//! second path for a value to reach a screen, so no second copy of it to keep right.
//!
//! **The library asked and the household beside it.** `X-Leaf-Library` names the library whose
//! catalogue, reading and scan are watched; profiles, devices and the list of libraries are the
//! household's and are the same whichever it is. The reading counter is the caller's profile's
//! own: what another profile reads is not said.
//!
//! **Nothing here keeps anything open.** The wait is on the counters' own channel — no
//! connection of the index, no thread — and an idle library is not opened by being waited on:
//! a personal library that is shut answers 423 at the door like any other request, and one that
//! is opening is told to come back.

use std::collections::HashMap;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;
use std::time::Duration;

use axum::extract::Query;
use axum::Json;
use serde::{Deserialize, Serialize};
use tokio::sync::watch;
use tokio::time::{sleep, timeout, Instant};

use super::routes::{AppState, Caller, Who};
use super::scope::Scoped;
use crate::store::ticks::Domain;

/// The longest a request is held. Under the minute a proxy or a mobile network is willing to
/// leave a connection silent, so that a quiet library is answered by us and not cut by them.
pub const LONGEST_WAIT: u64 = 25;

/// After a change, how long to wait for the next before answering: a burst is one answer.
const SETTLE: Duration = Duration::from_millis(250);

/// And the longest a burst can keep an answer waiting, so that a scan that never stops writing
/// does not leave a screen unanswered for as long as it runs.
const BURST: Duration = Duration::from_secs(3);

/// Who is waiting, one request per device and library: a client that asks again while its last
/// question is still open — it lost the connection and did not know, or it is not careful —
/// takes the place of the old one, which is answered at once with where things stand. So the
/// number held open is the number of devices, whatever a client does.
#[derive(Default)]
pub struct Waiting {
    held: Mutex<HashMap<String, watch::Sender<u64>>>,
}

/// A place in the line, given back when the request ends.
struct Place<'a> {
    waiting: &'a Waiting,
    key: String,
    mine: u64,
    replaced: watch::Receiver<u64>,
}

impl Waiting {
    fn take(&self, key: String) -> Place<'_> {
        let mut held = self
            .held
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mine = match held.get(&key) {
            Some(sender) => {
                let next = *sender.borrow() + 1;
                sender.send_replace(next);
                next
            }
            None => {
                held.insert(key.clone(), watch::channel(0).0);
                0
            }
        };
        let replaced = held[&key].subscribe();
        Place {
            waiting: self,
            key,
            mine,
            replaced,
        }
    }
}

impl Drop for Place<'_> {
    fn drop(&mut self) {
        let mut held = self
            .waiting
            .held
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        // Only the last of them clears the line; one that was replaced leaves it to its successor.
        if held
            .get(&self.key)
            .is_some_and(|s| *s.borrow() == self.mine)
        {
            held.remove(&self.key);
        }
    }
}

/// The line a caller waits in. A device has its own; a caller that is not one — the open mode, an old
/// key — has no identity to tell it from another, and sharing one line made two of them answer each
/// other at once, for ever, as fast as the network went (found in the review of 6 December 2026).
/// Each such question gets a line of its own: it is held for as long as it asks, and ends with it.
fn line_of(who: &Who) -> String {
    static ANONYMOUS: AtomicU64 = AtomicU64::new(0);
    match who {
        Who::Device(device, _) => device.id.clone(),
        Who::Open | Who::OldKey(_) => format!("-{}", ANONYMOUS.fetch_add(1, Ordering::Relaxed)),
    }
}

#[derive(Debug, Deserialize)]
pub struct ChangesQuery {
    /// The `token` of the last answer. Absent: answered at once with where things stand.
    since: Option<String>,
    /// Seconds to wait for a change, at most [`LONGEST_WAIT`]. Absent: that, when `since` is
    /// given, and none when it is not.
    wait: Option<u64>,
}

/// Where each kind of change stands. Only ever goes up, so a client compares for difference.
#[derive(Debug, Clone, PartialEq, Eq, Serialize)]
pub struct Counters {
    pub catalogue: u64,
    pub progress: u64,
    pub profiles: u64,
    pub devices: u64,
    pub libraries: u64,
    pub scan: u64,
}

impl Counters {
    fn token(&self) -> String {
        format!(
            "{}.{}.{}.{}.{}.{}",
            self.catalogue, self.progress, self.profiles, self.devices, self.libraries, self.scan
        )
    }
}

#[derive(Debug, Serialize)]
pub struct ChangesDto {
    /// Opaque: handed back as `since`. Anything that does not match what the server holds —
    /// one from before it restarted included — is taken for a change.
    pub token: String,
    pub counters: Counters,
}

fn standing(state: &AppState, profile: &str) -> Counters {
    let library = state.db.ticks().counts();
    let household = state.household.counts();
    Counters {
        catalogue: library.of(Domain::Catalogue),
        progress: library.reading_of(profile),
        profiles: household.of(Domain::Profiles),
        devices: household.of(Domain::Devices),
        libraries: household.of(Domain::Libraries),
        scan: library.of(Domain::Scan),
    }
}

fn answer(counters: Counters) -> Json<ChangesDto> {
    Json(ChangesDto {
        token: counters.token(),
        counters,
    })
}

pub async fn changes(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Query(query): Query<ChangesQuery>,
) -> Json<ChangesDto> {
    let profile = who.profile().to_owned();
    // Subscribed before looking, so a change between the look and the wait is not lost.
    let mut library = state.db.ticks().subscribe();
    let mut household = state.household.subscribe();
    let now = standing(&state, &profile);
    let Some(since) = query.since else {
        return answer(now);
    };
    if now.token() != since {
        return answer(now);
    }
    let line = line_of(&who);
    let key = format!(
        "{line}|{}",
        state
            .personal
            .as_ref()
            .map_or_else(|| "common".to_owned(), |p| p.owner())
    );
    let mut place = state.waiting.take(key);
    let held = Duration::from_secs(query.wait.unwrap_or(LONGEST_WAIT).min(LONGEST_WAIT));
    let end = Instant::now() + held;
    loop {
        let moved = async {
            tokio::select! {
                _ = library.changed() => false,
                _ = household.changed() => false,
                // A later question from the same device has taken this one's place.
                _ = place.replaced.changed() => true,
            }
        };
        match timeout(end.saturating_duration_since(Instant::now()), moved).await {
            Ok(false) => {}
            // Out of time, or replaced: where things stand, now.
            Ok(true) | Err(_) => return answer(standing(&state, &profile)),
        }
        // Something moved, but not necessarily what this caller sees: another profile's
        // reading is not its.
        if standing(&state, &profile).token() == since {
            continue;
        }
        let began = Instant::now();
        loop {
            sleep(SETTLE).await;
            let more =
                library.has_changed().unwrap_or(false) || household.has_changed().unwrap_or(false);
            library.mark_unchanged();
            household.mark_unchanged();
            if !more || began.elapsed() >= BURST {
                break;
            }
        }
        return answer(standing(&state, &profile));
    }
}

#[cfg(test)]
mod lines {
    use super::*;

    #[test]
    fn two_callers_that_are_not_devices_do_not_share_a_line() {
        assert_ne!(line_of(&Who::Open), line_of(&Who::Open));
    }
}
