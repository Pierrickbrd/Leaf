//! The libraries a profile may open, and the personal one's life: made, opened with its
//! password, closed, changed, recovered, deleted.
//!
//! **A personal library belongs to a profile, and a request reaches it only as that profile on
//! a device.** An old key or an open library has no profile, so it has no personal library: it
//! is told so, the same way a profile without the right is, and never that one exists.
//!
//! Every password asked is a guess at the lock and counts on `AppState::code_throttle`, under the
//! device's name **and** under the library's, apart from the household code's own count: the
//! password is the library's, so the devices of one profile share the tries rather than each
//! bringing its own. A wrong password is refused before Argon2 runs while either brake holds, so
//! a blocked device costs the server nothing, and the one that is right forgives the count.

use std::sync::Arc;

use axum::extract::{Path, State};
use axum::http::StatusCode;
use axum::response::IntoResponse;
use axum::Json;

use super::commune::Openness;
use super::dto::{
    ColorDto, LibrariesDto, LibraryDto, NewPasswordDto, NewPersonalDto, PasswordDto,
    RecoverPersonalDto, RecoveryKeyDto,
};
use super::linking::{say, Answer};
use super::routes::{blocking, now_in_millis, AppState, Caller, Failure, Principal, Who};
use super::scope::unavailable;
use super::throttle::Attempt;
use crate::crypto::keys::{
    check_password, Envelope, Kind, MasterKey, RecoveryKey, Secret, DEFAULT_ARGON,
};
use crate::store::devices::Device;
use crate::store::personal::{may_have, personal_id, Refusal, Standing, COMMON};
use crate::store::profiles::Profile;

/// A colour is named, not drawn: the palette file that says which names exist arrives with the
/// screens, and until then a name is the short lowercase word the screens will use.
fn check_color(color: &str) -> Result<(), Answer> {
    let fine = !color.is_empty()
        && color.len() <= 32
        && color
            .bytes()
            .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-');
    if fine {
        Ok(())
    } else {
        Err(say(StatusCode::BAD_REQUEST, "unknown colour"))
    }
}

fn weak_password() -> Answer {
    say(
        StatusCode::BAD_REQUEST,
        "a password has at least eight characters",
    )
}

fn wrong_password() -> Answer {
    say(StatusCode::UNAUTHORIZED, "password")
}

fn too_many(wait: std::time::Duration) -> Answer {
    super::profiles::too_many_for("passwords", wait)
}

/// The device and profile a personal library is reached as. Nothing else has one.
fn owner(who: &Who) -> Result<(&Device, &Profile), Answer> {
    match who {
        Who::Device(device, profile) => Ok((device, profile)),
        Who::Open | Who::OldKey(_) => Err(say(
            StatusCode::FORBIDDEN,
            "a personal library belongs to a profile on a device",
        )),
    }
}

/// What the profile has of a personal library, or the refusal that says why it may not use it.
/// A profile with no right to one is answered as if there were none to be had.
async fn held(state: &AppState, profile: &Profile) -> Result<(), Answer> {
    let libraries = Arc::clone(&state.libraries);
    let profile = profile.clone();
    match blocking(move || libraries.standing(&profile)).await? {
        Standing::Held => Ok(()),
        Standing::Unavailable => Err(say(StatusCode::FORBIDDEN, "no personal library for you")),
        Standing::Absent => Err(say(StatusCode::NOT_FOUND, "no personal library")),
        Standing::Suspended => Err(say(
            StatusCode::FORBIDDEN,
            "the personal library is suspended: it comes back with the right to import",
        )),
    }
}

/// The libraries this caller may open, the personal one only if it is theirs to know about.
pub async fn list_libraries(
    Caller(who): Caller,
    State(state): State<AppState>,
) -> Result<Json<LibrariesDto>, Answer> {
    let mut libraries = vec![LibraryDto {
        id: COMMON.to_string(),
        kind: "common",
        // Sealed and not yet open, or open and not yet built: what a screen says to a device
        // that has to wait, or has to type the recovery key.
        state: match state.commune.state() {
            Openness::Closed => "locked",
            Openness::Opening => "opening",
            Openness::Clear | Openness::Open => "open",
        },
        color: None,
    }];
    if let Who::Device(device, profile) = &who {
        let store = Arc::clone(&state.libraries);
        let asked = profile.clone();
        let (standing, library) = blocking(move || {
            let standing = store.standing(&asked)?;
            Ok((standing, store.personal_of(&asked.id)?))
        })
        .await?;
        let id = personal_id(&profile.id);
        let (open, shown) = match standing {
            Standing::Unavailable => (None, false),
            Standing::Absent => (Some("absent"), true),
            Standing::Suspended => (Some("suspended"), true),
            Standing::Held => {
                let opened = state
                    .vault
                    .key_for(&id, &device.id, &profile.id, now_in_millis())
                    .is_some();
                let name = match opened {
                    false => "locked",
                    true if state.runtimes.is_building(&id) => "opening",
                    true => "open",
                };
                (Some(name), true)
            }
        };
        if let (true, Some(state_name)) = (shown, open) {
            libraries.push(LibraryDto {
                id,
                kind: "personal",
                state: state_name,
                color: library.and_then(|l| l.color),
            });
        }
    }
    Ok(Json(LibrariesDto { libraries }))
}

/// Makes the personal library of the calling profile, opened, and shows its recovery key once.
pub async fn create_personal(
    Caller(who): Caller,
    State(state): State<AppState>,
    Json(request): Json<NewPersonalDto>,
) -> Result<(StatusCode, Json<RecoveryKeyDto>), Answer> {
    let (device, profile) = owner(&who)?;
    if !may_have(profile) {
        return Err(say(
            StatusCode::FORBIDDEN,
            "this profile has no right to a personal library",
        ));
    }
    check_color(&request.color)?;
    check_password(&request.password).map_err(|_| weak_password())?;
    // Before anything is made: a server with nowhere to keep it makes none, rather than a
    // library in the index that nothing can open.
    let Some(root) = state.personal_root.clone() else {
        return Err(not_set_up());
    };

    // Asked before the two seals, which take seconds: a profile that has one is refused without
    // paying for them.
    let libraries = Arc::clone(&state.libraries);
    let asked = profile.clone();
    if blocking(move || libraries.personal_of(&asked.id))
        .await?
        .is_some()
    {
        return Err(already_has_one());
    }
    let _seal = sealing(&state).await?;

    let libraries = Arc::clone(&state.libraries);
    let profile = profile.clone();
    let NewPersonalDto { password, color } = request;
    let made = blocking(move || {
        let id = personal_id(&profile.id);
        let master = MasterKey::generate()?;
        let recovery = RecoveryKey::generate()?;
        let envelopes = vec![
            Envelope::seal(
                &id,
                Kind::Password,
                "",
                &master,
                &Secret::Password(&password),
                DEFAULT_ARGON,
            )?,
            Envelope::seal(
                &id,
                Kind::Recovery,
                "",
                &master,
                &Secret::Recovery(&recovery.show()),
                DEFAULT_ARGON,
            )?,
        ];
        let now = now_in_millis();
        let outcome = libraries.create_personal(&profile, &color, &envelopes, now)?;
        if outcome.is_ok() {
            keep_keys(Some(&root), &libraries, &id, &profile.id);
        }
        Ok(outcome.map(|_| (id, master, recovery.show())))
    })
    .await?;
    match made {
        Ok((id, master, shown)) => {
            // Made and opened: asking for the password it was just made with would be a ceremony.
            state
                .vault
                .open_personal(&id, master, &device.id, who.profile(), now_in_millis());
            // The recovery key is shown once and nothing else holds it: a library that was made
            // and could not be opened is answered like one that was, and stays locked until the
            // password opens it.
            if let Err(failed) = bring_up_or_close(&state, &id, &device.id, who.profile()).await {
                // Said to the journal as any failure is, and not to the caller.
                drop(failed.into_response());
                tracing::warn!("a personal library was made and could not be opened: it is locked");
            }
            Ok((
                StatusCode::CREATED,
                Json(RecoveryKeyDto {
                    recovery_key: shown,
                }),
            ))
        }
        Err(Refusal::AlreadyHasOne) => Err(already_has_one()),
        Err(Refusal::NotEntitled) => Err(say(
            StatusCode::FORBIDDEN,
            "this profile has no right to a personal library",
        )),
        Err(Refusal::NoSuchLibrary) => Err(say(StatusCode::NOT_FOUND, "no personal library")),
    }
}

fn already_has_one() -> Answer {
    say(
        StatusCode::CONFLICT,
        "this profile already has a personal library",
    )
}

fn not_set_up() -> Answer {
    say(
        StatusCode::NOT_IMPLEMENTED,
        "personal libraries are not set up on this server",
    )
}

/// Writes the envelopes a password or a recovery key opens next to the library's objects
/// (`crypto::keysfile`), so that the folder copied alone can be opened again. The database has
/// already taken the change: a copy that could not be written is said, and the library goes on.
fn keep_keys(
    root: Option<&std::path::PathBuf>,
    libraries: &crate::store::personal::Libraries,
    library: &str,
    profile_id: &str,
) {
    // One writer at a time, and the envelopes read inside the turn: two changes in a row leave
    // the file of the later one, never an older read written over it.
    static ONE_AT_A_TIME: std::sync::Mutex<()> = std::sync::Mutex::new(());
    let Some(root) = root else { return };
    let _turn = ONE_AT_A_TIME
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner);
    let folder = root.join(profile_id);
    let written = libraries
        .envelopes(library)
        .and_then(|e| crate::crypto::keysfile::write(&folder, &e));
    if let Err(error) = written {
        // A file that could not be brought up to date must not go on holding the old password's
        // envelope, which a copy of the folder would still open with: better none than stale.
        let _ = std::fs::remove_file(folder.join(crate::crypto::keysfile::NAME));
        tracing::warn!("the keys of a personal library could not be written beside it: {error:#}");
    }
}

/// Opens what a personal library reads from — its sealed files and the index rebuilt from them —
/// when it is unlocked, so that a wrong store or an unreadable directory is the answer to the
/// password and not to the first shelf request after it.
async fn bring_up_or_close(
    state: &AppState,
    library: &str,
    device: &str,
    profile: &str,
) -> Result<(), Answer> {
    let outcome = bring_up(state, profile).await;
    if outcome.is_err() {
        // Not open, then: a session that is not backed by a library is a way in to nothing.
        state.vault.close_personal(library, device, profile);
    }
    outcome
}

async fn bring_up(state: &AppState, profile_id: &str) -> Result<(), Answer> {
    let Some(root) = state.personal_root.as_ref() else {
        return Err(not_set_up());
    };
    let folder = root.join(profile_id);
    let runtimes = Arc::clone(&state.runtimes);
    let vault = Arc::clone(&state.vault);
    let id = personal_id(profile_id);
    let anchor = state.libraries.anchor(&id);
    blocking(move || {
        runtimes.keep_only_open(&vault);
        let Some(key) = vault.any_key(&id) else {
            return Ok(());
        };
        runtimes.open(&id, &key, &folder, anchor).map(|_| ())
    })
    .await
    .map_err(unavailable)?;
    Ok(())
}

/// The envelope of `kind` of the library, opened with `secret`; `None` when the secret is not
/// what sealed it, or there is no such envelope.
fn open_with(envelopes: &[Envelope], kind: Kind, secret: &Secret) -> Option<MasterKey> {
    envelopes
        .iter()
        .find(|e| e.kind == kind)
        .and_then(|e| e.open(secret).ok())
}

/// Opens the personal library for this device, as this profile, with the password.
pub async fn unlock(
    Caller(who): Caller,
    State(state): State<AppState>,
    Json(request): Json<PasswordDto>,
) -> Result<StatusCode, Answer> {
    let (device, profile) = owner(&who)?;
    held(&state, profile).await?;
    let id = personal_id(&profile.id);
    let attempt = guess(&state, &device.id, &id)?;
    let libraries = Arc::clone(&state.libraries);
    let library = id.clone();
    let PasswordDto { password } = request;
    let opened = blocking(move || {
        let envelopes = libraries.envelopes(&library)?;
        Ok(open_with(
            &envelopes,
            Kind::Password,
            &Secret::Password(&password),
        ))
    })
    .await?;
    match opened {
        Some(master) => {
            attempt.succeeded();
            state
                .vault
                .open_personal(&id, master, &device.id, &profile.id, now_in_millis());
            // Asked again now that the session exists: a profile deleted while the password was
            // being checked closed the library before there was a session to close, and opening
            // it would make its folder again. Deleted after this, the session is closed with it.
            if let Err(gone) = held(&state, profile).await {
                state.vault.close_personal(&id, &device.id, &profile.id);
                return Err(gone);
            }
            let Some(root) = state.personal_root.as_ref() else {
                state.vault.close_personal(&id, &device.id, &profile.id);
                return Err(not_set_up());
            };
            // Asked for now and waited for a moment: a library that is up by then is answered as it
            // always was, a big one is answered 202 and goes on opening, and the client asks the list
            // until it says `open`.
            let building = super::scope::bring_up_behind(
                &state,
                &id,
                root.join(&profile.id),
                &device.id,
                &profile.id,
            );
            match tokio::time::timeout(state.runtimes.unlock_wait(), building).await {
                Ok(done) => {
                    done.map_err(|e| unavailable(Failure::Unhandled(e.into())))?
                        .map_err(|e| unavailable(Failure::Unhandled(e)))?;
                    Ok(StatusCode::NO_CONTENT)
                }
                Err(_) => Ok(StatusCode::ACCEPTED),
            }
        }
        None => {
            attempt.failed();
            Err(wrong_password())
        }
    }
}

/// A guess at a library's password, counted against the device that made it and against the
/// library, so that a second device of the same profile does not bring ten tries of its own.
struct Guess {
    device: Attempt,
    library: Attempt,
}

impl Guess {
    fn failed(self) {
        self.device.failed();
        self.library.failed();
    }

    fn succeeded(self) {
        self.device.succeeded();
        self.library.succeeded();
    }
}

fn guess(state: &AppState, device: &str, library: &str) -> Result<Guess, Answer> {
    let device = state
        .code_throttle
        .attempt(&format!("personal {device}"))
        .map_err(too_many)?;
    match state.code_throttle.attempt(&format!("library {library}")) {
        Ok(library) => Ok(Guess { device, library }),
        Err(wait) => {
            // Nothing was judged: the device is not charged for a library that was already shut.
            device.void();
            Err(too_many(wait))
        }
    }
}

/// One of the few Argon2 seals a server runs at once: a profile making, changing or recovering
/// its password in a loop holds the CPU for the seconds each costs, and the household's reading
/// shares it.
async fn sealing(state: &AppState) -> Result<tokio::sync::OwnedSemaphorePermit, Answer> {
    Arc::clone(&state.sealing)
        .acquire_owned()
        .await
        .map_err(|e| Failure::Unhandled(anyhow::anyhow!("sealing is closed: {e}")).into())
}

/// How many seals run at once.
pub const SEALS_AT_ONCE: usize = 2;

/// Closes it for this device, as this profile. Closing what is not open is closing it.
pub async fn lock(
    Caller(who): Caller,
    State(state): State<AppState>,
) -> Result<StatusCode, Answer> {
    let (device, profile) = owner(&who)?;
    state
        .vault
        .close_personal(&personal_id(&profile.id), &device.id, &profile.id);
    // Its index, its mount and its rendered pages go with the last session, now and not at the
    // next request that happens to sweep.
    state.runtimes.keep_only_open(&state.vault);
    Ok(StatusCode::NO_CONTENT)
}

/// A forgotten password, replaced with the recovery key. The key is spent: the answer carries
/// the one that replaces it, and the library is open afterwards.
pub async fn recover(
    Caller(who): Caller,
    State(state): State<AppState>,
    Json(request): Json<RecoverPersonalDto>,
) -> Result<Json<RecoveryKeyDto>, Answer> {
    let (device, profile) = owner(&who)?;
    held(&state, profile).await?;
    check_password(&request.password).map_err(|_| weak_password())?;
    let Some(typed) = RecoveryKey::parse(&request.recovery_key) else {
        // Nothing was guessed: a key of the wrong shape is refused before anything is compared.
        return Err(say(StatusCode::BAD_REQUEST, "that is not a recovery key"));
    };
    let id = personal_id(&profile.id);
    let attempt = guess(&state, &device.id, &id)?;
    let _seal = sealing(&state).await?;
    let libraries = Arc::clone(&state.libraries);
    let library = id.clone();
    let root = state.personal_root.clone();
    let profile_id = profile.id.clone();
    let password = request.password;
    let done = blocking(move || {
        let envelopes = libraries.envelopes(&library)?;
        let Some(master) = open_with(&envelopes, Kind::Recovery, &Secret::Recovery(&typed.show()))
        else {
            return Ok(None);
        };
        let fresh = RecoveryKey::generate()?;
        let replaced = [
            Envelope::seal(
                &library,
                Kind::Password,
                "",
                &master,
                &Secret::Password(&password),
                DEFAULT_ARGON,
            )?,
            Envelope::seal(
                &library,
                Kind::Recovery,
                "",
                &master,
                &Secret::Recovery(&fresh.show()),
                DEFAULT_ARGON,
            )?,
        ];
        libraries
            .put_envelopes(&replaced)?
            .map_err(|_| anyhow::anyhow!("the library went while its key was recovered"))?;
        keep_keys(root.as_deref(), &libraries, &library, &profile_id);
        Ok(Some((master, fresh.show())))
    })
    .await?;
    match done {
        Some((master, shown)) => {
            attempt.succeeded();
            // Whoever held the library open held it by the old password: every session is
            // closed, and only this device, which has just proved the new one, is opened again.
            state.vault.close_library(&id);
            state
                .vault
                .open_personal(&id, master, &device.id, &profile.id, now_in_millis());
            bring_up_or_close(&state, &id, &device.id, &profile.id).await?;
            Ok(Json(RecoveryKeyDto {
                recovery_key: shown,
            }))
        }
        None => {
            attempt.failed();
            Err(wrong_password())
        }
    }
}

/// A password changed: the old one opens the key, the new one seals it again; the files, which
/// the key seals and the password does not, stay as they are.
pub async fn change_password(
    Caller(who): Caller,
    State(state): State<AppState>,
    Json(request): Json<NewPasswordDto>,
) -> Result<StatusCode, Answer> {
    let (device, profile) = owner(&who)?;
    held(&state, profile).await?;
    check_password(&request.next).map_err(|_| weak_password())?;
    let library = personal_id(&profile.id);
    let attempt = guess(&state, &device.id, &library)?;
    let _seal = sealing(&state).await?;
    let libraries = Arc::clone(&state.libraries);
    let root = state.personal_root.clone();
    let profile_id = profile.id.clone();
    let NewPasswordDto { current, next } = request;
    let sealed_library = library.clone();
    let done = blocking(move || {
        let library = sealed_library;
        let envelopes = libraries.envelopes(&library)?;
        let Some(master) = open_with(&envelopes, Kind::Password, &Secret::Password(&current))
        else {
            return Ok(None);
        };
        let sealed = Envelope::seal(
            &library,
            Kind::Password,
            "",
            &master,
            &Secret::Password(&next),
            DEFAULT_ARGON,
        )?;
        libraries
            .put_envelope(&sealed)?
            .map_err(|_| anyhow::anyhow!("the library went while its password changed"))?;
        keep_keys(root.as_deref(), &libraries, &library, &profile_id);
        Ok(Some(master))
    })
    .await?;
    if let Some(master) = done {
        attempt.succeeded();
        // As in `recover`: the other devices opened it with the password that has just gone.
        state.vault.close_library(&library);
        state
            .vault
            .open_personal(&library, master, &device.id, &profile.id, now_in_millis());
        Ok(StatusCode::NO_CONTENT)
    } else {
        attempt.failed();
        Err(wrong_password())
    }
}

pub async fn change_color(
    Caller(who): Caller,
    State(state): State<AppState>,
    Json(request): Json<ColorDto>,
) -> Result<StatusCode, Answer> {
    let (_, profile) = owner(&who)?;
    held(&state, profile).await?;
    check_color(&request.color)?;
    let libraries = Arc::clone(&state.libraries);
    let library = personal_id(&profile.id);
    match blocking(move || libraries.set_color(&library, &request.color)).await? {
        Ok(()) => Ok(StatusCode::NO_CONTENT),
        Err(_) => Err(say(StatusCode::NOT_FOUND, "no personal library")),
    }
}

/// A profile id as it is written on a disk: letters, digits, `-` and `_`, never empty. Profile
/// ids are sixteen hexadecimal digits, or `default` for the principal's.
fn is_plain_id(id: &str) -> bool {
    !id.is_empty()
        && id
            .chars()
            .all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_')
}

/// A personal library's folder, gone when it is there. Said in a function of its own, called
/// from inside `blocking`, so that the blocking call is not written in the body of an async
/// handler: the analyser reads the handler, not the thread it runs on.
pub(super) fn remove_folder(folder: &std::path::Path) -> std::io::Result<()> {
    if folder.exists() {
        std::fs::remove_dir_all(folder)?;
    }
    Ok(())
}

/// The principal deletes a personal library, and never reads it. Irreversible: the rows, the
/// envelopes and every session that held it open go together.
pub async fn delete_personal(
    Principal(_): Principal,
    State(state): State<AppState>,
    Path(profile_id): Path<String>,
) -> Result<StatusCode, Answer> {
    // The id names a folder under the personal root and the folder is deleted before the rows
    // are looked at, so an id that is not a plain name (`%2E%2E` decodes to `..`) would delete
    // the root's parent. Said before anything touches the disk, in the words of a library
    // nobody has.
    if !is_plain_id(&profile_id) {
        return Err(say(StatusCode::NOT_FOUND, "no personal library"));
    }
    let libraries = Arc::clone(&state.libraries);
    let owner = profile_id.clone();
    let folder = state.personal_root.as_ref().map(|r| r.join(&profile_id));
    // Closed first, so that nothing holds a mount on the files that are about to go.
    state.vault.close_library(&personal_id(&profile_id));
    state.runtimes.keep_only_open(&state.vault);
    match blocking(move || {
        // The files first, and the rows after: a failure here leaves the library whole and
        // locked, never rows with nothing behind them and no way to say so.
        if let Some(folder) = folder {
            remove_folder(&folder)?;
        }
        libraries.delete_personal(&owner)
    })
    .await?
    {
        Ok(()) => Ok(StatusCode::NO_CONTENT),
        Err(_) => Err(say(StatusCode::NOT_FOUND, "no such personal library")),
    }
}
