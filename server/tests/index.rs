//! The index is a cache of the files: thrown away, it comes back the same.
//!
//! The reader's side — who they are, where they stand, which way they chose to read — and the
//! date a volume arrived are kept elsewhere, so none of it is touched when the index goes.

mod common;

use std::collections::BTreeMap;
use std::sync::Arc;

use leaf_server::scan::scanner::Scanner;
use leaf_server::store::{index, Db};

/// Enough volumes that a per-volume mistake shows, few enough that a debug build scans them in
/// seconds. The identifiers do not depend on the number.
const SERIES: usize = 12;
const VOLUMES: usize = 10;

fn a_library(server: &common::Server) {
    for s in 0..SERIES {
        let folder = server.library().join(format!("Serie {s:02}"));
        std::fs::create_dir_all(&folder).unwrap();
        for v in 1..=VOLUMES {
            std::fs::write(
                folder.join(format!("Tome {v:02}.cbz")),
                common::archive_bytes(Some(&leaf_server::metadata::sidecars::EntryJson {
                    leaf: Some(1),
                    work: Some(format!("Serie {s:02}")),
                    number: Some(v as f64),
                    ..Default::default()
                })),
            )
            .unwrap();
        }
    }
}

fn scan(db: &Arc<Db>, server: &common::Server) {
    Scanner::new(Arc::clone(db), true)
        .scan(&[server.library()])
        .expect("scanning");
}

/// Every identifier the index holds, with what a reader sees of the volume.
fn ids(db: &Db) -> BTreeMap<String, (String, i64)> {
    db.read(|cx| {
        Ok(cx
            .query(
                "SELECT id, edition_id, added_at FROM entry ORDER BY id",
                [],
                |r| Ok((r.get::<_, String>(0)?, (r.get(1)?, r.get(2)?))),
            )?
            .into_iter()
            .collect())
    })
    .unwrap()
}

fn count(db: &Db, table: &str) -> i64 {
    db.read(|cx| {
        Ok(cx
            .query_one(&format!("SELECT COUNT(*) FROM {table}"), [], |r| r.get(0))?
            .unwrap())
    })
    .unwrap()
}

#[test]
fn an_index_thrown_away_comes_back_with_the_same_identifiers_positions_and_dates() {
    let server = common::Server::new();
    a_library(&server);
    let db = Arc::clone(&server.db);
    scan(&db, &server);

    let some: Vec<(String, String)> = db
        .read(|cx| {
            cx.query(
                "SELECT id, edition_id FROM entry ORDER BY id LIMIT 25",
                [],
                |r| Ok((r.get(0)?, r.get(1)?)),
            )
        })
        .unwrap();
    db.write(|cx| {
        for (entry, edition) in &some {
            cx.execute(
                "INSERT INTO progress (profile_id, entry_id, edition_id, page, finished, updated_at)
                 VALUES ('default', ?1, ?2, 4, 0, 9)",
                [entry, edition],
            )?;
        }
        cx.execute(
            "INSERT INTO profile_reading_choice (profile_id, edition_id, reading_direction)
             VALUES ('default', ?1, 'rtl')",
            [&some[0].1],
        )?;
        // A date that is not today's, as the library's oldest volumes have.
        cx.execute("UPDATE entry_arrival SET added_at = 1000 + rowid", [])?;
        cx.execute(
            "INSERT INTO replaced_file (import_id, path, entry_id, kept_at, replaced_at, profile_id,
                                         old_size, new_size, positions)
             VALUES ('i', 'Serie 00/Tome 01.cbz', ?1, 'k', 1, 'default', 1, 2, 'KEPT')",
            [&some[0].0],
        )?;
        Ok(())
    })
    .unwrap();
    // The entry table follows what the arrivals say, as it does when they are read back.
    db.write(|cx| {
        cx.execute(
            "UPDATE entry SET added_at = (SELECT added_at FROM entry_arrival WHERE entry_id = entry.id)",
            [],
        )
    })
    .unwrap();
    let before = ids(&db);
    assert_eq!(before.len(), SERIES * VOLUMES);

    index::forget(&db).unwrap();
    assert_eq!(0, count(&db, "entry"), "the index is empty");
    assert_eq!(0, count(&db, "work"));
    assert_eq!(0, count(&db, "search"));
    assert_eq!(
        25,
        count(&db, "progress"),
        "what a reader keeps is not the index"
    );
    assert_eq!(
        1,
        count(&db, "replaced_file"),
        "a journal of the files is not the index"
    );

    scan(&db, &server);
    assert_eq!(
        ids(&db),
        before,
        "the same identifiers, editions and dates of arrival"
    );
    assert_eq!(
        25,
        count(&db, "progress"),
        "no position was set aside, none was lost"
    );
    assert_eq!(0, count(&db, "progress_orphan"));
    assert_eq!(1, count(&db, "profile_reading_choice"));
    assert_eq!(0, count(&db, "direction_orphan"));
}

#[test]
fn a_volume_that_arrives_after_the_index_was_thrown_away_is_new() {
    let server = common::Server::new();
    a_library(&server);
    let db = Arc::clone(&server.db);
    scan(&db, &server);
    let before = ids(&db);
    index::forget(&db).unwrap();

    let folder = server.library().join("Serie 00");
    std::fs::write(
        folder.join("Tome 99.cbz"),
        common::archive_bytes(Some(&leaf_server::metadata::sidecars::EntryJson {
            leaf: Some(1),
            work: Some("Serie 00".into()),
            number: Some(99.0),
            ..Default::default()
        })),
    )
    .unwrap();
    scan(&db, &server);

    let after = ids(&db);
    let newcomers: Vec<_> = after
        .keys()
        .filter(|id| !before.contains_key(*id))
        .collect();
    assert_eq!(1, newcomers.len());
    let oldest = before.values().map(|(_, at)| *at).max().unwrap();
    assert!(
        after[newcomers[0]].1 >= oldest,
        "a volume nobody had seen is dated when it arrived, not with the old ones"
    );
}

#[test]
fn a_database_from_before_arrivals_were_kept_is_given_them_from_its_index() {
    let server = common::Server::new();
    common::a_volume(&server);
    let file = server.dir.path().join("index.sqlite");
    let entry_added: i64 = server
        .db
        .read(|cx| {
            Ok(cx
                .query_one("SELECT added_at FROM entry", [], |r| r.get(0))?
                .unwrap())
        })
        .unwrap();
    // As it was at migration 43: no table of arrivals.
    {
        let conn = rusqlite::Connection::open(&file).unwrap();
        conn.execute_batch("DROP TABLE entry_arrival; PRAGMA user_version = 43;")
            .unwrap();
    }
    let reopened = Db::open(&file).unwrap();
    let kept: i64 = reopened
        .read(|cx| {
            Ok(cx
                .query_one("SELECT added_at FROM entry_arrival", [], |r| r.get(0))?
                .expect("the arrival of the volume the index held"))
        })
        .unwrap();
    assert_eq!(kept, entry_added);
}
