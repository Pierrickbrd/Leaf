//! Which library a request reads: the common one, or the personal one of the profile asking.
//!
//! A request names its library with `X-Leaf-Library` (absent, or `common`, is the common one).
//! **A route either handles the header or refuses it.** One that read the common library while
//! a client believed it was in its personal one would file a private volume where the whole
//! household reads it, and nothing would say so; so the refusal is the default, made once, on
//! the router (`refuse_unscoped`), and a route is opted in by being listed in [`HANDLES`] and
//! taking [`Scoped`] instead of `State<AppState>`.
//!
//! A personal library is reached only as its owner, on a device that opened it:
//! - the header names a library that is not the caller's → 403, the same answer whether or not
//!   the other exists;
//! - the caller's own, closed on this device → 423 Locked;
//! - an old key and an open library have no profile, so no personal library → 403.
//!
//! What the personal library's index holds lives in memory (`Db::open_memory`) and is let go of
//! when the last session closes: `Runtimes::keep_only_open`, asked on every scoped request and
//! when a library is locked.

use std::collections::{HashMap, HashSet};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

use axum::extract::{FromRequestParts, MatchedPath, Request};
use axum::http::request::Parts;
use axum::http::StatusCode;
use axum::middleware::Next;
use axum::response::{IntoResponse, Response};

use super::linking::{say, Answer};
use super::pages::Pages;
use super::routes::{door, now_in_millis, AppState, Failure, Who};
use crate::api::bulk_import::BulkImport;
use crate::crypto::keys::MasterKey;
use crate::crypto::objects::{Anchor, Store};
use crate::crypto::vault::Vault;
use crate::scan::readings::Readings;
use crate::scan::runner::ScanRunner;
use crate::scan::scanner::Scanner;
use crate::store::personal::{may_have, personal_id, COMMON};
use crate::store::ticks::{Domain, Ticks};
use crate::store::vfs::{self, Mount};
use crate::store::Db;
use std::path::PathBuf;

pub const HEADER: &str = "X-Leaf-Library";

/// The routes that read `X-Leaf-Library` as they should, by method and by their path as the
/// router spells it. A route is here when its handler takes [`Scoped`] and nothing else of the
/// library: reading the shelf, a series, a volume's pages and covers. Everything that writes,
/// scans or imports answers a personal library 501 until it learns to be scoped, because it
/// would otherwise act on the common library while a client believed itself in its own.
const READS: &[(&str, &str)] = &[
    // Where a reader is in a series, and what to read next, are the library's own.
    ("GET", "/next"),
    // What changed in the library named, and in the household beside it.
    ("GET", "/changes"),
    ("GET", "/series/{id}/progress"),
    ("PATCH", "/series/{id}/progress"),
    ("DELETE", "/series/{id}/progress"),
    ("PUT", "/series/{id}/reading-direction"),
    ("GET", "/entries/{id}/progress"),
    ("PATCH", "/entries/{id}/progress"),
    ("DELETE", "/entries/{id}/progress"),
    // The folder import: it opens, receives, commits and abandons inside the library named.
    ("GET", "/import"),
    ("POST", "/import"),
    ("GET", "/import/{id}"),
    ("DELETE", "/import/{id}"),
    ("PUT", "/import/{id}/file"),
    ("POST", "/import/{id}/commit"),
    ("GET", "/series"),
    ("GET", "/series/{id}"),
    ("GET", "/series/{id}/entries"),
    ("GET", "/series/{id}/chapters"),
    ("GET", "/series/{id}/arcs"),
    ("GET", "/series/{id}/cover"),
    ("GET", "/entries/{id}"),
    ("GET", "/entries/{id}/chapters"),
    ("GET", "/entries/{id}/pages"),
    ("GET", "/entries/{id}/pages/{number}"),
    ("GET", "/entries/{id}/cover"),
    ("GET", "/filters"),
    // The search of a personal library reads its own index: answered from the common one, it would
    // list the series of a library the reader is not in.
    ("GET", "/search"),
    ("GET", "/universes"),
    // What the last scan of the library read, and so what it holds: the counts the settings show.
    // Answered from the common library's runner it would show the counts of a library not being read.
    ("GET", "/scan"),
    // Any recognised caller may ask for one, a phone included; in a personal library it reads that library.
    ("POST", "/scan"),
];

fn handles(method: &str, path: &str) -> bool {
    READS.contains(&(method, path))
        || super::commune::BESIDE
            .iter()
            .any(|prefix| path.starts_with(prefix))
}

/// What a personal library holds while it is open: its sealed files mounted as paths, its index
/// in memory, and the pages it serves — their cache in memory too, not beside the library.
pub struct Personal {
    pub db: Arc<Db>,
    pub scanner: Arc<Scanner>,
    pub pages: Arc<Pages>,
    pub store: Arc<Store>,
    /// The folder import: its staging is a second sealed store beside the library's, so that
    /// what is received is never on a disk in the clear and never inside what the scanner reads.
    pub bulk: Arc<BulkImport>,
    /// Its own, so that the report of a scan of this library is never the one `GET /scan`
    /// gives every household, and its pending scan never replaces the common library's.
    pub runner: Arc<ScanRunner>,
    owner: String,
    /// The second sealed store of the library, beside its files: the staging of an import, and
    /// where its owner's places are written down.
    aside: Arc<Store>,
    readings: Arc<Readings>,
    mount: Mount,
    _inbox: Mount,
    cache: PathBuf,
}

/// Its name in the second store.
const STATE: &str = "state.json";

/// What the archives said when they were read, beside it.
const READINGS: &str = crate::scan::readings::FILE;

impl Personal {
    pub fn root(&self) -> &std::path::Path {
        self.mount.root()
    }

    /// The owner of the library: its id is `personal:<profile>`.
    pub fn owner(&self) -> String {
        self.owner.clone()
    }

    /// Writes down what the owner keeps, sealed. The index is in memory and rebuilt from the
    /// files at each opening, so this is the only copy of it that outlives one.
    /// Writes down what the archives said, sealed, when there is something new in it. It is a cache:
    /// a write that fails costs the next opening a read of what it did not keep, and nothing else.
    /// `prune` drops what this session did not see, which is right only after a whole scan.
    pub fn save_readings(&self, prune: bool) {
        let Some(bytes) = self.readings.to_bytes(prune) else {
            return;
        };
        let put = self.aside.put(
            READINGS,
            &mut std::io::Cursor::new(bytes),
            crate::store::state::now_ms(),
        );
        if let Err(e) = put {
            tracing::warn!(error = %e, "could not keep what the archives said");
            self.readings.unwritten();
        }
    }

    pub fn save_state(&self) -> anyhow::Result<()> {
        let owner = self.owner();
        let kept = self.db.read(|cx| crate::store::state::export(cx, &owner))?;
        let bytes = serde_json::to_vec(&kept)?;
        self.aside.put(
            STATE,
            &mut std::io::Cursor::new(bytes),
            crate::store::state::now_ms(),
        )?;
        self.save_readings(false);
        Ok(())
    }
}

/// Puts back what [`Personal::save_state`] wrote, into the index the scan has just rebuilt.
fn restore_state(db: &Db, aside: &Store, owner: &str) -> anyhow::Result<()> {
    let Ok(mut file) = aside.open_read(STATE) else {
        return Ok(());
    };
    let mut bytes = Vec::new();
    std::io::Read::read_to_end(&mut file, &mut bytes)?;
    let kept: crate::store::state::Kept = match serde_json::from_slice(&bytes) {
        Ok(kept) => kept,
        Err(why) => {
            // Opened without it rather than not at all: a state file that does not parse made
            // the library impossible to open, and nobody could mend a file only the library
            // can read. The bytes are put aside under another name before the next save
            // writes a new one over them.
            tracing::error!(?why, "the places of a personal library could not be read");
            aside.put(
                &format!("{STATE}.unreadable"),
                &mut std::io::Cursor::new(bytes),
                crate::store::state::now_ms(),
            )?;
            return Ok(());
        }
    };
    db.write(|cx| crate::store::state::import(cx, owner, &kept, crate::store::state::now_ms()))?;
    Ok(())
}

impl Drop for Personal {
    fn drop(&mut self) {
        // The rendered pages are images of the library: they go with it.
        let _ = std::fs::remove_dir_all(&self.cache);
    }
}

/// Where the rendered pages of a sealed library may be kept. They are the library's images in the
/// clear, so the place is memory (`/dev/shm`); a system without one writes them to the disk only
/// where the operator has said so (`LEAF_SEALED_CACHE_ON_DISK`), because a fallback nobody chose
/// leaves the one thing sealing was done to hide on the disk, with nothing to say so.
#[derive(Clone)]
pub struct CacheParent {
    memory: PathBuf,
    on_disk: bool,
}

/// There is no memory-backed folder and the disk was not allowed.
#[derive(Debug, thiserror::Error)]
#[error(
    "no memory-backed folder for the rendered pages: set LEAF_SEALED_CACHE_ON_DISK=1 to keep \
     them on the disk"
)]
pub struct NoMemoryFolder;

impl CacheParent {
    pub fn new(on_disk: bool) -> Self {
        CacheParent::at(PathBuf::from("/dev/shm"), on_disk)
    }

    /// With `memory` in the place of `/dev/shm`.
    pub fn at(memory: PathBuf, on_disk: bool) -> Self {
        CacheParent { memory, on_disk }
    }

    pub fn folder(&self) -> Result<PathBuf, NoMemoryFolder> {
        if self.memory.is_dir() {
            Ok(self.memory.clone())
        } else if self.on_disk {
            Ok(std::env::temp_dir())
        } else {
            Err(NoMemoryFolder)
        }
    }
}

/// What a request is answered when a library could not be brought up: the folder it lacks is
/// said, anything else is the server's fault and says nothing.
pub(super) fn unavailable(failure: Failure) -> Answer {
    match failure {
        Failure::Unhandled(e) if e.is::<NoMemoryFolder>() => {
            say(StatusCode::SERVICE_UNAVAILABLE, &e.to_string())
        }
        other => other.into(),
    }
}

/// The open personal libraries.
pub struct Runtimes {
    open: Mutex<HashMap<String, Arc<Personal>>>,
    /// One turn per library at a time: a library is a folder only one store may hold, so two
    /// sessions opening it together queue, and the second finds it open.
    opening: Mutex<HashMap<String, Arc<Mutex<()>>>>,
    /// The libraries being brought up right now, so that a request can be told to come back
    /// instead of waiting for minutes behind the one that is doing it.
    building: Mutex<HashSet<String>>,
    /// How long an unlock waits for the library before it answers that it is still being opened.
    unlock_wait_ms: AtomicU64,
    cache: CacheParent,
    /// Told when a library starts being brought up and when it is, which the list of libraries
    /// shows as « opening » and then « open ».
    ticks: Option<Arc<Ticks>>,
}

/// How long an unlock waits for the library before saying it is being opened: a small library is
/// up by then and the answer is the same as it always was.
pub const UNLOCK_WAIT: std::time::Duration = std::time::Duration::from_secs(2);

/// A library marked as being brought up, until this goes.
struct Building<'a> {
    set: &'a Mutex<HashSet<String>>,
    id: String,
    ticks: Option<&'a Arc<Ticks>>,
}

impl Drop for Building<'_> {
    fn drop(&mut self) {
        self.set
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .remove(&self.id);
        // Up, or given up: either way the list of libraries reads differently.
        if let Some(ticks) = self.ticks {
            ticks.moved(Domain::Libraries);
        }
    }
}

impl Default for Runtimes {
    fn default() -> Self {
        Runtimes::with_cache(CacheParent::new(false))
    }
}

impl Runtimes {
    pub fn new() -> Self {
        Runtimes::default()
    }

    pub fn with_cache(cache: CacheParent) -> Self {
        Runtimes {
            open: Mutex::default(),
            opening: Mutex::default(),
            building: Mutex::default(),
            unlock_wait_ms: AtomicU64::new(UNLOCK_WAIT.as_millis() as u64),
            cache,
            ticks: None,
        }
    }

    /// The same, saying to `ticks` when a library starts opening and when it has opened.
    pub fn telling(mut self, ticks: Arc<Ticks>) -> Self {
        self.ticks = Some(ticks);
        self
    }

    /// Whether `id` is being brought up at this moment.
    pub fn is_building(&self, id: &str) -> bool {
        self.building
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .contains(id)
    }

    /// How long an unlock waits before answering that the library is still being opened.
    pub fn unlock_wait(&self) -> std::time::Duration {
        std::time::Duration::from_millis(self.unlock_wait_ms.load(Ordering::Relaxed))
    }

    pub fn set_unlock_wait(&self, wait: std::time::Duration) {
        self.unlock_wait_ms
            .store(wait.as_millis() as u64, Ordering::Relaxed);
    }

    fn lock(&self) -> std::sync::MutexGuard<'_, HashMap<String, Arc<Personal>>> {
        self.open
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
    }

    /// The open library `id`, opened now if it was not: its sealed files read with `master`, its
    /// index rebuilt from them. `folder` is where its objects are, and `anchor` is what its
    /// directory is checked against.
    pub fn open(
        &self,
        id: &str,
        master: &MasterKey,
        folder: &std::path::Path,
        anchor: Arc<dyn Anchor>,
    ) -> anyhow::Result<Arc<Personal>> {
        self.building
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .insert(id.to_string());
        let _building = Building {
            set: &self.building,
            id: id.to_string(),
            ticks: self.ticks.as_ref(),
        };
        if let Some(ticks) = &self.ticks {
            ticks.moved(Domain::Libraries);
        }
        let turn = Arc::clone(
            self.opening
                .lock()
                .unwrap_or_else(std::sync::PoisonError::into_inner)
                .entry(id.to_string())
                .or_default(),
        );
        let _turn = turn
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        if let Some(there) = self.lock().get(id) {
            return Ok(Arc::clone(there));
        }
        // Said once the library is up, so that a long opening can be told from a short one by what it
        // spent its time on: the disk (a phase slow with every archive answered), the archives (many
        // read, few answered), or the file (none held).
        let began = std::time::Instant::now();
        let parent = self.cache.folder()?;
        let store = Arc::new(Store::open_anchored(folder, master, Some(anchor))?);
        let mount = vfs::mount(Arc::clone(&store))?;
        let aside = Arc::new(Store::open_anchored(&folder.join("inbox"), master, None)?);
        let inbox = vfs::mount(Arc::clone(&aside))?;
        let db = Arc::new(Db::open_memory()?);
        // The owner is the one profile that reads here, and what they read is kept against it.
        let owner = id.strip_prefix("personal:").unwrap_or(id).to_string();
        db.write(|cx| {
            cx.execute(
                "INSERT OR IGNORE INTO profile (id, name, name_key, created_at)
                 VALUES (?1, ?1, ?1, 0)",
                [&owner],
            )
        })?;
        // What the archives said the last time is read first, so that an archive that has not changed
        // is not opened again through the decryption: that was most of the wait at every unlock.
        let readings = Arc::new(match aside.open_read(READINGS) {
            Ok(mut file) => {
                let mut bytes = Vec::new();
                match std::io::Read::read_to_end(&mut file, &mut bytes) {
                    Ok(_) => Readings::load(mount.root(), &bytes),
                    Err(_) => Readings::new(mount.root()),
                }
            }
            Err(_) => Readings::new(mount.root()),
        });
        let held = readings.held();
        let mounted = began.elapsed();
        let scanner =
            Arc::new(Scanner::new(Arc::clone(&db), true).with_readings(Arc::clone(&readings)));
        let scanned = scanner.scan(&[mount.root().to_path_buf()])?;
        let scanned_in = began.elapsed();
        restore_state(&db, &aside, &owner)?;

        // Named for the process, as the common library's is: a server killed without a chance
        // to drop this left the pages of a personal library, in the clear, in memory until the
        // machine restarted — up to the 256 MB of the budget below, for every library open —
        // because only `leaf-common-<pid>-…` was ever looked for by the next one.
        super::commune::sweep_stale_caches(&parent);
        let mut random = [0u8; 8];
        getrandom::fill(&mut random).map_err(|e| anyhow::anyhow!("no randomness: {e}"))?;
        let cache = parent.join(format!(
            "leaf-personal-{}-{}",
            std::process::id(),
            random
                .iter()
                .map(|b| format!("{b:02x}"))
                .collect::<String>()
        ));
        // The rendered pages of a personal library are images of it in the clear: the folder is
        // made here, private to this process's user, and a name that already exists is not ours.
        crate::private::create_dir_all(&parent)?;
        crate::private::create_dir(&cache)?;
        // A modest budget: this is memory.
        let pages = Pages::new(Arc::clone(&db), cache.clone(), 85, 256 * 1024 * 1024);
        pages.prepare();
        let bulk = Arc::new(BulkImport::new(inbox.root(), mount.root(), Arc::clone(&db)));
        let runner = Arc::new(ScanRunner::watching(Arc::clone(db.ticks())));
        runner.record(&scanned);
        let made = Arc::new(Personal {
            db,
            bulk,
            runner,
            owner,
            aside,
            readings,
            _inbox: inbox,
            scanner,
            pages: Arc::new(pages),
            store,
            mount,
            cache,
        });
        // What the scan has just set aside carries the time it was set aside: written now, or
        // the ninety days would start over at every opening and never end.
        made.save_state()?;
        made.save_readings(true);
        let (reused, read) = made.readings.counts();
        tracing::info!(
            library = id,
            archives_in_file = held,
            archives_answered_from_file = reused,
            archives_opened = read,
            mounted_ms = mounted.as_millis() as u64,
            scanned_ms = (scanned_in - mounted).as_millis() as u64,
            total_ms = began.elapsed().as_millis() as u64,
            "a personal library was opened"
        );
        self.lock().insert(id.to_string(), Arc::clone(&made));
        Ok(made)
    }

    pub fn get(&self, id: &str) -> Option<Arc<Personal>> {
        self.lock().get(id).cloned()
    }

    /// Lets go of every library no session holds open any longer: its mount, its index, its cache.
    pub fn keep_only_open(&self, vault: &Vault) {
        self.lock().retain(|id, _| vault.is_open(id));
    }

    pub fn count(&self) -> usize {
        self.lock().len()
    }

    /// Closes the sessions that have asked nothing for `idle` milliseconds, and lets go of the
    /// libraries nobody holds any more with them. A phone left unlocked on a table does not keep
    /// a personal library readable for as long as the server runs: the key and the index go
    /// from memory, and the next request is answered 423. Returns how many sessions closed.
    pub fn lock_idle(&self, vault: &Vault, now: i64, idle: i64) -> usize {
        let closed = vault.sweep(now, idle);
        if closed > 0 {
            self.keep_only_open(vault);
        }
        closed
    }
}

/// How long a personal library stays open without a request.
pub const IDLE_MS: i64 = 30 * 60 * 1000;

/// How often the server looks for sessions gone quiet.
pub const IDLE_CHECK: std::time::Duration = std::time::Duration::from_secs(60);

/// The watch that locks what has been left open, until the server stops.
pub fn watch_idle(runtimes: Arc<Runtimes>, vault: Arc<Vault>) {
    tokio::spawn(async move {
        let mut tick = tokio::time::interval(IDLE_CHECK);
        loop {
            tick.tick().await;
            let (runtimes, vault) = (Arc::clone(&runtimes), Arc::clone(&vault));
            // Letting go of an index closes a database and unmounts a store: not for the reactor.
            let _ = tokio::task::spawn_blocking(move || {
                runtimes.lock_idle(&vault, super::routes::now_in_millis(), IDLE_MS)
            })
            .await;
        }
    });
}

/// A request's state, with the library it names in place of the common one. For the common
/// library, or no header, exactly what `State<AppState>` gave.
pub struct Scoped(pub AppState);

impl FromRequestParts<AppState> for Scoped {
    type Rejection = Answer;

    async fn from_request_parts(parts: &mut Parts, state: &AppState) -> Result<Self, Answer> {
        let Some(named) = named(parts) else {
            return Ok(Scoped(state.clone()));
        };
        if named == COMMON {
            return Ok(Scoped(state.clone()));
        }
        let who = door(parts, state).await.map_err(|refused| {
            let response: Response = refused.into_response();
            Answer::Said(Box::new(response))
        })?;
        let Who::Device(device, profile) = &who else {
            return Err(not_yours());
        };
        if named != personal_id(&profile.id) {
            return Err(not_yours());
        }
        // A library left open by a right that has since been taken away is not read on: the
        // vault holds the key until the session goes quiet, so the right is asked at each request.
        if !may_have(profile) {
            return Err(not_yours());
        }
        let (device_id, profile_id) = (device.id.clone(), profile.id.clone());
        // The question whether anything changed is not reading: it must not keep the session
        // from going quiet, or a library waited on from a pocket would never close on its own.
        let seated = if parts.uri.path() == "/changes" {
            state.vault.is_seated(&named, &device.id, &profile.id)
        } else {
            state
                .vault
                .key_for(&named, &device.id, &profile.id, now_in_millis())
                .is_some()
        };
        if !seated {
            return Err(say(StatusCode::LOCKED, "the personal library is locked"));
        }
        let Some(root) = state.personal_root.as_ref() else {
            return Err(say(
                StatusCode::NOT_IMPLEMENTED,
                "personal libraries are not set up on this server",
            ));
        };
        // Up, or on its way: a request does not wait minutes behind the opening of a big library,
        // it is told to come back, and the opening goes on behind it without it.
        let Some(personal) = state.runtimes.get(&named) else {
            if !state.runtimes.is_building(&named) {
                drop(bring_up_behind(
                    state,
                    &named,
                    root.join(&profile.id),
                    &device_id,
                    &profile_id,
                ));
            }
            return Err(preparing());
        };
        let mut scoped = state.clone();
        scoped.db = Arc::clone(&personal.db);
        scoped.scanner = Arc::clone(&personal.scanner);
        scoped.pages = Arc::clone(&personal.pages);
        scoped.bulk = Arc::clone(&personal.bulk);
        scoped.runner = Arc::clone(&personal.runner);
        scoped.personal = Some(Arc::clone(&personal));
        // The folder its files are mounted at, and nothing of the common library's.
        scoped.roots = Arc::new(vec![personal.root().to_path_buf()]);
        Ok(Scoped(scoped))
    }
}

/// A personal library that is being opened: the answer of the common library that is, and for the same reason.
pub(super) fn preparing() -> Answer {
    Answer::Said(Box::new(
        (
            StatusCode::SERVICE_UNAVAILABLE,
            [("Retry-After", "2")],
            axum::Json(super::dto::ErrorDto::new(
                "the personal library is being opened, ask again in a moment",
            )),
        )
            .into_response(),
    ))
}

/// Brings the personal library `id` up on a thread of its own, for as long as it takes, and lets go
/// of the session that asked for it when it cannot be: a session that is backed by no library is a
/// way in to nothing. The opening of a library of sixty gigabytes took two minutes, longer than a
/// client waits for one answer, so nothing waits for it here.
pub fn bring_up_behind(
    state: &AppState,
    id: &str,
    folder: PathBuf,
    device: &str,
    profile: &str,
) -> tokio::task::JoinHandle<anyhow::Result<()>> {
    let runtimes = Arc::clone(&state.runtimes);
    let vault = Arc::clone(&state.vault);
    let anchor = state.libraries.anchor(id);
    let (id, device, profile) = (id.to_string(), device.to_string(), profile.to_string());
    tokio::task::spawn_blocking(move || {
        runtimes.keep_only_open(&vault);
        let Some(key) = vault.any_key(&id) else {
            return Ok(());
        };
        let made = runtimes.open(&id, &key, &folder, anchor).map(|_| ());
        // A session may have closed the library while it was opening, after the sweep above and
        // before `open` inserted it: nothing would then let go of an index kept in the clear, since
        // the idle watch sweeps only when a session of its own closes.
        runtimes.keep_only_open(&vault);
        if let Err(error) = &made {
            tracing::warn!(library = %id, error = %format!("{error:#}"), "a personal library could not be opened: it is locked");
            vault.close_personal(&id, &device, &profile);
        }
        made
    })
}

fn not_yours() -> Answer {
    say(StatusCode::FORBIDDEN, "not your library")
}

/// The library the header names, trimmed; `None` when there is no header or it is blank.
fn named(parts: &Parts) -> Option<String> {
    let value = parts.headers.get(HEADER)?;
    let text = std::str::from_utf8(value.as_bytes()).ok()?.trim();
    if text.is_empty() {
        None
    } else {
        Some(text.to_string())
    }
}

/// On every route, before the handler: a request that names a personal library reaches only the
/// routes that handle it.
pub async fn refuse_unscoped(request: Request, next: Next) -> Response {
    let asked = request
        .headers()
        .get(HEADER)
        .and_then(|v| std::str::from_utf8(v.as_bytes()).ok())
        .map(str::trim)
        .is_some_and(|name| !name.is_empty() && name != COMMON);
    if asked {
        let path = request
            .extensions()
            .get::<MatchedPath>()
            .map(|p| p.as_str().to_string())
            .unwrap_or_default();
        if !handles(request.method().as_str(), &path) {
            return say(
                StatusCode::NOT_IMPLEMENTED,
                "a personal library does not answer this yet",
            )
            .into_response();
        }
    }
    next.run(request).await
}

#[cfg(test)]
mod tests {
    use super::*;

    fn read_all(store: &Store, name: &str) -> Vec<u8> {
        let mut bytes = Vec::new();
        std::io::Read::read_to_end(&mut store.open_read(name).expect("a file"), &mut bytes)
            .expect("read");
        bytes
    }

    /// A state file that did not parse once made the library impossible to open, and no one could
    /// mend a file that only the library can read: it opens without it, and the bytes are kept
    /// under another name before the next save writes a new one over them.
    #[test]
    fn a_state_that_cannot_be_read_is_put_aside_and_the_library_opens() {
        let dir = tempfile::tempdir().unwrap();
        let aside = Store::open(dir.path(), &MasterKey::from_bytes([7; 32])).unwrap();
        let db = Db::open_memory().unwrap();
        assert!(
            restore_state(&db, &aside, "someone").is_ok(),
            "nothing kept yet is not an error either"
        );
        assert!(aside.open_read(&format!("{STATE}.unreadable")).is_err());

        let broken = b"{ not the places of anyone".to_vec();
        aside
            .put(STATE, &mut std::io::Cursor::new(broken.clone()), 1)
            .unwrap();

        restore_state(&db, &aside, "someone").expect("opened without it");

        assert_eq!(broken, read_all(&aside, &format!("{STATE}.unreadable")));
    }
}
