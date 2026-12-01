//! A library's database split in two: the index in memory, what readers keep in a file.
//!
//! These hold the property the sealed common library stands on: the index can be thrown away
//! and rebuilt without a reader losing a position, and nothing that names a title reaches the
//! file.

mod common;

use std::collections::BTreeSet;
use std::sync::Arc;

use leaf_server::scan::scanner::Scanner;
use leaf_server::store::schema::INDEX_TABLES;
use leaf_server::store::Db;

/// Every table the schema makes, as a file holds them.
fn tables_of(path: &std::path::Path) -> BTreeSet<String> {
    let conn = rusqlite::Connection::open(path).expect("opening");
    let mut st = conn
        .prepare("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%'")
        .unwrap();
    st.query_map([], |r| r.get::<_, String>(0))
        .unwrap()
        .map(|r| r.unwrap())
        // The FTS5 shadow tables belong to `search`.
        .filter(|t| !t.starts_with("search_") || t == "search_ref")
        .collect()
}

/// What a reader keeps. A table added to the schema must be put in one list or the other, in
/// `schema::INDEX_TABLES` or here: a table nobody classified would be written to a file that is
/// meant to say nothing about the library, or lost with the index that should have kept it.
const STATE_TABLES: &[&str] = &[
    "profile",
    "household",
    "device",
    "closed",
    "link_code",
    "progress",
    "profile_reading_choice",
    "progress_orphan",
    "direction_orphan",
    "library",
    "envelope",
    "entry_arrival",
];

#[test]
fn every_table_of_the_schema_is_the_index_s_or_the_reader_s() {
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("state.sqlite");
    drop(Db::open(&file).unwrap());
    let made = tables_of(&file);
    let known: BTreeSet<String> = INDEX_TABLES
        .iter()
        .chain(STATE_TABLES)
        .map(|t| t.to_string())
        .collect();
    let unclassified: Vec<_> = made.difference(&known).collect();
    assert!(
        unclassified.is_empty(),
        "tables in neither list: {unclassified:?}"
    );
    let missing: Vec<_> = known.difference(&made).collect();
    assert!(
        missing.is_empty(),
        "tables listed that the schema does not make: {missing:?}"
    );
}

#[test]
fn a_sealed_index_holds_the_tables_of_the_index_and_none_of_the_state() {
    let dir = tempfile::tempdir().unwrap();
    let db = Db::open_sealed(&dir.path().join("state.sqlite")).unwrap();
    let in_memory: BTreeSet<String> = db
        .read(|cx| {
            cx.query(
                "SELECT name FROM main.sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%'",
                [],
                |r| r.get::<_, String>(0),
            )
        })
        .unwrap()
        .into_iter()
        .filter(|t| !t.starts_with("search_") || t == "search_ref")
        .collect();
    let expected: BTreeSet<String> = INDEX_TABLES.iter().map(|t| t.to_string()).collect();
    assert_eq!(in_memory, expected);
}

#[test]
fn a_scan_into_a_sealed_index_leaves_no_title_in_the_state_file() {
    let server = common::Server::new();
    common::a_volume(&server);
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("state.sqlite");
    let db = Arc::new(Db::open_sealed(&file).unwrap());
    Scanner::new(Arc::clone(&db), true)
        .scan(&[server.library()])
        .unwrap();
    let found: i64 = db
        .read(|cx| {
            Ok(cx
                .query_one("SELECT COUNT(*) FROM entry", [], |r| r.get(0))?
                .unwrap())
        })
        .unwrap();
    assert_eq!(found, 1, "the scan fills the index in memory");
    drop(db);
    let mut bytes = std::fs::read(&file).unwrap();
    for sibling in ["state.sqlite-wal", "state.sqlite-shm"] {
        if let Ok(more) = std::fs::read(dir.path().join(sibling)) {
            bytes.extend(more);
        }
    }
    assert!(
        !bytes.windows(5).any(|w| w == b"Bleach"),
        "the title of a series reached the state file"
    );
}

#[test]
fn a_reading_position_survives_the_index_it_was_made_in() {
    let server = common::Server::new();
    common::a_volume(&server);
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("state.sqlite");

    let entry = {
        let db = Arc::new(Db::open_sealed(&file).unwrap());
        Scanner::new(Arc::clone(&db), true)
            .scan(&[server.library()])
            .unwrap();
        let (entry, edition): (String, String) = db
            .read(|cx| {
                Ok(cx
                    .query_one("SELECT id, edition_id FROM entry", [], |r| {
                        Ok((r.get(0)?, r.get(1)?))
                    })?
                    .unwrap())
            })
            .unwrap();
        db.write(|cx| {
            cx.execute(
                "INSERT INTO progress (profile_id, entry_id, edition_id, page, finished, updated_at)
                 VALUES ('default', ?1, ?2, 7, 0, 1)",
                [&entry, &edition],
            )
        })
        .unwrap();
        // The join of the two halves, as the shelf's read status asks it.
        let joined: i64 = db
            .read(|cx| {
                Ok(cx
                    .query_one(
                        "SELECT COUNT(*) FROM progress p JOIN entry e ON e.id = p.entry_id",
                        [],
                        |r| r.get(0),
                    )?
                    .unwrap())
            })
            .unwrap();
        assert_eq!(joined, 1, "progress joins entry across the two files");
        entry
    };

    // The index is gone with the process; a new one is built from the files.
    let db = Arc::new(Db::open_sealed(&file).unwrap());
    let before: i64 = db
        .read(|cx| {
            Ok(cx
                .query_one("SELECT COUNT(*) FROM progress", [], |r| r.get(0))?
                .unwrap())
        })
        .unwrap();
    assert_eq!(before, 1, "the position is in the file, not in the index");
    Scanner::new(Arc::clone(&db), true)
        .scan(&[server.library()])
        .unwrap();
    let page: i64 = db
        .read(|cx| {
            Ok(cx
                .query_one(
                    "SELECT page FROM progress WHERE entry_id = ?1",
                    [&entry],
                    |r| r.get(0),
                )?
                .expect("the position is still there"))
        })
        .unwrap();
    assert_eq!(page, 7);
}

#[test]
fn scrubbing_a_file_that_held_an_index_leaves_no_title_in_it() {
    let server = common::Server::new();
    common::a_volume(&server);
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("state.sqlite");
    let db = Db::open(&file).unwrap();
    Scanner::new(Arc::new(Db::open(&file).unwrap()), true)
        .scan(&[server.library()])
        .unwrap();
    let held = |path: &std::path::Path| {
        let mut bytes = std::fs::read(path).unwrap();
        if let Ok(more) = std::fs::read(path.with_extension("sqlite-wal")) {
            bytes.extend(more);
        }
        bytes.windows(6).any(|w| w == b"Bleach")
    };
    assert!(held(&file), "the clear file starts with the title in it");
    db.scrub_index().unwrap();
    assert!(
        !held(&file),
        "the title is still in the file after the scrub"
    );
}
