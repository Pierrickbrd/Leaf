//! The journals of a sealed library, written down and put back.
//!
//! The index of a sealed library is memory, rebuilt by a scan; what was done to its files — a
//! rename in progress, what an import rewrote — is not in them and goes to one sealed file.

use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;

use leaf_server::store::{journal, Db};

fn written(db: &Db) {
    db.write(|cx| {
        cx.execute(
            "INSERT INTO rename_plan (id, created_at, works) VALUES (7, 1000, '[\"Bleach\"]')",
            [],
        )?;
        cx.execute(
            "INSERT INTO rename_step (plan_id, seq, kind, subject, from_path, content)
             VALUES (7, 0, 'REWRITE', 'e1', '/Bleach/entry.json', ?1)",
            [vec![0u8, 255, 1, 2]],
        )?;
        cx.execute(
            "INSERT INTO rename_step (plan_id, seq, kind, subject, from_path, to_path)
             VALUES (7, 1, 'FILE', 'e1', '/Bleach/a.cbz', '/Bleach/b.cbz')",
            [],
        )?;
        Ok(())
    })
    .unwrap();
}

#[test]
fn a_journal_comes_back_whole_blobs_and_nulls_included() {
    let from = Db::open_memory().unwrap();
    written(&from);
    let bytes = journal::export(&from).unwrap();

    let into = Db::open_memory().unwrap();
    journal::import(&into, &bytes).unwrap();

    let steps: Vec<(i64, Option<Vec<u8>>, Option<String>)> = into
        .read(|cx| {
            cx.query(
                "SELECT seq, content, to_path FROM rename_step WHERE plan_id = 7 ORDER BY seq",
                [],
                |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)),
            )
        })
        .unwrap();
    assert_eq!(
        vec![
            (0, Some(vec![0u8, 255, 1, 2]), None),
            (1, None, Some("/Bleach/b.cbz".to_string())),
        ],
        steps
    );
    // Written again over what is there, it is the same journal and not a second one.
    journal::import(&into, &bytes).unwrap();
    assert_eq!(bytes, journal::export(&into).unwrap());
}

#[test]
fn a_journal_from_another_build_loses_what_it_has_no_place_for_and_nothing_else() {
    let db = Db::open_memory().unwrap();
    let old = br#"{"rename_plan":[{"id":3,"created_at":5,"works":"[]","a_column_nobody_has":1}],
                   "a_table_nobody_has":[{"x":1}]}"#;
    journal::import(&db, old).unwrap();
    let plans: i64 = db
        .read(|cx| cx.query_one("SELECT COUNT(*) FROM rename_plan", [], |r| r.get(0)))
        .unwrap()
        .unwrap();
    assert_eq!(1, plans);
}

#[test]
fn the_sink_is_called_where_a_plan_cannot_wait_for_the_next_tick_and_only_one_is_kept() {
    let db = Arc::new(Db::open_memory().unwrap());
    let calls = Arc::new(AtomicUsize::new(0));
    db.journaled();
    let counted = Arc::clone(&calls);
    db.keep_journals_with(Box::new(move |_| {
        counted.fetch_add(1, Ordering::SeqCst);
    }));
    db.keep_journals_with(Box::new(|_| panic!("a second sink replaced the first")));
    db.journaled();
    assert_eq!(1, calls.load(Ordering::SeqCst));
}
