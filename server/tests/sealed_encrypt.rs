//! `library encrypt` and what follows it: a library in the clear becomes objects, the server
//! starts closed on it, a device opens it, and a restart needs nothing typed.

mod common;

use std::path::{Path, PathBuf};
use std::sync::Arc;

use axum::body::Body;
use axum::http::{Request, StatusCode};
use leaf_server::api::pages::Pages;
use leaf_server::api::routes::{router, AppState};
use leaf_server::boot::open_index;
use leaf_server::cli::{rotate, seal};
use leaf_server::config::Config;
use leaf_server::crypto::keys::{Kind, MasterKey, RecoveryKey};
use leaf_server::crypto::objects::Store;
use leaf_server::metadata::sidecars::EntryJson;
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::devices::Devices;
use leaf_server::store::personal::{Libraries, Phase, COMMON};
use leaf_server::store::Db;
use tower::ServiceExt;

use common::{archive_bytes, json_body, request};

const NOW: i64 = 1_790_000_000_000;

fn volume(work: &str, number: f64) -> Vec<u8> {
    archive_bytes(Some(&EntryJson {
        leaf: Some(1),
        work: Some(work.into()),
        number: Some(number),
        ..Default::default()
    }))
}

struct Home {
    dir: tempfile::TempDir,
    config: Config,
}

impl Home {
    /// A library in the clear, scanned, with a device linked to it.
    fn clear() -> (Home, String) {
        common::logging();
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().to_path_buf();
        let config = Config::read(|name| match name {
            "LEAF_LIBRARY" => Some(root.join("library").display().to_string()),
            "LEAF_DB" => Some(root.join("data/leaf.sqlite").display().to_string()),
            "LEAF_SEALED" => Some(root.join("sealed").display().to_string()),
            // Windows has no folder in memory for the pages: the operator says the disk will do.
            "LEAF_SEALED_CACHE_ON_DISK" if cfg!(windows) => Some("1".into()),
            _ => None,
        });
        std::fs::create_dir_all(config.library.join("Bleach")).unwrap();
        std::fs::create_dir_all(config.db.parent().unwrap()).unwrap();
        std::fs::write(
            config.library.join("Bleach/Tome 1.cbz"),
            volume("Bleach", 1.0),
        )
        .unwrap();
        std::fs::write(
            config.library.join("Bleach/Tome 2.cbz"),
            volume("Bleach", 2.0),
        )
        .unwrap();
        let db = Arc::new(Db::open(&config.db).unwrap());
        Scanner::new(Arc::clone(&db), true)
            .scan(std::slice::from_ref(&config.library))
            .unwrap();
        let key = Devices::new(Arc::clone(&db))
            .enroll("tablette", NOW)
            .unwrap()
            .unwrap()
            .key;
        (Home { dir, config }, key)
    }

    fn db(&self) -> Arc<Db> {
        Arc::new(Db::open(&self.config.db).unwrap())
    }

    /// The server as `main` builds it, started on whatever the files say.
    fn started(&self) -> Started {
        let (db, commune) = open_index(&self.config).unwrap();
        let pages = Pages::new(
            Arc::clone(&db),
            commune.cache().unwrap_or(&self.config.cache).to_path_buf(),
            85,
            64 * 1024 * 1024,
        );
        let state = AppState::with_pages(Arc::clone(&db), common::keys(), pages)
            .with_cache_on_disk(self.config.sealed_cache_on_disk)
            .with_library(vec![self.config.library.clone()], true)
            .with_personal(self.config.personal.clone())
            .with_import(
                &self.dir.path().join("inbox"),
                &self.config.library,
                None,
                4 * 1024,
            )
            .with_commune(commune, true, None);
        Started { state }
    }

    /// The command, in order, with the key it showed.
    fn encrypt(&self) -> String {
        let db = self.db();
        let (master, recovery) = seal::prepare().unwrap();
        seal::start(&db, &self.config.sealed, &master, &recovery, NOW).unwrap();
        let done = seal::seal_files(&master, &self.config.library, &self.config.sealed).unwrap();
        // The two volumes, and the sidecars the scan wrote beside them.
        assert!(done.files >= 2, "{done:?}");
        seal::finish(&db, &self.config.library, &self.config.sealed, NOW).unwrap();
        recovery.show()
    }
}

struct Started {
    state: AppState,
}

impl Started {
    async fn send(&self, request: Request<Body>) -> (StatusCode, serde_json::Value) {
        let response = router(self.state.clone()).oneshot(request).await.unwrap();
        let status = response.status();
        let bytes = http_body_util::BodyExt::collect(response.into_body())
            .await
            .unwrap()
            .to_bytes();
        (status, serde_json::from_slice(&bytes).unwrap_or_default())
    }

    async fn get(&self, uri: &str, key: &str) -> (StatusCode, serde_json::Value) {
        self.send(request("GET", uri, key).body(Body::empty()).unwrap())
            .await
    }

    /// Asks until the library has stopped saying it is opening.
    async fn get_when_open(&self, uri: &str, key: &str) -> (StatusCode, serde_json::Value) {
        for _ in 0..200 {
            let (status, body) = self.get(uri, key).await;
            if status != StatusCode::SERVICE_UNAVAILABLE {
                return (status, body);
            }
            tokio::time::sleep(std::time::Duration::from_millis(50)).await;
        }
        panic!("the library never finished opening");
    }
}

fn contains(file: &Path, word: &[u8]) -> bool {
    // A file that is not there holds nothing (the WAL and the shared memory come and go); any other
    // failure to read is a failure of the test, not "no title found".
    match std::fs::read(file) {
        Ok(bytes) => bytes.windows(word.len()).any(|w| w == word),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => false,
        Err(e) => panic!("reading {}: {e}", file.display()),
    }
}

fn state_files(config: &Config) -> Vec<PathBuf> {
    ["", "-wal", "-shm"]
        .iter()
        .map(|suffix| PathBuf::from(format!("{}{suffix}", config.db.display())))
        .collect()
}

#[test]
fn encrypting_leaves_the_clear_tree_aside_and_no_title_in_the_state_file() {
    let (home, _) = Home::clear();
    assert!(state_files(&home.config)
        .iter()
        .any(|f| contains(f, b"Bleach")));

    home.encrypt();

    assert!(
        home.config.db.is_file(),
        "the state file is there to be read, or \"no title in it\" proves nothing"
    );
    assert!(!home.config.library.exists());
    assert!(home
        .dir
        .path()
        .join("library.clear/Bleach/Tome 1.cbz")
        .is_file());
    for file in state_files(&home.config) {
        assert!(
            !contains(&file, b"Bleach"),
            "{} says a title",
            file.display()
        );
    }
    let objects = std::fs::read_dir(home.config.sealed.join("objects"))
        .unwrap()
        .count();
    assert!(objects >= 2);
    let libraries = Libraries::new(home.db());
    assert_eq!(Phase::Sealed, libraries.common_phase().unwrap());
    assert!(home.config.sealed.join("keys.leaf").is_file());
}

#[test]
fn encrypting_refuses_while_the_clear_drop_box_holds_a_file() {
    let (home, _) = Home::clear();
    let inbox = home.dir.path().join("inbox");
    // No folder, or an empty one: nothing to lose.
    seal::check_inbox_is_empty(&inbox).unwrap();
    std::fs::create_dir_all(&inbox).unwrap();
    seal::check_inbox_is_empty(&inbox).unwrap();

    std::fs::write(inbox.join("half-sent.cbz"), b"x").unwrap();
    let refused = seal::check_inbox_is_empty(&inbox).unwrap_err().to_string();
    assert!(refused.contains("is not empty"), "{refused}");
}

#[test]
fn a_cut_encryption_refuses_to_serve_and_is_resumed_by_the_same_steps() {
    let (home, _) = Home::clear();
    let db = home.db();
    let (master, recovery) = seal::prepare().unwrap();
    seal::start(&db, &home.config.sealed, &master, &recovery, NOW).unwrap();

    let refused = open_index(&home.config).err().expect("it must not start");
    assert!(
        format!("{refused:#}").contains("library encrypt"),
        "{refused:#}"
    );

    // The key typed back is what opens the resume, and a wrong one does not.
    assert!(seal::resume_key(&db, "0000-0000").is_err());
    let again = seal::resume_key(&db, &recovery.show()).unwrap();
    let done = seal::seal_files(&again, &home.config.library, &home.config.sealed).unwrap();
    let (sealed, kept) = (done.files, done.kept);
    assert!(sealed >= 2 && kept == 0, "{done:?}");
    // And a second pass, as after a cut in the middle, keeps what is already there.
    let done = seal::seal_files(&again, &home.config.library, &home.config.sealed).unwrap();
    assert_eq!((0, sealed), (done.files, done.kept));
    seal::finish(&db, &home.config.library, &home.config.sealed, NOW).unwrap();
    open_index(&home.config).expect("sealed, it starts");
}

#[tokio::test]
async fn a_sealed_library_is_closed_until_the_recovery_key_and_then_opens_by_itself() {
    let (home, tablet) = Home::clear();
    let recovery = home.encrypt();

    let server = home.started();
    // Closed: what is the server's own answers, what reads the library waits.
    let (status, _) = server.get("/health", &tablet).await;
    assert_eq!(StatusCode::OK, status);
    let (status, libraries) = server.get("/libraries", &tablet).await;
    assert_eq!(StatusCode::OK, status);
    assert_eq!("locked", libraries["libraries"][0]["state"], "{libraries}");
    let (status, _) = server.get("/series", &tablet).await;
    assert_eq!(
        StatusCode::LOCKED,
        status,
        "no envelope yet: the recovery key"
    );

    // An old key reads, and there is nothing to read until a device opens the library; a key
    // nobody holds is the door's to refuse, not the library's to call locked.
    let (status, _) = server.get("/series", common::READ_ONLY).await;
    assert_eq!(StatusCode::LOCKED, status);
    let (status, _) = server.get("/series", "no-such-key-at-all").await;
    assert_eq!(StatusCode::FORBIDDEN, status);

    // A wrong key opens nothing and the right one starts the opening.
    let wrong = RecoveryKey::generate().unwrap().show();
    let (status, _) = server
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": wrong})))
                .unwrap(),
        )
        .await;
    assert_eq!(StatusCode::UNAUTHORIZED, status);
    let (status, _) = server
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": recovery})))
                .unwrap(),
        )
        .await;
    assert_eq!(StatusCode::ACCEPTED, status);

    let (status, shelf) = server.get_when_open("/series", &tablet).await;
    assert_eq!(StatusCode::OK, status, "{shelf}");
    assert_eq!(1, shelf["items"].as_array().map_or(0, Vec::len), "{shelf}");

    // The device that typed the key now has an envelope of its own.
    let libraries = Libraries::new(Arc::clone(&server.state.db));
    assert!(libraries
        .envelopes(COMMON)
        .unwrap()
        .iter()
        .any(|e| e.kind == Kind::Device));
}

#[tokio::test]
async fn a_restart_opens_on_the_first_request_of_a_device_that_has_an_envelope() {
    let (home, tablet) = Home::clear();
    let recovery = home.encrypt();

    let first = home.started();
    first
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": recovery})))
                .unwrap(),
        )
        .await;
    let (_, shelf) = first.get_when_open("/series", &tablet).await;
    let series = shelf["items"][0]["id"].as_str().unwrap().to_string();
    let entry: String = first
        .state
        .db
        .read(|cx| cx.query_one("SELECT id FROM entry ORDER BY id", [], |r| r.get(0)))
        .unwrap()
        .expect("a volume");
    let (status, _) = first
        .send(
            request("PATCH", &format!("/entries/{entry}/progress"), &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"finished": true})))
                .unwrap(),
        )
        .await;
    assert_eq!(StatusCode::OK, status);
    first.state.commune.shut(&first.state.db);
    drop(first);

    // Another process: nothing typed, and what it reads is what was.
    let second = home.started();
    let (status, _) = second.get("/series", &tablet).await;
    assert_eq!(
        StatusCode::SERVICE_UNAVAILABLE,
        status,
        "the device's envelope opened it, and it is being built"
    );
    let (status, shelf) = second.get_when_open("/series", &tablet).await;
    assert_eq!(StatusCode::OK, status, "{shelf}");
    assert_eq!(series, shelf["items"][0]["id"].as_str().unwrap());
    let (status, place) = second
        .get(&format!("/entries/{entry}/progress"), &tablet)
        .await;
    assert_eq!(StatusCode::OK, status, "{place}");
    assert_eq!(true, place["finished"], "{place}");
    let (status, _) = second.get(&format!("/entries/{entry}/file"), &tablet).await;
    assert_eq!(StatusCode::OK, status);
}

#[tokio::test]
async fn a_device_linked_after_the_library_was_sealed_is_given_its_envelope_once_it_is_open() {
    let (home, tablet) = Home::clear();
    let recovery = home.encrypt();
    let server = home.started();
    server
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": recovery})))
                .unwrap(),
        )
        .await;
    server.get_when_open("/series", &tablet).await;

    let phone = Devices::new(Arc::clone(&server.state.db))
        .enroll("téléphone", NOW)
        .unwrap()
        .unwrap();
    let (status, _) = server.get("/series", &phone.key).await;
    assert_eq!(StatusCode::OK, status, "open, so any device reads it");
    let libraries = Libraries::new(Arc::clone(&server.state.db));
    let held = libraries
        .envelopes(COMMON)
        .unwrap()
        .into_iter()
        .any(|e| e.kind == Kind::Device && e.holder == phone.device.id);
    assert!(held, "the first request of the phone sealed its envelope");
}

#[tokio::test]
async fn a_device_that_leaves_takes_its_envelope_with_it() {
    let (home, tablet) = Home::clear();
    let recovery = home.encrypt();
    let server = home.started();
    server
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": recovery})))
                .unwrap(),
        )
        .await;
    server.get_when_open("/series", &tablet).await;
    let libraries = Libraries::new(Arc::clone(&server.state.db));
    let held = |l: &Libraries| {
        l.envelopes(COMMON)
            .unwrap()
            .iter()
            .filter(|e| e.kind == Kind::Device)
            .count()
    };
    assert_eq!(1, held(&libraries));

    let (status, _) = server
        .send(
            request("DELETE", "/device", &tablet)
                .body(Body::empty())
                .unwrap(),
        )
        .await;
    assert!(status.is_success(), "{status}");
    assert_eq!(0, held(&libraries));
}

impl Home {
    /// The first half of `library rotate`: the new key drawn, `<sealed>.next` made. Returns the
    /// old key, the new one and the new recovery key as it was shown.
    fn rotation_begun(&self, old_recovery: &str) -> (MasterKey, MasterKey, String) {
        let old = seal::resume_key(&self.db(), old_recovery).unwrap();
        let (new, recovery) = seal::prepare().unwrap();
        rotate::start(&self.config.sealed, &new, &recovery).unwrap();
        (old, new, recovery.show())
    }

    /// The whole command, in order.
    fn rotate(&self, old_recovery: &str) -> String {
        let (old, new, recovery) = self.rotation_begun(old_recovery);
        rotate::copy(&old, &new, &self.config.sealed).unwrap();
        rotate::commit(&self.db(), &self.config.sealed).unwrap();
        recovery
    }

    /// What a file of the library says under `key`: its path and its digest, in order.
    fn listed(&self, folder: &Path, key: &MasterKey) -> Vec<(String, String)> {
        Store::open(folder, key)
            .unwrap()
            .list()
            .into_iter()
            .map(|(path, item)| (path, item.digest))
            .collect()
    }
}

fn why_it_does_not_start(config: &Config) -> Option<String> {
    match open_index(config) {
        Ok(_) => None,
        Err(e) => Some(e.to_string()),
    }
}

#[tokio::test]
async fn rotating_gives_the_library_a_new_key_and_every_file_comes_with_it() {
    let (home, tablet) = Home::clear();
    let first = home.encrypt();

    // A device opens the library, so there is an envelope of its own to lose; and the drop box
    // holds something, which is sealed under the same key.
    let session = home.started();
    session
        .send(
            request("POST", "/libraries/common/unlock", &tablet)
                .header("content-type", "application/json")
                .body(json_body(serde_json::json!({"recoveryKey": first})))
                .unwrap(),
        )
        .await;
    session.get_when_open("/series", &tablet).await;
    drop(session);
    assert!(Libraries::new(home.db())
        .envelopes(COMMON)
        .unwrap()
        .iter()
        .any(|e| e.kind == Kind::Device));
    let old = seal::resume_key(&home.db(), &first).unwrap();
    Store::open(&home.config.sealed.join("inbox"), &old)
        .unwrap()
        .put("deposit/half.cbz", &mut &b"half a volume"[..], 7)
        .unwrap();
    let before = home.listed(&home.config.sealed, &old);
    let before_inbox = home.listed(&home.config.sealed.join("inbox"), &old);
    assert!(before.len() >= 2 && before_inbox.len() == 1);

    let second = home.rotate(&first);

    // The old key opens nothing that is served; the new one opens everything, as it was.
    let sealed = &home.config.sealed;
    assert!(!rotate::pending(sealed));
    assert!(Store::open(sealed, &old).is_err());
    let new = seal::resume_key(&home.db(), &second).unwrap();
    assert_eq!(before, home.listed(sealed, &new));
    assert_eq!(before_inbox, home.listed(&sealed.join("inbox"), &new));
    assert!(seal::resume_key(&home.db(), &first).is_err());
    let libraries = Libraries::new(home.db());
    assert!(libraries
        .envelopes(COMMON)
        .unwrap()
        .iter()
        .all(|e| e.kind == Kind::Recovery));

    // The old tree is kept, and still opens with the old key.
    let retired = rotate::retired_of(sealed);
    assert_eq!(before, home.listed(&retired, &old));
    // No object is the same file on the disk under two keys.
    let names = |folder: &Path| -> Vec<String> {
        let mut found: Vec<String> = std::fs::read_dir(folder.join("objects"))
            .unwrap()
            .flatten()
            .flat_map(|d| std::fs::read_dir(d.path()).unwrap().flatten())
            .map(|f| f.file_name().to_string_lossy().into_owned())
            .collect();
        found.sort();
        found
    };
    let (now, then) = (names(sealed), names(&retired));
    assert!(now.iter().all(|n| !then.contains(n)), "{now:?} {then:?}");

    // And a server opens it by the new recovery key, then gives the device an envelope again.
    let server = home.started();
    let (status, _) = server.get("/series", &tablet).await;
    assert_eq!(StatusCode::LOCKED, status);
    for (typed, wanted) in [
        (&first, StatusCode::UNAUTHORIZED),
        (&second, StatusCode::ACCEPTED),
    ] {
        let (status, _) = server
            .send(
                request("POST", "/libraries/common/unlock", &tablet)
                    .header("content-type", "application/json")
                    .body(json_body(serde_json::json!({"recoveryKey": typed})))
                    .unwrap(),
            )
            .await;
        assert_eq!(wanted, status);
    }
    let (status, shelf) = server.get_when_open("/series", &tablet).await;
    assert_eq!(StatusCode::OK, status, "{shelf}");
    assert_eq!(1, shelf["items"].as_array().map_or(0, Vec::len), "{shelf}");
    assert!(Libraries::new(Arc::clone(&server.state.db))
        .envelopes(COMMON)
        .unwrap()
        .iter()
        .any(|e| e.kind == Kind::Device));
}

#[test]
fn a_rotation_cut_before_the_copy_refuses_to_serve_and_is_resumed_by_the_same_steps() {
    let (home, _) = Home::clear();
    let first = home.encrypt();
    let sealed = &home.config.sealed;
    let (old, _, second) = home.rotation_begun(&first);
    let before = home.listed(sealed, &old);

    assert!(rotate::pending(sealed));
    let refused = why_it_does_not_start(&home.config).expect("a half rotation must not serve");
    assert!(refused.contains("library rotate"), "{refused}");

    // A wrong new key does not open what was begun; the right one does, and the old key is
    // still the one the index knows.
    let wrong = RecoveryKey::generate().unwrap().show();
    assert!(rotate::new_key(sealed, &wrong).is_err());
    let new = rotate::new_key(sealed, &second).unwrap();
    let old_again = seal::resume_key(&home.db(), &first).unwrap();
    assert!(!rotate::switched(&home.db(), sealed).unwrap());
    let copied = rotate::copy(&old_again, &new, sealed).unwrap();
    assert!(copied.files >= 2 && copied.kept == 0, "{copied:?}");
    // Run again, nothing is sealed twice: it is checked and kept.
    let again = rotate::copy(&old_again, &new, sealed).unwrap();
    assert_eq!((0, copied.files), (again.files, again.kept));
    rotate::commit(&home.db(), sealed).unwrap();

    assert!(why_it_does_not_start(&home.config).is_none());
    assert_eq!(before, home.listed(sealed, &new));
}

#[test]
fn a_rotation_cut_after_the_copy_only_swaps_the_folders() {
    let (home, _) = Home::clear();
    let first = home.encrypt();
    let sealed = &home.config.sealed;
    let (old, new, _) = home.rotation_begun(&first);
    rotate::copy(&old, &new, sealed).unwrap();
    // The index took the new envelopes and the process died before a folder moved.
    let held = Libraries::new(home.db());
    held.replace_envelopes(
        COMMON,
        &leaf_server::crypto::keysfile::read(&rotate::next_of(sealed), COMMON)
            .unwrap()
            .unwrap(),
    )
    .unwrap();
    assert!(rotate::switched(&home.db(), sealed).unwrap());
    assert!(why_it_does_not_start(&home.config).is_some());

    // And a cut between the two renames: the old tree is aside, the new one not yet in place.
    std::fs::rename(sealed, rotate::retired_of(sealed)).unwrap();
    assert!(why_it_does_not_start(&home.config).is_some());

    rotate::commit(&home.db(), sealed).unwrap();
    assert!(why_it_does_not_start(&home.config).is_none());
    assert!(Store::open(sealed, &new).is_ok());
    assert!(Store::open(&rotate::retired_of(sealed), &old).is_ok());
}

#[test]
fn a_rotation_does_not_begin_over_the_tree_a_previous_one_left() {
    let (home, _) = Home::clear();
    let first = home.encrypt();
    let sealed = &home.config.sealed;
    home.rotate(&first);
    let again = seal::prepare().unwrap();
    let refused = rotate::start(sealed, &again.0, &again.1)
        .unwrap_err()
        .to_string();
    assert!(refused.contains("already exists"), "{refused}");
    assert!(!rotate::pending(sealed), "nothing was written");
}

#[test]
fn a_rotated_tree_is_counted_from_nothing_where_the_old_one_was_counted() {
    let (home, _) = Home::clear();
    let first = home.encrypt();
    let libraries = Libraries::new(home.db());
    libraries.anchor(COMMON).keep(1_000_000);
    let until = std::time::Instant::now() + std::time::Duration::from_secs(10);
    while libraries.generation(COMMON).unwrap() < 1_000_000 {
        assert!(std::time::Instant::now() < until, "never kept");
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    home.rotate(&first);
    assert_eq!(
        0,
        libraries.generation(COMMON).unwrap(),
        "the new tree is the old one sealed again, and would be refused as older"
    );
}
