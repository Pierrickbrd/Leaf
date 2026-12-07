//! What the API returns.
//!
//! One shape per thing `contract/openapi.yaml` names, and the field names match it exactly
//! — that file is what both clients generate from, so a name that drifts here is a bug in
//! the contract, not a detail.
//!
//! # Defaults do not cross the wire
//!
//! A field left at its default is simply absent. That is not a quirk to tidy up: it is the
//! wire format both clients are written against, and it keeps a shelf of two hundred tiles
//! from carrying two hundred `"missingVolumes": []`.
//!
//! Verified against a running server rather than assumed — an unread series omits
//! `readStatus` entirely, because "UNREAD" *is* the default.

use serde::{Deserialize, Serialize};

// The read models are the store's; they are re-exported so that the API and its tests name them
// where they always did.
pub use crate::store::shapes::*;

/// The version of this API. Bumped whenever a change would break a client that has not
/// been rebuilt — a removed field, a renamed route, a changed meaning.
pub const API_VERSION: i32 = 1;

/// The version of the on-disk format this server reads and writes: the sidecars' own, said
/// here under the name the API gives it. One number — a second copy of it would be a format
/// that `/health` announced and the sidecars did not carry.
pub use crate::metadata::sidecars::FORMAT_VERSION;

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct HealthDto {
    pub status: &'static str,
    pub api: i32,
    pub format: i32,
    pub library: i64,
    #[serde(skip_serializing_if = "is_false")]
    pub local_drop: bool,
    /// Whether the library is closed to anyone without a key. Always sent, `false`
    /// included: a client that gets no field cannot tell "open" from "an older server".
    pub linked: bool,
    /// Only to a recognised key: whether another device can reach this server, so whether
    /// one linked here may link another. Absent rather than `false` for everyone else, who
    /// is told nothing about where the server is reached.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub relay: Option<bool>,
    /// Only to a recognised key, like `relay`: which release answers. A build number is a
    /// fact about the deployment that tells a stranger which known flaws to try.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub version: Option<&'static str>,
    /// Only to the principal profile: a newer release the server heard of.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub update: Option<String>,
}

// ------------------------------------------------------------------ linking

/// What a new device sends to be linked.
/// No `Debug`: it carries the code, which is a secret for as long as it lives.
#[derive(Deserialize)]
pub struct LinkRequest {
    pub code: String,
    pub name: String,
    /// What the client is: `desktop` or `phone`. Absent is a desktop; a word not known is a
    /// phone.
    #[serde(default)]
    pub kind: Option<String>,
}

/// A device as the one that holds it may see it.
#[derive(Debug, Serialize)]
pub struct DeviceDto {
    pub id: String,
    pub name: String,
    /// Absent for a device that has not said what it is yet.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub kind: Option<&'static str>,
}

/// The answer to a code: the key, which is shown this once and never again.
///
/// No `Debug`: the key is the secret, and a derived one would print it.
#[derive(Serialize)]
pub struct LinkedDto {
    pub key: String,
    pub device: DeviceDto,
}

/// A code just made, and when it stops working.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct IssuedCodeDto {
    pub id: String,
    pub code: String,
    pub expires_at: i64,
    /// The whole `leaf://` link, built by the server from an address another device can
    /// reach — never from the one the asking device happens to use.
    pub link: String,
    /// The link names one of the server's own network addresses, there being no public one:
    /// it works from the same network and nowhere else.
    pub local_network: bool,
}

/// What became of a code this device made.
#[derive(Debug, Serialize)]
#[serde(tag = "state", rename_all = "lowercase")]
pub enum CodeStateDto {
    Waiting,
    Served { name: String },
}

#[derive(Debug, Deserialize)]
pub struct DeviceRenameDto {
    pub name: String,
}

/// A name already carried by another device, as it spells it.
#[derive(Debug, Serialize)]
pub struct NameTakenDto {
    pub error: &'static str,
    pub name: String,
}

// ------------------------------------------------------------------ profiles

/// The three rights a reader may be given. Always all three on the wire, `false` included:
/// a box left unticked is a fact the settings screen draws, not a default to leave out.
#[derive(Debug, Clone, Copy, Serialize, Deserialize)]
pub struct RightsDto {
    pub import: bool,
    pub edit: bool,
    pub delete: bool,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ProfileDto {
    pub id: String,
    pub name: String,
    pub color: String,
    /// `principal`, `reader` or `restricted`.
    pub kind: &'static str,
    /// Only for a restricted profile.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub max_age: Option<u8>,
    /// « YYYY-MM »: only for a restricted profile that was given a birth month.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub born: Option<String>,
    pub rights: RightsDto,
}

/// « Qui lit ? »: every profile, and where the calling device sits. The three flags are
/// always sent: `choosing: false` is what lets a client open on the profile rather than on
/// the screen that asks.
#[derive(Debug, Serialize)]
pub struct ProfilesDto {
    pub profiles: Vec<ProfileDto>,
    pub active: String,
    pub kept: bool,
    pub choosing: bool,
    pub held: bool,
    /// `none`, `restricted` or `everything`: what the code is for, never the code.
    pub code: &'static str,
}

/// A new profile. No `Debug`: it may carry the code, and the principal's.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NewProfileDto {
    pub name: String,
    pub color: String,
    /// Read as text and judged by the route, so that `principal` is a 400 with a sentence
    /// rather than the 422 a failed enum gives.
    pub kind: String,
    /// Any number, judged by the route: see `profiles::age_from`.
    pub max_age: Option<serde_json::Number>,
    /// « YYYY-MM », judged by the route like `maxAge`; wins over it when both are given.
    pub born: Option<String>,
    pub rights: Option<RightsDto>,
    pub code: Option<String>,
    pub code_again: Option<String>,
    pub principal_code: Option<String>,
}

#[derive(Debug, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ProfilePatchDto {
    pub name: Option<String>,
    pub color: Option<String>,
    pub kind: Option<String>,
    /// Any number, judged by the route: see `profiles::age_from`.
    pub max_age: Option<serde_json::Number>,
    /// « YYYY-MM »: replaces the fixed age.
    pub born: Option<String>,
    pub rights: Option<RightsDto>,
}

/// A change of profile. No `Debug`: it carries the code.
#[derive(Deserialize)]
pub struct SeatDto {
    pub id: String,
    pub code: Option<String>,
    #[serde(default)]
    pub keep: bool,
}

/// No `Debug`: the code, twice.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct CodeDto {
    pub code: String,
    pub code_again: String,
    pub scope: String,
    /// The code the household has now, asked whenever there is one: a device left open on the
    /// principal could otherwise change it, or take it off, without ever knowing it.
    #[serde(default)]
    pub current_code: Option<String>,
}

/// What removing the code carries: the code being removed. No `Debug`, like the others.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct CurrentCodeDto {
    #[serde(default)]
    pub current_code: Option<String>,
}

/// The recovery code, in the clear: the one time it is ever sent.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct RecoveryDto {
    pub recovery_code: String,
}

/// A new code, asked for with the recovery code. No `Debug`: all three are secrets.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RecoverDto {
    pub recovery_code: String,
    pub code: String,
    pub code_again: String,
}

/// A linked device as the principal sees it in the Devices tab.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct DeviceEntryDto {
    pub id: String,
    pub name: String,
    /// Absent for a device that has not made a request since it was linked.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub seen_at: Option<i64>,
    pub profile: String,
    pub kept: bool,
    /// The device asking: the one row a client must not offer to remove without saying so.
    pub here: bool,
}

#[derive(Debug, Serialize)]
pub struct DevicesDto {
    pub devices: Vec<DeviceEntryDto>,
}

#[derive(Debug, Deserialize)]
pub struct PlacementDto {
    pub profile: String,
    pub kept: bool,
}

/// A page of series, and how many there are in total.
///
/// The total is the point: without it a client cannot tell a short page from the end of the
/// library, and would either stop early or ask forever.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct SeriesPageDto {
    pub items: Vec<SeriesDto>,
    pub total: i64,
    pub page: i64,
    pub size: i64,
}

#[derive(Debug, Serialize)]
pub struct ErrorDto {
    pub error: String,
}

impl ErrorDto {
    pub fn new(message: impl Into<String>) -> Self {
        ErrorDto {
            error: message.into(),
        }
    }
}

// ------------------------------------------------------------------ libraries

/// A library a profile may open: the common one, and its own personal one if it has a right
/// to it. `state` is what the client draws; never a reason a profile without the right could
/// learn that a personal library exists.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct LibraryDto {
    pub id: String,
    pub kind: &'static str,
    pub state: &'static str,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub color: Option<String>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct LibrariesDto {
    pub libraries: Vec<LibraryDto>,
}

/// The personal library to make. No `Debug`: it carries the password.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NewPersonalDto {
    pub password: String,
    pub color: String,
}

/// The key that opens a personal library when its password is forgotten, in the clear the
/// one time it is shown.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct RecoveryKeyDto {
    pub recovery_key: String,
}

/// A password. No `Debug`.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct PasswordDto {
    pub password: String,
}

/// A password changed. No `Debug`.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NewPasswordDto {
    pub current: String,
    pub next: String,
}

/// A forgotten password, replaced with the recovery key. No `Debug`.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RecoverPersonalDto {
    pub recovery_key: String,
    pub password: String,
}

/// The recovery key that opens the sealed common library. No `Debug`.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct UnlockCommuneDto {
    pub recovery_key: String,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ColorDto {
    pub color: String,
}
