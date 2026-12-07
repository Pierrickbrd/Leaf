//! The endpoints, and the shapes they answer with.

pub mod bulk_import;
pub mod cache_budget;
pub mod canonical;
pub mod changes;
pub mod commune;
pub mod cover_choice;
pub mod dto;
pub mod erase;
pub mod flight;
pub mod folders;
pub mod format;
pub mod intake;
pub mod keys;
pub mod libraries;
pub mod linking;
pub mod local_drop;
pub mod pages;
pub mod profiles;
pub mod progress;
pub mod records;
pub mod reimport;
pub mod relocate;
pub mod renames;
pub mod routes;
pub mod scope;
pub mod throttle;

/// Whether an id of an import or of a file waiting is made of nothing a path could be: letters,
/// digits and underscores. Both are folders named for it, so it is what keeps one from naming
/// another place.
pub(crate) fn is_plain_id(id: &str) -> bool {
    id.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
}

/// A fault in the request rather than in the server.
///
/// Carried inside an `anyhow::Error` like anything else and pulled back out at the edge —
/// in one place rather than in every handler. A malformed request is
/// the caller's problem, and it has to come back as a 400 carrying JSON rather than as an
/// internal error that says nothing.
#[derive(Debug, thiserror::Error)]
#[error("{0}")]
pub struct Invalid(pub String);

/// A thing that is not there: an import that expired, a series that was renamed. Not a
/// fault in the request, and not a server failure either.
#[derive(Debug, thiserror::Error)]
#[error("{0}")]
pub struct Absent(pub String);

/// What was asked cannot be done to the library as it is now, and nothing was changed: a
/// name taken by a file that is not the library's, a disk that will not take a rename. A
/// `409`, with the reason said in words a person can act on.
#[derive(Debug, thiserror::Error)]
#[error("{0}")]
pub struct Conflict(pub String);

pub fn conflict(what: impl Into<String>) -> anyhow::Error {
    anyhow::Error::new(Conflict(what.into()))
}

pub fn invalid(what: impl Into<String>) -> anyhow::Error {
    anyhow::Error::new(Invalid(what.into()))
}

pub fn absent(what: impl Into<String>) -> anyhow::Error {
    anyhow::Error::new(Absent(what.into()))
}
