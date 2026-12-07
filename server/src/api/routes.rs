//! The endpoints.
//!
//! Two kinds of key open the door. A linked device's own key carries the rights of the
//! profile it sits on — all of them for the principal, the ticked ones for a reader, none for
//! a restricted profile; an old key from `LEAF_KEYS` keeps exactly the rights written beside
//! it, and is the principal for everything else a profile decides — which is what still
//! makes "import from the desktop only" a rule the server enforces for those keys, rather
//! than a button missing from the mobile interface.
//!
//! A library with neither is open on the loopback, as it always was, and closed everywhere
//! else; the first linked device closes it on the loopback too, or a library behind a proxy
//! on the same machine would stay readable by everyone who reaches the proxy. For good:
//! revoking the last device leaves it closed.
//!
//! The guard is an **extractor**, so it appears in the handler's signature: a route that
//! reads takes a [`Reader`] (or a [`Caller`], when it needs to know who), one that writes
//! takes the guard of its right: [`Importer`], [`Editor`], [`Eraser`], [`Principal`] or
//! [`Exporter`]. A handler missing one is a handler that reads as unguarded — the property a
//! check spelled out on every route would buy, without spelling anything out. Every one of
//! them refuses a device that must choose a profile, but [`Unseated`].

use std::net::SocketAddr;
use std::sync::Arc;

use axum::body::Body;
use axum::extract::{ConnectInfo, FromRequestParts, Path, State};
use axum::http::request::Parts;
use axum::http::StatusCode;
use axum::response::{IntoResponse, Response};
use axum::routing::{delete, get, patch, post, put};
use axum::{Json, Router};
use http_body_util::BodyExt;

use super::bulk_import::{BulkImport, CleanupRequest, ImportRequest, ReceiveError};
use super::dto::{
    ArcDto, ChapterDto, EntryDto, ErrorDto, FacetsDto, HealthDto, PageDto, ReadingOrderDto,
    SeriesFilter, SeriesPageDto, SeriesSort, SortDirection, UniverseDto, API_VERSION,
    FORMAT_VERSION,
};
use super::erase::Erase;
use super::folders::Folders;
use super::intake::{Collision, FileRequest, Intake, Proposal};
use super::keys::{Key, Keys, Permission, HEADER, KIND_HEADER};
use super::libraries;
use super::linking;
use super::local_drop::{DropListing, DropRequest, LocalDrop};
use super::pages::{Pages, Served};
use super::profiles;
use super::progress::{Progress, ProgressDto, ProgressPatch, SeriesProgressPatch, UpNextDto};
use super::records::{EntryPatch, Records, SeriesPatch};
use super::relocate::{MoveRequest, Relocate};
use super::scope::Scoped;
use super::throttle::Throttle;
use crate::api::cover_choice::CoverChoice;
use crate::crypto::vault::Vault;
use crate::metadata::sidecars::ArcJson;
use crate::net::link::Relay;
use crate::scan::layout;
use crate::scan::runner::{ScanRunner, ScanStatus};
use crate::scan::scanner::Scanner;
use crate::store::devices::{Device, DeviceKind, Devices};
use crate::store::personal::Libraries;
use crate::store::profiles::{Kind, Profile, Profiles};
use crate::store::repository::Ceiling;
use crate::store::schema::DEFAULT_PROFILE;
use crate::store::{Db, Repository};

/// Enough for any grid, small enough that a thousand series never cross the wire at once.
const DEFAULT_PAGE: i64 = 100;
const MAX_PAGE: i64 = 500;

#[derive(Clone)]
pub struct AppState {
    pub db: Arc<Db>,
    pub keys: Arc<Keys>,
    /// The linked devices, asked on every request so that a removal made by another
    /// process — `leaf-server device remove` in a terminal — holds from the next one.
    pub devices: Arc<Devices>,
    /// The profiles, for the routes that manage them. The profile a device reads as is not
    /// asked here: `Devices::recognise` reads it with the key, in the same statement.
    pub profiles: Arc<Profiles>,
    /// The libraries and the envelopes that open them: the index's half of a personal library.
    pub libraries: Arc<Libraries>,
    /// Which libraries are open, for whom, with which key: memory only (`crypto::vault`).
    pub vault: Arc<Vault>,
    /// What the open personal libraries hold in memory: their indexes (`api::scope`).
    pub runtimes: Arc<super::scope::Runtimes>,
    /// The Argon2 seals a personal library's password may run at once (`api::libraries`).
    pub sealing: Arc<tokio::sync::Semaphore>,
    /// Where the sealed objects of each personal library are kept. Without it a personal library
    /// has no files and is an empty shelf, which is what a test that does not care gets.
    pub personal_root: Option<Arc<std::path::PathBuf>>,
    /// Whether the server listens only on this machine. Only there may a library with no
    /// key and no device be open; see [`AppState::bound_to`].
    pub loopback: bool,
    /// Where a device's relay points, settled once at start (`Reach::settle`): the server
    /// knows its own addresses, and a client only the one it happens to use.
    pub relay: Arc<Relay>,
    pub throttle: Arc<Throttle>,
    /// Wrong codes on `/link`, counted apart: a recognised key wipes `throttle`, and a
    /// caller holding any key could otherwise guess a code, wipe, and guess again for ever.
    pub link_throttle: Arc<Throttle>,
    /// Wrong codes of the household, counted per device and apart from both: a device whose
    /// key is good clears `throttle` with every request, and would otherwise guess the code
    /// that keeps a child in its profile ten at a time, for ever.
    pub code_throttle: Arc<Throttle>,
    pub pages: Arc<Pages>,
    pub scanner: Arc<Scanner>,
    pub runner: Arc<ScanRunner>,
    pub roots: Arc<Vec<std::path::PathBuf>>,
    pub intake: Arc<Intake>,
    pub bulk: Arc<BulkImport>,
    /// The personal library this state answers for, when it answers for one.
    pub personal: Option<Arc<super::scope::Personal>>,
    /// The common library's life when it is sealed: what opens it, and what answers until it is.
    pub commune: Arc<super::commune::Commune>,
    pub drop: Arc<LocalDrop>,
    /// The ceiling on a single upload. Nothing is streamed to disk without one: an
    /// unbounded upload is a way to fill a disk that needs no bug at all, only patience.
    pub max_upload_bytes: u64,
    /// Whether `X-Forwarded-For` may be believed.
    ///
    /// Behind a proxy every request otherwise appears to come from the proxy, and one
    /// misconfigured device would throttle the whole household. Off by default and
    /// deliberately so: trusting the header when nothing sets it lets a caller claim any
    /// address it likes and walk straight past the throttle.
    pub trust_proxy: bool,
    /// A newer release, once the daily check has heard of one (`net::updates`): said to the
    /// principal profile in `/health`, to nobody else.
    pub updates: crate::net::updates::Updates,
    /// What changes in the household's own tables — profiles, devices, libraries — whichever
    /// library a request is scoped to: those tables are the common index's, and a personal
    /// library's state clones this and keeps it (`api::changes`).
    pub household: Arc<crate::store::ticks::Ticks>,
    /// The requests waiting on `/changes`, one per device and library.
    pub waiting: Arc<super::changes::Waiting>,
}

impl AppState {
    pub fn new(db: Arc<Db>, keys: Keys) -> Self {
        let pages = Pages::new(
            Arc::clone(&db),
            std::env::temp_dir().join("leaf-cache"),
            85,
            4096 * 1024 * 1024,
        );
        AppState::with_pages(db, keys, pages)
    }

    pub fn with_pages(db: Arc<Db>, keys: Keys, pages: Pages) -> Self {
        pages.prepare();
        let pages = Arc::new(pages);
        // A quarter of the cores, and a queue four pages deep per worker: enough to stay
        // ahead of a reader, small enough that falling behind drops the page furthest away
        // rather than growing without bound.
        let workers = (std::thread::available_parallelism()
            .map(|n| n.get() / 4)
            .unwrap_or(2))
        .clamp(2, 4);
        pages.start_warming(workers, workers * 4);
        // Somewhere that exists and belongs to nobody. A state built without an inbox is a
        // state whose write routes are never called — every test that does calls
        // `with_import` and names one.
        let inbox = std::env::temp_dir().join("leaf-inbox");
        let intake = Arc::new(Intake::new(&inbox, Arc::clone(&db)));
        AppState {
            scanner: Arc::new(Scanner::new(Arc::clone(&db), true)),
            runner: Arc::new(ScanRunner::watching(Arc::clone(db.ticks()))),
            roots: Arc::new(Vec::new()),
            bulk: Arc::new(BulkImport::new(
                &inbox,
                std::path::Path::new("library"),
                Arc::clone(&db),
            )),
            drop: Arc::new(LocalDrop::new(None, Arc::clone(&intake))),
            max_upload_bytes: 2048 * 1024 * 1024,
            trust_proxy: false,
            intake,
            devices: Arc::new(Devices::new(Arc::clone(&db))),
            profiles: Arc::new(Profiles::new(Arc::clone(&db))),
            libraries: Arc::new(Libraries::new(Arc::clone(&db))),
            vault: Arc::new(Vault::telling(Arc::clone(db.ticks()))),
            runtimes: Arc::new(super::scope::Runtimes::new().telling(Arc::clone(db.ticks()))),
            sealing: Arc::new(tokio::sync::Semaphore::new(super::libraries::SEALS_AT_ONCE)),
            personal_root: None,
            personal: None,
            commune: Arc::new(super::commune::Commune::clear()),
            // The safe guess would be `false`, but every state built without saying where it
            // listens is a test's, and the binary always says: `main.rs` calls `bound_to`.
            loopback: true,
            // Nowhere another device can reach, for the same reason: the binary says where
            // it is reached (`reached_at`), and a test that relays says so too.
            relay: Arc::new(Relay::Nowhere),
            updates: Default::default(),
            household: Arc::clone(db.ticks()),
            waiting: Arc::default(),
            db,
            keys: Arc::new(keys),
            throttle: Arc::new(Throttle::default()),
            link_throttle: Arc::new(Throttle::default().counting("wrong link codes")),
            code_throttle: Arc::new(Throttle::default().counting("wrong codes")),
            pages,
        }
    }

    /// Where files arrive, where they end up, and the shared folder that skips the wire.
    pub fn with_import(
        mut self,
        inbox: &std::path::Path,
        library: &std::path::Path,
        drop_folder: Option<std::path::PathBuf>,
        max_upload_bytes: u64,
    ) -> Self {
        let intake = Arc::new(Intake::new(inbox, Arc::clone(&self.db)));
        self.bulk = Arc::new(BulkImport::new(inbox, library, Arc::clone(&self.db)));
        self.drop = Arc::new(LocalDrop::new(drop_folder, Arc::clone(&intake)));
        self.intake = intake;
        self.max_upload_bytes = max_upload_bytes;
        self
    }

    /// Where the server listens, which decides whether a library with no key and no device
    /// is open (the loopback) or closed (anywhere else, where only `/health` answers).
    pub fn bound_to(mut self, host: &str) -> Self {
        self.loopback = crate::boot::is_loopback(host);
        self
    }

    /// Where a device's relay points, as `Reach::settle` decided it.
    pub fn relaying(mut self, relay: Relay) -> Self {
        self.relay = Arc::new(relay);
        self
    }

    /// Believe `X-Forwarded-For`. Only correct when a proxy actually sets it.
    pub fn trusting_proxy(mut self, trust: bool) -> Self {
        if trust {
            tracing::info!("Trusting X-Forwarded-For — only correct when a proxy sets it");
        }
        self.trust_proxy = trust;
        self
    }

    /// The common library sealed: its files are mounted at the roots the commune reserved, and
    /// nothing is read from them until it is opened. The scanner, the intake and the folder import
    /// are built on those roots now, which is why this is a builder and not a thing a request does.
    pub fn with_commune(
        mut self,
        commune: super::commune::Commune,
        all_dimensions: bool,
        drop_folder: Option<std::path::PathBuf>,
    ) -> Self {
        if let Some((library, inbox)) = commune.roots() {
            let (library, inbox) = (library.to_path_buf(), inbox.to_path_buf());
            let ceiling = self.max_upload_bytes;
            self = self
                .with_library(vec![library.clone()], all_dimensions)
                .with_import(&inbox, &library, drop_folder, ceiling);
        }
        self.commune = Arc::new(commune);
        self
    }

    /// Where personal libraries keep their sealed objects.
    pub fn with_personal(mut self, root: std::path::PathBuf) -> Self {
        self.personal_root = Some(Arc::new(root));
        self
    }

    /// Whether a sealed library's rendered pages may go to the disk where there is no memory.
    pub fn with_cache_on_disk(mut self, on_disk: bool) -> Self {
        self.runtimes = Arc::new(
            super::scope::Runtimes::with_cache(super::scope::CacheParent::new(on_disk))
                .telling(Arc::clone(&self.household)),
        );
        self
    }

    /// The roots a background scan sweeps, and the scanner that does it.
    pub fn with_library(mut self, roots: Vec<std::path::PathBuf>, all_dimensions: bool) -> Self {
        self.scanner = Arc::new(Scanner::new(Arc::clone(&self.db), all_dimensions));
        self.roots = Arc::new(roots);
        self
    }
}

pub fn router(state: AppState) -> Router {
    Router::new()
        .route("/health", get(health))
        // No key: the caller has none yet. The code, and the throttle, stand in for it.
        .route("/link", post(linking::link))
        .route("/link/codes", post(linking::issue_code))
        .route(
            "/link/codes/{id}",
            get(linking::follow_code).delete(linking::cancel_code),
        )
        .route(
            "/device",
            delete(linking::unlink_device).patch(linking::rename_device),
        )
        // The two routes of « Qui lit ? » come first: a device that must choose reaches these
        // and nothing else.
        .route(
            "/profiles",
            get(profiles::list_profiles).post(profiles::create_profile),
        )
        .route("/profiles/active", put(profiles::switch_profile))
        // Reachable by a device that must choose: a forgotten code is found out there.
        .route("/profiles/code/recover", post(profiles::recover_code))
        .route(
            "/profiles/code",
            put(profiles::set_code).delete(profiles::clear_code),
        )
        .route("/profiles/code/recovery", post(profiles::new_recovery))
        .route(
            "/profiles/{id}",
            patch(profiles::patch_profile).delete(profiles::delete_profile),
        )
        .route(
            "/profile/reading",
            get(profiles::get_reading).put(profiles::put_reading),
        )
        .route("/libraries", get(libraries::list_libraries))
        .route("/libraries/common/unlock", post(super::commune::unlock))
        .route("/libraries/personal", post(libraries::create_personal))
        .route("/libraries/personal/unlock", post(libraries::unlock))
        .route("/libraries/personal/lock", post(libraries::lock))
        .route("/libraries/personal/recover", post(libraries::recover))
        .route(
            "/libraries/personal/password",
            put(libraries::change_password),
        )
        .route("/libraries/personal/color", put(libraries::change_color))
        .route(
            "/libraries/personal/{profile_id}",
            delete(libraries::delete_personal),
        )
        .route("/devices", get(profiles::list_devices))
        .route(
            "/devices/{id}",
            patch(profiles::place_device).delete(profiles::remove_device),
        )
        .route("/series", get(list_series))
        .route("/filters", get(get_filters))
        .route("/universes", get(list_universes))
        .route("/universes/{id}/orders", get(list_universe_orders))
        .route("/format", get(get_format))
        .route("/series/{id}/entries", get(list_series_entries))
        .route("/series/{id}/chapters", get(list_series_chapters))
        .route("/entries/{id}/chapters", get(list_entry_chapters))
        .route("/entries/{id}/pages", get(list_entry_pages))
        .route("/entries/{id}/pages/{number}", get(get_page))
        .route(
            "/entries/{id}/cover",
            get(entry_cover)
                .put(put_entry_cover)
                .delete(delete_entry_cover)
                .layer(cover_body_limit()),
        )
        .route(
            "/series/{id}/cover",
            get(series_cover)
                .put(put_series_cover)
                .delete(delete_series_cover)
                .layer(cover_body_limit()),
        )
        .route("/entries/{id}/file", get(download_entry_file))
        .route("/series/{id}/folders", get(list_series_folders))
        .route("/series/{id}/files/{index}", get(download_series_file))
        .route("/scan", get(scan_status).post(start_scan))
        .route("/cache", delete(purge_cache))
        .route("/profile/export", get(export_reading))
        .route("/series/{id}/rescan", post(rescan_series))
        .route("/entries/{id}/rescan", post(rescan_entry))
        .route(
            "/series/{id}",
            get(get_series).patch(patch_series).delete(erase_series),
        )
        .route("/series/{id}/arcs", get(list_series_arcs).patch(patch_arcs))
        .route(
            "/entries/{id}",
            get(get_entry).patch(patch_entry).delete(erase_entry),
        )
        .route("/drop", get(list_drop).post(take_from_drop))
        .route("/entries", post(receive_entry))
        // A staged file is not an entry: it is a proposal awaiting a confirmation, and
        // /intake/{id} says so. The old spelling shared a shape with /entries/{id}/file,
        // which only ever worked by the router matching the literal segment first.
        .route("/intake/{id}", get(staged_entry).delete(abandon_entry))
        // POST confirms, PUT carries bytes — the same pair the bulk path uses, so that one
        // reading of either explains the other.
        .route(
            "/intake/{id}/file",
            post(file_entry).put(receive_staged_file),
        )
        .route("/preflight", post(preflight))
        .route(
            "/import",
            get(list_imports)
                .post(open_import)
                .layer(announcement_body_limit()),
        )
        .route("/intake", get(list_intake))
        .route("/import/{id}", get(import_state).delete(abandon_import))
        .route("/import/{id}/file", axum::routing::put(receive_import_file))
        .route("/import/{id}/commit", post(commit_import))
        .route("/cleanup", post(cleanup))
        .route("/works/{id}/move", post(move_work))
        .route("/search", get(search))
        .route("/next", get(up_next))
        .route("/changes", get(super::changes::changes))
        .route(
            "/series/{id}/progress",
            get(series_progress)
                .patch(record_series_progress)
                .delete(forget_series_progress),
        )
        .route(
            "/series/{id}/reading-direction",
            axum::routing::put(choose_reading_direction),
        )
        .route(
            "/entries/{id}/progress",
            get(entry_progress)
                .patch(record_progress)
                .delete(forget_progress),
        )
        .route_layer(axum::middleware::from_fn(super::scope::refuse_unscoped))
        .route_layer(axum::middleware::from_fn_with_state(
            state.clone(),
            super::commune::gate,
        ))
        .with_state(state)
        .layer(axum::middleware::map_response(never_sniffed))
        .layer(axum::middleware::map_response(says_its_api))
}

/// On every answer, the refusals included: which API it is in, so that an application of
/// another one stops at the first answer with « update one or the other », rather than reading
/// a field that changed meaning and showing whatever comes of it.
async fn says_its_api(mut response: Response) -> Response {
    response
        .headers_mut()
        .insert("leaf-api", axum::http::HeaderValue::from(API_VERSION));
    response
}

/// On every answer, the refusals included: the type of a page or a cover is read from its
/// first bytes, and a program that opens one of these addresses should take that type and
/// not guess another from the content.
async fn never_sniffed(mut response: Response) -> Response {
    response.headers_mut().insert(
        axum::http::header::X_CONTENT_TYPE_OPTIONS,
        axum::http::HeaderValue::from_static("nosniff"),
    );
    response
}

// -------------------------------------------------------------------- guards

/// Who a request is, once it is past the door.
pub enum Who {
    /// A library with no key and no device, reached on the loopback.
    Open,
    /// A linked device, by its own key, and the profile it sits on — read with the key, in
    /// the same statement, so what the door decides on is one moment's state.
    Device(Device, Profile),
    /// A key from `LEAF_KEYS`, with the rights written beside it.
    OldKey(Key),
}

impl Who {
    /// The profile whose progress this caller reads and writes: the device's own, and the
    /// default one for an old key or an open library, which have no profile to carry.
    pub fn profile(&self) -> &str {
        match self {
            Who::Device(device, _) => &device.profile_id,
            Who::Open | Who::OldKey(_) => DEFAULT_PROFILE,
        }
    }

    /// The oldest rating this caller may see. An old key and an open library are the
    /// principal, and see everything; a device sees what the profile it sits on allows.
    ///
    /// The profile was read with the key, on this request: lowering a child's age from the
    /// parent's laptop holds from the tablet's next request, and asks nothing more of the
    /// index than recognising the tablet already did.
    pub fn ceiling(&self) -> Ceiling {
        let Who::Device(device, profile) = self else {
            return Ceiling::NONE;
        };
        // Held: its restricted profile was deleted under it, and it sits on the principal
        // only to hold its key until somebody chooses. Every route but `/health` refuses it
        // until then; `/health` counts under this, so the number it says is not the whole
        // library's because a parent deleted the child's profile.
        if device.held {
            return Ceiling(Some(0));
        }
        match profile.kind {
            Kind::Restricted => Ceiling(Some(profile.max_age.unwrap_or(0))),
            Kind::Principal | Kind::Reader => Ceiling::NONE,
        }
    }

    /// A device whose profile was deleted under it: it must say who reads before anything
    /// else. It sits on the principal meanwhile only to hold its key.
    fn must_choose(&self) -> bool {
        matches!(self, Who::Device(device, _) if device.choosing || device.held)
    }
}

/// What a route asks of its caller, beyond being recognised.
#[derive(Debug, Clone, Copy)]
enum Need {
    Read,
    Import,
    Edit,
    Delete,
    /// The principal profile: cleaning up, linking and the devices.
    Principal,
    /// What a device does about its own bond: renames itself, leaves, and links another — the
    /// codes it makes, follows and withdraws. The principal profile's, like the routes above,
    /// but a phone's too: a phone that cannot unlink itself would have to be unlinked from a
    /// computer it may not have at hand, and one that cannot link another would be no use to
    /// someone with a phone and no computer within reach. What a phone's code links is a phone
    /// (`Devices::exchange_as`), so linking never hands out more than the phone had.
    Itself,
    /// The whole file of a volume: any profile but a restricted one, whose limit and code a
    /// file outside Leaf would escape.
    Export,
}

/// Whether a route waits for a device that must choose a profile to have chosen.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum Seating {
    Required,
    /// Only the routes that let it choose: who reads, and the change of profile.
    Waived,
}

/// Any recognised caller, and who it is — for the routes whose answer depends on it.
pub struct Caller(pub Who);

/// Any caller the door lets through: a key, or none while the library is open.
pub struct Reader;

/// A caller whose profile — or old key — carries the import right.
pub struct Importer(pub Who);

/// A caller whose profile carries the edit right. An old key has no such right of its own:
/// it edits with the import right, which is what it always did.
pub struct Editor(pub Who);

/// A caller whose profile carries the delete right, which no old key has unless it says so.
pub struct Eraser(pub Who);

/// The principal profile, an open library, or an old key that may import — the keys that
/// could already scan before profiles existed.
pub struct Principal(pub Who);

/// The principal profile acting on its own device, a phone included.
pub struct Itself(pub Who);

/// Any profile but a restricted one; an old key that may read.
pub struct Exporter(pub Who);

/// Any recognised caller, including a device that must still choose who reads. Only for the
/// routes of « Qui lit ? »: every other guard refuses such a device.
pub struct Unseated(pub Who);

/// Each guard is the same three words — which right, whether seated, what it carries — so
/// they are written once, and a new one cannot forget the seat.
macro_rules! guard {
    ($name:ident, $need:expr, $seating:expr, $wrap:expr) => {
        impl FromRequestParts<AppState> for $name {
            type Rejection = Refused;
            async fn from_request_parts(
                parts: &mut Parts,
                state: &AppState,
            ) -> Result<Self, Refused> {
                allowed(parts, state, $need, $seating).await.map($wrap)
            }
        }
    };
}

guard!(Caller, Need::Read, Seating::Required, Caller);
guard!(Reader, Need::Read, Seating::Required, |_| Reader);
guard!(Importer, Need::Import, Seating::Required, Importer);
guard!(Editor, Need::Edit, Seating::Required, Editor);
guard!(Eraser, Need::Delete, Seating::Required, Eraser);
guard!(Principal, Need::Principal, Seating::Required, Principal);
guard!(Itself, Need::Itself, Seating::Required, Itself);
guard!(Exporter, Need::Export, Seating::Required, Exporter);
guard!(Unseated, Need::Read, Seating::Waived, Unseated);

/// Whether a request offered a key the door recognises — for `/health`, which answers
/// everyone and says a little more to a caller it knows. Never a refusal: a key that is
/// wrong, or an address the throttle holds back, is simply not recognised. Offering no key
/// asks nothing, so an open library is not recognising anybody.
///
/// Who it is when it is: `/health` counts the library under that caller's ceiling. A device
/// that must choose a profile is recognised here like any other: `/health` is how a client
/// learns the server is there at all, and a 409 there would read as a server that is not.
pub struct Recognised(pub Option<Who>);

impl FromRequestParts<AppState> for Recognised {
    type Rejection = Failure;
    async fn from_request_parts(parts: &mut Parts, state: &AppState) -> Result<Self, Failure> {
        let offered = parts
            .headers
            .get(HEADER)
            .is_some_and(|v| !v.as_bytes().trim_ascii().is_empty());
        if !offered {
            return Ok(Recognised(None));
        }
        match door(parts, state).await {
            Ok(who) => Ok(Recognised(Some(who))),
            Err(Refused::Failed(failure)) => Err(failure),
            Err(Refused::Forbidden(_) | Refused::TooMany(_) | Refused::Choose) => {
                Ok(Recognised(None))
            }
        }
    }
}

/// The door, then the seat, then the right — in that order, so a device that must choose is
/// told so whatever it asked, rather than told it lacks a right of a profile it is not on.
async fn allowed(
    parts: &Parts,
    state: &AppState,
    need: Need,
    seating: Seating,
) -> Result<Who, Refused> {
    let who = door(parts, state).await?;
    if seating == Seating::Required && who.must_choose() {
        return Err(Refused::Choose);
    }
    grant(&who, need)?;
    Ok(who)
}

/// Whether a recognised caller carries what the route needs. Never counted by the throttle:
/// a key that works asking for a right it has not got is guessing nothing.
fn grant(who: &Who, need: Need) -> Result<(), Refused> {
    match who {
        Who::Open => Ok(()),
        Who::OldKey(key) => {
            // An old key keeps exactly the rights written beside it. Editing and the
            // principal's routes were the import right's before profiles, and stay so.
            let permission = match need {
                Need::Read | Need::Export => Permission::Read,
                Need::Import | Need::Edit | Need::Principal | Need::Itself => Permission::Import,
                Need::Delete => Permission::Delete,
            };
            if key.permissions.contains(&permission) {
                return Ok(());
            }
            Err(Refused::Forbidden(format!(
                "this key does not carry the \"{}\" right",
                permission.name()
            )))
        }
        Who::Device(device, profile) => {
            // A phone reads, whatever profile it sits on, the principal's included: a key
            // taken out of one must not be able to write to the disk, to take a volume out
            // of the library, or to do what a computer does to the library. Asked before the profile's rights,
            // which would have said yes. Marking a volume read or unread is progress, not a
            // need of the library, and stays a phone's.
            if device.kind == Some(DeviceKind::Phone) && !matches!(need, Need::Read | Need::Itself)
            {
                return Err(Refused::Forbidden(
                    "a phone only reads: this is done from a computer".to_string(),
                ));
            }
            let rights = profile.rights;
            let (carried, refusal) = match need {
                Need::Read => (true, String::new()),
                Need::Import => (rights.import, lacking("import")),
                Need::Edit => (rights.edit, lacking("edit")),
                Need::Delete => (rights.delete, lacking("delete")),
                Need::Principal | Need::Itself => (
                    profile.kind == Kind::Principal,
                    "only the principal profile may do this".to_string(),
                ),
                Need::Export => (
                    profile.kind != Kind::Restricted,
                    "a restricted profile cannot take the whole file".to_string(),
                ),
            };
            if carried {
                Ok(())
            } else {
                Err(Refused::Forbidden(refusal))
            }
        }
    }
}

/// Whether a caller is the principal, by the same rule [`Principal`] applies: the routes that
/// split a row of the table between the principal and the others ask this rather than
/// restate it, so the two cannot come apart.
pub(super) fn is_principal(who: &Who) -> bool {
    grant(who, Need::Principal).is_ok()
}

fn lacking(right: &str) -> String {
    format!("this profile does not carry the \"{right}\" right")
}

/// Whether the request was addressed to a name of this machine. An open library trusts the
/// loopback, but a web page in a browser here can make a name of its own resolve to
/// 127.0.0.1 and then call it with the browser's own rights (DNS rebinding); the name it
/// has to use is the one in `Host`. A request that names none (HTTP/1.0) is let through:
/// no browser sends one.
fn addressed_to_this_machine(parts: &Parts) -> bool {
    let Some(host) = parts.headers.get(axum::http::header::HOST) else {
        return true;
    };
    let Ok(host) = host.to_str() else {
        return false;
    };
    // The port is not the name: `[::1]:8081`, `localhost:8081`, `127.0.0.1`.
    let name = match host.strip_prefix('[') {
        Some(rest) => rest.split(']').next().unwrap_or_default(),
        None => host.rsplit_once(':').map_or(host, |(name, _)| name),
    };
    crate::boot::is_loopback(name)
}

/// Who is at the door, without asking what they want: a key the server knows, a device, or
/// nobody while the library is open.
pub(super) async fn door(parts: &Parts, state: &AppState) -> Result<Who, Refused> {
    // The bytes, decoded as UTF-8. `to_str` admits visible ASCII and nothing else, so a
    // secret with an accent in it would be configurable — `Keys::parse` measures it in
    // characters — and then never recognised at the door.
    let offered = parts
        .headers
        .get(HEADER)
        .and_then(|v| std::str::from_utf8(v.as_bytes()).ok())
        .map(str::to_owned);

    // Open only while nothing could close it: no old key configured, no device ever linked,
    // and nobody but this machine able to connect. Ever, not now: a library whose last
    // device was revoked stays closed. And only to a request that offers no key — one that
    // offers a key is asking to be recognised, and a key this server does not know is
    // refused, so a revoked key never reads through an open door. The keys are asked first
    // because they cost nothing; the marker is a query.
    let keyless = offered.as_deref().is_none_or(|k| k.trim().is_empty());
    if keyless && state.loopback && state.keys.open() && addressed_to_this_machine(parts) {
        let devices = Arc::clone(&state.devices);
        if !blocking(move || devices.closed()).await? {
            return Ok(Who::Open);
        }
    }
    let address = caller(parts, state.trust_proxy);

    // Before either lookup, so that a blocked address costs no query at all.
    if let Some(wait) = state.throttle.blocked_for(&address) {
        return Err(Refused::TooMany(wait.as_secs().max(1)));
    }

    if let Some(key) = state.keys.recognise(offered.as_deref()) {
        // A key that works clears the slate — the device was misconfigured, not hostile.
        state.throttle.record_success(&address);
        return Ok(Who::OldKey(key.clone()));
    }

    // What the client says it is, with every request: kept once for a device that had never
    // said (see `Devices::recognise_declaring`), and ignored for one that has.
    let declared = parts
        .headers
        .get(KIND_HEADER)
        .and_then(|v| v.to_str().ok())
        .filter(|word| !word.trim().is_empty())
        .map(|word| DeviceKind::declared(Some(word)));
    let device = match offered.filter(|k| !k.trim().is_empty()) {
        Some(key) => {
            let devices = Arc::clone(&state.devices);
            let now = now_in_millis();
            blocking(move || devices.recognise_declaring(&key, declared, now)).await?
        }
        None => None,
    };
    let Some((device, profile)) = device else {
        state.throttle.record_failure(&address);
        return Err(Refused::Forbidden("unknown key".into()));
    };
    state.throttle.record_success(&address);
    Ok(Who::Device(device, profile))
}

/// Who the throttle counts a request against.
///
/// The socket, unless a proxy is trusted — in which case the **rightmost entry of the last**
/// `X-Forwarded-For` header, and both halves of that are the whole point of the function.
///
/// The header is a list a caller starts and every hop appends to: sending
/// `X-Forwarded-For: 1.2.3.4` makes the proxy write `1.2.3.4, <the real address>`, so the
/// leftmost entry is whatever the caller cared to type. Counting wrong keys against it meant
/// a fresh made-up address per guess, ten of them never landing on one key, and the throttle
/// never firing at all. The rightmost is the one the trusted hop wrote itself, about the
/// connection it actually accepted.
///
/// And the *last* header, because a header may arrive more than once. Some proxies append to
/// the list already there, others add a second `X-Forwarded-For:` line of their own, and
/// `HeaderMap::get` returns only the first — which, against a caller who sent one, is the
/// caller's. That reopened the same hole from the other side: the rightmost entry of a line
/// the attacker wrote is still a value the attacker chose. The trusted hop writes last.
///
/// **Exactly one proxy in front**, which is what `trust_proxy` says and all it says. Behind
/// two hops — a CDN in front of a reverse proxy — the last entry is the proxy's view of the
/// CDN, identical for every reader, and one device guessing keys would shut out the whole
/// deployment. Reading any of it untrusted would hand the forgery to everybody, so it is
/// opt-in and the socket is what stands otherwise.
pub(super) fn caller(parts: &Parts, trust_proxy: bool) -> String {
    if trust_proxy {
        if let Some(written) = parts
            .headers
            .get_all("x-forwarded-for")
            .into_iter()
            .next_back()
            // Cut out of the bytes, and only then read as text. `to_str` refuses a header
            // value holding anything in 0x80–0xFF, which hyper accepts and passes on — and
            // with a proxy that appends to the list, the caller's own bytes are in that same
            // value. So `X-Forwarded-For: 1.2.3.\xff` threw away the entry the *proxy* had
            // written and dropped the whole deployment onto the socket address, the one key
            // every request without the header already lands on. The last entry is the
            // trusted hop's, whatever the caller put before the comma.
            .and_then(|v| v.as_bytes().rsplit(|b| *b == b',').next())
            .map(<[u8]>::trim_ascii)
            .filter(|v| !v.is_empty() && v.is_ascii())
            .and_then(|v| std::str::from_utf8(v).ok())
        {
            return written.to_string();
        }
    }
    parts
        .extensions
        .get::<ConnectInfo<SocketAddr>>()
        .map(|ConnectInfo(a)| a.ip().to_string())
        .unwrap_or_else(|| "unknown".to_string())
}

pub enum Refused {
    /// No key, an unrecognised one, or one without the right. Deliberately one answer:
    /// telling a caller which of the three it was is telling it how to get closer.
    Forbidden(String),
    TooMany(u64),
    /// A device whose profile was deleted under it, asking for anything but the choice.
    Choose,
    /// The index could not be asked. Not a refusal of the caller, and answered as the
    /// failure it is rather than as a 403 that would send someone hunting for a wrong key.
    Failed(Failure),
}

impl From<Failure> for Refused {
    fn from(failure: Failure) -> Self {
        Refused::Failed(failure)
    }
}

impl IntoResponse for Refused {
    fn into_response(self) -> Response {
        match self {
            Refused::Forbidden(reason) => {
                (StatusCode::FORBIDDEN, Json(ErrorDto::new(reason))).into_response()
            }
            Refused::TooMany(seconds) => (
                StatusCode::TOO_MANY_REQUESTS,
                [("Retry-After", seconds.to_string())],
                Json(ErrorDto::new("too many wrong keys — try again later")),
            )
                .into_response(),
            Refused::Choose => (
                StatusCode::CONFLICT,
                Json(ErrorDto::new("choose a profile")),
            )
                .into_response(),
            Refused::Failed(failure) => failure.into_response(),
        }
    }
}

// -------------------------------------------------------------------- routes

/// What the server is, and whether it is up. With `POST /link`, the only route that answers without a key.
///
/// To a key it recognises, and only then, it also says `relay`: whether another device can
/// reach this server, which is the settings screen's one question before it offers to link
/// another device or to unlink this one. Behind the key because it is a fact about the
/// deployment, which a stranger at the door has no business learning, and judged by the same
/// door as every other route — a key tried here is counted, or `/health` would be the one
/// place to guess keys without the throttle noticing.
async fn health(
    State(state): State<AppState>,
    Recognised(recognised): Recognised,
) -> Result<Json<HealthDto>, Failure> {
    let relay = recognised.is_some().then(|| state.relay.possible());
    // Read from `VERSION` by the build script, which refuses a Cargo.toml that disagrees.
    let version = recognised.is_some().then_some(env!("LEAF_VERSION"));
    // The principal alone runs the server, so the principal alone is told it is behind.
    let update = recognised
        .as_ref()
        .filter(|who| is_principal(who))
        .and_then(|_| state.updates.newer());
    let local_drop = state.drop.enabled();
    let could_be_open = state.loopback && state.keys.open();
    let (library, closed) = blocking(move || {
        // A restricted profile's connection line reads « N séries pour vous »: the count is
        // the caller's shelf, not the library's — a child told « 212 séries » while shown
        // eight would learn that the rest is being kept from them, and how much of it.
        let ceiling = match &recognised {
            Some(who) => who.ceiling(),
            None => Ceiling::NONE,
        };
        // Counted, not built: reading the length of a list of every series was a real
        // defect on the one route anyone can call.
        // One statement for both answers: `linked` rides along rather than costing a
        // second trip on the route a container polls every few seconds.
        let sql = format!(
            "SELECT (SELECT COUNT(*) FROM edition e WHERE 1 = 1{}),
                    EXISTS (SELECT 1 FROM closed)",
            ceiling.and_edition("e.id")
        );
        state.db.read(|cx| {
            Ok(cx
                .query_one(&sql, [], |r| {
                    Ok((r.get::<_, i64>(0)?, r.get::<_, bool>(1)?))
                })?
                .unwrap_or((0, false)))
        })
    })
    .await?;

    Ok(Json(HealthDto {
        status: "ok",
        api: API_VERSION,
        format: FORMAT_VERSION,
        library,
        local_drop,
        linked: !could_be_open || closed,
        relay,
        version,
        update,
    }))
}

/// The level a grid can draw.
const EDITIONS: &str = "EDITION";

/// The ceiling on how many editions a search may reduce the shelf to. Five hundred is
/// `MAX_PAGE`: past the point where a page could show them, the number stops being the
/// shelf's problem and starts being the search's.
const SEARCH_CEILING: i64 = MAX_PAGE;

/// The shelf, filtered, sorted and paged.
async fn list_series(
    Caller(who): Caller,
    Scoped(state): Scoped,
    query: ListQuery,
) -> Result<Json<SeriesPageDto>, Failure> {
    let filter = query.filter;
    let sort = SeriesSort::of(query.sort.as_deref());
    let direction = SortDirection::of(query.direction.as_deref(), sort);
    // A default that bounds the answer rather than one that hides part of it: `total`
    // always says how many there are, so a client can see it has only part and ask for the
    // rest. size=0 asks for everything on purpose.
    let size = query.size.unwrap_or(DEFAULT_PAGE).clamp(0, MAX_PAGE);
    let page = query.page.unwrap_or(0).max(0);
    // Both of these come off the query string, and `page * size` overflowed on the way in:
    // `?page=9223372036854775807&size=500` panicked the handler's task in a debug build and
    // wrapped to a negative offset in a release one, which the repository then clamped back
    // to zero — a request for the last page of the shelf quietly answered with the first.
    // Past the end is an empty page, and that is what an offset nothing can reach gives.
    let offset = page.checked_mul(size).unwrap_or(i64::MAX);

    // What was typed, when anything was. Blank is not a search: a client clearing its field
    // sends `q=` and means "the whole shelf", the same way a cleared chip does.
    let wanted = query.q.unwrap_or_default().trim().to_string();

    let page_dto = blocking(move || {
        let ceiling = who.ceiling();
        let repository = Repository::new(&state.db);
        let mut filter = filter;

        if !wanted.is_empty() {
            // The same query the search route runs, restricted to the level a grid can draw:
            // an edition is a tile, a chapter whose title matches is a line and belongs to
            // `/search`. The chips go in with it, so the search happens inside what is
            // showing rather than beside it, and the ids it finds become the filter the
            // shelf already knows how to apply — which is why there is no second query here.
            // One window of the size the search itself allows (`MOST_SEARCH_PAGE`, the ceiling):
            // it went through windows of 200 — up to three complete searches per call — and
            // windows by OFFSET of a score that tied could repeat an edition and skip another.
            let ids: Vec<String> = repository
                .search_page(
                    &wanted,
                    SEARCH_CEILING,
                    0,
                    &[EDITIONS.to_string()],
                    &filter,
                    who.profile(),
                    &ceiling,
                )?
                .items
                .into_iter()
                .map(|hit| hit.id)
                .collect();
            if ids.is_empty() {
                // An empty shelf, and not the whole one. `ids` empty means "no restriction"
                // to the query builder, so nothing matching has to be answered here or a
                // search for a word nobody has would hand back the entire library.
                return Ok(SeriesPageDto {
                    items: Vec::new(),
                    total: 0,
                    page,
                    size,
                });
            }
            filter.ids = ids;
        }

        Ok(SeriesPageDto {
            items: repository.series_ordered(
                &filter,
                sort,
                direction,
                size,
                offset,
                who.profile(),
                &ceiling,
            )?,
            total: repository.count_series(&filter, who.profile(), &ceiling)?,
            page,
            size,
        })
    })
    .await?;
    Ok(Json(page_dto))
}

/// The universes this library holds, and how many ways through each one it declares.
async fn list_universes(
    Caller(who): Caller,
    Scoped(state): Scoped,
) -> Result<Json<Vec<UniverseDto>>, Failure> {
    Ok(Json(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).universes(&ceiling)
        })
        .await?,
    ))
}

/// The named ways through one universe, in the order its file writes them.
///
/// An empty list and not a 404 for a universe that declares none: declaring no order is the
/// ordinary case, and a client asking has learnt something true either way. A 404 for one
/// that is not there — or holds nothing the caller may see, which must read the same.
async fn list_universe_orders(
    Caller(who): Caller,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<ReadingOrderDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).orders_of_universe(&id, &ceiling)
        })
        .await?,
        "unknown universe",
    )
}

/// The values the filters can take, so the application can offer them rather than make you
/// spell them.
async fn get_filters(
    Caller(who): Caller,
    Scoped(state): Scoped,
    query: ListQuery,
) -> Result<Json<FacetsDto>, Failure> {
    // `over=files` counts the two axes a row of pills draws over files rather than over
    // series, narrowed by `q` when one is given. A row above sixty file rows saying « Non
    // lues 5 » is counting series, which is not what the reader is looking at and not what
    // the pill beneath their finger would filter.
    let over_files = query.over.as_deref() == Some("files");
    let wanted = query.q.unwrap_or_default();
    let facets = blocking(move || {
        let ceiling = who.ceiling();
        let repository = Repository::new(&state.db);
        if over_files {
            repository.file_facets(&wanted, who.profile(), &ceiling)
        } else {
            repository.facets(who.profile(), &ceiling)
        }
    })
    .await?;
    Ok(Json(facets))
}

/// The rules of the on-disk format: where files go, and what may be written in them.
///
/// Served rather than written into the applications, because a page baked into a client
/// drifts from the server the first time the scanner learns something — and drifts in
/// silence, since nothing compares the two. These rules changed three times in one
/// afternoon.
async fn get_format(_: Reader) -> Json<super::format::Format> {
    Json(super::format::describe())
}

async fn get_series(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).one_series(&id, who.profile(), &ceiling)
        })
        .await?,
        "unknown series",
    )
}

// The four lists of a series below answer 404 for a series that is not there, where they
// used to answer `[]`. An empty list for an unknown id was harmless while every caller saw
// every series; under a ceiling it is the one difference between « hidden » and « absent »
// that a 404 on the series itself would not cover, so both now answer what `/series/{id}`
// answers.

/// Volumes and standalone chapters, mixed, in reading order.
async fn list_series_entries(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<EntryDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).entries(&id, &ceiling)
        })
        .await?,
        "unknown series",
    )
}

/// The whole edition sequence, whatever the materialisation.
async fn list_series_chapters(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<ChapterDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).chapters_of_edition(&id, &ceiling)
        })
        .await?,
        "unknown series",
    )
}

async fn list_series_arcs(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<ArcDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).arcs(&id, &ceiling)
        })
        .await?,
        "unknown series",
    )
}

async fn get_entry(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).entry(&id, &ceiling)
        })
        .await?,
        "unknown entry",
    )
}

/// A volume's markers — what no tool can read today.
async fn list_entry_chapters(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<ChapterDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Repository::new(&state.db).chapters_of_entry(&id, &ceiling)
        })
        .await?,
        "unknown entry",
    )
}

/// The pages of an entry.
///
/// `?width` tells the server what the pages will be asked for at, so the first of them can
/// be prepared while the client is still drawing the list. Without it nothing is prepared:
/// a guessed width is work thrown away.
async fn list_entry_pages(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    query: ListQuery,
) -> Result<Response, Failure> {
    let width = query.width;
    or_missing::<Vec<PageDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            let pages = Repository::new(&state.db).pages(&id, &ceiling)?;
            // Only for an entry this caller may open: warming one it may not would be work
            // done for a reader who is about to be told it is not there.
            if pages.is_some() {
                state.pages.warm_opening(who.profile(), &id, width);
            }
            Ok(pages)
        })
        .await?,
        "unknown entry",
    )
}

// -------------------------------------------------------------- maintenance

/// Where the scan is, and what the last one found.
///
/// Under a ceiling, where it is and nothing of what it found: the findings name folders and
/// series — « Nuit/Ombre : ageRating » — and a restricted profile reading them would be
/// reading the shelf it is kept from.
async fn scan_status(
    Caller(who): Caller,
    Scoped(state): Scoped,
) -> Result<Json<ScanStatus>, Failure> {
    let mut status = state.runner.status();
    if who.ceiling() != Ceiling::NONE {
        status.report = None;
    }
    Ok(Json(status))
}

/// Starts a scan.
///
/// Answers at once and scans behind: a full library takes tens of seconds, which no client
/// should hold a connection open for. One at a time — a second request is told so rather
/// than queued, because the second would read the same disk. Any recognised caller may ask,
/// a phone included: it only reads the disk, and a phone that could not would have no way to
/// find a volume just put there.
async fn start_scan(_: Reader, Scoped(state): Scoped) -> Response {
    let scanner = Arc::clone(&state.scanner);
    let roots = Arc::clone(&state.roots);
    let pages = Arc::clone(&state.pages);
    let personal = state.personal.clone();
    let started = state.runner.start("Scan", move || {
        let report = scanner.scan(&roots)?;
        // A personal library's index is in memory and rebuilt at every opening: what this scan found, and what
        // the archives said, are written down now or the next opening reads them all again.
        if let Some(personal) = personal {
            personal.save_state()?;
            personal.save_readings(true);
        }
        // The covers of whatever it found are prepared afterwards, once the library is
        // already browsable — the scan stays the fast thing.
        pages.warm_covers();
        Ok(report)
    });

    scan_answer(&state, started)
}

/// What a scan that was asked for answers: where it is, and whether it was the one that
/// started — 202 for it, 409 for one that met another already running.
fn scan_answer(state: &AppState, started: bool) -> Response {
    let status = state.runner.status();
    let code = if started {
        StatusCode::ACCEPTED
    } else {
        StatusCode::CONFLICT
    };
    (code, Json(status)).into_response()
}

/// Reads one series' work again from its files, and nothing else.
///
/// What `PATCH` already does after an edit, asked for by itself: files changed under the
/// server — renamed, replaced, a sidecar edited by hand — are read back without sweeping a
/// library whose cost grows with it. It goes through the scan runner, so `GET /scan` says
/// it is running and a second request, of either kind, is told so with a 409.
async fn rescan_series(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let lookup = state.clone();
    let folder = blocking(move || Repository::new(&lookup.db).work_folder_of_series(&id)).await?;
    aimed_scan(&state, folder, "unknown series")
}

/// The same from a volume: the work it belongs to is read again, which is the smallest
/// thing the scanner can be aimed at — an archive is never read apart from its folder.
async fn rescan_entry(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let lookup = state.clone();
    let folder = blocking(move || Repository::new(&lookup.db).work_folder_of_entry(&id)).await?;
    aimed_scan(&state, folder, "unknown entry")
}

fn aimed_scan(
    state: &AppState,
    folder: Option<String>,
    what: &'static str,
) -> Result<Response, Failure> {
    let Some(folder) = folder else {
        return Err(Failure::Missing(what));
    };
    let scanner = Arc::clone(&state.scanner);
    let pages = Arc::clone(&state.pages);
    let started = state.runner.start("Rescan", move || {
        let report = scanner.rescan_work(std::path::Path::new(&folder))?;
        pages.warm_covers();
        Ok(report)
    });
    Ok(scan_answer(state, started))
}

// -------------------------------------------------------------------- pages

/// A page, at the width you ask for.
///
/// Without `?width` the original bytes are served untouched. With it the page comes back
/// downscaled — never upscaled: asking for 4000 on a 1500-wide scan returns the original
/// rather than a blurred enlargement.
async fn get_page(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path((id, number)): Path<(String, String)>,
    query: ListQuery,
    headers: axum::http::HeaderMap,
) -> Result<Response, Failure> {
    let Ok(number) = number.parse::<i64>() else {
        return Ok((
            StatusCode::BAD_REQUEST,
            Json(ErrorDto::new("page number expected")),
        )
            .into_response());
    };
    let width = query.width;
    let held = held_tag(&headers);
    let served = blocking(move || {
        let ceiling = who.ceiling();
        let served =
            state
                .pages
                .page_or_unchanged(&id, number, width, held.as_deref(), &ceiling)?;
        // Only when a width was asked for: serving the source costs nothing to begin with.
        // And never from a cover or from the warming itself — without that distinction the
        // preparation fed itself, and fetching a grid of covers quietly resized the opening
        // pages of every volume in the library. Nor for a page this caller was refused.
        if let (Some(width), Some(_)) = (width, &served) {
            state.pages.warm_ahead(&id, number, width);
        }
        Ok(served)
    })
    .await?;
    Ok(image_response(served))
}

/// The cover, small by default. A thumbnail is a page asked for narrow.
async fn entry_cover(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    query: ListQuery,
    headers: axum::http::HeaderMap,
) -> Result<Response, Failure> {
    let width = query.width;
    let held = held_tag(&headers);
    let served = blocking(move || {
        let ceiling = who.ceiling();
        state
            .pages
            .cover_or_unchanged(&id, width, held.as_deref(), &ceiling)
    })
    .await?;
    Ok(image_response(served))
}

/// The tile of a grid: one request, not one to find the first entry and another for its
/// cover.
async fn series_cover(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    query: ListQuery,
    headers: axum::http::HeaderMap,
) -> Result<Response, Failure> {
    let width = query.width;
    let held = held_tag(&headers);
    let served = blocking(move || {
        let ceiling = who.ceiling();
        state
            .pages
            .series_cover_or_unchanged(&id, width, held.as_deref(), &ceiling)
    })
    .await?;
    Ok(image_response(served))
}

/// The folders a series sits in, each with its sidecar: what an export needs besides the
/// volumes. Behind the same guard as the volumes' own download, since it is the other half
/// of the same copy.
async fn list_series_folders(
    Exporter(who): Exporter,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing(
        blocking(move || {
            let ceiling = who.ceiling();
            Folders::new(&state.db).of(&id, &ceiling)
        })
        .await?,
        "unknown series",
    )
}

/// One file of the listing above, by its place in it. A volume goes through exactly the
/// route of `GET /entries/{id}/file` — stamp included — because an export that copied
/// volumes unstamped would hand back files that cannot find their way home.
async fn download_series_file(
    Exporter(who): Exporter,
    State(state): State<AppState>,
    Path((id, index)): Path<(String, usize)>,
) -> Result<Response, Failure> {
    let ceiling = who.ceiling();
    let located = {
        let state = state.clone();
        blocking(move || Folders::new(&state.db).nth(&id, index, &ceiling))
            .await?
            .ok_or(Failure::Missing("unknown file"))?
    };
    match located.file.entry_id {
        Some(entry) if located.file.kind == "VOLUME" => {
            download_entry_file(Exporter(who), State(state), Path(entry)).await
        }
        _ => {
            let name = located
                .disk
                .file_name()
                .map(|n| n.to_string_lossy().to_string())
                .unwrap_or_default();
            stream_file(&located.disk.to_string_lossy(), &name).await
        }
    }
}

/// The original file: this is how a volume comes back down to be retouched.
async fn download_entry_file(
    Exporter(who): Exporter,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let (path, offered) = blocking(move || {
        let ceiling = who.ceiling();
        // Asked before the stamp, not after: the stamp writes into the file, and a request
        // for a volume the caller may not see must not touch it.
        let Some(path) = Repository::new(&state.db).entry_path(&id, &ceiling)? else {
            return Ok(None);
        };
        let offered = Repository::new(&state.db).download_name(&id, &ceiling)?;
        // It leaves stamped — work, edition, number — so it can find its own way home when
        // it comes back. A GET that writes: deliberate,
        // because the stamp has to be in the copy that leaves rather than the one that
        // stays.
        Records::new(&state.db)
            .in_library(state.bulk.library())
            .stamp_entry(&id)?;
        Ok(Some((path, offered)))
    })
    .await?
    .ok_or(Failure::Missing("unknown entry"))?;

    // The library's name for it, and the file's own only when it has none to give.
    let name = offered.filter(|n| !n.is_empty()).unwrap_or_else(|| {
        std::path::Path::new(&path)
            .file_name()
            .map(|n| n.to_string_lossy().to_string())
            .unwrap_or_else(|| "volume.cbz".to_string())
    });

    stream_file(&path, &name).await
}

/// Opened and handed to the wire frame by frame. Read whole first, one download of a
/// 130 MB volume held 130 MB before a byte left, three at once held four hundred, and a
/// volume larger than what is free took the server down. `receive_import_file` streams
/// the other way for exactly this reason.
async fn stream_file(path: &str, name: &str) -> Result<Response, Failure> {
    // A volume of a sealed library is not on a disk: it is opened through the library, and
    // opened blocks by blocks, each one unsealed as it is sent.
    if crate::store::vfs::is_mounted(path) {
        return stream_sealed(path, name).await;
    }
    let file = match tokio::fs::File::open(path).await {
        Ok(it) => it,
        // A volume taken off the disk between two scans is a thing that is not there, which
        // is exactly what the line above answers for an entry the index has never heard of.
        // As a 500 it read as "the server is broken" for a library that had merely moved a
        // file, and it put an error-level line in the log for a condition that is routine.
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => {
            return Err(Failure::Missing("this entry's file is not there any more"));
        }
        Err(e) => return Err(Failure::Unhandled(e.into())),
    };
    let facts = file
        .metadata()
        .await
        .map_err(|e| Failure::Unhandled(e.into()))?;
    // Opening a folder succeeds on Linux; reading one does not. Whole, the failure came back
    // as a 500 before a byte left. Streamed, the answer had already gone out 200 with the
    // folder's own size as `Content-Length` and died on the first read — a truncated file and
    // no error document, which is the one shape a client cannot tell from a short download.
    if !facts.is_file() {
        return Err(Failure::Unhandled(anyhow::anyhow!(
            "{path} is not a file — the entry points at something else"
        )));
    }

    let answer = Response::builder()
        .header(axum::http::header::CONTENT_TYPE, "application/octet-stream")
        .header(axum::http::header::CONTENT_DISPOSITION, attachment(name))
        // Streamed, so nothing counts the bytes on the way out: without this the answer is
        // chunked and no client can say how far along it is.
        .header(axum::http::header::CONTENT_LENGTH, facts.len());
    answer
        // 64 KiB, not the 4 KiB `new` defaults to: a 130 MB volume is thirty-two thousand
        // chunks at the default, each one an allocation and a trip through the body stream,
        // for the exact case the comment above is about.
        .body(Body::from_stream(
            tokio_util::io::ReaderStream::with_capacity(file, 64 * 1024),
        ))
        .map_err(|e| Failure::Unhandled(e.into()))
}

/// [`stream_file`] for a path inside a sealed library: read a chunk at a time on a blocking
/// thread, since unsealing is work and not waiting, and handed to the wire as it comes.
async fn stream_sealed(path: &str, name: &str) -> Result<Response, Failure> {
    const CHUNK: usize = 256 * 1024;
    let at = std::path::PathBuf::from(path);
    let (reader, length) = tokio::task::spawn_blocking(move || {
        let meta = crate::store::vfs::metadata(&at)?;
        if !meta.is_file() {
            return Err(std::io::Error::from(std::io::ErrorKind::NotFound));
        }
        Ok((crate::store::vfs::open(&at)?, meta.len()))
    })
    .await
    .map_err(|e| Failure::Unhandled(anyhow::anyhow!("the task did not finish: {e}")))?
    .map_err(|e| {
        if e.kind() == std::io::ErrorKind::NotFound {
            Failure::Missing("this entry's file is not there any more")
        } else {
            Failure::Unhandled(e.into())
        }
    })?;

    let chunks = futures_util::stream::unfold(Some(reader), |held| async move {
        let mut reader = held?;
        let read = tokio::task::spawn_blocking(move || {
            let mut buffer = vec![0u8; CHUNK];
            let mut filled = 0;
            // A chunk is whole unless the file ends: a short read mid-file would send a short
            // piece, which is allowed, but a whole chunk is fewer trips through the stream.
            while filled < CHUNK {
                match std::io::Read::read(&mut reader, &mut buffer[filled..]) {
                    Ok(0) => break,
                    Ok(n) => filled += n,
                    Err(e) => return (reader, Err(e)),
                }
            }
            buffer.truncate(filled);
            (reader, Ok(buffer))
        })
        .await;
        match read {
            Ok((reader, Ok(bytes))) if bytes.is_empty() => {
                drop(reader);
                None
            }
            Ok((reader, Ok(bytes))) => Some((
                Ok::<_, std::io::Error>(axum::body::Bytes::from(bytes)),
                Some(reader),
            )),
            Ok((_, Err(e))) => Some((Err(e), None)),
            Err(e) => Some((Err(std::io::Error::other(e.to_string())), None)),
        }
    });

    Response::builder()
        .header(axum::http::header::CONTENT_TYPE, "application/octet-stream")
        .header(axum::http::header::CONTENT_DISPOSITION, attachment(name))
        .header(axum::http::header::CONTENT_LENGTH, length)
        .body(Body::from_stream(chunks))
        .map_err(|e| Failure::Unhandled(e.into()))
}

/// `Content-Disposition` for a file name, in both of the spellings that exist.
///
/// A header value is bytes, and `filename="…"` is read as Latin-1: "Tome 1 — Été.cbz" put
/// there whole is saved as "Tome 1 â€” Ã‰tÃ©.cbz", a `"` in a name closes the string early
/// and truncates what follows, and a control byte makes the value unbuildable — a download
/// turned into a 500 by the name of the file it was for. A library in French is mostly
/// accented file names.
///
/// So `filename*=UTF-8''…` from RFC 8187, which every browser prefers when both are there,
/// and the plain one left behind for whatever does not — carrying only what a quoted string
/// can hold, and an underscore everywhere else.
fn attachment(name: &str) -> String {
    let plain: String = name
        .chars()
        .map(|c| {
            if c.is_ascii_alphanumeric() || " .-_()[]".contains(c) {
                c
            } else {
                '_'
            }
        })
        .collect();
    let mut encoded = String::new();
    for byte in name.as_bytes() {
        match byte {
            b'A'..=b'Z'
            | b'a'..=b'z'
            | b'0'..=b'9'
            | b'!'
            | b'#'
            | b'$'
            | b'&'
            | b'+'
            | b'-'
            | b'.'
            | b'^'
            | b'_'
            | b'`'
            | b'|'
            | b'~' => encoded.push(char::from(*byte)),
            // Written into the buffer rather than through a `format!` per byte: an accented
            // name escapes a dozen of them, and this runs on every download.
            other => {
                use std::fmt::Write;
                let _ = write!(encoded, "%{other:02X}");
            }
        }
    }
    format!("attachment; filename=\"{plain}\"; filename*=UTF-8''{encoded}")
}

/// The tag the client says it already holds, without its quotes.
///
/// Read before the work rather than after it: the tag of an answer is known from the index
/// alone, so a client that already holds it is told so before the archive is opened.
///
/// A weak validator (`W/"tag"`) is the same tag: a proxy in front of the server that
/// recompresses a response turns the strong tag it was given into one, and the client then
/// sends it back with the prefix; kept, it matched nothing and every revalidation through
/// such a proxy downloaded the image again.
fn held_tag(headers: &axum::http::HeaderMap) -> Option<String> {
    headers
        .get(axum::http::header::IF_NONE_MATCH)
        .and_then(|v| v.to_str().ok())
        .map(|v| {
            v.trim()
                .trim_start_matches("W/")
                .trim_matches('"')
                .to_string()
        })
}

/// The tag carries the file's modification time, so a cached page can be trusted for as
/// long as the client cares to keep it.
fn image_response(served: Option<Served>) -> Response {
    let cache_control = (
        axum::http::header::CACHE_CONTROL.as_str(),
        "private, max-age=31536000".to_string(),
    );
    match served {
        None => (StatusCode::NOT_FOUND, Json(ErrorDto::new("unknown page"))).into_response(),
        // The freshness headers go on the 304 too: a client that revalidates and gets a
        // bare 304 has learnt nothing about how long it may now keep what it has.
        Some(Served::Unchanged(tag)) => (
            StatusCode::NOT_MODIFIED,
            [(axum::http::header::ETAG.as_str(), tag), cache_control],
        )
            .into_response(),
        Some(Served::Image(image)) => (
            [
                (axum::http::header::ETAG.as_str(), image.tag),
                cache_control,
                (axum::http::header::CONTENT_TYPE.as_str(), image.media_type),
            ],
            image.bytes,
        )
            .into_response(),
    }
}

// ------------------------------------------------------------------- search

/// Find something by name.
///
/// The shelf's own filters apply: a search runs *inside* what is showing, not beside it. A
/// lit chip is a statement about what you are looking at, and a search that ignored it would
/// hand back series the shelf behind it is hiding.
async fn search(
    Caller(who): Caller,
    Scoped(state): Scoped,
    query: ListQuery,
) -> Result<Response, Failure> {
    // A client opts into the page envelope by naming either page coordinate. With neither,
    // the historical bare array remains byte-for-byte the shape older clients understand.
    let paged = query.page.is_some() || query.size.is_some();
    let wanted = query.q.unwrap_or_default();
    let size = query.size.or(query.limit).unwrap_or(40);
    let page = query.page.unwrap_or(0);
    let kinds = query.kind;
    let filter = query.filter;
    let explicitly_sorted = query.sort.is_some() || query.direction.is_some();
    let sort = SeriesSort::of(query.sort.as_deref());
    let direction = SortDirection::of(query.direction.as_deref(), sort);
    let order = explicitly_sorted.then_some((sort, direction));

    // One question to the store whichever of the three shapes was asked for: the envelope, the
    // bare array of an ordered search, and the bare array older clients read.
    let answer = blocking(move || {
        let ceiling = who.ceiling();
        let repository = Repository::new(&state.db);
        if paged || order.is_some() {
            let found = repository.search_page_ordered(
                &wanted,
                size,
                if paged { page } else { 0 },
                &kinds,
                &filter,
                order,
                who.profile(),
                &ceiling,
            )?;
            Ok(if paged {
                Json(found).into_response()
            } else {
                Json(found.items).into_response()
            })
        } else {
            let found =
                repository.search(&wanted, size, &kinds, &filter, who.profile(), &ceiling)?;
            Ok(Json(found).into_response())
        }
    })
    .await?;
    Ok(answer)
}

// ----------------------------------------------------------------- progress

/// The clock the recording handlers and the door stamp with: the store's own, under the name
/// the handlers know it by. Written once because copies of the same expression drift the day
/// one of them is fixed.
pub(super) use crate::store::state::now_ms as now_in_millis;

/// Where the reader stands in one entry.
///
/// 404 for an entry that is not there, where it used to be the 204 of one never opened: under
/// a ceiling, « never opened » about a hidden volume would say that it exists.
async fn entry_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let found = blocking(move || {
        let ceiling = who.ceiling();
        Progress::new(&state.db).of_entry(&id, who.profile(), &ceiling)
    })
    .await?;
    match found {
        Some(Some(progress)) => Ok(Json(progress).into_response()),
        // Never opened. Not an error, and not an empty object either.
        Some(None) => Ok(StatusCode::NO_CONTENT.into_response()),
        None => Err(Failure::Missing("unknown entry")),
    }
}

/// Records a position.
///
/// Recording progress is part of reading, so a read-only key is allowed to do it —
/// otherwise the phone could not remember where you stopped.
async fn record_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    Json(patch): Json<ProgressPatch>,
) -> Result<Response, Failure> {
    let now = now_in_millis();
    let profile = who.profile().to_owned();
    let recorded = recording(state, move |state| {
        let ceiling = who.ceiling();
        Progress::new(&state.db).record(&profile, &id, &patch, now, &ceiling)
    })
    .await?;
    or_missing(recorded, "unknown entry")
}

async fn forget_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<StatusCode, Failure> {
    let profile = who.profile().to_owned();
    recording(state, move |state| {
        Progress::new(&state.db).forget(&profile, &id)
    })
    .await?;
    Ok(StatusCode::NO_CONTENT)
}

/// Where the reader stands in every entry of a series — a 404 for a series that is not
/// there for this caller, as on every other route of a series.
async fn series_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing::<Vec<ProgressDto>>(
        blocking(move || {
            let ceiling = who.ceiling();
            Progress::new(&state.db).of_series(&id, who.profile(), &ceiling)
        })
        .await?,
        "unknown series",
    )
}

/// Marks a whole series read, or unread — one statement rather than one call per volume.
async fn record_series_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    Json(patch): Json<SeriesProgressPatch>,
) -> Result<Response, Failure> {
    let now = now_in_millis();
    let profile = who.profile().to_owned();
    let recorded = recording(state, move |state| {
        let ceiling = who.ceiling();
        Progress::new(&state.db).record_series(&profile, &id, patch.finished, now, &ceiling)
    })
    .await?;
    or_missing(recorded, "unknown series")
}

async fn forget_series_progress(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<StatusCode, Failure> {
    let profile = who.profile().to_owned();
    recording(state, move |state| {
        Progress::new(&state.db).forget_series(&profile, &id)
    })
    .await?;
    Ok(StatusCode::NO_CONTENT)
}

/// The way a reader chose to read a series, which is not what its files say.
///
/// Behind `Reader` like progress, and for the same reason: it is the reader's own state, and a
/// phone with a read-only key could not remember that a manga is read the other way round.
/// Not a `PATCH /series/{id}`, which writes into the sidecars and would put a reader's choice
/// in a file somebody else describes the work in.
async fn choose_reading_direction(
    Caller(who): Caller,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    Json(body): Json<ReadingChoice>,
) -> Result<Response, Failure> {
    let series = recording(state, move |state| {
        let said = body.reading_direction.ok_or_else(|| {
            crate::api::invalid(
                "readingDirection is required — null goes back to what the files declare",
            )
        })?;
        let chosen = match said.as_deref() {
            None => None,
            Some(spelled) => Some(
                crate::metadata::sidecars::reading_direction(spelled).ok_or_else(|| {
                    crate::api::invalid(format!(
                        "\"{spelled}\" is not a reading direction — {}",
                        crate::metadata::sidecars::READING_DIRECTIONS.join(", ")
                    ))
                })?,
            ),
        };
        let repository = Repository::new(&state.db);
        // A series above this profile's age is not there for it, to be told or to be chosen:
        // the same 404 as for one that does not exist.
        let ceiling = who.ceiling();
        let Some(series) = repository.one_series(&id, who.profile(), &ceiling)? else {
            return Ok(None);
        };
        // A webtoon is a strip cut into pieces and read from top to bottom: there is no way
        // round to choose, and the desktop does not offer one. Going back to the default
        // (`null`) stays allowed, so that a choice made before the medium was known can be taken back.
        if chosen.is_some() && series.medium.as_deref() == Some("webtoon") {
            return Err(crate::api::invalid(
                "a webtoon has no reading direction: it is read from top to bottom",
            ));
        }
        if !repository.choose_reading_direction(who.profile(), &id, chosen)? {
            return Ok(None);
        }
        repository.one_series(&id, who.profile(), &ceiling)
    })
    .await?;
    or_missing(series, "unknown series")
}

/// Runs what changes a reader's own state off the runtime, then writes it down: five handlers
/// ended with the same clone of the state and the same call, and one forgetting it would have
/// lost a place only in a personal library, where nothing else would have said so.
async fn recording<T, F>(state: AppState, work: F) -> Result<T, Failure>
where
    F: FnOnce(&AppState) -> anyhow::Result<T> + Send + 'static,
    T: Send + 'static,
{
    let after = state.clone();
    let done = blocking(move || work(&state)).await?;
    keep_place(after).await?;
    Ok(done)
}

/// Where a reader stands, written down when the library is a personal one: its index is in
/// memory and is rebuilt from its files at every opening, so what only the index holds would
/// be gone at the next. Nothing to do for the common library, whose index is a file.
async fn keep_place(state: AppState) -> Result<(), Failure> {
    let Some(personal) = state.personal.clone() else {
        return Ok(());
    };
    blocking(move || personal.save_state()).await?;
    Ok(())
}

/// `null` is a value here and not an absence: it says "go back to what the files declare".
/// The two are told apart, outer `None` for a field left out and `Some(None)` for `null`: a
/// plain `Option` read both as `None`, and a body of `{}` answered 200 and erased the choice
/// the reader had made, where the contract says the field is required.
#[derive(serde::Deserialize)]
#[serde(rename_all = "camelCase")]
struct ReadingChoice {
    #[serde(default, deserialize_with = "present")]
    reading_direction: Option<Option<String>>,
}

/// Called only when the field is in the body, so whatever it holds — `null` included — is
/// `Some`; `default` leaves an absent field `None`.
fn present<'de, D, T>(deserializer: D) -> Result<Option<T>, D::Error>
where
    D: serde::Deserializer<'de>,
    T: serde::Deserialize<'de>,
{
    T::deserialize(deserializer).map(Some)
}

// -------------------------------------------------------------------- erasing

/// Takes a whole edition off the disk.
///
/// Behind `Eraser` and not `Importer`: filling a shelf and emptying it are not the same
/// power, and a key written before this right existed cannot do it.
async fn erase_series(
    _: Eraser,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let roots = Arc::clone(&state.roots);
    or_missing(
        blocking(move || Erase::new(&state.db, &roots).series(&id)).await?,
        "unknown series",
    )
}

async fn erase_entry(
    _: Eraser,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let roots = Arc::clone(&state.roots);
    or_missing(
        blocking(move || Erase::new(&state.db, &roots).entry(&id)).await?,
        "unknown entry",
    )
}

/// What to open next: what you are in the middle of, then what follows it.
async fn up_next(
    Caller(who): Caller,
    Scoped(state): Scoped,
    query: ListQuery,
) -> Result<Json<Vec<UpNextDto>>, Failure> {
    // Bounded like every other list: SQLite reads `LIMIT -1` as no limit, and this comes off
    // the query string.
    let limit = query.limit.unwrap_or(20).clamp(0, MAX_PAGE);
    Ok(Json(
        blocking(move || {
            let ceiling = who.ceiling();
            Progress::new(&state.db).up_next(limit, who.profile(), &ceiling)
        })
        .await?,
    ))
}

// ------------------------------------------------- records, no file transfer

/// Edits what a series says about itself.
///
/// The edit goes into a sidecar on the disk, never into the index; the rescan that follows
/// reads it back. See [`super::records`] for why.
async fn patch_series(
    Editor(who): Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    Json(patch): Json<SeriesPatch>,
) -> Result<Response, Failure> {
    let series = blocking(move || {
        // Planned before the sidecar is written: a refusal — a name taken, a disk that will
        // not take a rename — leaves the title where it was, and the sidecar with it.
        // Planned under the scanners' lock, with the rename that carries it out: a scan that ran
        // between the plan and the rename moved files the plan had not seen.
        let patched = state.scanner.exclusive(|held| -> anyhow::Result<bool> {
            let renames = super::renames::for_series(&state.db, &id, &patch)?;
            if !Records::new(&state.db).patch_series(&id, &patch)? {
                return Ok(false);
            }
            super::renames::apply_held(&state.scanner, held, &state.db, renames.as_ref())?;
            Ok(true)
        })?;
        if !patched {
            return Ok(None);
        }
        // After the sidecar is written, so a refused patch leaves the image where it was.
        if matches!(patch.cover_volume, Some(Some(_))) {
            CoverChoice::new(&state.db).yield_to_volume(&id)?;
        }
        rescan_around_series(&state, &id)?;
        // Read back as whoever edited: their own read status, under their own ceiling. A
        // restricted profile has no right to edit and never gets this far, but an answer
        // read as the principal is the principal's answer whoever it is handed to.
        Repository::new(&state.db).one_series(&id, who.profile(), &who.ceiling())
    })
    .await?;
    or_missing(series, "unknown series")
}

/// Replaces a series' arcs outright: an arc list is a whole, and patching one entry of it
/// would need a name for each, which the sidecar deliberately does not have.
async fn patch_arcs(
    Editor(who): Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    Json(arcs): Json<Vec<ArcJson>>,
) -> Result<Response, Failure> {
    let arcs = blocking(move || {
        if !Records::new(&state.db).set_arcs(&id, arcs)? {
            return Ok(None);
        }
        rescan_around_series(&state, &id)?;
        Repository::new(&state.db).arcs(&id, &who.ceiling())
    })
    .await?;
    or_missing(arcs, "unknown series")
}

async fn patch_entry(
    Editor(who): Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    Json(patch): Json<EntryPatch>,
) -> Result<Response, Failure> {
    let entry = blocking(move || {
        let patched = state.scanner.exclusive(|held| -> anyhow::Result<bool> {
            let renames = super::renames::for_entry(&state.db, &id, &patch)?;
            if !Records::new(&state.db)
                .in_library(state.bulk.library())
                .patch_entry(&id, &patch)?
            {
                return Ok(false);
            }
            super::renames::apply_held(&state.scanner, held, &state.db, renames.as_ref())?;
            Ok(true)
        })?;
        if !patched {
            return Ok(None);
        }
        rescan_around_entry(&state, &id)?;
        Repository::new(&state.db).entry(&id, &who.ceiling())
    })
    .await?;
    or_missing(entry, "unknown entry")
}

/// The ceiling on an announcement. axum's own is 2 MB, and a whole library announced at once
/// — thousands of paths, every declaration's text — refused with a 413 before anything read
/// it. [`MAX_ANNOUNCEMENT_BYTES`](super::bulk_import::MAX_ANNOUNCEMENT_BYTES) says the real one.
fn announcement_body_limit() -> axum::extract::DefaultBodyLimit {
    axum::extract::DefaultBodyLimit::max(super::bulk_import::MAX_ANNOUNCEMENT_BYTES)
}

/// The ceiling on an image sent as a cover. axum's own is 2 MB, which refuses a photograph
/// of a cover before anything looks at it; [`cover_choice`](super::cover_choice) says the
/// real one, and the check there is the one that decides.
fn cover_body_limit() -> axum::extract::DefaultBodyLimit {
    axum::extract::DefaultBodyLimit::max(super::cover_choice::MAX_BYTES)
}

/// Gives a series the cover of an image sent by the client, which the server decodes and
/// writes into the series' folder. See [`super::cover_choice`].
async fn put_series_cover(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    body: axum::body::Bytes,
) -> Result<Response, Failure> {
    let done = blocking(move || {
        if !CoverChoice::new(&state.db).set_series(&id, &body)? {
            return Ok(false);
        }
        rescan_around_series(&state, &id)?;
        Ok(true)
    })
    .await?;
    cover_answer(done, "unknown series")
}

/// Takes back the image the server wrote for a series; a cover somebody put there stays.
async fn delete_series_cover(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let done = blocking(move || {
        if !CoverChoice::new(&state.db).clear_series(&id)? {
            return Ok(false);
        }
        rescan_around_series(&state, &id)?;
        Ok(true)
    })
    .await?;
    cover_answer(done, "unknown series")
}

async fn put_entry_cover(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    body: axum::body::Bytes,
) -> Result<Response, Failure> {
    let done = blocking(move || {
        if !CoverChoice::new(&state.db)
            .in_library(state.bulk.library())
            .set_entry(&id, &body)?
        {
            return Ok(false);
        }
        rescan_around_entry(&state, &id)?;
        Ok(true)
    })
    .await?;
    cover_answer(done, "unknown entry")
}

async fn delete_entry_cover(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    let done = blocking(move || {
        if !CoverChoice::new(&state.db)
            .in_library(state.bulk.library())
            .clear_entry(&id)?
        {
            return Ok(false);
        }
        rescan_around_entry(&state, &id)?;
        Ok(true)
    })
    .await?;
    cover_answer(done, "unknown entry")
}

fn cover_answer(done: bool, missing: &'static str) -> Result<Response, Failure> {
    if done {
        Ok(StatusCode::NO_CONTENT.into_response())
    } else {
        or_missing(None::<()>, missing)
    }
}

/// Moves a work's folder into a universe, or out to the library root it lives under.
///
/// A `rename` and a rescan. It is only that because an identity no longer comes from a path
/// — see [`super::relocate`] — and the rescan is aimed at the work rather than swept over the
/// library, which would cost as much as the library is big.
async fn move_work(
    _: Editor,
    State(state): State<AppState>,
    Path(id): Path<String>,
    Json(request): Json<MoveRequest>,
) -> Result<Response, Failure> {
    let state_after = state.clone();
    let moved = blocking(move || {
        // The whole of it under the scanners' lock: the names, the folder, and the index
        // told where it went. A scan between the folder moving and the index following saw
        // a work that had vanished and another that had appeared.
        state.scanner.exclusive(|held| {
            let relocate = Relocate::new(&state.db, &state.roots);
            let Some(to) = relocate.into_universe(&id, request.universe_id.as_deref())? else {
                return Ok(None);
            };
            // Before anything moves: a folder in the way, or a name in the way, refuses the
            // move with nothing changed, which is what the answer says.
            relocate.check(&id, &to)?;
            let was_in: Option<String> = state
                .db
                .read(|cx| {
                    cx.query_one(
                        "SELECT universe_id FROM work WHERE id = ?1",
                        [id.as_str()],
                        |r| r.get::<_, Option<String>>(0),
                    )
                })?
                .flatten();
            let plan = super::renames::before_move(&state.db, &id, request.universe_id.as_deref())?;
            super::renames::apply_held(&state.scanner, held, &state.db, plan.as_ref())?;
            let moved = match relocate.work(&id, &to) {
                Ok(Some(moved)) => moved,
                other => {
                    // The names took the universe and the folder did not follow: they are
                    // given back what they had, so that nothing says a universe the series
                    // is not in.
                    if plan.is_some() {
                        let back = super::renames::before_move(&state.db, &id, was_in.as_deref())
                            .and_then(|undo| {
                                super::renames::apply_held(
                                    &state.scanner,
                                    held,
                                    &state.db,
                                    undo.as_ref(),
                                )
                            });
                        if let Err(why) = back {
                            tracing::warn!(?why, work = %id, "names could not be given back");
                        }
                    }
                    return other.map(|_| None);
                }
            };
            // Only what moved is read again. A work asked to go where it already is has
            // changed nothing on the disk, and rescanning it would be a second answer to a
            // first one.
            let mut sweep = false;
            if moved.moved {
                // The index is told where the folder went before anything reads it: the
                // volumes are found by their files.
                //
                // Neither step may turn the answer into an error: the folder has moved and
                // the names have been written, and a 500 told the client the move failed,
                // so it offered the same move again from a place the work had left. What
                // could not be read now is read by a sweep behind the request.
                let indexed = crate::store::renaming::follow_moved_folder(
                    &state.db,
                    &moved.from,
                    std::path::Path::new(&moved.path),
                )
                .and_then(|()| {
                    state
                        .scanner
                        .rescan_work_held(held, std::path::Path::new(&moved.path))
                        .map(|_| ())
                });
                if let Err(why) = indexed {
                    tracing::warn!(?why, work = %id, "the index could not follow a moved work");
                    sweep = true;
                }
            }
            Ok(Some((moved, sweep)))
        })
    })
    .await?;
    let moved = moved.map(|(moved, sweep)| {
        if sweep {
            background_scan(&state_after, "Scan after a move");
        }
        moved
    });
    or_missing(moved, "unknown work")
}

// ------------------------------------------------ the short path, same machine

/// What is sitting in the shared folder, waiting to be taken in.
async fn list_drop(_: Importer, State(state): State<AppState>) -> Json<DropListing> {
    Json(state.drop.list())
}

/// Takes a file from the shared folder rather than through the loopback. Same proposal,
/// same confirmation afterwards — only the bytes travelled differently.
async fn take_from_drop(
    _: Importer,
    State(state): State<AppState>,
    Json(request): Json<DropRequest>,
) -> Result<Json<Proposal>, Failure> {
    Ok(Json(blocking(move || state.drop.receive(&request)).await?))
}

// -------------------------------------------- one file at a time: where does it go?

/// What the client could read cheaply, so the server can propose before the bytes move.
#[derive(serde::Deserialize)]
#[serde(rename_all = "camelCase")]
struct PreflightRequest {
    name: String,
    size: u64,
    /// The `entry.json` found inside the archive, as it stands. Absent when the client
    /// could not open the file — the proposal is then weaker, and the screen says so.
    #[serde(default)]
    sidecar: Option<String>,
}

/// Holds a place for a file and says where it would go, before a byte has moved.
async fn preflight(
    _: Importer,
    State(state): State<AppState>,
    Json(request): Json<PreflightRequest>,
) -> Result<Json<super::intake::Reserved>, Failure> {
    let bytes = request.sidecar.map(String::into_bytes);
    // Refused here rather than at the last byte. The ceiling is the same one `stream_to`
    // enforces while receiving; without this the client announced a file, held a place for
    // it, sent it, and was refused at the end — a whole transfer spent to learn something
    // the first request already said.
    if request.size > state.max_upload_bytes {
        return Err(Failure::Unhandled(super::invalid(format!(
            "{} is larger than this server accepts in one upload",
            request.name
        ))));
    }
    Ok(Json(
        blocking(move || {
            state
                .intake
                .reserve(&request.name, request.size, bytes.as_deref())
        })
        .await?,
    ))
}

/// How much of a reserved file the server holds. Enough for a broken transfer to resume.
async fn staged_entry(
    _: Importer,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<Json<super::intake::Staged>, Failure> {
    blocking(move || state.intake.staged(&id))
        .await?
        .map(Json)
        .ok_or_else(|| Failure::Unhandled(crate::api::absent("unknown intake".to_string())))
}

/// The bytes of a reserved file, from an offset.
async fn receive_staged_file(
    _: Importer,
    State(state): State<AppState>,
    Path(id): Path<String>,
    headers: axum::http::HeaderMap,
    body: Body,
) -> Result<Response, Failure> {
    let from = resume_from(&headers);

    let target = {
        let state = state.clone();
        let id = id.clone();
        match blocking(move || Ok(state.intake.writing_at(&id, from))).await? {
            Ok((path, _)) => path,
            Err(ReceiveError::BadOffset(offset)) => return Ok(impossible_offset(&offset)),
            Err(ReceiveError::Unknown(what)) => {
                return Err(Failure::Unhandled(crate::api::absent(what)))
            }
            Err(ReceiveError::Other(e)) => return Err(Failure::Unhandled(e)),
        }
    };

    let name = target
        .file_name()
        .unwrap_or_default()
        .to_string_lossy()
        .to_string();
    let received = stream_to(body, target, from, state.max_upload_bytes).await?;
    // A file received into a sealed library is sealed once it is whole.
    {
        let state = state.clone();
        blocking(move || state.intake.seal_if_whole(&id)).await?;
    }
    Ok(Json(serde_json::json!({ "path": name, "received": received })).into_response())
}

/// Drop it, the server proposes a destination. Nothing has moved yet.
async fn receive_entry(
    _: Importer,
    State(state): State<AppState>,
    headers: axum::http::HeaderMap,
    body: Body,
) -> Result<Json<Proposal>, Failure> {
    let Some(name) = headers
        .get("X-Leaf-Name")
        // The bytes, decoded as UTF-8, not `to_str`: that admits visible ASCII only, and
        // reported "Tome 1 — Été.cbz" as no header at all rather than as a name it could
        // not read. A library in French is mostly accented file names.
        .and_then(|v| std::str::from_utf8(v.as_bytes()).ok())
        .map(str::to_string)
    else {
        return Err(Failure::Unhandled(crate::api::invalid(
            "header \"X-Leaf-Name\" expected",
        )));
    };

    let staging = {
        let state = state.clone();
        blocking(move || state.intake.staging_for(&name)).await?
    };
    // Half a file left in the inbox says nothing and cannot be resumed — this path has no
    // offset, unlike the bulk one. The staging clears itself if anything below fails, an
    // interrupted connection included.
    stream_to(
        body,
        staging.path().to_path_buf(),
        0,
        state.max_upload_bytes,
    )
    .await?;

    Ok(Json(
        blocking(move || {
            // Whole: nothing more comes down this road. Into a sealed library it is sealed now.
            if let Some(sealed) = crate::store::vfs::finish_partial(staging.path()) {
                sealed?;
            }
            let proposal = state.intake.propose_for(staging.path())?;
            staging.keep();
            Ok(proposal)
        })
        .await?,
    ))
}

/// You confirm the destination, and only then is the file filed.
async fn file_entry(
    _: Importer,
    State(state): State<AppState>,
    Path(id): Path<String>,
    Json(request): Json<FileRequest>,
) -> Result<Response, Failure> {
    let filed = blocking(move || {
        let mut filed = state.intake.file(&id, &request)?;
        // The volume is in the library and its folder in the inbox is gone: nothing below
        // may answer an error for it. A 500 here made the client file the same intake again
        // and be told it was unknown, for a file it had already sent.
        // Only the series that received it can have changed.
        if let Err(why) = rescan_around_series(&state, &request.series_id) {
            tracing::warn!(?why, "the series could not be read again after a file");
        }
        // A new volume is given its identity by the scan, once, and the answer names that
        // one: the id the file would have had before the scan drew it is held by nothing.
        let held = state.db.read(|cx| {
            cx.query_one(
                "SELECT id FROM entry WHERE file = ?1",
                [filed.path.as_str()],
                |r| r.get::<_, String>(0),
            )
        });
        match held {
            Ok(Some(held)) => filed.entry_id = held,
            Ok(None) => {}
            Err(why) => tracing::warn!(?why, "the entry of a filed volume was not looked up"),
        }
        Ok(filed)
    })
    .await?;
    Ok(Json(filed).into_response())
}

async fn abandon_entry(
    _: Importer,
    State(state): State<AppState>,
    Path(id): Path<String>,
) -> Result<StatusCode, Failure> {
    blocking(move || state.intake.abandon(&id)).await?;
    Ok(StatusCode::NO_CONTENT)
}

// --------------------------------------------------------------- bulk import

async fn open_import(
    Importer(who): Importer,
    Scoped(state): Scoped,
    Json(request): Json<ImportRequest>,
) -> Result<Response, Failure> {
    // A target is read as this caller sees the library: one it may not see is unknown.
    let profile = who.profile().to_string();
    let ceiling = who.ceiling();
    let opened = blocking(move || state.bulk.open(&request, &profile, &ceiling)).await?;
    Ok(Json(opened).into_response())
}

/// Every file staged and waiting for a decision.
///
/// Nothing sweeps the inbox, and the inbox sits on the library's own filesystem — so a
/// proposal made and never answered holds the library's own space for good. Without this
/// there was no way to reach one: every other route takes an id, and a desktop that crashed
/// took the only copy of it with it.
async fn list_intake(
    _: Importer,
    State(state): State<AppState>,
) -> Result<Json<Vec<super::intake::Waiting>>, Failure> {
    Ok(Json(blocking(move || state.intake.waiting()).await?))
}

/// Every bulk session opened and not yet finished.
async fn list_imports(
    _: Importer,
    Scoped(state): Scoped,
) -> Result<Json<Vec<super::bulk_import::Open>>, Failure> {
    Ok(Json(blocking(move || state.bulk.waiting()).await?))
}

/// How much of each file the server holds, so a broken transfer knows where to resume.
async fn import_state(
    _: Importer,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<Response, Failure> {
    or_missing(
        blocking(move || state.bulk.state(&id)).await?,
        "unknown import",
    )
}

/// One file of an import, at an offset.
///
/// The body goes to the disk as it arrives. Buffering it first would mean holding a whole
/// volume in memory — a hundred and thirty megabytes for one, and an import sends them back
/// to back.
async fn receive_import_file(
    _: Importer,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    query: ListQuery,
    headers: axum::http::HeaderMap,
    body: Body,
) -> Result<Response, Failure> {
    let Some(path) = query.path else {
        return Err(Failure::Unhandled(crate::api::invalid(
            "query parameter \"path\" expected",
        )));
    };
    let from = resume_from(&headers);

    // Before anything is opened for writing, and held until the body has been written and
    // sealed: a second request for the same file is told to wait.
    let _writing = state
        .bulk
        .claim_writing(&id, &path)
        .map_err(Failure::Unhandled)?;
    let ceiling = {
        let (state, id, path) = (state.clone(), id.clone(), path.clone());
        let most = state.max_upload_bytes;
        blocking(move || Ok(state.bulk.ceiling_for(&id, &path, most))).await?
    };
    let target = {
        let (state, path) = (state.clone(), path.clone());
        let id = id.clone();
        match blocking(move || Ok(state.bulk.writing_at(&id, &path, from, ceiling))).await? {
            Ok(target) => target,
            // 409 carrying what the server holds: the client knows exactly where to resume.
            Err(ReceiveError::BadOffset(offset)) => return Ok(impossible_offset(&offset)),
            Err(ReceiveError::Unknown(id)) => {
                return Err(Failure::Unhandled(crate::api::absent(format!(
                    "unknown import: {id}"
                ))))
            }
            Err(ReceiveError::Other(e)) => return Err(Failure::Unhandled(e)),
        }
    };

    let received = stream_to(body, target, from, ceiling).await?;
    // A file arriving into a sealed library is sealed once it is whole.
    {
        let (state, id, path) = (state.clone(), id.clone(), path.clone());
        blocking(move || state.bulk.seal_if_whole(&id, &path, received)).await?;
    }
    // A number, like every other count in this API. Built from a map of strings it would
    // come back as text, which is an accident of the type rather than a decision.
    Ok(Json(serde_json::json!({ "path": path, "received": received })).into_response())
}

/// Moves the inbox into the library, then rescans.
///
/// Nothing is deleted: orphans are handed back to the client, which shows them to you
/// before you decide.
async fn commit_import(
    Importer(who): Importer,
    Scoped(state): Scoped,
    Path(id): Path<String>,
    request: Option<Json<CommitRequest>>,
) -> Result<Response, Failure> {
    let asked = request.map(|Json(it)| it).unwrap_or_default();
    let wanted = asked.move_these;
    let replacing = asked.replace_these;
    let declaring = asked.declare_these;
    let resetting = asked.reset_these;
    let profile = who.profile().to_string();
    let result = blocking(move || {
        // **Before the install, not after.** The commit writes the folder's declarations
        // into the library, so the place a work is being filed under exists by the time it
        // finishes — and a move onto a folder that is already there is refused, rightly.
        // Moving first is also what the announcement promised: install this *here*.
        //
        // Only what the request named. Moving what nobody asked to move rearranges a
        // library that was fine, and it is the one thing this route must never decide by
        // itself.
        let filed = file_the_works_asked_for(&state, &id, &wanted)?;

        let mut result =
            super::renames::commit_import(&state.scanner, &state.db, &state.bulk, &id, |first| {
                state
                    .bulk
                    .commit_with(&id, &replacing, &declaring, &resetting, &profile, first)
            })?;
        result.moved = filed;

        read_back_after_import(&state, &result);
        // The volumes are installed whatever this says: naming them afterwards is a courtesy,
        // and an error of it must not turn a commit that happened into one that failed.
        if let Err(why) =
            super::renames::after_replacement(&state.scanner, &state.db, &result.replaced)
        {
            tracing::warn!(?why, "replaced volumes keep the names they had");
        }
        Ok(result)
    })
    .await?;
    Ok(Json(result).into_response())
}

/// Files under the folder being installed the works the request ticked, and says which it moved.
///
/// **Before the install, not after.** The commit writes the folder's declarations into the
/// library, so the place a work is being filed under exists by the time it finishes — and a move
/// onto a folder that is already there is refused, rightly. Moving first is also what the
/// announcement promised: install this *here*.
///
/// Only what the request named. Moving what nobody asked to move rearranges a library that was
/// fine, and it is the one thing this route must never decide by itself.
fn file_the_works_asked_for(
    state: &AppState,
    id: &str,
    wanted: &[String],
) -> anyhow::Result<Vec<String>> {
    if wanted.is_empty() {
        return Ok(Vec::new());
    }
    // Asked before the first folder moves: a commit that is going to be refused for a name left
    // every series it had been told to file moved already, for an import that installed nothing.
    state.bulk.refuse_if_blocked(id)?;
    // As `move_work` does it, and for the same reason: the folder and the index told where it
    // went are one step under the scanners' lock. A sweep between the two saw a work that had
    // vanished and another that had appeared, and the places of the first were lost with it.
    // The names of the volumes are not worked out here: the announcement names a folder, not a
    // universe, so there is nothing to enter into them.
    let (moved, sweep, failed) = state.scanner.exclusive(|held| {
        let relocate = Relocate::new(&state.db, &state.roots);
        let mut moved = Vec::new();
        let mut sweep = false;
        for work_id in wanted {
            let to = match state.bulk.place_for(id, work_id) {
                Ok(Some(to)) => to,
                Ok(None) => continue,
                Err(why) => return (moved, sweep, Some(why)),
            };
            match relocate.work(work_id, &to) {
                Ok(Some(done)) if done.moved => {
                    sweep |= !index_follows(state, held, work_id, &done);
                    moved.push(work_id.clone());
                }
                Ok(_) => {}
                Err(why) => return (moved, sweep, Some(why)),
            }
        }
        (moved, sweep, None)
    });
    if sweep || (failed.is_some() && !moved.is_empty()) {
        background_scan(state, "Scan after a move");
    }
    match failed {
        Some(why) => Err(why),
        None => Ok(moved),
    }
}

/// Tells the index where a moved work went, under the lock the move was made under. `false` when it
/// could not follow, which is for a sweep to put right.
fn index_follows(
    state: &AppState,
    held: &crate::scan::scanner::Held,
    work_id: &str,
    done: &crate::api::relocate::Moved,
) -> bool {
    let indexed = crate::store::renaming::follow_moved_folder(
        &state.db,
        &done.from,
        std::path::Path::new(&done.path),
    )
    .and_then(|()| {
        state
            .scanner
            .rescan_work_held(held, std::path::Path::new(&done.path))
            .map(|_| ())
    });
    if let Err(why) = &indexed {
        tracing::warn!(?why, work = %work_id, "the index could not follow a moved work");
    }
    indexed.is_ok()
}

/// Reads again what a commit has just put in the library.
///
/// Aimed at what has just arrived rather than at the whole library. A full scan here costs as
/// much as the library is big — fifteen seconds at two hundred series — and the request held the
/// connection open for all of it, to index one folder.
fn read_back_after_import(state: &AppState, result: &super::bulk_import::ImportResult) {
    let target = state.bulk.target_of(&result.root);
    let Some(aimed) = aimed_after_import(&target, result) else {
        // A whole shelf at once is too broad to aim: it goes behind, like any scan.
        background_scan(state, "Scan after import");
        return;
    };
    // The volumes are installed and the session is gone whatever this says: an error here answered
    // 500 for a commit that had happened, and the client, told it failed, asked for a session that
    // no longer existed. The sweep behind the request reads the same folder.
    match state.scanner.rescan_work(&aimed) {
        Ok(_) => state.pages.warm_covers(),
        Err(why) => {
            tracing::warn!(?why, "the work could not be read again after an import");
            background_scan(state, "Scan after import");
        }
    }
}

/// What a commit may be told to do besides installing. Optional: a commit with no body is
/// the ordinary one, and was the only one there was.
#[derive(Debug, Default, serde::Deserialize)]
#[serde(default, rename_all = "camelCase")]
pub struct CommitRequest {
    /// The works to file under the folder being installed, by identity — the ones the
    /// announcement listed under `moves` and a reader ticked.
    #[serde(rename = "move")]
    pub move_these: Vec<String>,
    /// The paths this commit may install on top of a file the library already holds — the
    /// ones the announcement listed under `replaces` and a reader ticked. Its twin above,
    /// and for the same reason: overwriting a volume somebody already has is a decision,
    /// and a commit must never take it on its own.
    #[serde(rename = "replace")]
    pub replace_these: Vec<String>,
    /// The sidecars this commit may write over one the library already holds — the ones the
    /// announcement listed under `declarations` and a reader ticked. A declaration with no
    /// counterpart is installed whatever this says: `creates` announced it.
    #[serde(rename = "declare")]
    pub declare_these: Vec<String>,
    /// The paths, among those replaced, whose volume this profile starts again from the
    /// first page. Only this profile's: another reader's place is not theirs to move.
    #[serde(rename = "reset")]
    pub reset_these: Vec<String>,
}

async fn abandon_import(
    _: Importer,
    Scoped(state): Scoped,
    Path(id): Path<String>,
) -> Result<StatusCode, Failure> {
    blocking(move || state.bulk.abandon(&id)).await?;
    Ok(StatusCode::NO_CONTENT)
}

/// The calling profile's shelf and places as one JSON file to keep.
///
/// Any seated profile, for itself only, and under its own ceiling: a child's export holds
/// what the child sees. A GET that answers as an attachment, so a browser saves it.
async fn export_reading(
    Caller(who): Caller,
    State(state): State<AppState>,
) -> Result<Response, Failure> {
    let export = blocking(move || {
        Repository::new(&state.db).reading_export(who.profile(), &who.ceiling(), now_in_millis())
    })
    .await?;
    let mut response = Json(export).into_response();
    response.headers_mut().insert(
        axum::http::header::CONTENT_DISPOSITION,
        axum::http::HeaderValue::from_static("attachment; filename=\"leaf-lecture.json\""),
    );
    Ok(response)
}

/// Empties the disk cache of resized pages and covers. Reserved like the scan: it costs
/// every reader the resizes again, and touches no file of the library nor the index.
async fn purge_cache(_: Principal, State(state): State<AppState>) -> Result<Response, Failure> {
    let done = blocking(move || Ok(state.pages.purge_cache())).await?;
    Ok(Json(serde_json::json!({ "files": done.files, "bytes": done.bytes })).into_response())
}

/// Deletion on an explicit, by-name order, never inferred from a manifest.
async fn cleanup(
    _: Principal,
    State(state): State<AppState>,
    Json(request): Json<CleanupRequest>,
) -> Result<Response, Failure> {
    let removed = blocking(move || {
        let removed = state.bulk.cleanup(&request)?;
        // Behind, through the runner. It used to be a full scan inside the request: fifteen
        // seconds with the connection held open, invisible to /scan, and able to meet a
        // scan already under way.
        background_scan(&state, "Scan after a cleanup");
        Ok(removed)
    })
    .await?;
    Ok(Json(serde_json::json!({ "removed": removed })).into_response())
}

// ------------------------------------------------------- rescanning, and bytes

/// Rescans only the work something belongs to.
///
/// Reading the whole library after one edited field is five seconds on six series and a
/// minute on sixty. When the thing cannot be placed — the only case where something outside
/// it might have moved — the sweep goes **behind**, through the runner, rather than being
/// run inside the request. That last part is the fix for wart 6.
fn rescan_around(state: &AppState, work_folder: Option<String>) {
    match work_folder {
        Some(folder) => {
            if let Err(e) = state.scanner.rescan_work(std::path::Path::new(&folder)) {
                tracing::warn!(folder, error = %e, "could not rescan the work");
            }
        }
        None => background_scan(state, "Scan after an edit"),
    }
}

/// [`rescan_around`] the work a series belongs to.
fn rescan_around_series(state: &AppState, id: &str) -> anyhow::Result<()> {
    rescan_around(state, Repository::new(&state.db).work_folder_of_series(id)?);
    Ok(())
}

/// [`rescan_around`] the work an entry belongs to.
fn rescan_around_entry(state: &AppState, id: &str) -> anyhow::Result<()> {
    rescan_around(state, Repository::new(&state.db).work_folder_of_entry(id)?);
    Ok(())
}

/// A full sweep, behind the request, with the covers of whatever it found prepared after —
/// so the library is browsable first and the tiles catch up.
fn background_scan(state: &AppState, label: &'static str) {
    let scanner = Arc::clone(&state.scanner);
    let roots = Arc::clone(&state.roots);
    let pages = Arc::clone(&state.pages);
    // Asked again rather than dropped: a scan that has already read the library folder does
    // not see what arrives after, and a universe committed during one stayed unindexed
    // until the next scan happened to run.
    state.runner.start_or_again(label, move || {
        let report = scanner.scan(&roots)?;
        pages.warm_covers();
        Ok(report)
    });
}

/// The folder a commit's rescan reads, or `None` when it has to sweep behind.
///
/// Never aimed once something moved: a work filed under the folder that just arrived is a
/// second place that changed, and one aimed rescan cannot read both.
pub fn aimed_after_import(
    target: &std::path::Path,
    result: &super::bulk_import::ImportResult,
) -> Option<std::path::PathBuf> {
    if !result.moved.is_empty() {
        return None;
    }
    // A series of a universe lands under the universe's folder, which cannot be aimed at;
    // its work can, and is all that changed.
    if let Some(work) = result.work_folder.as_deref().filter(|w| can_be_aimed_at(w)) {
        return Some(work.to_path_buf());
    }
    can_be_aimed_at(target).then(|| target.to_path_buf())
}

/// Whether a rescan can be aimed at this folder rather than at the library.
///
/// Only at a **work**, because `rescan_work` is what it would be aimed with, and that reads
/// the folder it is given as a work: its sub-folders become editions and its archives become
/// entries. Aimed at a universe, it filed the universe as a work and each of its works as an
/// edition — the whole hierarchy off by one, `universeId` gone, and `?universe=` answering
/// nothing until the next full scan happened to repair it. And importing into a universe
/// folder is an ordinary thing to do: `root: "Terres d'Arran"` is how a new work joins one.
///
/// So the classification the scanner itself uses decides, rather than a hand-rolled guess at
/// the same question. It errs towards the sweep — a folder of folders with no `work.json` is
/// taken for a universe here exactly as it is there, and the two agree by construction. The
/// cost of not aiming is seconds; the cost of aiming wrongly was the model.
pub fn can_be_aimed_at(target: &std::path::Path) -> bool {
    layout::kind(target).0 == layout::Kind::Work
}

/// How long a body may go without a byte before the request is given up. A connection that died
/// without a word — a phone out of range, a tunnel that dropped — left its request waiting for ever
/// on a body that would never come, with the file reserved: the same file could not be sent again
/// until the process was restarted.
const BODY_IDLE: std::time::Duration = std::time::Duration::from_secs(60);

/// The body stopped arriving; the reservation of the file ends with the request.
#[derive(Debug, thiserror::Error)]
#[error("no data arrived for {} seconds: send the rest again from what the server holds", BODY_IDLE.as_secs())]
struct Stalled;

/// The next bytes of a body, or [`Stalled`] when none come in [`BODY_IDLE`]. `None` at its end.
async fn next_chunk(body: &mut Body) -> Result<Option<axum::body::Bytes>, Failure> {
    loop {
        match tokio::time::timeout(BODY_IDLE, body.frame()).await {
            Ok(Some(Ok(frame))) => {
                if let Ok(data) = frame.into_data() {
                    return Ok(Some(data));
                }
            }
            Ok(Some(Err(e))) => return Err(Failure::Unhandled(anyhow::anyhow!("{e}"))),
            Ok(None) => return Ok(None),
            Err(_) => return Err(Failure::Unhandled(anyhow::Error::new(Stalled))),
        }
    }
}

/// Streams a request body to a file, under a ceiling, without ever holding it whole.
///
/// The ceiling is checked as the bytes arrive rather than from a declared length: a body
/// that lies about its size is stopped at the limit instead of after it.
async fn stream_to(
    body: Body,
    target: std::path::PathBuf,
    from: u64,
    max_bytes: u64,
) -> Result<u64, Failure> {
    use tokio::io::AsyncWriteExt;

    // Into a sealed library the bytes are held as they come and sealed whole by the caller:
    // there is no file to open, and a disk must not see them.
    if crate::store::vfs::is_mounted(&target) {
        let mut written = from;
        let mut body = body;
        while let Some(chunk) = next_chunk(&mut body).await? {
            if written + chunk.len() as u64 > max_bytes {
                return Err(Failure::Unhandled(super::bulk_import::over(max_bytes)));
            }
            // Not `unwrap_or(Ok(written))`: `None` is a library that was locked while its
            // file was arriving, and carrying on as if the chunk had been written ended in a
            // file cut short that the client was told was whole.
            written = crate::store::vfs::write_at(&target, written, &chunk)
                .ok_or_else(|| {
                    Failure::Unhandled(anyhow::anyhow!(
                        "the library was closed while a file was being received"
                    ))
                })?
                .map_err(|e| Failure::Unhandled(e.into()))?;
        }
        return Ok(written);
    }

    let file = tokio::task::spawn_blocking(move || super::bulk_import::open_at(&target, from))
        .await
        .map_err(|e| Failure::Unhandled(anyhow::anyhow!("the task did not finish: {e}")))?
        .map_err(|e| Failure::Unhandled(e.into()))?;
    let mut file = tokio::fs::File::from_std(file);

    let mut written = from;
    let mut body = body;
    while let Some(chunk) = next_chunk(&mut body).await? {
        written += chunk.len() as u64;
        if written > max_bytes {
            return Err(Failure::Unhandled(super::bulk_import::over(max_bytes)));
        }
        file.write_all(&chunk)
            .await
            .map_err(|e| Failure::Unhandled(e.into()))?;
    }
    file.flush()
        .await
        .map_err(|e| Failure::Unhandled(e.into()))?;
    Ok(written)
}

/// Where a body resumes, from its `Content-Range`; zero for the whole file.
fn resume_from(headers: &axum::http::HeaderMap) -> u64 {
    headers
        .get(axum::http::header::CONTENT_RANGE)
        .and_then(|v| v.to_str().ok())
        .and_then(range_start)
        .unwrap_or(0)
}

/// The 409 carrying what the server holds: the client knows exactly where to resume.
fn impossible_offset(offset: &super::bulk_import::BadOffset) -> Response {
    (
        StatusCode::CONFLICT,
        Json(serde_json::json!({
            "error": format!(
                "impossible offset, the server holds {} byte(s)",
                offset.received
            ),
            "received": offset.received,
        })),
    )
        .into_response()
}

/// `bytes 104857600-134217727/134217728` → 104857600
fn range_start(header: &str) -> Option<u64> {
    let rest = header.trim().strip_prefix("bytes")?.trim_start();
    let digits: String = rest.chars().take_while(char::is_ascii_digit).collect();
    // Only when a range was actually spelled out: "bytes */134217728" declares no start.
    rest[digits.len()..]
        .starts_with('-')
        .then(|| digits.parse().ok())?
}

// --------------------------------------------------------------- the plumbing

/// Reads the filters off the query string: `?medium=manga&medium=bd&author=Ohba`.
///
/// Repeating a parameter widens the choice, naming a second one narrows it. Blanks are
/// dropped so that an application clearing a chip and sending an empty value asks for
/// everything rather than for series whose author is the empty string.
///
/// Parsed by hand rather than through `Query`: `serde_urlencoded`, which is what axum's
/// extractor uses, keeps only the last value of a repeated key. `?author=a&author=b` would
/// silently mean `author=b`, and the widening half of the whole filter design would be
/// gone without an error to notice.
#[derive(Debug, Default)]
pub struct ListQuery {
    pub filter: SeriesFilter,
    pub sort: Option<String>,
    pub direction: Option<String>,
    /// `series` or `files`: what `/filters` counts. Absent is `series`, which is what every
    /// client asking before this existed means.
    pub over: Option<String>,
    pub page: Option<i64>,
    pub size: Option<i64>,
    /// What was typed, for /search.
    pub q: Option<String>,
    /// Which levels to answer with; empty means all three.
    pub kind: Vec<String>,
    pub limit: Option<i64>,
    /// The width an image is wanted at. Never upscales beyond the original.
    pub width: Option<u32>,
    /// Which file of an import is being sent.
    pub path: Option<String>,
}

impl ListQuery {
    pub fn parse(query: Option<&str>) -> Self {
        let mut out = ListQuery::default();
        for (key, raw) in form_urlencoded::parse(query.unwrap_or_default().as_bytes()) {
            let value = raw.trim().to_string();
            match key.as_ref() {
                "sort" => out.sort = Some(value),
                "direction" => out.direction = Some(value),
                "over" => out.over = Some(value),
                "page" => out.page = value.parse().ok(),
                "size" => out.size = value.parse().ok(),
                "limit" => out.limit = value.parse().ok(),
                "width" => out.width = value.parse().ok(),
                "q" => out.q = Some(value),
                // Not trimmed: it is the spelling of a file the manifest announced, and a
                // name that begins or ends with a blank is not the one without it.
                "path" if !value.is_empty() => out.path = Some(raw.into_owned()),
                "kind" if !value.is_empty() => out.kind.push(value),
                _ if value.is_empty() => {}
                // An unknown parameter is not an error: a client from a later version may
                // send one this server has never heard of, and a shelf is the right answer.
                other => out.filter.add(other, value),
            }
        }
        out
    }
}

impl<S: Send + Sync> FromRequestParts<S> for ListQuery {
    type Rejection = std::convert::Infallible;
    async fn from_request_parts(parts: &mut Parts, _: &S) -> Result<Self, Self::Rejection> {
        Ok(ListQuery::parse(parts.uri.query()))
    }
}

/// A thing, or a 404 naming what was not there.
///
/// The most common answer this server gives after the thing itself, and it was written
/// seven times in two different spellings. One is enough.
fn or_missing<T: serde::Serialize>(
    found: Option<T>,
    what: &'static str,
) -> Result<Response, Failure> {
    match found {
        Some(value) => Ok(Json(value).into_response()),
        None => Err(Failure::Missing(what)),
    }
}

/// Runs database work off the runtime. See `store::db` for why the database is not async.
pub async fn blocking<T, F>(f: F) -> Result<T, Failure>
where
    F: FnOnce() -> anyhow::Result<T> + Send + 'static,
    T: Send + 'static,
{
    match tokio::task::spawn_blocking(f).await {
        Ok(Ok(value)) => Ok(value),
        Ok(Err(e)) => Err(Failure::Unhandled(e)),
        Err(e) => Err(Failure::Unhandled(anyhow::anyhow!(
            "the task did not finish: {e}"
        ))),
    }
}

pub enum Failure {
    /// A thing that is not there. Not a fault in the request.
    Missing(&'static str),
    /// Anything unforeseen: logged in full, answered with nothing. An error message can
    /// carry a path, a query, a piece of the schema.
    Unhandled(anyhow::Error),
}

impl IntoResponse for Failure {
    fn into_response(self) -> Response {
        match self {
            Failure::Missing(what) => {
                (StatusCode::NOT_FOUND, Json(ErrorDto::new(what))).into_response()
            }
            Failure::Unhandled(e) => {
                // A malformed request is the caller's problem, not a server failure — and
                // it comes back as JSON like everything else, or a client would need a
                // second way of reading errors.
                if let Some(bad) = e.downcast_ref::<crate::api::Invalid>() {
                    return (
                        StatusCode::BAD_REQUEST,
                        Json(ErrorDto::new(bad.to_string())),
                    )
                        .into_response();
                }
                // Asking about an import that has expired or been committed is not a fault
                // in the request: it is a thing that is not there.
                if let Some(gone) = e.downcast_ref::<crate::api::Absent>() {
                    return (StatusCode::NOT_FOUND, Json(ErrorDto::new(gone.to_string())))
                        .into_response();
                }
                if let Some(busy) = e.downcast_ref::<super::bulk_import::BeingReceived>() {
                    return (
                        StatusCode::CONFLICT,
                        Json(serde_json::json!({
                            "error": busy.to_string(),
                            "received": busy.received,
                        })),
                    )
                        .into_response();
                }
                if let Some(stalled) = e.downcast_ref::<Stalled>() {
                    return (
                        StatusCode::REQUEST_TIMEOUT,
                        Json(ErrorDto::new(stalled.to_string())),
                    )
                        .into_response();
                }
                if let Some(blocked) = e.downcast_ref::<crate::api::Conflict>() {
                    return (
                        StatusCode::CONFLICT,
                        Json(ErrorDto::new(blocked.to_string())),
                    )
                        .into_response();
                }
                // A name already taken in the series. Not a fault and not a thing missing:
                // a decision nobody has made, handed back with what each of the two files
                // says about itself so it can be made about the volumes.
                if let Some(collision) = e.downcast_ref::<Collision>() {
                    return (StatusCode::CONFLICT, Json(collision.clone())).into_response();
                }
                // Anything unforeseen is logged in full and answered with nothing: an error
                // message can carry a path, a query, a piece of the schema.
                tracing::error!(error = format!("{e:#}"), "unhandled failure");
                (
                    StatusCode::INTERNAL_SERVER_ERROR,
                    Json(ErrorDto::new("internal error")),
                )
                    .into_response()
            }
        }
    }
}
