//! What an archive said the last time is not asked of it again: the index of a personal library is
//! rebuilt at every opening, and opening every archive through a decryption was most of the wait.

mod common;

use std::path::Path;
use std::sync::Arc;

use leaf_server::metadata::sidecars::EntryJson;
use leaf_server::scan::readings::Readings;
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::Db;

fn entry() -> EntryJson {
    serde_json::from_str(r#"{"leaf":1,"title":"Artic Nation","number":2}"#).unwrap()
}

fn library(dir: &Path) -> std::path::PathBuf {
    let folder = dir.join("Blacksad");
    std::fs::create_dir_all(&folder).unwrap();
    let file = folder.join("Tome 2.cbz");
    std::fs::write(&file, common::archive_of_pages(&entry(), 12)).unwrap();
    file
}

fn pages(db: &Db) -> Vec<(i64, String, Option<i64>, Option<i64>)> {
    db.read(|cx| {
        cx.query(
            "SELECT number, entry_name, width, height FROM page ORDER BY number",
            [],
            |r| {
                Ok((
                    r.get::<_, i64>(0)?,
                    r.get::<_, String>(1)?,
                    r.get::<_, Option<i64>>(2)?,
                    r.get::<_, Option<i64>>(3)?,
                ))
            },
        )
    })
    .unwrap()
}

fn titles(db: &Db) -> Vec<String> {
    db.read(|cx| cx.query("SELECT title FROM entry", [], |r| r.get(0)))
        .unwrap()
}

fn scanned(root: &Path, readings: Option<Arc<Readings>>) -> Arc<Db> {
    let db = Arc::new(Db::open_memory().unwrap());
    let mut scanner = Scanner::new(Arc::clone(&db), true);
    if let Some(readings) = readings {
        scanner = scanner.with_readings(readings);
    }
    scanner.scan(&[root.to_path_buf()]).unwrap();
    db
}

#[test]
fn an_opening_that_uses_the_readings_builds_the_index_the_archives_would_have() {
    let dir = tempfile::tempdir().unwrap();
    library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    let first = scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = kept
        .to_bytes(true)
        .expect("a first reading is something to write");

    let again = scanned(
        dir.path(),
        Some(Arc::new(Readings::load(dir.path(), &written))),
    );
    let plain = scanned(dir.path(), None);
    assert_eq!(12, pages(&plain).len());
    assert_eq!(pages(&plain), pages(&again));
    assert_eq!(pages(&first), pages(&again));
    assert_eq!(titles(&plain), titles(&again));
    assert_eq!(vec!["Artic Nation".to_string()], titles(&again));
}

#[test]
fn an_archive_of_the_same_size_and_date_is_not_opened_again() {
    let dir = tempfile::tempdir().unwrap();
    let file = library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = kept.to_bytes(true).unwrap();

    // Same length, same date, nothing in it that can be read: opened, this archive is an error.
    let modified = std::fs::metadata(&file).unwrap().modified().unwrap();
    let size = std::fs::metadata(&file).unwrap().len() as usize;
    std::fs::write(&file, vec![0u8; size]).unwrap();
    std::fs::File::options()
        .write(true)
        .open(&file)
        .unwrap()
        .set_modified(modified)
        .unwrap();

    let db = scanned(
        dir.path(),
        Some(Arc::new(Readings::load(dir.path(), &written))),
    );
    assert_eq!(
        12,
        pages(&db).len(),
        "the readings answered, the archive was not asked"
    );
    let unasked = scanned(dir.path(), None);
    assert!(
        pages(&unasked).is_empty(),
        "without them the same file reads as nothing"
    );
}

#[test]
fn an_archive_that_changed_is_read_again() {
    let dir = tempfile::tempdir().unwrap();
    let file = library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = kept.to_bytes(true).unwrap();

    std::fs::write(&file, common::archive_of_pages(&entry(), 5)).unwrap();
    let db = scanned(
        dir.path(),
        Some(Arc::new(Readings::load(dir.path(), &written))),
    );
    assert_eq!(5, pages(&db).len());
}

#[test]
fn what_the_server_cannot_trust_is_ignored_and_the_library_is_read_in_full() {
    let dir = tempfile::tempdir().unwrap();
    library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = String::from_utf8(kept.to_bytes(true).unwrap()).unwrap();

    // Written by another version of the server: what is derived from an archive may have changed.
    let version = env!("CARGO_PKG_VERSION");
    let other = written.replace(
        &format!("\"version\":\"{version}\""),
        "\"version\":\"0.0.0\"",
    );
    assert_ne!(written, other);
    for bytes in [
        other.as_bytes(),
        b"not json at all".as_slice(),
        b"".as_slice(),
    ] {
        let db = scanned(
            dir.path(),
            Some(Arc::new(Readings::load(dir.path(), bytes))),
        );
        assert_eq!(12, pages(&db).len());
    }
}

#[test]
fn nothing_is_written_twice_and_what_has_left_the_library_leaves_the_readings() {
    let dir = tempfile::tempdir().unwrap();
    let file = library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    assert!(kept.to_bytes(true).is_some());
    assert!(
        kept.to_bytes(true).is_none(),
        "nothing new, nothing to write"
    );

    let written = {
        let all = Arc::new(Readings::new(dir.path()));
        scanned(dir.path(), Some(Arc::clone(&all)));
        all.to_bytes(true).unwrap()
    };
    // The archive is gone: the next opening saw nothing of it, and writes without it.
    std::fs::remove_file(&file).unwrap();
    let after = Arc::new(Readings::load(dir.path(), &written));
    scanned(dir.path(), Some(Arc::clone(&after)));
    assert!(!after.changed(), "nothing was read, so nothing changed…");
    assert!(
        after.to_bytes(true).is_none(),
        "…and an unchanged set is not rewritten, gone archives left in it until something else is"
    );
}
