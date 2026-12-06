//! What a library says it changed, as the counters a client waits on.
//!
//! Each test is a sentence about the one thing the counters are for: a screen is told when what
//! it shows is no longer true, and not before, and not for what it does not show.

use leaf_server::api::progress::{Progress, ProgressPatch};
use leaf_server::store::repository::Ceiling;
use leaf_server::store::ticks::{domain_of, Counts, Domain, UNSEEN};
use leaf_server::store::Db;

fn a_library() -> Db {
    let db = Db::open_memory().expect("an index");
    db.write(|cx| {
        cx.execute("INSERT INTO work (id, name, path) VALUES ('w', 'W', '/w')", [])?;
        cx.execute(
            "INSERT INTO edition (id, work_id, path, implicit) VALUES ('e', 'w', '/w/e', 1)",
            [],
        )?;
        cx.execute(
            "INSERT INTO entry (id, edition_id, type, file, size, modified_at, volume_number, page_count)
             VALUES ('v1', 'e', 'VOLUME', '/w/e/1.cbz', 1, 1, 1, 10)",
            [],
        )?;
        cx.execute(
            "INSERT INTO profile (id, name, name_key, created_at) VALUES ('p2', 'Two', 'two', 1)",
            [],
        )?;
        Ok(())
    })
    .expect("seeding");
    db
}

fn moved(before: &Counts, after: &Counts) -> Vec<&'static str> {
    Domain::ALL
        .into_iter()
        .filter(|d| before.of(*d) != after.of(*d))
        .map(Domain::name)
        .collect()
}

#[test]
fn every_table_of_the_schema_names_a_domain_or_is_said_to_be_unseen() {
    let db = Db::open_memory().expect("an index");
    let tables: Vec<String> = db
        .read(|cx| {
            cx.query(
                "SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name",
                [],
                |r| r.get(0),
            )
        })
        .expect("listing");
    assert!(tables.len() > 20, "the schema is not empty: {tables:?}");
    let unnamed: Vec<&String> = tables
        .iter()
        .filter(|t| domain_of(t).is_none() && !UNSEEN.contains(&t.as_str()))
        .collect();
    assert!(
        unnamed.is_empty(),
        "a table that is in no domain is a change no screen hears of; name it in `domain_of`, or in `UNSEEN` if nobody sees it: {unnamed:?}"
    );
    let stale: Vec<&&str> = UNSEEN
        .iter()
        .filter(|u| !tables.iter().any(|t| t == **u))
        .collect();
    assert!(
        stale.is_empty(),
        "`UNSEEN` names a table the schema no longer has: {stale:?}"
    );
}

#[test]
fn a_write_to_the_catalogue_moves_the_catalogue_and_nothing_else() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute("UPDATE work SET name = 'Renamed' WHERE id = 'w'", [])?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(moved(&before, &db.ticks().counts()), vec!["catalogue"]);
}

#[test]
fn a_transaction_that_is_undone_moves_nothing() {
    let db = a_library();
    let before = db.ticks().counts();
    let failed: anyhow::Result<()> = db.write(|cx| {
        cx.execute("UPDATE work SET name = 'Renamed' WHERE id = 'w'", [])?;
        anyhow::bail!("not after all")
    });
    assert!(failed.is_err());
    assert_eq!(db.ticks().counts(), before);
    // And what it noted is not the next one's: a write that touches nothing moves nothing.
    db.write(|_| Ok(())).expect("writing nothing");
    assert_eq!(db.ticks().counts(), before);
}

#[test]
fn many_statements_in_one_transaction_are_one_change() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        for n in 0..50 {
            cx.execute(
                "UPDATE work SET name = ?1 WHERE id = 'w'",
                [format!("N{n}")],
            )?;
        }
        Ok(())
    })
    .expect("writing");
    assert_eq!(
        db.ticks().counts().of(Domain::Catalogue),
        before.of(Domain::Catalogue) + 1
    );
}

#[test]
fn a_delete_of_a_whole_table_is_a_change_too() {
    // SQLite empties a table without a WHERE in one go, and does not tell the hook unless it
    // has been asked to: the one the library's scrub and a rescan both use.
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute("DELETE FROM work_genre", [])?;
        cx.execute(
            "INSERT INTO work_genre (work_id, name, key) VALUES ('w', 'A', 'a')",
            [],
        )?;
        cx.execute("DELETE FROM work_genre", [])?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(moved(&before, &db.ticks().counts()), vec!["catalogue"]);
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute("DELETE FROM work_tag", [])?;
        Ok(())
    })
    .expect("writing");
    // Nothing was in it: nothing was deleted, and nothing moves.
    assert_eq!(db.ticks().counts(), before);
}

#[test]
fn reading_moves_the_counter_of_the_profile_that_read_and_of_no_other() {
    let db = a_library();
    let progress = Progress::new(&db);
    let before = db.ticks().counts();
    progress
        .record(
            "default",
            "v1",
            &ProgressPatch {
                page: Some(3),
                ..Default::default()
            },
            10,
            &Ceiling::NONE,
        )
        .expect("recording");
    let after = db.ticks().counts();
    assert_eq!(moved(&before, &after), vec!["progress"]);
    assert!(after.reading_of("default") > before.reading_of("default"));
    assert_eq!(
        after.reading_of("p2"),
        before.reading_of("p2"),
        "what one profile reads is nothing another is told"
    );
}

#[test]
fn forgetting_a_place_is_reading_too() {
    let db = a_library();
    let progress = Progress::new(&db);
    progress
        .record(
            "default",
            "v1",
            &ProgressPatch {
                page: Some(3),
                ..Default::default()
            },
            10,
            &Ceiling::NONE,
        )
        .expect("recording");
    let before = db.ticks().counts();
    progress.forget("default", "v1").expect("forgetting");
    let after = db.ticks().counts();
    assert!(after.reading_of("default") > before.reading_of("default"));
    assert_eq!(after.reading_of("p2"), before.reading_of("p2"));
}

#[test]
fn a_write_that_cannot_say_whose_reading_it_took_moves_everybody_s() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute(
            "INSERT INTO progress (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at)
             VALUES ('p2', 'v1', 'e', 2, 0, 0, 1)",
            [],
        )?;
        Ok(())
    })
    .expect("writing");
    let after = db.ticks().counts();
    assert!(after.reading_of("default") > before.reading_of("default"));
    assert!(after.reading_of("p2") > before.reading_of("p2"));
}

#[test]
fn a_profile_and_a_device_are_not_the_catalogue() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute(
            "UPDATE profile SET name = 'Deux', name_key = 'deux' WHERE id = 'p2'",
            [],
        )?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(moved(&before, &db.ticks().counts()), vec!["profiles"]);
}

#[test]
fn a_waiting_receiver_wakes_when_a_transaction_lands_and_not_before() {
    let db = a_library();
    let mut waiting = db.ticks().subscribe();
    waiting.mark_unchanged();
    assert!(!waiting.has_changed().expect("open"));
    let failed: anyhow::Result<()> = db.write(|cx| {
        cx.execute("UPDATE work SET name = 'Renamed' WHERE id = 'w'", [])?;
        anyhow::bail!("undone")
    });
    assert!(failed.is_err());
    assert!(
        !waiting.has_changed().expect("open"),
        "an undone write wakes nobody"
    );
    db.write(|cx| {
        cx.execute("UPDATE work SET name = 'Renamed' WHERE id = 'w'", [])?;
        Ok(())
    })
    .expect("writing");
    assert!(waiting.has_changed().expect("open"));
}

#[test]
fn a_sealed_library_counts_what_it_writes_to_the_file_beside_it_too() {
    // `progress` lives in the attached file and `entry` in memory; the hook is told the table.
    let dir = tempfile::tempdir().expect("a directory");
    let db = Db::open_sealed(&dir.path().join("state.sqlite")).expect("a sealed index");
    db.write(|cx| {
        cx.execute(
            "INSERT INTO work (id, name, path) VALUES ('w', 'W', '/w')",
            [],
        )?;
        Ok(())
    })
    .expect("seeding");
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.execute(
            "INSERT INTO profile (id, name, name_key, created_at) VALUES ('p2', 'Two', 'two', 1)",
            [],
        )?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(moved(&before, &db.ticks().counts()), vec!["profiles"]);
}

#[test]
fn a_write_that_says_it_is_not_a_change_moves_nothing() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.not_a_change();
        cx.execute("UPDATE profile SET created_at = 2 WHERE id = 'p2'", [])?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(db.ticks().counts(), before);
    // And it is that transaction's alone.
    db.write(|cx| {
        cx.execute("UPDATE profile SET created_at = 3 WHERE id = 'p2'", [])?;
        Ok(())
    })
    .expect("writing");
    assert_eq!(moved(&before, &db.ticks().counts()), vec!["profiles"]);
}

/// A library opened again must not say what the last run said. From nought, a client holding the
/// token of before a restart and a server that had written the catalogue once agreed on it, and the
/// client was told nothing for as long as it held.
#[test]
fn a_library_opens_at_a_count_a_restart_cannot_repeat() {
    let db = a_library();
    let counts = db.ticks().subscribe().borrow().clone();
    for domain in Domain::ALL {
        assert!(
            counts.of(domain) > 1_000_000_000,
            "{} starts at the second it was opened",
            domain.name()
        );
    }
}

/// A client reads the words, and a word that were wrong for one domain would send it to reload another.
#[test]
fn every_domain_has_its_own_word() {
    let words: Vec<&str> = Domain::ALL.into_iter().map(Domain::name).collect();
    assert_eq!(
        vec![
            "catalogue",
            "progress",
            "profiles",
            "devices",
            "libraries",
            "scan"
        ],
        words
    );
}

/// A transaction that says whose reading it wrote tells that profile, once however many lines it
/// wrote, and nobody else.
#[test]
fn a_write_that_says_whose_reading_it_took_tells_that_profile_only() {
    let db = a_library();
    let before = db.ticks().counts();
    db.write(|cx| {
        cx.wrote_reading_of("p2");
        cx.wrote_reading_of("p2");
        cx.execute(
            "INSERT INTO progress (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at)
             VALUES ('p2', 'v1', 'e', 2, 0, 0, 1)",
            [],
        )?;
        Ok(())
    })
    .expect("writing");
    let after = db.ticks().counts();
    assert!(after.reading_of("p2") > before.reading_of("p2"));
    assert_eq!(after.reading_of("default"), before.reading_of("default"));
}

/// A deferred constraint is only checked when the transaction commits: what failed there never
/// landed, so nothing is told of it.
#[test]
fn a_transaction_the_commit_refuses_moves_nothing() {
    let db = a_library();
    let before = db.ticks().counts();
    let refused = db.write(|cx| {
        cx.execute("PRAGMA defer_foreign_keys = ON", [])?;
        cx.execute(
            "INSERT INTO progress (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at)
             VALUES ('nobody', 'v1', 'e', 2, 0, 0, 1)",
            [],
        )?;
        Ok(())
    });
    assert!(
        refused.is_err(),
        "the commit found the progress of a profile that does not exist"
    );
    assert_eq!(db.ticks().counts(), before);
}
