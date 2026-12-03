//! The common library, sealed: every route that answers on a disk answers the same here.
//!
//! The library is a store of sealed objects mounted at a path no disk has (`store::vfs`), the
//! index is in memory with the readers' state attached, and the router is the real one. A route
//! that still reaches for `std::fs` fails here, because the path it was given is not a place.

mod common;

use std::path::PathBuf;
use std::sync::Arc;

use axum::body::Body;
use axum::http::{Request, StatusCode};
use http_body_util::BodyExt;
use leaf_server::api::routes::{router, AppState};
use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::objects::Store;
use leaf_server::metadata::sidecars::EntryJson;
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::vfs::{self, Mount};
use leaf_server::store::Db;
use tower::ServiceExt;

use common::{archive_bytes, request, ERASER, IMPORTER, READ_ONLY};

pub struct Sealed {
    pub dir: tempfile::TempDir,
    pub store: Arc<Store>,
    pub aside: Arc<Store>,
    pub db: Arc<Db>,
    pub library: Mount,
    pub inbox: Mount,
}

impl Sealed {
    pub fn open() -> Self {
        common::logging();
        let dir = tempfile::tempdir().unwrap();
        let master = MasterKey::generate().unwrap();
        let store = Arc::new(Store::open(&dir.path().join("sealed"), &master).unwrap());
        let aside = Arc::new(Store::open(&dir.path().join("sealed/inbox"), &master).unwrap());
        let library = vfs::mount(Arc::clone(&store)).unwrap();
        let inbox = vfs::mount(Arc::clone(&aside)).unwrap();
        let db = Arc::new(Db::open_sealed(&dir.path().join("state.sqlite")).unwrap());
        Sealed {
            dir,
            store,
            aside,
            db,
            library,
            inbox,
        }
    }

    pub fn root(&self) -> PathBuf {
        self.library.root().to_path_buf()
    }

    /// A file in the library, as an import would leave it.
    pub fn put(&self, path: &str, bytes: &[u8]) {
        self.store
            .put(path, &mut std::io::Cursor::new(bytes.to_vec()), 1_000)
            .unwrap();
    }

    pub fn has(&self, path: &str) -> bool {
        self.store.get(path).is_some()
    }

    pub fn bytes(&self, path: &str) -> Vec<u8> {
        vfs::read(self.root().join(path)).unwrap()
    }

    pub fn scan(&self) {
        Scanner::new(Arc::clone(&self.db), true)
            .scan(&[self.root()])
            .expect("scanning");
    }

    pub fn state(&self) -> AppState {
        // Windows has no folder in memory for a sealed library's pages: `LEAF_SEALED_CACHE_ON_DISK`.
        AppState::new(Arc::clone(&self.db), common::keys())
            .with_cache_on_disk(cfg!(windows))
            .with_library(vec![self.root()], true)
            .with_import(self.inbox.root(), self.library.root(), None, 4 * 1024)
    }

    pub async fn send(&self, request: Request<Body>) -> (StatusCode, serde_json::Value) {
        let (status, bytes) = self.raw(request).await;
        let json = if bytes.is_empty() {
            serde_json::Value::Null
        } else {
            serde_json::from_slice(&bytes).unwrap_or(serde_json::Value::Null)
        };
        (status, json)
    }

    pub async fn raw(&self, request: Request<Body>) -> (StatusCode, Vec<u8>) {
        let response = router(self.state()).oneshot(request).await.unwrap();
        let status = response.status();
        (
            status,
            response
                .into_body()
                .collect()
                .await
                .unwrap()
                .to_bytes()
                .to_vec(),
        )
    }

    pub fn first(&self, column: &str, table: &str) -> String {
        self.db
            .read(|cx| {
                cx.query_one(&format!("SELECT {column} FROM {table}"), [], |r| {
                    r.get::<_, String>(0)
                })
            })
            .unwrap()
            .expect("a row")
    }
}

pub fn volume(work: &str, number: f64) -> Vec<u8> {
    archive_bytes(Some(&EntryJson {
        leaf: Some(1),
        work: Some(work.into()),
        number: Some(number),
        ..Default::default()
    }))
}

fn a_sealed_series() -> Sealed {
    let sealed = Sealed::open();
    sealed.put("Bleach/Tome 1.cbz", &volume("Bleach", 1.0));
    sealed.put("Bleach/Tome 2.cbz", &volume("Bleach", 2.0));
    sealed.scan();
    sealed
}

#[tokio::test]
async fn a_sealed_library_is_listed_and_read_like_any_other() {
    let sealed = a_sealed_series();
    let (status, body) = sealed
        .send(
            request("GET", "/series", READ_ONLY)
                .body(Body::empty())
                .unwrap(),
        )
        .await;
    assert_eq!(StatusCode::OK, status);
    assert_eq!(1, body["items"].as_array().map_or(0, Vec::len), "{body}");

    let entry = sealed.first("id", "entry");
    let (status, _) = sealed
        .raw(
            request("GET", &format!("/entries/{entry}/pages/0"), READ_ONLY)
                .body(Body::empty())
                .unwrap(),
        )
        .await;
    assert_eq!(
        StatusCode::OK,
        status,
        "a page of a sealed volume is served"
    );
}

fn json(method: &str, uri: &str, key: &str, body: serde_json::Value) -> Request<Body> {
    request(method, uri, key)
        .header("content-type", "application/json")
        .body(common::json_body(body))
        .unwrap()
}

fn nothing(method: &str, uri: &str, key: &str) -> Request<Body> {
    request(method, uri, key).body(Body::empty()).unwrap()
}

#[tokio::test]
async fn a_volume_is_downloaded_from_the_sealed_library() {
    let sealed = a_sealed_series();
    let entry = sealed.first("id", "entry");
    let (status, bytes) = sealed
        .raw(nothing("GET", &format!("/entries/{entry}/file"), READ_ONLY))
        .await;
    assert_eq!(StatusCode::OK, status);
    assert!(bytes.starts_with(b"PK"), "a zip");
}

#[tokio::test]
async fn a_volume_edited_is_rewritten_inside_the_sealed_library() {
    let sealed = a_sealed_series();
    let entry = sealed.first("id", "entry WHERE volume_number = 1");
    let (status, body) = sealed
        .send(json(
            "PATCH",
            &format!("/entries/{entry}"),
            IMPORTER,
            serde_json::json!({"title": "Un titre qui n'y était pas"}),
        ))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    assert_eq!("Un titre qui n'y était pas", body["title"]);
    // Nothing was left beside it, on the disk or in the library.
    let listed: Vec<String> = sealed.store.list().into_iter().map(|(n, _)| n).collect();
    assert_eq!(
        2,
        listed.iter().filter(|n| n.ends_with(".cbz")).count(),
        "{listed:?}"
    );
    assert!(listed.iter().all(|n| !n.contains(".part")), "{listed:?}");
}

#[tokio::test]
async fn a_series_edited_writes_its_sidecar_and_follows_its_title() {
    let sealed = a_sealed_series();
    let series = sealed.first("id", "edition");
    let (status, body) = sealed
        .send(json(
            "PATCH",
            &format!("/series/{series}"),
            IMPORTER,
            serde_json::json!({"title": "BLEACH", "author": "Tite Kubo"}),
        ))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    assert_eq!("Tite Kubo", body["author"]);
    assert!(sealed.has("BLEACH/work.json"), "{:?}", sealed.store.list());
    assert!(!sealed.has("Bleach/Tome 1.cbz"), "the folder moved");
}

#[tokio::test]
async fn a_volume_erased_goes_out_of_the_sealed_library() {
    let sealed = a_sealed_series();
    let entry = sealed.first("id", "entry WHERE volume_number = 2");
    let (status, body) = sealed
        .send(nothing("DELETE", &format!("/entries/{entry}"), ERASER))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    assert!(!sealed.has("Bleach/Tome 2.cbz"));
    assert!(sealed.has("Bleach/Tome 1.cbz"));
}

#[tokio::test]
async fn a_series_erased_goes_out_of_the_sealed_library() {
    let sealed = a_sealed_series();
    let series = sealed.first("id", "edition");
    let (status, body) = sealed
        .send(nothing("DELETE", &format!("/series/{series}"), ERASER))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    // The volumes go and the sidecars stay, as on a disk: a lost `work.json` is not recoverable.
    assert!(!sealed.has("Bleach/Tome 1.cbz") && !sealed.has("Bleach/Tome 2.cbz"));
    assert!(sealed.has("Bleach/work.json"));
    let (status, _) = sealed
        .send(nothing("GET", &format!("/series/{series}"), READ_ONLY))
        .await;
    assert_eq!(StatusCode::NOT_FOUND, status);
}

#[tokio::test]
async fn a_cover_chosen_is_written_into_the_sealed_library_and_forgotten() {
    let sealed = a_sealed_series();
    let entry = sealed.first("id", "entry WHERE volume_number = 1");
    let (status, body) = sealed
        .send(json(
            "PATCH",
            &format!("/entries/{entry}"),
            IMPORTER,
            serde_json::json!({"coverPage": 0}),
        ))
        .await;
    assert!(status.is_success(), "{status} {body}");
    let (status, _) = sealed
        .raw(nothing(
            "DELETE",
            &format!("/entries/{entry}/cover"),
            IMPORTER,
        ))
        .await;
    assert!(status.is_success(), "{status}");
}

#[tokio::test]
async fn a_series_rescanned_by_itself_reads_a_sidecar_written_in_the_library() {
    let sealed = a_sealed_series();
    sealed.put(
        "Bleach/work.json",
        br#"{"leaf":1,"title":"Bleach","author":"Kubo"}"#,
    );
    let series = sealed.first("id", "edition");
    let (status, body) = sealed
        .send(nothing(
            "POST",
            &format!("/series/{series}/rescan"),
            IMPORTER,
        ))
        .await;
    assert!(status.is_success(), "{status} {body}");
    for _ in 0..50 {
        if sealed
            .db
            .read(|cx| {
                Ok(cx
                    .query_one("SELECT 1 FROM work_author", [], |r| r.get::<_, i64>(0))?
                    .is_some())
            })
            .unwrap()
        {
            return;
        }
        tokio::time::sleep(std::time::Duration::from_millis(40)).await;
    }
    panic!("the sidecar was not read");
}

#[tokio::test]
async fn a_file_is_sent_in_pieces_confirmed_and_filed_into_the_sealed_library() {
    let sealed = a_sealed_series();
    let series = sealed.first("id", "edition");
    let bytes = volume("Bleach", 3.0);
    let whole = bytes.len() as u64;
    let half = (whole / 2) as usize;

    let (status, reserved) = sealed
        .send(json(
            "POST",
            "/preflight",
            IMPORTER,
            serde_json::json!({
                "name": "Tome 3.cbz",
                "size": whole,
                "sidecar": serde_json::json!({"leaf": 1, "work": "Bleach", "number": 3.0}).to_string(),
            }),
        ))
        .await;
    assert_eq!(StatusCode::OK, status, "{reserved}");
    let id = reserved["id"].as_str().unwrap().to_string();

    for (from, to) in [(0, half), (half, bytes.len())] {
        let (status, body) = sealed
            .send(
                request("PUT", &format!("/intake/{id}/file"), IMPORTER)
                    .header("content-range", format!("bytes {from}-{}/{whole}", to - 1))
                    .body(Body::from(bytes[from..to].to_vec()))
                    .unwrap(),
            )
            .await;
        assert_eq!(StatusCode::OK, status, "{body}");
    }

    let (status, body) = sealed
        .send(json(
            "POST",
            &format!("/intake/{id}/file"),
            IMPORTER,
            serde_json::json!({"seriesId": series}),
        ))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    // Filed under the library's own name for it, as on a disk, and stamped on the way in.
    assert!(
        sealed.has("Bleach/bleach_tome_003.cbz"),
        "{:?}",
        sealed.store.list()
    );
    assert!(sealed
        .bytes("Bleach/bleach_tome_003.cbz")
        .starts_with(b"PK"));
    // And the staging is gone: nothing of it is left in the second store.
    assert!(
        sealed
            .aside
            .list()
            .into_iter()
            .all(|(n, _)| !n.contains("Tome 3")),
        "{:?}",
        sealed.aside.list()
    );
}

#[tokio::test]
async fn a_file_sent_whole_waits_as_a_proposal_and_is_not_in_the_library_yet() {
    let sealed = a_sealed_series();
    let (status, body) = sealed
        .send(
            request("POST", "/entries", IMPORTER)
                .header("X-Leaf-Name", "Tome 4.cbz")
                .body(Body::from(volume("Bleach", 4.0)))
                .unwrap(),
        )
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    assert_eq!("Bleach", body["read"]["work"], "{body}");
    assert!(!sealed.has("Bleach/Tome 4.cbz"));
}

#[tokio::test]
async fn a_work_moved_into_a_universe_moves_its_sealed_folder() {
    let sealed = Sealed::open();
    sealed.put("Bleach/Tome 1.cbz", &volume("Bleach", 1.0));
    sealed.put(
        "Arran/universe.json",
        "{\"leaf\":1,\"name\":\"Terres d’Arran\"}".as_bytes(),
    );
    sealed.put("Arran/Elfes/Tome 1.cbz", &archive_bytes(None));
    sealed.scan();
    let work = sealed.first("id", "work WHERE name = 'Bleach'");
    let universe = sealed.first("id", "universe");

    let (status, body) = sealed
        .send(json(
            "POST",
            &format!("/works/{work}/move"),
            IMPORTER,
            serde_json::json!({"universeId": universe}),
        ))
        .await;
    assert_eq!(StatusCode::OK, status, "{body}");
    assert_eq!(true, body["moved"]);
    assert!(!sealed.has("Bleach/Tome 1.cbz"));
    assert!(
        sealed
            .store
            .list()
            .iter()
            .any(|(n, _)| n.starts_with("Arran/Bleach/") && n.ends_with(".cbz")),
        "{:?}",
        sealed.store.list()
    );
}

#[test]
fn a_sealed_common_library_is_not_reserved_where_its_pages_could_only_go_to_a_disk() {
    use leaf_server::api::commune::Commune;
    use leaf_server::api::scope::CacheParent;
    let dir = tempfile::tempdir().unwrap();
    let nowhere = dir.path().join("no-shm");
    let refused = Commune::sealed(dir.path(), &CacheParent::at(nowhere.clone(), false))
        .err()
        .expect("refused");
    assert!(
        format!("{refused:#}").contains("no memory-backed folder"),
        "{refused:#}"
    );
    assert!(Commune::sealed(dir.path(), &CacheParent::at(nowhere, true)).is_ok());
    let shm = dir.path().join("shm");
    std::fs::create_dir(&shm).unwrap();
    assert!(Commune::sealed(dir.path(), &CacheParent::at(shm, false)).is_ok());
}
