//! Serving HTTPS with nothing in front.
//!
//! The clients pin the fingerprint rather than trusting a public authority, so the two
//! things that matter are that the pair survives a restart unchanged — a fingerprint that
//! moved would lock every client out — and that the key is not readable by the machine at
//! large.

mod common;
use common::logging;

use leaf_server::net::tls::{observe, Presented, Tls};

#[tokio::test]
async fn a_pair_is_generated_once_and_then_kept() {
    logging();
    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("tls/leaf.crt");
    let key = dir.path().join("tls/leaf.key");
    let hosts = vec!["leaf.local".to_string(), "127.0.0.1".to_string()];

    let first = Tls::of(&certificate, &key, &hosts)
        .await
        .expect("first start");
    assert!(certificate.exists() && key.exists());
    assert_eq!(
        95,
        first.fingerprint.len(),
        "a SHA-256 printed as 32 colon-separated bytes"
    );

    let again = Tls::of(&certificate, &key, &hosts).await.expect("restart");
    // A restart that generated a new certificate would silently lock out every client that
    // had pinned the old one.
    assert_eq!(first.fingerprint, again.fingerprint);
}

#[tokio::test]
#[cfg(unix)]
async fn the_key_is_readable_by_its_owner_and_nobody_else() {
    use std::os::unix::fs::PermissionsExt;

    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    let key = dir.path().join("leaf.key");
    Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("generating");

    // This is what replaced the keystore's password: on Unix a private key is guarded by
    // its mode, and there is then nothing to configure, lose, or leave in an environment
    // variable.
    let mode = std::fs::metadata(&key).unwrap().permissions().mode();
    assert_eq!(0o600, mode & 0o777, "the key must not be world-readable");
}

/// And a key that is already there is closed too.
///
/// `OpenOptions::mode` is honoured only when the file is created, so rewriting a key left at
/// 0644 by an earlier version, restored from a backup or made by hand kept it at 0644 — and
/// this module's whole argument for having no password is that the mode does the guarding.
/// Generation is reached whenever the certificate is missing, which is exactly when a key
/// can already be sitting there.
#[tokio::test]
#[cfg(unix)]
async fn a_key_left_open_by_something_else_is_closed_when_it_is_rewritten() {
    use leaf_server::net::tls::reachable_by_others;
    use std::os::unix::fs::PermissionsExt;

    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    let key = dir.path().join("leaf.key");
    std::fs::write(&key, b"whatever was here before").unwrap();

    // Not staged: the write above already leaves the key reachable by others under the
    // umask this runs with (0664 under the usual 0002). But the mode a write lands at is the
    // umask's choice, not this test's, and a restrictive umask (0077) would create the key
    // already closed — the assertion below would then pass with `close_private` never
    // having done anything, a test that is green for the wrong reason. Asserted rather than
    // assumed, so that machine fails loudly instead.
    let before = std::fs::metadata(&key).unwrap().permissions().mode() & 0o777;
    assert!(
        reachable_by_others(before),
        "the key must start reachable by others or this test proves nothing: {before:04o}"
    );

    Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("generating");

    let mode = std::fs::metadata(&key).unwrap().permissions().mode();
    assert_eq!(0o600, mode & 0o777, "the key must not be world-readable");
}

/// And the far commoner case: a key sitting beside a certificate that is already there.
///
/// The repair above only ran on the path that generates, and generating happens once. Every
/// start after it takes the branch that reads the pair straight through, so a key left at
/// 0644 stayed at 0644 for the life of the deployment — and the module's whole argument for
/// having no password is that the mode does the guarding. It was true on first boot and
/// nowhere else.
#[tokio::test]
#[cfg(unix)]
async fn a_key_left_open_beside_a_certificate_that_exists_is_closed_on_the_way_in() {
    use leaf_server::net::tls::reachable_by_others;
    use std::os::unix::fs::PermissionsExt;

    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    let key = dir.path().join("leaf.key");
    let first = Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("generating");

    // What an earlier version left, or a restore, or a copy by hand: the same key, at a mode
    // this server did not choose. Not staged with a chmod: `write_private` already wrote
    // this file once at its own fixed 0600, and a chmod on top would pass even under a
    // umask that makes the write below land closed on its own, proving nothing about
    // `close_private`. Removed and rewritten instead — `std::fs::write` on a path that
    // already exists keeps that path's mode, the same "the open's mode is honoured only on
    // creation" rule this module's own doc comment names, so only a fresh creation is
    // actually subject to the umask.
    let bytes = std::fs::read(&key).unwrap();
    std::fs::remove_file(&key).unwrap();
    std::fs::write(&key, &bytes).unwrap();
    let before = std::fs::metadata(&key).unwrap().permissions().mode() & 0o777;
    assert!(
        reachable_by_others(before),
        "the key must start reachable by others or this test proves nothing: {before:04o}"
    );

    let again = Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("restart");

    let mode = std::fs::metadata(&key).unwrap().permissions().mode();
    assert_eq!(0o600, mode & 0o777, "the key must not be world-readable");
    // And it is still the same pair: closing a key must never be a way of quietly issuing a
    // new one, which would lock out every client that had pinned the old fingerprint.
    assert_eq!(first.fingerprint, again.fingerprint);
}

/// A key closed tighter than this server writes is not a key that was left open.
///
/// The check asked whether the mode *was* 0600, which is not what the sentence above it
/// promises: what it promises is that nobody but the owner can reach the file. A key an
/// operator had deliberately made read-only failed that equality, so the server announced
/// that it had been readable by the machine at large — told somebody to issue a new one and
/// re-pin every client over nothing — and then chmod'ed it back to 0600, which on a 0400 key
/// hands back the write bit. A false alarm and a real loosening, from one comparison.
#[tokio::test]
#[cfg(unix)]
async fn a_key_shut_tighter_than_this_server_writes_is_left_exactly_as_it_is() {
    use std::os::unix::fs::PermissionsExt;

    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    let key = dir.path().join("leaf.key");
    let first = Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("generating");

    std::fs::set_permissions(&key, std::fs::Permissions::from_mode(0o400)).unwrap();

    let again = Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("restart");

    let mode = std::fs::metadata(&key).unwrap().permissions().mode();
    assert_eq!(
        0o400,
        mode & 0o777,
        "stricter than 0600 is not a mode to repair"
    );
    assert_eq!(first.fingerprint, again.fingerprint);
}

#[tokio::test]
async fn a_certificate_that_does_not_match_its_key_is_refused_at_startup() {
    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    let key = dir.path().join("leaf.key");
    Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .expect("generating");

    // A second pair, and then the halves swapped: the kind of thing that happens when two
    // certificates are copied by hand.
    let other_certificate = dir.path().join("other.crt");
    let other_key = dir.path().join("other.key");
    Tls::of(&other_certificate, &other_key, &["leaf.local".to_string()])
        .await
        .expect("generating a second");
    std::fs::copy(&other_key, &key).unwrap();

    // Said at startup rather than at the first connection, which is where a mismatch would
    // otherwise show up: as a handshake failure on the client, with nothing in the log.
    assert!(Tls::of(&certificate, &key, &["leaf.local".to_string()])
        .await
        .is_err());
}

#[tokio::test]
async fn the_fingerprint_for_a_link_is_sixty_four_lowercase_hex_digits() {
    let dir = tempfile::tempdir().unwrap();
    let tls = Tls::of(
        &dir.path().join("leaf.crt"),
        &dir.path().join("leaf.key"),
        &["leaf.local".to_string()],
    )
    .await
    .expect("generating");

    assert_eq!(64, tls.fingerprint_hex.len());
    assert!(
        tls.fingerprint_hex
            .chars()
            .all(|c| c.is_ascii_digit() || ('a'..='f').contains(&c)),
        "{}",
        tls.fingerprint_hex
    );
    // The same digest as the one the log has always printed, written the way a link carries
    // it: a link pasted with colons and capitals would be two forms of one fingerprint.
    assert_eq!(
        tls.fingerprint.replace(':', "").to_lowercase(),
        tls.fingerprint_hex
    );
}

#[tokio::test]
async fn observing_a_self_signed_server_answers_its_fingerprint() {
    let dir = tempfile::tempdir().unwrap();
    let tls = Tls::of(
        &dir.path().join("leaf.crt"),
        &dir.path().join("leaf.key"),
        &["127.0.0.1".to_string()],
    )
    .await
    .expect("generating");

    // Handed the listener rather than a port number, so nothing else can take the port
    // between finding it and serving on it.
    let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let port = listener.local_addr().unwrap().port();
    // tokio takes over a socket only once it is non-blocking, and says so with a panic.
    listener.set_nonblocking(true).unwrap();
    let server = axum_server::from_tcp_rustls(listener, tls.config.clone())
        .unwrap()
        .serve(axum::Router::new().into_make_service());
    tokio::spawn(server);

    // `observe` blocks, and the server it observes runs on this same runtime.
    let seen = tokio::task::spawn_blocking(move || observe("127.0.0.1", port))
        .await
        .unwrap();
    assert_eq!(Presented::Pinned(tls.fingerprint_hex.clone()), seen);
}

#[test]
fn observing_a_closed_port_says_it_is_unreachable() {
    let port = {
        let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        listener.local_addr().unwrap().port()
    };
    match observe("127.0.0.1", port) {
        Presented::Unreachable(why) => assert!(!why.is_empty()),
        other => panic!("a closed port presents nothing, got {other:?}"),
    }
}

#[tokio::test]
async fn a_key_that_cannot_be_written_leaves_no_certificate_behind() {
    logging();
    let dir = tempfile::tempdir().unwrap();
    let certificate = dir.path().join("leaf.crt");
    // The key's path is a folder: writing it fails, and the certificate — which is what says
    // a pair exists — must not be there to claim otherwise.
    let key = dir.path().join("key-is-a-folder");
    std::fs::create_dir(&key).unwrap();
    let hosts = vec!["leaf.local".to_string()];
    assert!(Tls::of(&certificate, &key, &hosts).await.is_err());
    assert!(!certificate.exists());
}
