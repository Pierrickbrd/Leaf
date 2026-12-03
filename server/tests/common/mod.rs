//! The harness the route tests share: a real library on disk, a real index, a real router.
//!
//! One copy, because two would drift — and a fixture that drifts makes two test files
//! disagree about what the server does without either of them being wrong.

#![allow(dead_code)]

use std::io::Write;
use std::sync::Arc;

use axum::body::Body;
use axum::http::{Request, StatusCode};
use http_body_util::BodyExt;
use leaf_server::api::keys::Keys;
use leaf_server::api::routes::{router, AppState};
use leaf_server::metadata::sidecars::{self, EntryJson};
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::devices::Devices;
use leaf_server::store::Db;
use tower::ServiceExt;

pub const READ_ONLY: &str = "1111111111111111";
pub const IMPORTER: &str = "8f3a92c1d4e5b6a7";
/// A key that may erase. Apart from `IMPORTER` on purpose: the tests that check a right is
/// required are only worth anything if some key in the set does not carry it.
pub const ERASER: &str = "c5d6e7f8a9b0c1d2";

pub fn keys() -> Keys {
    Keys::parse(Some(
        "phone:1111111111111111:read  desktop:8f3a92c1d4e5b6a7:read,import  \
         cleaner:c5d6e7f8a9b0c1d2:read,delete",
    ))
    .expect("keys")
}

pub fn jpeg() -> Vec<u8> {
    let mut buffer = image::RgbImage::new(60, 90);
    for (x, y, pixel) in buffer.enumerate_pixels_mut() {
        *pixel = image::Rgb([(x % 256) as u8, (y % 256) as u8, 128]);
    }
    let mut out = std::io::Cursor::new(Vec::new());
    image::DynamicImage::ImageRgb8(buffer)
        .write_to(&mut out, image::ImageFormat::Jpeg)
        .unwrap();
    out.into_inner()
}

pub fn archive_bytes(entry: Option<&EntryJson>) -> Vec<u8> {
    let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
    let options = zip::write::SimpleFileOptions::default();
    zip.start_file::<_, ()>("000.jpg", options).unwrap();
    zip.write_all(&jpeg()).unwrap();
    if let Some(entry) = entry {
        zip.start_file::<_, ()>("entry.json", options).unwrap();
        zip.write_all(&sidecars::write(entry).unwrap()).unwrap();
    }
    zip.finish().unwrap().into_inner()
}

/// A picture no other `coloured_jpeg` is, so that two pages served are told apart by their
/// bytes and not by trusting their names.
pub fn coloured_jpeg(seed: u8) -> Vec<u8> {
    let mut buffer = image::RgbImage::new(60, 90);
    for (x, y, pixel) in buffer.enumerate_pixels_mut() {
        *pixel = image::Rgb([seed.wrapping_mul(80), (x % 256) as u8, (y % 256) as u8]);
    }
    let mut out = std::io::Cursor::new(Vec::new());
    image::DynamicImage::ImageRgb8(buffer)
        .write_to(&mut out, image::ImageFormat::Jpeg)
        .unwrap();
    out.into_inner()
}

/// An archive of `pages` different pages, `entry.json` first.
pub fn archive_of_pages(entry: &EntryJson, pages: u8) -> Vec<u8> {
    let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
    let options = zip::write::SimpleFileOptions::default();
    for seed in 0..pages {
        zip.start_file::<_, ()>(format!("{seed:03}.jpg"), options)
            .unwrap();
        zip.write_all(&coloured_jpeg(seed)).unwrap();
    }
    zip.start_file::<_, ()>("entry.json", options).unwrap();
    zip.write_all(&sidecars::write(entry).unwrap()).unwrap();
    zip.finish().unwrap().into_inner()
}

pub struct Server {
    pub dir: tempfile::TempDir,
    pub db: Arc<Db>,
    pub drop: Option<std::path::PathBuf>,
    pub trust_proxy: bool,
}

/// Turns the server's own logging on, once per test binary.
///
/// Without a subscriber every `tracing::warn!` short-circuits before it evaluates its
/// arguments, so the lines that say what went wrong are never run — and the one thing a
/// test of an error path should be sure of is that the report of it works.
pub fn logging() {
    static ONCE: std::sync::Once = std::sync::Once::new();
    ONCE.call_once(|| {
        let _ = tracing_subscriber::fmt()
            .with_test_writer()
            .with_max_level(tracing::Level::DEBUG)
            .try_init();
    });
}

impl Server {
    pub fn new() -> Self {
        logging();
        let dir = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(dir.path().join("library")).unwrap();
        std::fs::create_dir_all(dir.path().join("inbox")).unwrap();
        let db = Arc::new(Db::open(&dir.path().join("index.sqlite")).unwrap());
        Server {
            dir,
            db,
            drop: None,
            trust_proxy: false,
        }
    }

    pub fn library(&self) -> std::path::PathBuf {
        self.dir.path().join("library")
    }

    pub fn state(&self) -> AppState {
        // Windows has no folder in memory for a sealed library's pages: `LEAF_SEALED_CACHE_ON_DISK`.
        AppState::new(Arc::clone(&self.db), keys())
            .with_cache_on_disk(cfg!(windows))
            .with_library(vec![self.library()], true)
            .trusting_proxy(self.trust_proxy)
            .with_personal(self.dir.path().join("personal"))
            .with_import(
                &self.dir.path().join("inbox"),
                &self.library(),
                self.drop.clone(),
                4 * 1024,
            )
    }

    /// Links a device the way `leaf-server device enroll` does, and hands back its key.
    pub fn linked_device(&self, name: &str) -> String {
        let now = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_millis() as i64;
        Devices::new(Arc::clone(&self.db))
            .enroll(name, now)
            .expect("enrolling")
            .expect("a linked device")
            .key
    }

    pub fn scan(&self) {
        Scanner::new(Arc::clone(&self.db), true)
            .scan(&[self.library()])
            .expect("scanning");
    }

    pub fn series(&self) -> String {
        self.db
            .read(|cx| cx.query_one("SELECT id FROM edition", [], |r| r.get::<_, String>(0)))
            .unwrap()
            .expect("a series")
    }

    pub async fn send(&self, request: Request<Body>) -> (StatusCode, serde_json::Value) {
        self.send_to(self.state(), request).await
    }

    /// Through one router, so that state a test wants to survive between calls — the
    /// throttle, which counts — actually does.
    pub async fn send_to(
        &self,
        state: AppState,
        request: Request<Body>,
    ) -> (StatusCode, serde_json::Value) {
        let response = router(state).oneshot(request).await.expect("a response");
        let status = response.status();
        let bytes = response.into_body().collect().await.unwrap().to_bytes();
        let json = if bytes.is_empty() {
            serde_json::Value::Null
        } else {
            serde_json::from_slice(&bytes).unwrap_or(serde_json::Value::Null)
        };
        (status, json)
    }
}

pub fn request(method: &str, uri: &str, key: &str) -> axum::http::request::Builder {
    Request::builder()
        .method(method)
        .uri(uri)
        .header("X-Leaf-Key", key)
}

pub fn json_body(value: serde_json::Value) -> Body {
    Body::from(serde_json::to_vec(&value).unwrap())
}

/// Closes `path` to writers, for a test that needs a folder or a file it cannot write to.
///
/// `Permissions::set_readonly` is the portable API: it is documented to clear the write bit
/// for every class (`chmod a-w`) rather than replace the mode outright, so this cannot hand
/// back a mode looser than the one already there — the mistake a literal `from_mode` risks
/// the moment the starting mode is not the one somebody assumed.
pub fn read_only(path: &std::path::Path) {
    let mut permissions = std::fs::metadata(path).unwrap().permissions();
    permissions.set_readonly(true);
    std::fs::set_permissions(path, permissions).unwrap();
}

/// The inverse of [`read_only`], and the only reason it exists: a directory closed by
/// `read_only` is a directory its `TempDir` cannot walk to delete on drop, and this is what
/// a test calls once its assertions are done so cleanup does not fail silently and leave the
/// mess for the next run.
///
/// Not `set_readonly(false)`: clippy refuses that call outright, because on Unix it grants
/// the write bit to every class rather than to the owner alone — a directory `read_only`
/// left at 0555 would come back at 0777, world-writable, which is the exact shape of finding
/// this whole rewrite exists to stop creating. Restoring the owner's three bits is both
/// enough for this process to walk and delete a tree it owns and, for a directory `read_only`
/// closed, an exact inverse: 0o555 or 0o000 both come back able to be read, written and
/// entered by the owner and touched by nobody else.
pub fn writable(path: &std::path::Path) {
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let mut permissions = std::fs::metadata(path).unwrap().permissions();
        let mode = permissions.mode() | 0o700;
        permissions.set_mode(mode);
        std::fs::set_permissions(path, permissions).unwrap();
    }
    // Windows has one read-only attribute and no classes to grant it to.
    #[cfg(windows)]
    {
        let mut permissions = std::fs::metadata(path).unwrap().permissions();
        #[allow(clippy::permissions_set_readonly_false)]
        permissions.set_readonly(false);
        std::fs::set_permissions(path, permissions).unwrap();
    }
}

/// A work whose edition has a folder and a file of its own — the other half of the model,
/// where the edition is declared rather than implied by the volumes sitting beside work.json.
pub fn a_named_edition(server: &Server) {
    let folder = server.library().join("Bleach/Perfect Edition");
    std::fs::create_dir_all(&folder).unwrap();
    std::fs::write(
        server.library().join("Bleach/work.json"),
        br#"{"leaf":1,"title":"Bleach"}"#,
    )
    .unwrap();
    std::fs::write(
        folder.join("edition.json"),
        br#"{"leaf":1,"name":"Perfect Edition"}"#,
    )
    .unwrap();
    std::fs::write(
        folder.join("Tome 1.cbz"),
        archive_bytes(Some(&EntryJson {
            leaf: Some(1),
            work: Some("Bleach".into()),
            number: Some(1.0),
            ..Default::default()
        })),
    )
    .unwrap();
    server.scan();
}

pub fn a_volume(server: &Server) {
    let folder = server.library().join("Bleach");
    std::fs::create_dir_all(&folder).unwrap();
    std::fs::write(
        folder.join("Tome 1.cbz"),
        archive_bytes(Some(&EntryJson {
            leaf: Some(1),
            work: Some("Bleach".into()),
            number: Some(1.0),
            ..Default::default()
        })),
    )
    .unwrap();
    server.scan();
}

impl Server {
    /// What a route answers with, as the bytes it sent and the tag that goes with them.
    pub async fn bytes(&self, uri: &str, held: Option<&str>) -> (StatusCode, Vec<u8>, String) {
        let mut asked = request("GET", uri, READ_ONLY);
        if let Some(held) = held {
            asked = asked.header("If-None-Match", held);
        }
        let response = router(self.state())
            .oneshot(asked.body(Body::empty()).unwrap())
            .await
            .expect("a response");
        let status = response.status();
        let tag = response
            .headers()
            .get(axum::http::header::ETAG)
            .and_then(|v| v.to_str().ok())
            .unwrap_or_default()
            .to_string();
        let bytes = response.into_body().collect().await.unwrap().to_bytes();
        (status, bytes.to_vec(), tag)
    }

    /// The ETag one route hands out, for the test that asks for it again.
    pub async fn tagged(&self, uri: &str) -> Option<String> {
        let response = router(self.state())
            .oneshot(request("GET", uri, READ_ONLY).body(Body::empty()).unwrap())
            .await
            .expect("a response");
        response
            .headers()
            .get(axum::http::header::ETAG)
            .and_then(|v| v.to_str().ok())
            .map(str::to_string)
    }

    /// One entry's id, for the routes that take one.
    pub fn entry(&self) -> String {
        self.db
            .read(|cx| cx.query_one("SELECT id FROM entry", [], |r| r.get::<_, String>(0)))
            .unwrap()
            .expect("an entry")
    }
}

/// Whether `path` is the server's alone: `0700` for a folder and `0600` for a file on Unix; on
/// Windows, the protected access list `private` sets — the system, the administrators and the
/// owner, nothing inherited — read as SDDL, which no language of the system translates.
pub fn private_to_owner(path: &std::path::Path) -> bool {
    let folder = path.is_dir();
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let mode = std::fs::metadata(path).unwrap().permissions().mode() & 0o777;
        mode == if folder { 0o700 } else { 0o600 }
    }
    #[cfg(windows)]
    {
        // The list, and the account this test runs as: the third entry names it by its SID.
        // Through the environment: after `-Command`, an argument is more command, not `$args`.
        let said = std::process::Command::new("powershell")
            .args([
                "-NoProfile",
                "-Command",
                "(Get-Acl -LiteralPath $env:LEAF_ACL_OF).Sddl; \
                 [Security.Principal.WindowsIdentity]::GetCurrent().User.Value",
            ])
            .env("LEAF_ACL_OF", path)
            // Inherited from a PowerShell 7 shell, the module path hides Windows PowerShell's
            // own `Get-Acl`, which then says nothing at all.
            .env_remove("PSModulePath")
            .output()
            .unwrap();
        let said = String::from_utf8_lossy(&said.stdout).into_owned();
        let mut lines = said.lines();
        let (sddl, me) = (
            lines.next().unwrap_or(""),
            lines.next().unwrap_or("").trim(),
        );
        let dacl = sddl.trim().split("D:").nth(1).unwrap_or_default();
        let flags = if folder { "OICI" } else { "" };
        // The service's own account is the system, which SDDL writes as SY.
        // And the built-in administrator, the account a CI runner is, as LA.
        let me = if me == "S-1-5-18" {
            "SY"
        } else if me.starts_with("S-1-5-21-") && me.ends_with("-500") {
            "LA"
        } else {
            me
        };
        let wanted = format!("P(A;{flags};FA;;;SY)(A;{flags};FA;;;BA)(A;{flags};FA;;;{me})");
        if dacl != wanted {
            // A list read in another order or with another account says which, rather than false.
            eprintln!("{}: {sddl} — wanted {wanted}", path.display());
        }
        dacl == wanted
    }
}
