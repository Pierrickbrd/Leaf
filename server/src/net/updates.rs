//! Whether a newer release of Leaf exists, asked once a day and said to the principal profile.
//!
//! A server installed once and forgotten keeps its flaws for ever: nobody looks at a release
//! page for a program that works. So the server asks — the latest release's address, which
//! GitHub answers `/releases/latest` with as a redirect to its tag. Not the API: it counts
//! sixty calls an hour per address, which a household behind one address could share with
//! anything else that asks. The request carries nothing but the server's own version, in its
//! `User-Agent`.
//!
//! `LEAF_UPDATE_CHECK=off` turns it off. `LEAF_UPDATE_URL` points it elsewhere, which is how
//! the tests and a mirror do it; plain http is accepted there only, since what comes back is
//! a version number shown to a person, never something run.

use std::io::{Read, Write};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use anyhow::{anyhow, bail, Context, Result};

/// Where the latest release is asked for.
pub const RELEASES: &str = "https://github.com/Pierrickbrd/Leaf/releases/latest";

/// How often: a release a day late is no harm, and a request a day is nobody's load.
pub const EVERY: Duration = Duration::from_secs(24 * 60 * 60);

/// How long one attempt may take, connecting and reading.
const PATIENCE: Duration = Duration::from_secs(10);

/// The newest release this server has heard of, when it is newer than itself.
#[derive(Clone, Default)]
pub struct Updates {
    newer: Arc<Mutex<Option<String>>>,
}

impl Updates {
    /// The version to offer, or `None` when this server is the latest it knows of.
    pub fn newer(&self) -> Option<String> {
        self.newer.lock().ok().and_then(|held| held.clone())
    }

    /// Records what the latest release is, keeping it only when it is newer than `current`.
    pub fn heard(&self, latest: &str, current: &str) {
        if let Ok(mut held) = self.newer.lock() {
            *held = newer_than(latest, current).then(|| latest.to_string());
        }
    }
}

/// `MAJOR.MINOR.PATCH`, as the tags are written (`v` dropped); anything else is no version.
fn parts(version: &str) -> Option<(u64, u64, u64)> {
    let mut each = version.trim().trim_start_matches('v').split('.');
    let parsed = (
        each.next()?.parse().ok()?,
        each.next()?.parse().ok()?,
        each.next()?.parse().ok()?,
    );
    each.next().is_none().then_some(parsed)
}

/// Whether `latest` is a later release than `current`. A version either cannot read is not
/// later: a server is never told to update to something it cannot name.
pub fn newer_than(latest: &str, current: &str) -> bool {
    matches!((parts(latest), parts(current)), (Some(l), Some(c)) if l > c)
}

/// The version a release's address names: `…/releases/tag/v1.2.3` is `1.2.3`.
pub fn version_of(location: &str) -> Option<String> {
    let tag = location.trim().trim_end_matches('/').rsplit('/').next()?;
    let (major, minor, patch) = parts(tag)?;
    Some(format!("{major}.{minor}.{patch}"))
}

/// Asks `url` once and reads the version out of where it redirects to.
pub fn ask(url: &str, current: &str) -> Result<String> {
    let (https, rest) = if let Some(rest) = url.strip_prefix("https://") {
        (true, rest)
    } else if let Some(rest) = url.strip_prefix("http://") {
        (false, rest)
    } else {
        bail!("{url} is not an http(s) address");
    };
    let (authority, path) = rest
        .split_once('/')
        .map_or((rest, "/".to_string()), |(a, p)| (a, format!("/{p}")));
    let default_port = if https { 443 } else { 80 };
    // An IPv6 address is written in brackets, and its own colons are not a port's: split at the
    // last colon, `http://[::1]` read `[:` as the host and `1]` as a port that is not one.
    let (host, port) = if let Some(bracketed) = authority.strip_prefix('[') {
        let (host, after) = bracketed
            .split_once(']')
            .ok_or_else(|| anyhow!("{url}: a bracket is not closed"))?;
        match after.strip_prefix(':') {
            Some(port) => (host, port.parse().context("the port")?),
            None => (host, default_port),
        }
    } else {
        match authority.rsplit_once(':') {
            Some((host, port)) => (host, port.parse().context("the port")?),
            None => (authority, default_port),
        }
    };
    let request = format!(
        "GET {path} HTTP/1.1\r\nHost: {authority}\r\nUser-Agent: leaf-server/{current}\r\n\
         Accept: text/html\r\nConnection: close\r\n\r\n"
    );

    use std::net::ToSocketAddrs;
    let address = (host, port)
        .to_socket_addrs()?
        .next()
        .ok_or_else(|| anyhow!("{host} resolves to no address"))?;
    let socket = std::net::TcpStream::connect_timeout(&address, PATIENCE)?;
    socket.set_read_timeout(Some(PATIENCE))?;
    socket.set_write_timeout(Some(PATIENCE))?;

    // The head of the answer is all that is read: a redirect has no body worth having, and a
    // server that sends one for ever is not read for ever.
    let mut head = Vec::new();
    let mut read_head = |stream: &mut dyn ReadWrite| -> Result<()> {
        stream.write_all(request.as_bytes())?;
        let mut byte = [0u8; 1];
        while !head.ends_with(b"\r\n\r\n") {
            if head.len() > 16 * 1024 || stream.read(&mut byte)? == 0 {
                break;
            }
            head.push(byte[0]);
        }
        Ok(())
    };
    if https {
        let provider = Arc::new(rustls::crypto::ring::default_provider());
        let mut roots = rustls::RootCertStore::empty();
        roots.add_parsable_certificates(rustls_native_certs::load_native_certs().certs);
        let config = rustls::ClientConfig::builder_with_provider(provider)
            .with_safe_default_protocol_versions()?
            .with_root_certificates(roots)
            .with_no_client_auth();
        let name = rustls::pki_types::ServerName::try_from(host.to_string())?;
        let connection = rustls::ClientConnection::new(Arc::new(config), name)?;
        let mut stream = rustls::StreamOwned::new(connection, socket);
        read_head(&mut stream)?;
    } else {
        let mut stream = socket;
        read_head(&mut stream)?;
    }

    let head = String::from_utf8_lossy(&head);
    let mut lines = head.split("\r\n");
    let status = lines.next().unwrap_or_default();
    if !status
        .split_whitespace()
        .nth(1)
        .is_some_and(|c| c.starts_with('3'))
    {
        bail!("{url} answered '{status}' rather than pointing at a release");
    }
    let location = lines
        .filter_map(|line| line.split_once(':'))
        .find(|(name, _)| name.trim().eq_ignore_ascii_case("location"))
        .map(|(_, value)| value.trim())
        .ok_or_else(|| anyhow!("{url} pointed nowhere"))?;
    version_of(location).ok_or_else(|| anyhow!("{location} names no release"))
}

trait ReadWrite: Read + Write {}
impl<T: Read + Write> ReadWrite for T {}

/// Whether the check is wanted: anything but `off` (or `0`, `false`, `no`) leaves it on.
pub fn wanted(setting: Option<&str>) -> bool {
    !matches!(
        setting.map(|s| s.trim().to_ascii_lowercase()).as_deref(),
        Some("off" | "0" | "false" | "no")
    )
}

/// Asks now and then every [`EVERY`], for as long as the server runs. A failed attempt is a
/// line in the log and nothing else: no network, no update offered.
pub fn watch(updates: Updates, url: String, current: &'static str) {
    tokio::spawn(async move {
        loop {
            let asked = url.clone();
            match tokio::task::spawn_blocking(move || ask(&asked, current)).await {
                Ok(Ok(latest)) => {
                    updates.heard(&latest, current);
                    if let Some(newer) = updates.newer() {
                        tracing::info!(version = %newer, "A newer release of Leaf is available");
                    }
                }
                Ok(Err(e)) => tracing::debug!(error = %e, "could not ask for the latest release"),
                Err(e) => tracing::debug!(error = %e, "the update check did not finish"),
            }
            tokio::time::sleep(EVERY).await;
        }
    });
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::net::TcpListener;

    #[test]
    fn a_later_release_is_one_whose_numbers_are_larger_not_whose_text_sorts_after() {
        assert!(newer_than("1.0.10", "1.0.9"));
        assert!(newer_than("v2.0.0", "1.9.9"));
        assert!(!newer_than("1.0.0", "1.0.0"));
        assert!(!newer_than("0.9.0", "1.0.0"));
        // What cannot be read is never offered.
        assert!(!newer_than("1.1", "1.0.0"));
        assert!(!newer_than("1.1.0-rc1", "1.0.0"));
        assert!(!newer_than("latest", "1.0.0"));
    }

    #[test]
    fn the_version_is_the_last_part_of_the_release_address() {
        let tag = "https://github.com/Pierrickbrd/Leaf/releases/tag/v1.2.3";
        assert_eq!(Some("1.2.3".into()), version_of(tag));
        // No release yet: GitHub sends to the list of releases, which names none.
        assert_eq!(
            None,
            version_of("https://github.com/Pierrickbrd/Leaf/releases")
        );
    }

    #[test]
    fn only_a_plain_no_turns_the_check_off() {
        assert!(wanted(None));
        assert!(wanted(Some("on")));
        for off in ["off", "OFF", "0", "false", "no", " off "] {
            assert!(!wanted(Some(off)), "{off}");
        }
    }

    /// One connection, answered with `answer`; hands back what was asked.
    fn answering(answer: &'static str) -> (String, std::thread::JoinHandle<String>) {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("http://{}/releases/latest", listener.local_addr().unwrap());
        let served = std::thread::spawn(move || {
            let (mut socket, _) = listener.accept().unwrap();
            let mut asked = Vec::new();
            let mut byte = [0u8; 1];
            while !asked.ends_with(b"\r\n\r\n") && socket.read(&mut byte).unwrap() == 1 {
                asked.push(byte[0]);
            }
            socket.write_all(answer.as_bytes()).unwrap();
            String::from_utf8(asked).unwrap()
        });
        (url, served)
    }

    #[test]
    fn a_redirect_to_a_tag_names_the_latest_release_and_the_request_carries_only_the_version() {
        let (url, served) = answering(
            "HTTP/1.1 302 Found\r\nlocation: https://example.org/releases/tag/v3.1.4\r\n\r\n",
        );
        assert_eq!("3.1.4", ask(&url, "1.0.0").unwrap());
        let asked = served.join().unwrap();
        assert!(
            asked.starts_with("GET /releases/latest HTTP/1.1\r\n"),
            "{asked}"
        );
        assert!(
            asked.contains("User-Agent: leaf-server/1.0.0\r\n"),
            "{asked}"
        );
    }

    #[test]
    fn an_answer_that_is_not_a_redirect_names_no_release() {
        let (url, served) = answering("HTTP/1.1 200 OK\r\ncontent-length: 0\r\n\r\n");
        assert!(ask(&url, "1.0.0").is_err());
        served.join().unwrap();
    }

    #[test]
    fn hearing_of_a_release_keeps_it_only_when_it_is_newer() {
        let updates = Updates::default();
        updates.heard("1.1.0", "1.0.0");
        assert_eq!(Some("1.1.0".into()), updates.newer());
        // Updated since: the offer goes.
        updates.heard("1.1.0", "1.1.0");
        assert_eq!(None, updates.newer());
    }
}
