//! The common library, sealed: how it is opened, who may open it, and what answers while it is not.
//!
//! A sealed common library is the same thing as a personal one — objects that only a key reads, an
//! index that is memory and nothing else — with two differences. It belongs to the household, so
//! the key that opens it is held by the server for as long as it runs, once something has opened
//! it. And it is read by every device, so *what opens it* is each device's own envelope, sealed
//! with the key that device sends on every request.
//!
//! **Closed, opening, open.** The server starts with the commune closed: its state (profiles,
//! devices, positions) is in the clear in `config.db` and answers at once, its files are objects
//! nobody can read yet. The first request of a device that has an envelope opens it — the
//! objects are mounted, the journals put back, the index built by a scan — and until the scan is
//! over every route that reads the library answers 503 with `Retry-After`; before it, 423.
//! `/health`, the libraries, the profiles, the devices and linking answer throughout.
//!
//! **A device with no envelope** (one linked before the library was sealed — the offline tool
//! cannot write it: the server keeps only a digest of a device's key) opens the library with the
//! recovery key, once, through `POST /libraries/common/unlock`; and from then on, while the
//! library is open, the first request of any device without an envelope is the moment one is made
//! for it (`catch_up`), sealed with the key it has just presented.

use std::collections::HashSet;
use std::io::Read;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU8, Ordering};
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::Duration;

use axum::extract::{MatchedPath, Request, State};
use axum::http::{HeaderMap, StatusCode};
use axum::middleware::Next;
use axum::response::{IntoResponse, Response};
use axum::Json;
use sha2::{Digest, Sha256};

use super::dto::UnlockCommuneDto;
use super::keys::HEADER;
use super::linking::{say, Answer};
use super::routes::{blocking, now_in_millis, AppState, Principal, Who};

/// Work for a thread that may wait, whose failure is the caller's to say in words: unlike
/// `blocking`, it does not turn what went wrong into a 500.
async fn off<T: Send + 'static>(
    work: impl FnOnce() -> anyhow::Result<T> + Send + 'static,
) -> anyhow::Result<T> {
    tokio::task::spawn_blocking(work)
        .await
        .map_err(|e| anyhow::anyhow!("the task did not finish: {e}"))?
}
use super::scope;
use crate::crypto::keys::{Envelope, Kind, MasterKey, RecoveryKey, Secret, DEFAULT_ARGON};
use crate::crypto::objects::Store;
use crate::scan::report::ScanReport;
use crate::store::journal;
use crate::store::personal::{Libraries, COMMON};
use crate::store::vfs::{self, Mount};
use crate::store::Db;

/// How often the journals are looked at, and written if they changed.
const JOURNAL_TICK: Duration = Duration::from_secs(2);

/// What a client waiting on the opening is told to wait.
const RETRY_AFTER: &str = "2";

/// Where the common library is, as a request meets it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Openness {
    /// Never sealed: files in the clear, nothing here applies.
    Clear,
    /// Sealed, and nobody has opened it since the server started.
    Closed,
    /// Mounted, the index being built.
    Opening,
    Open,
}

const CLOSED: u8 = 0;
const OPENING: u8 = 1;
const OPEN: u8 = 2;

/// What a library that is open holds, for as long as the server runs.
struct Held {
    key: Arc<MasterKey>,
    /// The second store: staging of the imports and the journals.
    aside: Arc<Store>,
    _library: Mount,
    _inbox: Mount,
}

struct Sealed {
    /// Where the objects are (`Config::sealed`).
    folder: PathBuf,
    /// The paths the two stores are mounted at, reserved once so that the scanner, the intake and
    /// the pages — built before anything is opened — already point at them.
    library: PathBuf,
    inbox: PathBuf,
    /// Where the rendered pages of the library are kept: memory, and gone with the process.
    cache: PathBuf,
    status: AtomicU8,
    held: Mutex<Option<Held>>,
    /// The devices whose envelope is known to be there, by the digest of their key.
    enveloped: Mutex<HashSet<[u8; 32]>>,
    stopping: Arc<AtomicBool>,
}

/// The common library's life as sealed. For one that is not, it is inert.
pub struct Commune {
    sealed: Option<Sealed>,
}

/// What a killed server left in memory: the pages of a library, common or personal, in a folder
/// named for the process that held them. A process that is no longer there holds nothing, and
/// its pages go. Only a name that says a process number is taken for one: the personal caches
/// of an earlier version carried a random word where the number is, and a folder that is not
/// plainly stale is left alone.
pub(super) fn sweep_stale_caches(parent: &Path) {
    let Ok(entries) = std::fs::read_dir(parent) else {
        return;
    };
    for entry in entries.flatten() {
        let name = entry.file_name().to_string_lossy().into_owned();
        let Some(pid) = ["leaf-common-", "leaf-personal-"]
            .iter()
            .find_map(|prefix| name.strip_prefix(prefix))
            .and_then(|rest| rest.split('-').next())
            .filter(|pid| !pid.is_empty() && pid.bytes().all(|b| b.is_ascii_digit()))
        else {
            continue;
        };
        if !Path::new("/proc").join(pid).exists() {
            let _ = std::fs::remove_dir_all(entry.path());
        }
    }
}

fn digest(key: &str) -> [u8; 32] {
    Sha256::digest(key.trim().as_bytes()).into()
}

fn poisoned<T>(lock: &Mutex<T>) -> MutexGuard<'_, T> {
    lock.lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

impl Commune {
    /// A common library in the clear: every method answers « nothing to do ».
    pub fn clear() -> Self {
        Commune { sealed: None }
    }

    /// A sealed common library whose objects are in `folder`. Nothing is opened: the paths its two
    /// stores will be mounted at are reserved, and that is all. Refused where the pages could only
    /// be rendered to a disk the operator did not say they could be rendered to.
    pub fn sealed(folder: &Path, cache: &scope::CacheParent) -> anyhow::Result<Self> {
        let parent = cache.folder()?;
        sweep_stale_caches(&parent);
        let mut random = [0u8; 6];
        getrandom::fill(&mut random).map_err(|e| std::io::Error::other(e.to_string()))?;
        let cache = parent.join(format!(
            "leaf-common-{}-{}",
            std::process::id(),
            random
                .iter()
                .map(|b| format!("{b:02x}"))
                .collect::<String>()
        ));
        // Made here, private and new: `/dev/shm` is shared by every account, and the pages of a
        // sealed library are images of it. A folder that already exists is not ours.
        crate::private::create_dir(&cache)?;
        Ok(Commune {
            sealed: Some(Sealed {
                folder: folder.to_path_buf(),
                library: vfs::reserve()?,
                inbox: vfs::reserve()?,
                cache,
                status: AtomicU8::new(CLOSED),
                held: Mutex::new(None),
                enveloped: Mutex::new(HashSet::new()),
                stopping: Arc::new(AtomicBool::new(false)),
            }),
        })
    }

    pub fn is_sealed(&self) -> bool {
        self.sealed.is_some()
    }

    pub fn state(&self) -> Openness {
        match &self.sealed {
            None => Openness::Clear,
            Some(sealed) => match sealed.status.load(Ordering::Acquire) {
                OPENING => Openness::Opening,
                OPEN => Openness::Open,
                _ => Openness::Closed,
            },
        }
    }

    /// Where the library is mounted, and where its import staging is: the paths the scanner and
    /// the intake are given before anything is open.
    pub fn roots(&self) -> Option<(&Path, &Path)> {
        self.sealed
            .as_ref()
            .map(|s| (s.library.as_path(), s.inbox.as_path()))
    }

    /// Where the pages of the library are rendered to.
    pub fn cache(&self) -> Option<&Path> {
        self.sealed.as_ref().map(|s| s.cache.as_path())
    }

    /// The key of the library, while it is open: for sealing the envelope of a device.
    fn key(&self) -> Option<Arc<MasterKey>> {
        let sealed = self.sealed.as_ref()?;
        poisoned(&sealed.held).as_ref().map(|h| Arc::clone(&h.key))
    }

    /// Mounts the library under `key` and builds its index behind, on the scan runner (so that
    /// `/scan` says how far it is). Returns whether it started: a library already opening or open
    /// is not opened twice, and a key that is not the library's is an error.
    pub fn open(self: &Arc<Self>, key: MasterKey, state: &AppState) -> anyhow::Result<bool> {
        let Some(sealed) = &self.sealed else {
            return Ok(false);
        };
        let mut held = poisoned(&sealed.held);
        if sealed
            .status
            .compare_exchange(CLOSED, OPENING, Ordering::AcqRel, Ordering::Acquire)
            .is_err()
        {
            return Ok(false);
        }
        let mounted = (|| -> anyhow::Result<Held> {
            let anchor = Some(state.libraries.anchor(COMMON));
            let store = Arc::new(Store::open_anchored(&sealed.folder, &key, anchor)?);
            let aside = Arc::new(Store::open_anchored(
                &sealed.folder.join("inbox"),
                &key,
                None,
            )?);
            Ok(Held {
                key: Arc::new(key),
                _library: vfs::mount_at(sealed.library.clone(), store),
                _inbox: vfs::mount_at(sealed.inbox.clone(), Arc::clone(&aside)),
                aside,
            })
        })();
        let mounted = match mounted {
            Ok(mounted) => mounted,
            Err(e) => {
                sealed.status.store(CLOSED, Ordering::Release);
                return Err(e);
            }
        };
        let aside = Arc::clone(&mounted.aside);
        *held = Some(mounted);
        drop(held);

        let (db, scanner, roots) = (
            Arc::clone(&state.db),
            Arc::clone(&state.scanner),
            Arc::clone(&state.roots),
        );
        let begun = state.runner.start("Opening the library", {
            let aside = Arc::clone(&aside);
            let db = Arc::clone(&db);
            let commune = Arc::clone(self);
            move || match bring_up(&aside, &db, &scanner, &roots) {
                Ok(report) => {
                    keep_journals(&aside, &db);
                    commune.opened();
                    Ok(report)
                }
                Err(e) => {
                    // Mounted and not built: closed again, so that the next request tries again
                    // rather than meeting a library that answers from an index that is not there.
                    commune.close_again();
                    Err(e)
                }
            }
        });
        if !begun {
            self.close_again();
            anyhow::bail!("a scan is running: the library is opened when it is over");
        }
        Ok(true)
    }

    /// What a failed opening goes back to.
    fn close_again(&self) {
        if let Some(sealed) = &self.sealed {
            *poisoned(&sealed.held) = None;
            sealed.status.store(CLOSED, Ordering::Release);
        }
    }

    /// The library is built and answers: called by the job that built it, once it has.
    fn opened(&self) {
        if let Some(sealed) = &self.sealed {
            sealed.status.store(OPEN, Ordering::Release);
        }
    }

    /// At the end of the server: the journals written one last time, the rendered pages gone.
    pub fn shut(&self, db: &Db) {
        let Some(sealed) = &self.sealed else { return };
        sealed.stopping.store(true, Ordering::Release);
        if let Some(held) = poisoned(&sealed.held).as_ref() {
            if sealed.status.load(Ordering::Acquire) == OPEN {
                save_journals(&held.aside, db, &mut Vec::new());
            }
        }
        let _ = std::fs::remove_dir_all(&sealed.cache);
    }
}

/// Journals back, cut renames finished, then the scan that builds the index.
fn bring_up(
    aside: &Store,
    db: &Db,
    scanner: &crate::scan::scanner::Scanner,
    roots: &[PathBuf],
) -> anyhow::Result<ScanReport> {
    if let Ok(mut file) = aside.open_read(journal::NAME) {
        let mut bytes = Vec::new();
        file.read_to_end(&mut bytes)?;
        journal::import(db, &bytes)?;
    }
    crate::boot::finish_interrupted_renames(scanner, db)?;
    scanner.scan(roots)
}

/// From the moment the index is built: the journals are written when they change, and before
/// anything the next thing to happen to the files depends on them.
fn keep_journals(aside: &Arc<Store>, db: &Arc<Db>) {
    let last = Arc::new(Mutex::new(Vec::<u8>::new()));
    {
        let (aside, last) = (Arc::clone(aside), Arc::clone(&last));
        db.keep_journals_with(Box::new(move |db| {
            save_journals(&aside, db, &mut poisoned(&last));
        }));
    }
    // Held weakly: the store is locked while anything holds it, so a tick that kept the library
    // alive would keep its folder from being opened again after the server's state is gone.
    let (aside, db) = (Arc::downgrade(aside), Arc::downgrade(db));
    std::thread::spawn(move || loop {
        std::thread::sleep(JOURNAL_TICK);
        let (Some(aside), Some(db)) = (aside.upgrade(), db.upgrade()) else {
            return;
        };
        save_journals(&aside, &db, &mut poisoned(&last));
    });
}

/// Writes the journals if they are not what was written last. A failure is said and tried again
/// at the next tick: a disk that is full is not a reason to stop the library.
fn save_journals(aside: &Store, db: &Db, last: &mut Vec<u8>) {
    let result = journal::export(db).and_then(|bytes| {
        if bytes == *last {
            return Ok(());
        }
        aside.put(
            journal::NAME,
            &mut std::io::Cursor::new(bytes.clone()),
            crate::store::state::now_ms(),
        )?;
        *last = bytes;
        Ok(())
    });
    if let Err(error) = result {
        tracing::warn!("the journals of the sealed library could not be written: {error:#}");
    }
}

// ------------------------------------------------------------------------------ the gate

/// The routes that answer whether or not the library is open, and that the `X-Leaf-Library`
/// header is no business of: the server's own, the libraries, the profiles, the devices
/// and linking. One list for the sealed gate and for the personal one: they were two copies,
/// and the second lacked `/device`, so `DELETE` and `PATCH /device` were answered 501 from
/// inside a personal library while the first let them through.
pub(super) const BESIDE: &[&str] = &[
    "/libraries",
    "/profile",
    "/device",
    "/health",
    "/format",
    "/link",
];

fn locked() -> Response {
    say(
        StatusCode::LOCKED,
        "the common library is sealed and closed: a device with its key opens it, or the recovery key",
    )
    .into_response()
}

fn opening() -> Response {
    (
        StatusCode::SERVICE_UNAVAILABLE,
        [("Retry-After", RETRY_AFTER)],
        Json(super::dto::ErrorDto::new(
            "the common library is opening, ask again in a moment",
        )),
    )
        .into_response()
}

/// The key a request offers, as the door reads it.
fn offered(headers: &HeaderMap) -> Option<String> {
    headers
        .get(HEADER)
        .and_then(|v| std::str::from_utf8(v.as_bytes()).ok())
        .map(|k| k.trim().to_string())
        .filter(|k| !k.is_empty())
}

/// Whether the request names a personal library, which the scope answers for.
fn names_another(headers: &HeaderMap) -> bool {
    headers
        .get(scope::HEADER)
        .and_then(|v| std::str::from_utf8(v.as_bytes()).ok())
        .map(str::trim)
        .is_some_and(|name| !name.is_empty() && name != COMMON)
}

/// On every route, before the handler: while the common library is sealed, what reads it waits
/// for it to be open.
pub async fn gate(State(state): State<AppState>, request: Request, next: Next) -> Response {
    if !state.commune.is_sealed() {
        return next.run(request).await;
    }
    let path = request
        .extensions()
        .get::<MatchedPath>()
        .map(|p| p.as_str().to_string())
        .unwrap_or_default();
    if path.is_empty()
        || BESIDE.iter().any(|prefix| path.starts_with(prefix))
        || names_another(request.headers())
    {
        return next.run(request).await;
    }
    let key = offered(request.headers());
    match state.commune.state() {
        Openness::Open => {
            if let Some(key) = key {
                catch_up(&state, &key).await;
            }
            next.run(request).await
        }
        Openness::Opening => opening(),
        Openness::Closed => {
            let Some(key) = key else { return locked() };
            match open_with_device(&state, &key).await {
                Opened::Started => opening(),
                // No device's key. An old key is a way to read, and there is nothing to read until a
                // device opens the library; a key nobody holds is the door's to refuse.
                Opened::Unknown if state.keys.recognise(Some(&key)).is_some() => locked(),
                Opened::Unknown => next.run(request).await,
                Opened::Locked => locked(),
            }
        }
        Openness::Clear => next.run(request).await,
    }
}

enum Opened {
    /// The device's envelope opened it, and the index is being built.
    Started,
    /// The key is no device's: the door answers it.
    Unknown,
    /// A device, with no envelope that opens: it needs the recovery key.
    Locked,
}

/// The first request of a device, with the library closed: its envelope, if it has one, opens it.
async fn open_with_device(state: &AppState, key: &str) -> Opened {
    let (devices, libraries, state, key) = (
        Arc::clone(&state.devices),
        Arc::clone(&state.libraries),
        state.clone(),
        key.to_string(),
    );
    let outcome = off(move || {
        let Some((device, _)) = devices.recognise(&key, now_in_millis())? else {
            return Ok(Opened::Unknown);
        };
        let master = libraries
            .envelopes(COMMON)?
            .iter()
            .filter(|e| e.kind == Kind::Device && e.holder == device.id)
            .find_map(|e| e.open(&Secret::Device(&key)).ok());
        let Some(master) = master else {
            return Ok(Opened::Locked);
        };
        state.commune.open(master, &state)?;
        Ok(Opened::Started)
    })
    .await;
    outcome.unwrap_or_else(|failure| {
        tracing::warn!("the common library could not be opened: {failure:#}");
        Opened::Locked
    })
}

/// A device that is recognised and has no envelope gets one, now that there is a key to seal.
async fn catch_up(state: &AppState, key: &str) {
    let Some(sealed) = &state.commune.sealed else {
        return;
    };
    let digest = digest(key);
    if poisoned(&sealed.enveloped).contains(&digest) {
        return;
    }
    let (devices, libraries, commune, key) = (
        Arc::clone(&state.devices),
        Arc::clone(&state.libraries),
        Arc::clone(&state.commune),
        key.to_string(),
    );
    let done = off(move || {
        let Some((device, _)) = devices.recognise(&key, now_in_millis())? else {
            return Ok(false);
        };
        envelope_for(&libraries, &commune, &device.id, &key)?;
        // The envelope is sealed by this device's key, so one left behind by a device taken
        // away while it was being made would open for whoever still holds that key. Asked
        // again once it is written: a removal that came before is seen here, and one that
        // comes after finds the envelope and takes it.
        if devices.recognise(&key, now_in_millis())?.is_none() {
            libraries.forget_device(&device.id)?;
            return Ok(false);
        }
        Ok(true)
    })
    .await;
    match done {
        Ok(true) => {
            poisoned(&sealed.enveloped).insert(digest);
        }
        Ok(false) => {}
        Err(failure) => tracing::warn!("a device could not be given its envelope: {failure:#}"),
    }
}

/// The envelope of `device` for the common library: there already, or sealed now with `key`.
fn envelope_for(
    libraries: &Libraries,
    commune: &Commune,
    device: &str,
    key: &str,
) -> anyhow::Result<()> {
    let there = libraries
        .envelopes(COMMON)?
        .iter()
        .any(|e| e.kind == Kind::Device && e.holder == device);
    if there {
        return Ok(());
    }
    let Some(master) = commune.key() else {
        return Ok(());
    };
    let envelope = Envelope::seal(
        COMMON,
        Kind::Device,
        device,
        &master,
        &Secret::Device(key),
        DEFAULT_ARGON,
    )?;
    libraries
        .put_envelope(&envelope)?
        .map_err(|_| anyhow::anyhow!("the common library has no row"))?;
    Ok(())
}

// ------------------------------------------------------------------------------ the route

fn too_many(wait: Duration) -> Answer {
    super::profiles::too_many_for("recovery keys", wait)
}

/// `POST /libraries/common/unlock`: the recovery key opens the common library once, for a server
/// whose devices have no envelope yet. The calling device is given its own, so that its next
/// start needs nothing typed.
pub async fn unlock(
    Principal(who): Principal,
    State(state): State<AppState>,
    headers: HeaderMap,
    Json(request): Json<UnlockCommuneDto>,
) -> Result<StatusCode, Answer> {
    if !state.commune.is_sealed() {
        return Err(say(
            StatusCode::CONFLICT,
            "the common library is not sealed",
        ));
    }
    let Who::Device(device, _) = &who else {
        return Err(say(
            StatusCode::FORBIDDEN,
            "the recovery key is typed on a linked device",
        ));
    };
    if state.commune.state() != Openness::Closed {
        return Ok(StatusCode::NO_CONTENT);
    }
    let Some(typed) = RecoveryKey::parse(&request.recovery_key) else {
        return Err(say(StatusCode::BAD_REQUEST, "that is not a recovery key"));
    };
    let attempt = state
        .code_throttle
        .attempt(&format!("common {}", device.id))
        .map_err(too_many)?;
    let (libraries, shown) = (Arc::clone(&state.libraries), typed.show());
    let master = blocking(move || {
        Ok(libraries
            .envelopes(COMMON)?
            .iter()
            .filter(|e| e.kind == Kind::Recovery)
            .find_map(|e| e.open(&Secret::Recovery(&shown)).ok()))
    })
    .await?;
    let Some(master) = master else {
        attempt.failed();
        return Err(say(StatusCode::UNAUTHORIZED, "recovery key"));
    };
    attempt.succeeded();
    let (opened_state, key, device_id) = (state.clone(), offered(&headers), device.id.clone());
    blocking(move || {
        opened_state.commune.open(master, &opened_state)?;
        // The device that typed the key is given its envelope now: the library is mounted, and
        // the key it has just sent is what seals it.
        if let Some(key) = key {
            envelope_for(
                &opened_state.libraries,
                &opened_state.commune,
                &device_id,
                &key,
            )?;
        }
        Ok(())
    })
    .await?;
    Ok(StatusCode::ACCEPTED)
}
