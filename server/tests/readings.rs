//! What an archive said the last time is not asked of it again: the index of a personal library is
//! rebuilt at every opening, and opening every archive through a decryption was most of the wait.

mod common;

use std::path::Path;
use std::sync::Arc;

use leaf_server::metadata::sidecars::EntryJson;
use leaf_server::scan::readings::{Readings, FORMAT};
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

    // Written under another reading of the archives: what is derived from one may have changed.
    let other = written.replace(
        &format!("\"format\":{}", FORMAT),
        &format!("\"format\":{}", FORMAT + 1),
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

/// A copy of `library` whose archive is unreadable but the same size and date, so that a run that
/// asks the archive finds nothing, and a run that asks the readings finds every page.
fn emptied_but_remembered(dir: &Path, file: &Path, written: &[u8]) -> usize {
    let modified = std::fs::metadata(file).unwrap().modified().unwrap();
    let size = std::fs::metadata(file).unwrap().len() as usize;
    std::fs::write(file, vec![0u8; size]).unwrap();
    std::fs::File::options()
        .write(true)
        .open(file)
        .unwrap()
        .set_modified(modified)
        .unwrap();
    pages(&scanned(dir, Some(Arc::new(Readings::load(dir, written))))).len()
}

#[test]
fn a_file_written_by_another_version_of_the_server_is_still_used() {
    let dir = tempfile::tempdir().unwrap();
    let file = library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = String::from_utf8(kept.to_bytes(true).unwrap()).unwrap();

    let version = env!("CARGO_PKG_VERSION");
    let later = written.replace(
        &format!("\"version\":\"{version}\""),
        "\"version\":\"9.9.9\"",
    );
    assert_ne!(written, later);
    assert_eq!(
        12,
        emptied_but_remembered(dir.path(), &file, later.as_bytes())
    );
}

#[test]
fn a_file_written_before_the_readings_were_numbered_is_still_used() {
    let dir = tempfile::tempdir().unwrap();
    let file = library(dir.path());
    let kept = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&kept)));
    let written = String::from_utf8(kept.to_bytes(true).unwrap()).unwrap();

    // What the first server to write one wrote: its version, and no number.
    let first = written
        .replace(&format!("\"format\":{FORMAT},"), "")
        .replace(
            &format!("\"version\":\"{}\"", env!("CARGO_PKG_VERSION")),
            "\"version\":\"1.0.2\"",
        );
    assert!(!first.contains("format"));
    assert_eq!(
        12,
        emptied_but_remembered(dir.path(), &file, first.as_bytes())
    );

    // Another unnumbered version is not known to read as this one does.
    let unknown = first.replace("\"version\":\"1.0.2\"", "\"version\":\"1.0.1\"");
    assert_eq!(
        0,
        emptied_but_remembered(dir.path(), &file, unknown.as_bytes())
    );
}

/// Why `FORMAT` exists: the file is kept across updates, so what an archive is read as must not
/// change under it. This is that reading, written out for an archive of known members. If it
/// fails, either the reading changed on purpose — raise `readings::FORMAT`, then this text — or
/// it changed by accident, which is the defect the file would have carried into every library.
#[test]
fn reads_what_it_always_read() {
    use std::io::Write;
    let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
    let options = zip::write::SimpleFileOptions::default();
    for (name, seed) in [
        ("Chapter 2/002.jpg", 2),
        ("Chapter 1/001.jpg", 1),
        ("Chapter 3/001.jpg", 3),
    ] {
        zip.start_file::<_, ()>(name, options).unwrap();
        zip.write_all(&common::coloured_jpeg(seed)).unwrap();
    }
    zip.start_file::<_, ()>("ComicInfo.xml", options).unwrap();
    zip.write_all(b"<ComicInfo><Title>T</Title></ComicInfo>")
        .unwrap();
    zip.start_file::<_, ()>("notes.txt", options).unwrap();
    zip.write_all(b"not a page").unwrap();
    let bytes = zip.finish().unwrap().into_inner();

    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("book.cbz");
    std::fs::write(&file, bytes).unwrap();
    let read = leaf_server::archive::cbz::read(&file, true).unwrap();

    let mut said = String::new();
    for page in &read.pages {
        said += &format!("{} {} {:?}\n", page.name, page.media_type, page.dimension);
    }
    for (name, text) in &read.sidecars {
        said += &format!("sidecar {name} {}\n", text.len());
    }
    said += &format!("repeated {:?}\n", read.duplicate_names);
    assert_eq!(
        concat!(
            "Chapter 1/001.jpg image/jpeg Some((60, 90))\n",
            "Chapter 3/001.jpg image/jpeg Some((60, 90))\n",
            "Chapter 2/002.jpg image/jpeg Some((60, 90))\n",
            "sidecar ComicInfo.xml 39\n",
            "sidecar notes.txt 10\n",
            "repeated [\"001.jpg\"]\n",
        ),
        said,
        "the reading of an archive changed: raise readings::FORMAT"
    );
}

/// What an opening says of itself: how many archives the file answered and how many it had to
/// open, which is how a long opening is told from one that was short for the same library.
#[test]
fn an_opening_counts_the_archives_it_was_answered_for_and_the_ones_it_opened() {
    let dir = tempfile::tempdir().unwrap();
    library(dir.path());
    let first = Arc::new(Readings::new(dir.path()));
    scanned(dir.path(), Some(Arc::clone(&first)));
    assert_eq!((0, 1), first.counts());
    let written = first.to_bytes(true).unwrap();

    let again = Arc::new(Readings::load(dir.path(), &written));
    assert_eq!(1, again.held());
    scanned(dir.path(), Some(Arc::clone(&again)));
    assert_eq!((1, 0), again.counts());
}
