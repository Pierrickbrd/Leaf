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

/// The version of this API. Bumped whenever a change would break a client that has not
/// been rebuilt — a removed field, a renamed route, a changed meaning.
pub const API_VERSION: i32 = 1;

/// The version of the on-disk format this server reads and writes.
pub const FORMAT_VERSION: i32 = 1;

/// UNREAD, and the reason `read_status` is usually absent from a response.
pub const UNREAD: &str = "UNREAD";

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

/// A series is an **edition**: the level that carries entries, chapters and progress.
/// `work_id` is what ties it to its siblings — the other editions of the same story.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct SeriesDto {
    pub id: String,
    pub work_id: String,
    /// Built from the levels that add something: "Terres d'Arran · Elfes".
    pub name: String,
    /// Beside the name, because `/universes/{id}/orders` is addressed by id and a client
    /// holding only the name had to fetch every universe in the library and match strings
    /// to find one — a whole request, and an answer that goes wrong the day a universe is
    /// renamed under it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub universe_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub universe: Option<String>,
    pub work: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub edition: Option<String>,
    /// The former singular, kept for a client that has not been rebuilt: the writers
    /// joined by ", " when there is more than one, absent when there are none. `authors`
    /// carries the same names separately, and is what a new client should read.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub author: Option<String>,
    /// The writers. Several populate — *Les Terres d'Arran* carries five.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub authors: Vec<String>,
    /// The illustrators — penciller, inker and cover artist in one.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub artists: Vec<String>,
    /// What `work.json` declares, and only that: what a volume that says nothing is
    /// credited with. `authors` and `artists` are everybody the volumes are credited with,
    /// so a series whose writer changed hands lists both and declares one. Always present,
    /// empty when nothing is declared — even when a ComicInfo credits every volume.
    pub declared_authors: Vec<String>,
    pub declared_artists: Vec<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub medium: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub reading_direction: Option<String>,
    /// What the reader chose instead, kept apart from `reading_direction` because that one is
    /// what the files declare and this one is what a person decided. Absent means "by
    /// default": the series is read the way it says.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub reading_direction_chosen: Option<String>,
    /// An image was chosen for this series through `PUT /series/{id}/cover`, as opposed to a
    /// `cover.jpg` placed in its folder by hand.
    #[serde(skip_serializing_if = "is_false")]
    pub cover_image: bool,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub status: Option<String>,
    /// The prose somebody wrote about the work, shown as it stands.
    ///
    /// Stored since the first version and served nowhere: a page that describes a series had
    /// no way to show the one thing a reader opens that tab for.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub summary: Option<String>,
    /// What the edition says of itself, when it does: the part of `summary` that is not the
    /// work's. A client editing the description needs to know which of the two it is
    /// editing, and copying the work's sentence into the edition is what it must not do.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub own_summary: Option<String>,
    /// Computed, never declared. Absent means UNREAD.
    #[serde(skip_serializing_if = "is_unread")]
    pub read_status: String,
    /// What exists out in the world. Declared, not counted.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub declared_volumes: Option<i32>,
    /// What you own. Counted. The two do not say the same thing.
    #[serde(skip_serializing_if = "is_zero")]
    pub owned_volumes: i64,
    /// The gaps in your collection. A volume whose chapters are here under another name is
    /// not one of them.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub missing_volumes: Vec<f64>,
    /// The gaps in the story itself — the other granularity.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub missing_chapters: Vec<f64>,
    /// The single file of a book that is a whole book, and absent for everything else.
    ///
    /// The id and not a flag, because a shelf tile that opens the reader needs to know
    /// *what* to open at the moment it is clicked. A boolean would have sent the client
    /// back for the entry list first — a request between the click and the page, which is
    /// the blank screen this avoids.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub one_shot_entry: Option<String>,
    pub entry_count: i64,
    /// How many of those entries are finished.
    ///
    /// `read_status` says unread, started or finished; it cannot say *how far*, and a tile
    /// that drew a full bar the moment a series was opened was answering a question nobody
    /// asked. Counted in the listing's own statement, never per row.
    #[serde(skip_serializing_if = "is_zero")]
    pub read_entries: i64,
    /// How far into the entries that are *not* finished, in volumes: 0.82 is one volume
    /// left at page 156 of 189.
    ///
    /// Beside `read_entries` rather than folded into it, because each is a plain fact and
    /// their sum is the reader's business. « Where am I in this series » is the two
    /// together: eleven finished and 0.82 of a twelfth, out of twenty-one.
    #[serde(skip_serializing_if = "is_nought")]
    pub part_read: f64,
    pub chapter_count: i64,
    pub arc_count: i64,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub genres: Vec<String>,
    /// Beside `genres`, never folded into them.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub tags: Vec<String>,
    /// A free string, never an enum: "16+" at Kana, "T" elsewhere.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub age_rating: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub publisher: Option<String>,
    /// The publisher's imprint, a sibling of `publisher`.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub collection: Option<String>,
    /// Positive form, never `blackAndWhite`.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub colour: Option<bool>,
    /// The number of the volume the series shows as its cover; absent when none was chosen.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub cover_volume: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub language: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub added_at: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub last_added_at: Option<i64>,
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
pub struct FacetDto {
    pub value: String,
    /// How many series carry it — a filter offering a choice that returns nothing is a bug.
    pub count: i64,
}

/// Every value you can actually filter on, with its weight.
#[derive(Debug, Default, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct FacetsDto {
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub read_statuses: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub universes: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub authors: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub genres: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub media: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub statuses: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub languages: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub publishers: Vec<FacetDto>,
    /// The vocabulary an editing window suggests from, so that « Horreur » is picked and not
    /// retyped as « Horeur ». Not a filter, so only `/series/facets` over series fills them.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub tags: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub artists: Vec<FacetDto>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub collections: Vec<FacetDto>,
}

/// What a profile has read, in a file it can keep: the series it may see, their volumes, and
/// where it stands in each. Nothing about where the library lives on a disk and nothing
/// about who may open it — no path, no key, no code, no device, no other profile.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ReadingExportDto {
    /// Milliseconds since the epoch, when the file was drawn.
    pub exported_at: i64,
    pub series: Vec<ExportedSeriesDto>,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ExportedSeriesDto {
    pub id: String,
    pub work: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub edition: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub universe: Option<String>,
    pub entries: Vec<ExportedEntryDto>,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ExportedEntryDto {
    pub id: String,
    #[serde(rename = "type")]
    pub kind: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
    pub page_count: i64,
    /// UNREAD, IN_PROGRESS or READ, as the shelf would say it for this volume.
    pub read_status: &'static str,
    /// The page the profile stands on; 0 when nothing was opened.
    pub page: i64,
    pub times_finished: i64,
    /// When the place was last written, absent for a volume never opened.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub updated_at: Option<i64>,
}

/// A file — a volume, or a chapter that arrived on its own.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct EntryDto {
    pub id: String,
    #[serde(rename = "type")]
    pub kind: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
    /// What orders it in the edition: the first chapter's number, otherwise the volume
    /// number. Position belongs to the edition; number identifies across editions.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub sort_key: Option<f64>,
    pub page_count: i64,
    pub chapter_count: i64,
    /// The file name alone, never a path.
    pub file: String,
    /// The name a copy of it is offered under, worked out from where it sits in the library
    /// and never stored (see `store::naming`).
    #[serde(skip_serializing_if = "String::is_empty")]
    pub download_name: String,
    pub size: i64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub isbn: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub published_on: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub summary: Option<String>,
    /// Recorded on arrival and never again: a rescan rebuilds everything else, not this.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub added_at: Option<i64>,
    #[serde(skip_serializing_if = "is_false")]
    pub own_cover: bool,
    /// An image was chosen for this volume through `PUT /entries/{id}/cover`, as opposed to
    /// one placed beside the archive by hand: what a client needs to offer taking it back.
    #[serde(skip_serializing_if = "is_false")]
    pub cover_image: bool,
    /// The page chosen as the cover, counted from 0; absent when none was chosen.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub cover_page: Option<i64>,
    /// No cover of its own — nothing chosen, and a first page numbered `001` — so its tile
    /// shows the series' cover, which the client marks with the volume's number: without it,
    /// 120 chapters were 120 copies of one picture.
    #[serde(skip_serializing_if = "is_false")]
    pub borrowed_cover: bool,
    /// Who wrote and who drew this volume: its own word, else its series' default.
    pub authors: Vec<String>,
    pub artists: Vec<String>,
    /// Field by field, whether that came from the series: what the client shows in grey,
    /// and what emptying a volume's own list returns it to.
    pub authors_inherited: bool,
    pub artists_inherited: bool,
}

/// A marker. It may live inside a volume or be an entry of its own — the numbering is the
/// same either way, which is the whole point of the model.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ChapterDto {
    pub id: String,
    /// What the file actually said.
    pub raw: String,
    /// What to show.
    pub label: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
    pub kind: String,
    pub position: i64,
    /// Null is common and honest: ComicInfo has no such field, so 3 008 chapters here have
    /// none. A reader must treat it as "I do not know" rather than as zero.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub start_page: Option<i64>,
    pub entry_id: String,
}

/// A range, not a list: four volumes can belong to two arcs, because an arc does not end
/// where a volume ends.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ArcDto {
    pub id: String,
    pub name: String,
    pub unit: String,
    pub from: f64,
    pub to: f64,
    pub position: i64,
    /// The arc this one sits inside — a saga holding its arcs — and absent for an arc that
    /// sits inside nothing. Declared in the sidecar, never read out of the ranges.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub parent_id: Option<String>,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct PageDto {
    pub number: i64,
    /// The entry name inside the archive.
    pub name: String,
    pub media_type: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub width: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub height: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub size: Option<i64>,
    /// Wider than tall: two pages side by side. Fitted to screen width, each half comes out
    /// at half the resolution of a single page, and the reader needs to know.
    #[serde(skip_serializing_if = "is_false")]
    pub spread: bool,
}

#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct SearchHitDto {
    /// EDITION, ENTRY or CHAPTER — the three things that can be opened. Neither a universe
    /// nor a work appears: both are searched through the editions that carry them.
    pub kind: String,
    pub id: String,
    pub label: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub series_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub series_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_id: Option<String>,
    /// The file that contains the hit. A chapter inside a volume needs both levels on screen:
    /// its own label is not enough to say where opening it will land.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_kind: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_title: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub entry_page_count: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub chapter_number: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub chapter_title: Option<String>,
    /// What the chapter is called in front of its title, as `Chapter.label` says it. The hit's
    /// own label is what was searched — the title, or what the file said when it has none,
    /// « #13 » — so a result could not name a chapter the way the reader does.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub chapter_label: Option<String>,
    /// A guess, offered because nothing matched: "did you mean", not "here it is". It has
    /// to reach the screen as a guess — an approximate hit shown like an exact one costs
    /// more trust than finding nothing ever does.
    #[serde(skip_serializing_if = "is_false")]
    pub approximate: bool,
}

/// A searchable result set rather than one arbitrarily long response.
///
/// `/search` keeps returning a bare list unless a client explicitly supplies `page` or
/// `size`. That makes this an additive contract: a running older client keeps working while
/// the paged desktop learns exactly how much is behind its first screenful.
#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct SearchPageDto {
    pub items: Vec<SearchHitDto>,
    /// Every exact hit at the requested levels. Approximate suggestions count only when
    /// there was no exact hit at all.
    pub total: i64,
    /// ENTRY and CHAPTER only — the number a heading labelled "Files" must display even
    /// though the same question also asks for editions to support "did you mean".
    pub file_total: i64,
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

// --------------------------------------------------------------- the filter

/// What to keep when listing series.
///
/// Several values for one field mean "any of them"; several fields mean "all of them".
/// Asking for two authors widens, asking for an author and a genre narrows — which is what
/// a row of filter chips does, and what anyone expects it to do.
#[derive(Debug, Default, Clone)]
pub struct SeriesFilter {
    /// Specific series, by id — how a single one is fetched without building them all.
    pub ids: Vec<String>,
    /// The works whose editions are wanted — how "the other editions of this one" is asked
    /// for. A work is never a result on its own, so it is a filter and not a level.
    pub works: Vec<String>,
    pub universes: Vec<String>,
    pub authors: Vec<String>,
    /// Who drew it, on the same terms as `authors`.
    pub artists: Vec<String>,
    pub genres: Vec<String>,
    pub media: Vec<String>,
    pub statuses: Vec<String>,
    /// UNREAD, IN_PROGRESS, READ.
    pub read_statuses: Vec<String>,
    pub languages: Vec<String>,
    pub publishers: Vec<String>,
}

impl SeriesFilter {
    pub fn is_empty(&self) -> bool {
        self.ids.is_empty()
            && self.works.is_empty()
            && self.universes.is_empty()
            && self.authors.is_empty()
            && self.artists.is_empty()
            && self.genres.is_empty()
            && self.media.is_empty()
            && self.statuses.is_empty()
            && self.read_statuses.is_empty()
            && self.languages.is_empty()
            && self.publishers.is_empty()
    }

    /// Just this one series, by id.
    pub fn of(id: impl Into<String>) -> Self {
        SeriesFilter {
            ids: vec![id.into()],
            ..Default::default()
        }
    }
}

/// How a list of series is ordered.
///
/// An universe, and how many ways through it it declares.
///
/// Answered apart from the series it holds: a universe is a shelf and not a thing to read,
/// and a client listing them wants their names, not four hundred editions.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct UniverseDto {
    pub id: String,
    pub name: String,
    /// Zero for a universe that declares none, which is most of them.
    pub order_count: i64,
}

/// One named way through a universe.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ReadingOrderDto {
    /// The id the file declares, not the row's — an order is addressed by what its author
    /// called it, and that survives a rescan where a derived id need not.
    pub id: String,
    pub name: String,
    /// Exactly one order of a universe carries this, or none does.
    #[serde(skip_serializing_if = "is_false")]
    pub default: bool,
    pub steps: Vec<ReadingStepDto>,
}

/// A stretch of one work, at this point of the order.
#[derive(Debug, Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ReadingStepDto {
    pub work_id: String,
    /// The work's name, so a client can draw the step without a second request per step.
    pub work: String,
    /// `CHAPTER`, `VOLUME`, or absent for the whole work.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub unit: Option<String>,
    /// The edition a VOLUME range is counted in — `seriesId` here is what `/series` calls an
    /// id, because an edition is what that route answers with. Absent on a CHAPTER range,
    /// whose numbers identify the same story in every edition.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub series_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub series: Option<String>,
    /// Inclusive, and open at either end: absent `from` is the beginning, absent `to` is the
    /// current end and whatever is added after it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub from: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub to: Option<f64>,
}

/// Ordering happens in SQL rather than after the fact, because a page of fifty out of a
/// thousand is only the right fifty if the database did the sorting.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub enum SeriesSort {
    /// Universe, then work, then edition — how a shelf reads.
    #[default]
    Name,
    /// What last received a volume, newest first. Adding one tome to a series a reader
    /// already owns is an arrival on this shelf: ordering on the *first* volume's date
    /// instead left that series exactly where it was, which is not what "récent" means to
    /// anyone watching a collection grow.
    Added,
    /// The longest first.
    Volumes,
    /// When a volume of this series was last read. The one order that says where a reader
    /// left off across the whole shelf, which no count and no arrival date stands in for.
    Read,
}

/// The direction is orthogonal to the criterion on the wire. When it is absent, each
/// criterion keeps its familiar direction: names A–Z, dates newest first, counts largest
/// first. Older clients therefore keep the shelf they already know.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SortDirection {
    Ascending,
    Descending,
}

impl SortDirection {
    pub fn of(value: Option<&str>, sort: SeriesSort) -> Self {
        match value
            .map(str::trim)
            .unwrap_or_default()
            .to_ascii_lowercase()
            .as_str()
        {
            "asc" => SortDirection::Ascending,
            "desc" => SortDirection::Descending,
            _ => sort.natural_direction(),
        }
    }

    /// The word SQLite reads. Here rather than at each `ORDER BY`, so that the two places
    /// that build one cannot disagree about which way `Descending` is.
    pub fn sql(self) -> &'static str {
        match self {
            SortDirection::Ascending => "ASC",
            SortDirection::Descending => "DESC",
        }
    }
}

impl SeriesSort {
    /// Unknown values fall back to `Name` rather than failing: a client sending a sort this
    /// server has not heard of should get a shelf, not an error.
    pub fn of(value: Option<&str>) -> Self {
        match value
            .map(str::trim)
            .unwrap_or_default()
            .to_ascii_lowercase()
            .as_str()
        {
            "added" => SeriesSort::Added,
            "volumes" => SeriesSort::Volumes,
            "read" => SeriesSort::Read,
            _ => SeriesSort::Name,
        }
    }

    pub fn natural_direction(self) -> SortDirection {
        match self {
            SeriesSort::Name => SortDirection::Ascending,
            SeriesSort::Added | SeriesSort::Volumes | SeriesSort::Read => SortDirection::Descending,
        }
    }

    /// The `ORDER BY` for a shelf, with the direction where it belongs.
    ///
    /// One arm per criterion and not one per pair. Written as eight, it hid the rule it was
    /// following: the direction turns the *leading* term and nothing else. « Ajout récent »
    /// reversed still reads its ties by name, A to Z, because a tie is not part of what you
    /// asked to reverse — and that was invisible in eight arms where only two characters
    /// differed between halves.
    pub fn sql(self, direction: SortDirection) -> String {
        let way = direction.sql();
        match self {
            // COLLATE LEAF and not the default: SQLite's own collations are ASCII, so an
            // accented initial sorted past Z and a French shelf ran A, B, … Z, À, É. See
            // `store::db::name_order` — an accent keeps its letter's place, digits come
            // first. Name is the one criterion whose ties are part of the answer, so the
            // direction runs through all of it.
            SeriesSort::Name => format!(
                "COALESCE(u.name, '') COLLATE LEAF {way}, w.name COLLATE LEAF {way}, \
                 COALESCE(e.name, '') COLLATE LEAF {way}, e.id {way}"
            ),
            // `IS NULL` first, always ascending: a series nobody has added to or read is
            // last whichever way the rest runs, rather than first half the time.
            SeriesSort::Added => format!(
                "last_added_at IS NULL, last_added_at {way}, w.name COLLATE LEAF ASC, e.id ASC"
            ),
            // Never opened counts as read at the beginning of time, so the unread follow the
            // oldest reading and the order reversed opens on them. Pinned to the far end, they
            // stayed last both ways: « la plus ancienne » showed the one series read first, and
            // a shelf of a hundred unread looked as if it had left them out. Search already
            // read them so (`search_order`), and the two lists disagreed about one sort.
            SeriesSort::Read => {
                format!("COALESCE(last_read_at, 0) {way}, w.name COLLATE LEAF ASC, e.id ASC")
            }
            SeriesSort::Volumes => {
                format!("entry_count {way}, w.name COLLATE LEAF ASC, e.id ASC")
            }
        }
    }
}

fn is_false(value: &bool) -> bool {
    !*value
}

pub(crate) fn is_zero(value: &i64) -> bool {
    *value == 0
}

/// Nought, for a count that is a fraction of a volume rather than a number of them.
///
/// Compared against a tolerance and not against zero: the sum of a few ratios lands on
/// 0.0000000001 as easily as on nought, and a field that is « absent at zero » must not
/// reappear because arithmetic drifted.
fn is_nought(value: &f64) -> bool {
    value.abs() < 1e-9
}

fn is_unread(value: &str) -> bool {
    value == UNREAD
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
