//! Configured through the environment, and from nowhere else.
//!
//! One place to look when a server is behaving oddly, and one thing for a unit file to set.
//! Nothing here reads a configuration file: a setting that can arrive by two routes is a
//! setting somebody will change in the wrong one.

use std::env;
use std::path::PathBuf;

pub struct Config {
    /// The root that is read and written.
    pub library: PathBuf,
    /// Transfers in flight. Must sit on the library's filesystem: committing an import is
    /// a rename, instant and atomic. On another volume it would be a multi-gigabyte copy,
    /// and neither of those two things.
    pub inbox: PathBuf,
    /// Resized pages, disposable.
    pub cache: PathBuf,
    /// The index, rebuildable.
    pub db: PathBuf,
    /// Where each personal library keeps its sealed objects, one folder per profile. Only what
    /// is sealed lives here: copying it is a backup that opens with the password or the recovery
    /// key, and with nothing else.
    pub personal: PathBuf,
    /// Where the common library's sealed objects are, once `library encrypt` has made it so: the
    /// objects, their directory, the envelopes beside them (`keys.leaf`) and, in `inbox/`, the
    /// import staging and the journals. A library that was never sealed has nothing here.
    pub sealed: PathBuf,
    /// Let a sealed library's rendered pages (its images, in the clear) be kept on the disk where
    /// the system has no memory-backed folder (`/dev/shm`). Off: such a library is not opened.
    pub sealed_cache_on_disk: bool,
    /// A folder the application and the server share, for the short path.
    pub drop: Option<PathBuf>,
    /// Read `X-Forwarded-For`. Only correct behind a proxy that sets it.
    pub trust_proxy: bool,
    /// The ceiling on a single upload.
    pub max_upload_bytes: u64,
    /// Serving HTTPS directly, for the case where nothing sits in front.
    pub tls_certificate: Option<PathBuf>,
    pub tls_key: Option<PathBuf>,
    pub tls_hosts: Vec<String>,
    pub host: String,
    pub port: u16,
    /// The address as the clients type it, scheme and port included. Changes nothing about
    /// where the server listens: links are made from it, and behind a proxy or a tunnel it is
    /// the only address a client can reach.
    pub public_url: Option<String>,
    /// Where to ask, once a day, whether a newer release exists (`net::updates`); `None` when
    /// `LEAF_UPDATE_CHECK` turns the check off.
    pub update_url: Option<String>,
    /// What was set and could not be used, one sentence each, for the log at start: a setting
    /// that falls back in silence is one nobody learns was wrong (a port typed `80 80` served
    /// on 8081 and the unit file looked right).
    pub ignored: Vec<String>,
}

impl Config {
    pub fn from_env() -> Self {
        Self::read(|name| env::var(name).ok())
    }

    /// Every setting, from wherever they come.
    ///
    /// `from_env` reads the process environment; a test reads whatever it likes. The two
    /// are the same code, because a defaulting rule that only the real environment can
    /// exercise is a rule nothing checks — and every value below has one.
    pub fn read(get: impl Fn(&str) -> Option<String>) -> Self {
        let get = |name: &str| get(name).filter(|v| !v.is_empty());
        let path = |name: &str| get(name).map(PathBuf::from);
        let library = path("LEAF_LIBRARY").unwrap_or_else(|| PathBuf::from("library"));
        let mut ignored = Vec::new();
        let beside = |name: &str| {
            library
                .parent()
                .unwrap_or_else(|| std::path::Path::new("."))
                .join(name)
        };
        // A key with no certificate is read by nothing: the pair is served only when both are named,
        // and the server went on to make a self-signed one of its own beside the index.
        if get("LEAF_TLS_KEY").is_some() && get("LEAF_TLS_CERT").is_none() {
            ignored.push(
                "LEAF_TLS_KEY is ignored without LEAF_TLS_CERT: name the certificate too, or the \
                 server makes a self-signed pair of its own"
                    .to_string(),
            );
        }
        Config {
            inbox: path("LEAF_INBOX").unwrap_or_else(|| beside("inbox")),
            cache: path("LEAF_CACHE").unwrap_or_else(|| beside("cache")),
            db: path("LEAF_DB").unwrap_or_else(|| PathBuf::from("data/leaf.sqlite")),
            personal: path("LEAF_PERSONAL").unwrap_or_else(|| beside("personal")),
            sealed: path("LEAF_SEALED").unwrap_or_else(|| beside("sealed")),
            drop: path("LEAF_DROP"),
            sealed_cache_on_disk: matches!(
                get("LEAF_SEALED_CACHE_ON_DISK")
                    .unwrap_or_default()
                    .to_lowercase()
                    .as_str(),
                "1" | "true" | "yes"
            ),
            trust_proxy: matches!(
                get("LEAF_TRUST_PROXY")
                    .unwrap_or_default()
                    .to_lowercase()
                    .as_str(),
                "1" | "true" | "yes"
            ),
            // A typo is not a licence: `LEAF_MAX_UPLOAD_MB=99999999999999` wrapped round to a few
            // megabytes in a release build and stopped a debug one with a panic, and saturated it
            // became a ceiling of no size at all. Past [`MOST_MEGABYTES`] the value is ignored like
            // any other that cannot be read, and the startup log says so.
            max_upload_bytes: megabytes(&get, "LEAF_MAX_UPLOAD_MB", 2048, &mut ignored)
                * 1024
                * 1024,
            tls_certificate: path("LEAF_TLS_CERT"),
            // Beside the certificate unless it is named: two paths for one thing is two
            // chances to configure half of it.
            tls_key: path("LEAF_TLS_KEY")
                .or_else(|| path("LEAF_TLS_CERT").map(|c| c.with_extension("key"))),
            tls_hosts: get("LEAF_TLS_HOSTS")
                .map(|v| {
                    v.split(',')
                        .map(str::trim)
                        .filter(|h| !h.is_empty())
                        .map(str::to_string)
                        .collect()
                })
                .unwrap_or_default(),
            // Loopback by default. A server run straight on a desktop has no business
            // being reachable from the rest of the house, and a warning is not a
            // protection. Binding wider is a thing the unit file says out loud.
            host: get("LEAF_HOST").unwrap_or_else(|| "127.0.0.1".into()),
            port: number(&get, "LEAF_PORT", 8081, &mut ignored),
            public_url: get("LEAF_PUBLIC_URL"),
            update_url: crate::net::updates::wanted(get("LEAF_UPDATE_CHECK").as_deref()).then(
                || get("LEAF_UPDATE_URL").unwrap_or_else(|| crate::net::updates::RELEASES.into()),
            ),
            library,
            ignored,
        }
    }
}

/// A numeric setting, or `default` when it is absent — and, said in `ignored`, when it is there
/// and is not a number of the kind the field holds.
/// The largest ceiling, in megabytes, that a setting may name: one tebibyte. Far past any file or
/// cache this server will meet, and small enough that the product in bytes cannot overflow.
pub const MOST_MEGABYTES: u64 = 1 << 20;

fn megabytes(
    get: &impl Fn(&str) -> Option<String>,
    name: &str,
    default: u64,
    ignored: &mut Vec<String>,
) -> u64 {
    let read = number(get, name, default, ignored);
    if read > MOST_MEGABYTES {
        ignored.push(format!(
            "{name}={read} is past the {MOST_MEGABYTES} megabytes a ceiling may name, so {default} is used"
        ));
        return default;
    }
    read
}

fn number<T: std::str::FromStr + std::fmt::Display>(
    get: &impl Fn(&str) -> Option<String>,
    name: &str,
    default: T,
    ignored: &mut Vec<String>,
) -> T {
    match get(name) {
        None => default,
        Some(typed) => typed.parse().unwrap_or_else(|_| {
            ignored.push(format!(
                "{name}={typed} is not a number this setting can hold, so {default} is used"
            ));
            default
        }),
    }
}
