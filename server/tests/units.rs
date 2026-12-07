//! The small decisions, each asked directly.
//!
//! Everything here is a pure function with one job and a case somebody will meet: a padding
//! spec nobody defined, an entity no XML reader knows, a magic number this server refuses on
//! purpose. They are cheap to get wrong and invisible when they are.

use std::path::Path;

mod common;
use common::{read_only, writable};

use leaf_server::api::dto::{SeriesSort, SortDirection};
use leaf_server::archive::images::media_type;
use leaf_server::metadata::label::{compose, parse};
use leaf_server::metadata::legacy_comic_info;
use leaf_server::scan::layout::holds_archives_within;
use leaf_server::store::files::write_whole;

// ------------------------------------------------------------------- the images

/// Twelve bytes: four of length, `ftyp`, and the brand.
fn boxed(brand: &[u8]) -> Vec<u8> {
    let mut head = vec![0, 0, 0, 0x18];
    head.extend_from_slice(b"ftyp");
    head.extend_from_slice(brand);
    head.extend_from_slice(&[0u8; 8]);
    head
}

#[test]
fn the_formats_this_server_will_not_decode_are_still_recognised() {
    // Named rather than ignored: a page that is AVIF is a page, and the scan should say so
    // instead of reporting a volume with fewer pages than it has.
    assert_eq!(Some("image/avif"), media_type(&boxed(b"avif")));
    assert_eq!(Some("image/avif"), media_type(&boxed(b"avis")));
    for brand in [b"heic", b"heix", b"hevc", b"mif1"] {
        assert_eq!(Some("image/heic"), media_type(&boxed(brand)), "{brand:?}");
    }
}

#[test]
fn a_box_of_some_other_kind_is_not_an_image() {
    assert_eq!(None, media_type(&boxed(b"mp42")));
    assert_eq!(None, media_type(b"not long enough"));
    assert_eq!(None, media_type(&[]));
}

// ------------------------------------------------------------------- the layout

#[test]
fn a_search_with_no_levels_left_finds_nothing() {
    // The floor of the recursion, and the thing that stops a library of symlinks walking
    // for ever.
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("Tome 1.cbz"), b"pk").unwrap();
    assert!(holds_archives_within(dir.path(), 1));
    assert!(!holds_archives_within(dir.path(), 0));
}

// --------------------------------------------------------------------- the shelf

const ORDERS: [SeriesSort; 4] = [
    SeriesSort::Name,
    SeriesSort::Added,
    SeriesSort::Volumes,
    SeriesSort::Read,
];

#[test]
fn every_way_of_ordering_a_shelf_names_a_column() {
    // Four orders and two directions, and each has to reach SQL as something the index
    // can use.
    for sort in ORDERS {
        for direction in [SortDirection::Ascending, SortDirection::Descending] {
            let sql = sort.sql(direction);
            assert!(!sql.is_empty(), "{sort:?} {direction:?}");
            assert!(sql.contains("w.name"), "{sort:?} {direction:?}: {sql}");
        }
    }
    let natural = |sort: SeriesSort| sort.sql(sort.natural_direction());
    // `added` is the *latest* volume the series received, not the first: a tome added to a
    // series already held is an arrival, and ordering on MIN left it where it was.
    assert!(natural(SeriesSort::Added).contains("last_added_at DESC"));
    assert!(natural(SeriesSort::Read).contains("last_read_at, 0) DESC"));
    assert!(natural(SeriesSort::Volumes).starts_with("entry_count DESC"));
}

/// Page two of a shelf may not repeat or skip what page one held, and it will whenever the
/// order leaves rows tied: LIMIT/OFFSET reruns the query, and SQLite is free to break a tie
/// differently the second time. Every order therefore ends on a column that is unique.
#[test]
fn every_order_ends_on_something_that_cannot_tie() {
    for sort in ORDERS {
        for direction in [SortDirection::Ascending, SortDirection::Descending] {
            let sql = sort.sql(direction);
            assert!(
                sql.contains("e.id"),
                "{sort:?} {direction:?} can tie: {sql}"
            );
        }
    }
}

/// A date that is not there sorts with the other absences rather than with the oldest: a
/// series nobody dated is not a series added in 1970.
#[test]
fn a_shelf_ordered_by_date_keeps_the_undated_together() {
    for direction in [SortDirection::Ascending, SortDirection::Descending] {
        assert!(
            SeriesSort::Added.sql(direction).contains("IS NULL"),
            "{direction:?}"
        );
    }
}

/// Reading is the exception, on purpose: never opened *is* older than any reading, so the
/// unread follow the oldest and the order reversed opens on them. Kept at the far end both
/// ways, « la plus ancienne » opened on the one series that had been read.
#[test]
fn a_series_never_opened_reads_as_the_oldest_reading() {
    for direction in [SortDirection::Ascending, SortDirection::Descending] {
        let sql = SeriesSort::Read.sql(direction);
        assert!(!sql.contains("IS NULL"), "{direction:?}: {sql}");
        assert!(
            sql.starts_with("COALESCE(last_read_at, 0)"),
            "{direction:?}: {sql}"
        );
    }
}

/// Each criterion has the direction a reader expects of it, so a client that names none
/// still gets the shelf it knows.
#[test]
fn a_criterion_that_names_no_direction_keeps_its_familiar_one() {
    assert_eq!(
        SortDirection::Ascending,
        SeriesSort::Name.natural_direction()
    );
    for sort in [SeriesSort::Added, SeriesSort::Volumes, SeriesSort::Read] {
        assert_eq!(
            SortDirection::Descending,
            sort.natural_direction(),
            "{sort:?}"
        );
    }
}

/// `updated` was a criterion of this shelf and is not one any more. It falls back like any
/// other word the server does not know, so a client built before the change gets a shelf.
#[test]
fn the_criterion_this_shelf_dropped_falls_back_like_any_other_unknown_word() {
    assert_eq!(SeriesSort::Name, SeriesSort::of(Some("updated")));
    assert_eq!(SeriesSort::Read, SeriesSort::of(Some("read")));
    assert_eq!(SeriesSort::Added, SeriesSort::of(Some("added")));
}

#[test]
fn a_direction_nobody_knows_is_the_one_the_criterion_would_have_chosen() {
    // Named, in either case and with the spaces a query string can carry.
    assert_eq!(
        SortDirection::Ascending,
        SortDirection::of(Some("asc"), SeriesSort::Added)
    );
    assert_eq!(
        SortDirection::Descending,
        SortDirection::of(Some("DESC"), SeriesSort::Name)
    );
    assert_eq!(
        SortDirection::Ascending,
        SortDirection::of(Some(" Asc "), SeriesSort::Volumes)
    );

    // Absent, empty, or a word this server does not know: the criterion decides, which is
    // what keeps `?sort=added` alone meaning what it has always meant.
    for value in [None, Some(""), Some("   "), Some("ascending"), Some("↑")] {
        assert_eq!(
            SortDirection::Descending,
            SortDirection::of(value, SeriesSort::Added),
            "{value:?}"
        );
        assert_eq!(
            SortDirection::Ascending,
            SortDirection::of(value, SeriesSort::Name),
            "{value:?}"
        );
    }
}

// -------------------------------------------------------------------- the labels

#[test]
fn a_colon_with_no_space_before_it_still_separates() {
    // ": " on its own is what a colon usually gets — nobody writes " : " in a file name.
    let read = parse("Chapitre 12: L'Été");
    assert_eq!("Chapitre 12", read.label);
    assert_eq!(Some("L'Été"), read.title.as_deref());
}

#[test]
fn a_pattern_that_opens_a_placeholder_and_never_closes_it_stops_there() {
    // Written by hand into edition.json, so it will be wrong sooner or later. What it must
    // not do is loop, or swallow the rest of the pattern in silence.
    assert_eq!(
        Some("Chapitre {n"),
        compose(Some("Chapitre {n"), Some(7.0)).as_deref()
    );
    // And the part before it is written once, not twice.
    assert_eq!(
        Some("Vol. 007 — Chapitre {n"),
        compose(Some("Vol. {n:000} — Chapitre {n"), Some(7.0)).as_deref()
    );
}

#[test]
fn a_padding_nobody_defined_is_written_out_as_it_stands() {
    // `{n:xxx}` is not a padding. Left verbatim, so the mistake is visible in the label
    // rather than silently becoming a number nobody asked for.
    assert_eq!(
        Some("Chapitre {n:xxx}"),
        compose(Some("Chapitre {n:xxx}"), Some(7.0)).as_deref()
    );
    assert_eq!(
        Some("Chapitre 007"),
        compose(Some("Chapitre {n:000}"), Some(7.0)).as_deref()
    );
}

// ------------------------------------------------------------------ the ComicInfo

#[test]
fn an_entity_no_reader_knows_is_given_back_as_it_was_written() {
    // Nothing external is fetched and nothing is invented: a document that declares its own
    // entities gets them back verbatim rather than expanded.
    let read = legacy_comic_info::read(
        b"<?xml version=\"1.0\"?><ComicInfo><Title>Death &amp; &inconnu; Strawberry</Title></ComicInfo>",
    )
    .expect("a document");
    assert_eq!(
        Some("Death & &inconnu; Strawberry"),
        read.entry.title.as_deref()
    );
}

#[test]
fn a_document_that_is_not_xml_is_nothing_rather_than_half_of_something() {
    assert!(legacy_comic_info::read(b"<ComicInfo><Title>unclosed").is_none());
    assert!(legacy_comic_info::read(&[0xff, 0xfe, 0x00]).is_none());
}

// -------------------------------------------------------------- writing a file

#[test]
fn a_whole_file_is_written_beside_and_then_renamed_over() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("work.json");
    write_whole(&path, b"{\"leaf\":1}").unwrap();
    assert_eq!(std::fs::read(&path).unwrap(), b"{\"leaf\":1}");
    // And nothing is left beside it.
    let left: Vec<_> = std::fs::read_dir(dir.path())
        .unwrap()
        .flatten()
        .map(|e| e.file_name().to_string_lossy().to_string())
        .collect();
    assert_eq!(left, vec!["work.json".to_string()]);
}

#[cfg_attr(
    windows,
    ignore = "Windows has no permission that closes a folder or file to its owner"
)]
#[test]
fn a_write_that_cannot_start_leaves_nothing_behind() {
    if !common::permissions_bind() {
        // `root` walks through a closed folder: nothing here could be refused.
        return;
    }
    // A folder nobody may write in: the temporary is never created, so there is nothing to
    // clean up and the failure is the caller's to see.
    let dir = tempfile::tempdir().unwrap();
    let closed = dir.path().join("closed");
    std::fs::create_dir(&closed).unwrap();
    read_only(&closed);

    let refused = write_whole(&closed.join("work.json"), b"{}").unwrap_err();
    assert_eq!(refused.kind(), std::io::ErrorKind::PermissionDenied);

    writable(&closed);
    assert_eq!(0, std::fs::read_dir(&closed).unwrap().count());
}

// ------------------------------------------------------------------ the throttle

#[test]
fn ten_wrong_keys_from_one_address_close_the_door_for_a_while() {
    use leaf_server::api::throttle::Throttle;
    use std::time::Duration;

    let throttle = Throttle::new(3, Duration::from_secs(300), Duration::from_secs(900));
    assert!(throttle.blocked_for("10.0.0.1").is_none());

    for _ in 0..3 {
        throttle.record_failure("10.0.0.1");
    }
    let left = throttle.blocked_for("10.0.0.1").expect("refused");
    assert!(left.as_secs() > 800, "{left:?}");
    // And only that address: one device getting it wrong must not lock out the household.
    assert!(throttle.blocked_for("10.0.0.2").is_none());
}

#[test]
fn a_key_that_works_clears_the_slate() {
    use leaf_server::api::throttle::Throttle;
    use std::time::Duration;

    let throttle = Throttle::new(3, Duration::from_secs(300), Duration::from_secs(900));
    throttle.record_failure("10.0.0.1");
    throttle.record_failure("10.0.0.1");
    throttle.record_success("10.0.0.1");
    // Two more would have been three without the clearing.
    throttle.record_failure("10.0.0.1");
    throttle.record_failure("10.0.0.1");
    assert!(throttle.blocked_for("10.0.0.1").is_none());
}

#[test]
fn too_many_addresses_presenting_wrong_keys_and_the_oldest_are_forgotten() {
    // The table is bounded: an attacker rotating source addresses must not be able to make
    // this server hold one record per address it has ever seen.
    use leaf_server::api::throttle::Throttle;
    use std::time::Duration;

    let throttle = Throttle::new(2, Duration::from_secs(300), Duration::from_secs(900));
    // One that is actually blocked, put in first so it is the oldest of all.
    throttle.record_failure("10.0.0.1");
    throttle.record_failure("10.0.0.1");
    assert!(throttle.blocked_for("10.0.0.1").is_some());

    for n in 0..1200u32 {
        throttle.record_failure(&format!("192.168.{}.{}", n / 256, n % 256));
    }

    // Bounded, whatever arrives.
    assert!(throttle.remembered() <= 1024, "{}", throttle.remembered());
    // And a block is the thing actually being enforced, so it outlives a bare count: the
    // address that was refused is still refused.
    assert!(throttle.blocked_for("10.0.0.1").is_some());
}

#[test]
fn failures_age_out_so_a_device_that_gets_it_wrong_once_a_week_never_accumulates() {
    use leaf_server::api::throttle::Throttle;
    use std::time::Duration;

    // A window of milliseconds rather than minutes: the rule is the same one, and the test
    // waits for it rather than for five minutes.
    let throttle = Throttle::new(3, Duration::from_millis(60), Duration::from_secs(900));
    throttle.record_failure("10.0.0.1");
    throttle.record_failure("10.0.0.1");
    std::thread::sleep(Duration::from_millis(120));

    // Two more. Four failures in all, and still not refused: the first two fell out of the
    // window before the last two arrived.
    throttle.record_failure("10.0.0.1");
    throttle.record_failure("10.0.0.1");
    assert!(throttle.blocked_for("10.0.0.1").is_none());
}

#[test]
fn a_table_full_of_addresses_nothing_is_held_against_empties_itself() {
    // The cheap half of making room: everything in there had aged out, so forgetting the
    // oldest by hand is not needed.
    use leaf_server::api::throttle::Throttle;
    use std::time::Duration;

    let throttle = Throttle::new(10, Duration::from_millis(40), Duration::from_secs(1));
    for n in 0..1024u32 {
        throttle.record_failure(&format!("192.168.{}.{}", n / 256, n % 256));
    }
    assert_eq!(1024, throttle.remembered());

    std::thread::sleep(Duration::from_millis(80));
    throttle.record_failure("10.0.0.9");
    assert!(
        throttle.remembered() < 100,
        "everything that aged out should be gone, not just the oldest half: {}",
        throttle.remembered()
    );
}

// -------------------------------------------------------------- folding a title

#[test]
fn what_separates_and_what_joins_inside_a_search_key() {
    use leaf_server::store::text::search_key;
    // A separator writes one space, and only between two things — never before the first.
    assert_eq!("bleach", search_key("  ---  Bleach  ---  "));
    assert_eq!("death strawberry", search_key("Death & Strawberry"));
    // The ligatures NFD does not take apart, because they are letters and not a mark.
    assert_eq!("orsted", search_key("Ørsted"));
    assert_eq!("coeur aether strasse", search_key("Cœur Æther Straße"));
}

#[test]
fn a_collection_with_no_whole_number_in_it_has_no_gaps_to_report() {
    use leaf_server::store::text::gaps;
    // 45.5 and 108.5 are chapters between volumes, not volumes. With nothing whole to count
    // from, "which volumes are missing" has no answer worth inventing.
    assert!(gaps(&[45.5, 108.5], None, &[]).is_empty());
    assert!(gaps(&[], Some(4), &[]).is_empty());
}

#[test]
fn a_word_nobody_typed_is_near_nothing() {
    use leaf_server::store::text::{nearest, tolerance};
    // A term short enough to allow no mistakes at all: anything that is not a prefix of a
    // candidate is simply not that candidate.
    assert_eq!(0, tolerance("ab"));
    assert_eq!(Some(0), nearest("ab", ["abricot", "zz"].into_iter()));
    assert_eq!(None, nearest("qq", ["abricot", "zz"].into_iter()));
}

// -------------------------------------------------------------------- the keys

#[test]
fn a_secret_too_short_to_be_one_stops_the_server_rather_than_being_ignored() {
    use leaf_server::api::keys::Keys;
    // A short secret is not a key, it is a password somebody will guess. The throttle slows
    // an attacker down; it does not make this safe.
    let refused = Keys::parse(Some("phone:a:read")).unwrap_err().to_string();
    assert!(refused.contains("characters"), "{refused}");
}

#[test]
fn a_key_with_no_right_anyone_recognises_gets_the_read_one() {
    use leaf_server::api::keys::Keys;
    let keys = Keys::parse(Some("phone:1111111111111111:écrire,tout")).unwrap();
    let key = keys.recognise(Some("1111111111111111")).expect("the key");
    assert_eq!(1, key.permissions.len());
}

#[test]
fn no_secret_at_all_is_not_a_key() {
    use leaf_server::api::keys::Keys;
    let keys = Keys::parse(Some("phone:1111111111111111:read")).unwrap();
    assert!(keys.recognise(None).is_none());
    assert!(keys.recognise(Some("   ")).is_none());
    assert!(keys.recognise(Some("2222222222222222")).is_none());
}

// ------------------------------------------------------------------ the report

#[test]
fn a_report_with_more_than_sixteen_of_one_thing_says_how_many_more() {
    use leaf_server::scan::report::ScanReport;
    // A scan of a real library finds hundreds. A report nobody can read to the end is a
    // report nobody reads at all.
    let report = ScanReport {
        errors: (1..=20).map(|n| format!("erreur {n}")).collect(),
        chapters_without_start_page: vec!["Tome 1 → Chapitre 1".into()],
        ..Default::default()
    };

    let said = report.summary();
    assert!(said.contains("Errors (20)"), "{said}");
    assert!(said.contains("… and 4 more"), "{said}");
    assert!(said.contains("Chapters without a start page: 1"), "{said}");
}

// ------------------------------------------------------------------- the cache

#[test]
fn a_cache_with_no_budget_or_no_folder_is_left_alone() {
    use leaf_server::api::cache_budget::enforce;
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("a"), vec![0u8; 1024]).unwrap();

    enforce(dir.path(), 0);
    enforce(Path::new("/no/such/cache"), 4096);
    // Nothing was asked for, so nothing was taken.
    assert!(dir.path().join("a").is_file());
}

#[test]
fn a_cache_already_under_its_ceiling_keeps_everything() {
    use leaf_server::api::cache_budget::enforce;
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("a"), vec![0u8; 100]).unwrap();
    enforce(dir.path(), 1024 * 1024);
    assert!(dir.path().join("a").is_file());
}

#[cfg_attr(
    windows,
    ignore = "Windows has no permission that closes a folder or file to its owner"
)]
#[test]
fn a_cache_that_cannot_be_read_is_said_and_left() {
    if !common::permissions_bind() {
        // `root` walks through a closed folder: nothing here could be refused.
        return;
    }
    use leaf_server::api::cache_budget::enforce;
    let dir = tempfile::tempdir().unwrap();
    let cache = dir.path().join("cache");
    std::fs::create_dir(&cache).unwrap();
    read_only(&cache);
    // It exists and cannot be walked: said out loud rather than treated as empty, which
    // would look exactly like a cache that fits.
    enforce(&cache, 1);
    writable(&cache);
}

/// An empty file weighed nothing, so a cache of markers was a cache with no ceiling.
#[test]
fn an_empty_file_in_the_cache_costs_at_least_a_block() {
    use leaf_server::api::cache_budget::on_disk;
    let dir = tempfile::tempdir().unwrap();
    let marker = dir.path().join("marker.original");
    std::fs::write(&marker, b"").unwrap();
    assert!(on_disk(&std::fs::metadata(&marker).unwrap()) >= 4096);
}

#[test]
fn a_cache_of_empty_markers_is_trimmed_to_its_budget_like_any_other() {
    use leaf_server::api::cache_budget::enforce;
    let dir = tempfile::tempdir().unwrap();
    for n in 0..100 {
        std::fs::write(dir.path().join(format!("{n}.original")), b"").unwrap();
    }
    enforce(dir.path(), 40 * 4096);
    let left = std::fs::read_dir(dir.path()).unwrap().count();
    assert!(left <= 40, "{left} markers under a budget of forty blocks");
    assert!(left > 0, "trimmed to the budget, not emptied");
}

// ------------------------------------------------------------ one at a time

/// A warmer that panics mid-page drops its flight on the way out, and whoever was waiting
/// on it is woken at once to do the work itself — not left for the whole of its patience,
/// and never for ever.
#[test]
fn a_flight_that_ends_in_a_panic_wakes_who_waits_on_it() {
    use leaf_server::api::flight::{Flights, Takeoff};
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    let flights = Arc::new(Flights::default());
    let (airborne, took_off) = std::sync::mpsc::channel();
    let crashing = {
        let flights = Arc::clone(&flights);
        std::thread::spawn(move || {
            let _flight = flights.take_off("v1/0@1200", None);
            airborne.send(()).unwrap();
            std::thread::sleep(Duration::from_millis(200));
            panic!("a decoder that gave up");
        })
    };
    took_off.recv().unwrap();

    let started = Instant::now();
    assert!(matches!(
        flights.take_off("v1/0@1200", Some(Duration::from_secs(5))),
        Takeoff::Landed
    ));
    assert!(
        started.elapsed() < Duration::from_secs(2),
        "{:?}",
        started.elapsed()
    );
    assert!(crashing.join().is_err());
    assert!(
        flights.try_take_off("v1/0@1200").is_some(),
        "the work is free to do"
    );
}

#[test]
fn different_widths_of_one_page_do_not_wait_on_each_other() {
    use leaf_server::api::flight::{Flights, Takeoff};
    let flights = Flights::default();
    let _first = flights.take_off("v1/0@1200", None);
    let started = std::time::Instant::now();
    assert!(matches!(
        flights.take_off("v1/0@1000", Some(std::time::Duration::from_secs(5))),
        Takeoff::Mine(_)
    ));
    assert!(started.elapsed() < std::time::Duration::from_millis(500));
}

/// Bounded: a reader is better served by a second copy of the work than by a wait with no
/// end. And the warming does not wait at all — it has other pages to prepare.
#[test]
fn a_wait_for_someone_elses_work_runs_out_and_the_warming_does_not_wait() {
    use leaf_server::api::flight::{Flights, Takeoff};
    let flights = Flights::default();
    let _first = flights.take_off("k", None);
    assert!(matches!(
        flights.take_off("k", Some(std::time::Duration::from_millis(50))),
        Takeoff::TimedOut
    ));
    assert!(matches!(flights.take_off("k", None), Takeoff::Busy));
}

// ------------------------------------------------------------ which chapter

#[test]
fn a_volume_with_one_marker_and_no_start_page_answers_that_marker() {
    use leaf_server::api::dto::ChapterDto;
    use leaf_server::api::progress::chapter_at_page;

    let one = ChapterDto {
        id: "c1".into(),
        raw: "Chapitre 45.5".into(),
        label: "Chapitre 45.5".into(),
        number: Some(45.5),
        title: None,
        kind: "CHAPTER".into(),
        position: 1,
        start_page: None,
        entry_id: "v1".into(),
    };
    // A standalone chapter entry is one marker with no start page: it is the answer, on
    // every page of it. Treating the missing start page as zero used to answer "chapter 1"
    // confidently and wrongly.
    assert_eq!(
        chapter_at_page(std::slice::from_ref(&one), 0).map(|c| c.id),
        Some("c1".into())
    );
    assert_eq!(chapter_at_page(&[one], 40).map(|c| c.id), Some("c1".into()));
    assert!(chapter_at_page(&[], 0).is_none());
}

// -------------------------------------------------------- when a write cannot land

#[test]
fn a_write_that_cannot_be_renamed_into_place_leaves_nothing_beside_it() {
    // The bytes are written beside and then renamed, because a rename within a directory is
    // atomic. When the rename cannot happen the temporary must go with it, or the folder
    // fills with half-written files nobody will ever look at.
    use leaf_server::store::files::write_whole;
    let dir = tempfile::tempdir().unwrap();
    // The target is an existing, non-empty directory: writing beside it works, renaming a
    // file over it cannot.
    let occupied = dir.path().join("work.json");
    std::fs::create_dir(&occupied).unwrap();
    std::fs::write(occupied.join("inside"), b"x").unwrap();

    assert!(write_whole(&occupied, b"{}").is_err());
    let left: Vec<String> = std::fs::read_dir(dir.path())
        .unwrap()
        .flatten()
        .map(|e| e.file_name().to_string_lossy().to_string())
        .collect();
    assert_eq!(left, vec!["work.json".to_string()], "no .part left behind");
}

#[test]
fn a_sidecar_that_cannot_be_rewritten_leaves_the_archive_as_it_was() {
    // The whole archive is rewritten beside the original and swapped in. A failure halfway
    // through must take the half-written copy with it and leave the volume untouched.
    use leaf_server::archive::cbz_writer::replace_sidecar;
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("Tome 1.cbz");
    std::fs::write(&path, b"not a zip at all").unwrap();

    assert!(replace_sidecar(&path, "entry.json", b"{\"leaf\":1}").is_err());
    assert_eq!(std::fs::read(&path).unwrap(), b"not a zip at all");
    let left: Vec<String> = std::fs::read_dir(dir.path())
        .unwrap()
        .flatten()
        .map(|e| e.file_name().to_string_lossy().to_string())
        .collect();
    assert_eq!(
        left,
        vec!["Tome 1.cbz".to_string()],
        "no temporary left behind"
    );
}

/// Two writers, one target, and the file they both write beside.
///
/// A temporary named only after its target is shared by everything writing that target at
/// once: they interleave their bytes into the one file and then each renames it over the
/// original. On a sidecar that costs a record; on a volume — `GET /entries/{id}/file` stamps
/// the archive before it hands it over, so two readers downloading the same volume is all it
/// takes — it costs the volume.
#[test]
fn two_writers_of_one_file_do_not_share_a_temporary() {
    use leaf_server::store::files::beside;
    let target = Path::new("/library/Bleach/Tome 1.cbz");

    let mine = beside(target, "leaf-tmp");
    let theirs = std::thread::spawn(move || beside(target, "leaf-tmp"))
        .join()
        .unwrap();

    assert_ne!(mine, theirs);
    // In the same folder, both of them: a rename is only atomic within one directory.
    assert_eq!(target.parent(), mine.parent());
    assert_eq!(target.parent(), theirs.parent());
}

/// The same thing at full speed, on the operation that actually does it.
#[test]
fn a_volume_stamped_by_four_threads_at_once_is_still_a_volume() {
    use leaf_server::archive::cbz_writer::replace_sidecar;
    use std::io::Write;
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("Tome 1.cbz");

    let mut zip = zip::ZipWriter::new(std::fs::File::create(&path).unwrap());
    zip.start_file::<_, ()>("000.jpg", zip::write::SimpleFileOptions::default())
        .unwrap();
    zip.write_all(&[7u8; 64 * 1024]).unwrap();
    zip.finish().unwrap();

    let start = std::sync::Arc::new(std::sync::Barrier::new(4));
    let mut threads = Vec::new();
    for n in 0..4 {
        let path = path.clone();
        let start = std::sync::Arc::clone(&start);
        threads.push(std::thread::spawn(move || {
            start.wait();
            for round in 0..5 {
                let said = format!("{{\"leaf\":1,\"id\":\"{n}-{round}\"}}");
                replace_sidecar(&path, "entry.json", said.as_bytes()).unwrap();
            }
        }));
    }
    for thread in threads {
        thread.join().unwrap();
    }

    // Whoever wrote last, the archive still opens, the sidecar is one of the twenty that
    // were written, and the 64 KB beside it came through untouched. A shared temporary
    // leaves a truncated zip that fails all three.
    let read = leaf_server::archive::cbz::read(&path, false).expect("the archive still opens");
    let said = read.sidecar("entry.json").expect("the sidecar is there");
    assert!(
        std::str::from_utf8(said)
            .unwrap()
            .starts_with("{\"leaf\":1"),
        "one whole sidecar, not two halves: {}",
        String::from_utf8_lossy(said)
    );
    let page = leaf_server::archive::cbz::extract(&path, "000.jpg")
        .expect("reading the page")
        .expect("the page is still in the volume");
    assert_eq!(
        vec![7u8; 64 * 1024],
        page,
        "the page came through untouched"
    );
}

#[test]
fn an_inbox_on_another_filesystem_copies_instead_of_renaming() {
    // Committing an import is a rename, instant and atomic. Across two volumes it becomes a
    // multi-gigabyte copy — which is why the server warns about it at startup, and why it
    // still has to work when somebody sets it up that way anyway.
    use leaf_server::api::intake::move_or_copy;

    let shm = std::path::Path::new("/dev/shm");
    if !shm.is_dir() {
        return; // no second filesystem to hand: the rename path is covered elsewhere
    }
    let source = shm.join(format!("leaf-test-{}.cbz", std::process::id()));
    std::fs::write(&source, b"nine gigabytes, in spirit").unwrap();

    let dir = tempfile::tempdir().unwrap();
    let target = dir.path().join("Tome 1.cbz");
    move_or_copy(&source, &target).expect("across two volumes");

    assert_eq!(
        std::fs::read(&target).unwrap(),
        b"nine gigabytes, in spirit"
    );
    assert!(
        !source.exists(),
        "the original goes, as a rename would have taken it"
    );
}

// ------------------------------------------------------------------ the runner

#[test]
fn a_scan_that_fails_says_why_rather_than_only_writing_it_down() {
    // A scan that quietly did nothing is worse than one that says why: the failure has to
    // reach /scan, not only the log.
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    let runner = Arc::new(ScanRunner::default());
    assert!(runner.start("Essai", || {
        Err(anyhow::anyhow!("the library is not there"))
    }));

    let deadline = Instant::now() + Duration::from_secs(30);
    loop {
        let status = runner.status();
        if status.state == "DONE" {
            // Named on its own field rather than buried in a paragraph: a client shows a
            // failure differently from a count, and cannot if it has to read prose to
            // tell them apart.
            let said = status.report.expect("a report").failure.unwrap_or_default();
            assert!(said.contains("the library is not there"), "{said}");
            return;
        }
        assert!(Instant::now() < deadline, "the scan never finished");
        std::thread::sleep(Duration::from_millis(20));
    }
}

#[test]
fn a_scan_asked_for_twice_only_starts_once() {
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::Arc;

    let runner = Arc::new(ScanRunner::default());
    let (gate, wait) = std::sync::mpsc::channel::<()>();
    let started = runner.start("Long", move || {
        let _ = wait.recv();
        Ok(Default::default())
    });
    assert!(started);
    // While it runs, a second is refused rather than queued behind it.
    assert!(!runner.start("Encore", || Ok(Default::default())));
    let _ = gate.send(());
}

#[test]
fn a_scan_asked_while_one_runs_runs_once_more_after_it() {
    // An import committed while a scan was reading the library was installed on disk and
    // never indexed: the commit's own request was told a scan was running, and the running
    // one had already passed that folder. Three asks while it runs are one more pass.
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    let runner = Arc::new(ScanRunner::default());
    let passes = Arc::new(AtomicUsize::new(0));
    let (gate, wait) = std::sync::mpsc::channel::<()>();
    let first = Arc::clone(&passes);
    assert!(runner.start("Long", move || {
        let _ = wait.recv();
        first.fetch_add(1, Ordering::SeqCst);
        Ok(Default::default())
    }));
    for _ in 0..3 {
        let again = Arc::clone(&passes);
        runner.start_or_again("Encore", move || {
            again.fetch_add(1, Ordering::SeqCst);
            Ok(Default::default())
        });
    }
    assert_eq!(0, passes.load(Ordering::SeqCst));
    let _ = gate.send(());

    let deadline = Instant::now() + Duration::from_secs(30);
    while runner.status().state != "DONE" {
        assert!(Instant::now() < deadline, "the scans never finished");
        std::thread::sleep(Duration::from_millis(10));
    }
    assert_eq!(2, passes.load(Ordering::SeqCst));
}

#[test]
fn asking_for_a_scan_while_none_runs_runs_it_once() {
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    let runner = Arc::new(ScanRunner::default());
    let passes = Arc::new(AtomicUsize::new(0));
    let counted = Arc::clone(&passes);
    runner.start_or_again("Seul", move || {
        counted.fetch_add(1, Ordering::SeqCst);
        Ok(Default::default())
    });
    let deadline = Instant::now() + Duration::from_secs(30);
    while runner.status().state != "DONE" {
        assert!(Instant::now() < deadline, "the scan never finished");
        std::thread::sleep(Duration::from_millis(10));
    }
    std::thread::sleep(Duration::from_millis(100));
    assert_eq!(1, passes.load(Ordering::SeqCst));
}

#[test]
fn scans_asked_as_one_ends_never_run_side_by_side_nor_go_unanswered() {
    // The flag was cleared twice on the way out; a scan started between the two had it
    // cleared under it, and a third could run beside it. Asked from several threads at the
    // instant scans end, two must never overlap, and a pass must begin after the last ask.
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    for _ in 0..200 {
        let runner = Arc::new(ScanRunner::default());
        let inside = Arc::new(AtomicUsize::new(0));
        let overlapped = Arc::new(AtomicUsize::new(0));
        // Asks made so far, counted before each call; a pass notes how many it began after.
        let asked = Arc::new(AtomicUsize::new(0));
        let began_after = Arc::new(AtomicUsize::new(0));
        let askers: Vec<_> = (0..4usize)
            .map(|_| {
                let (runner, inside, overlapped, asked, began_after) = (
                    Arc::clone(&runner),
                    Arc::clone(&inside),
                    Arc::clone(&overlapped),
                    Arc::clone(&asked),
                    Arc::clone(&began_after),
                );
                std::thread::spawn(move || {
                    for _ in 0..5 {
                        let (inside, overlapped, asked, began_after) = (
                            Arc::clone(&inside),
                            Arc::clone(&overlapped),
                            Arc::clone(&asked),
                            Arc::clone(&began_after),
                        );
                        asked.fetch_add(1, Ordering::SeqCst);
                        runner.start_or_again("Course", move || {
                            if inside.fetch_add(1, Ordering::SeqCst) > 0 {
                                overlapped.fetch_add(1, Ordering::SeqCst);
                            }
                            began_after.store(asked.load(Ordering::SeqCst), Ordering::SeqCst);
                            std::thread::sleep(Duration::from_micros(300));
                            inside.fetch_sub(1, Ordering::SeqCst);
                            Ok(Default::default())
                        });
                    }
                })
            })
            .collect();
        for a in askers {
            a.join().unwrap();
        }
        let deadline = Instant::now() + Duration::from_secs(30);
        while runner.status().state != "DONE" {
            assert!(Instant::now() < deadline, "the scans never finished");
            std::thread::sleep(Duration::from_millis(1));
        }
        assert_eq!(
            0,
            overlapped.load(Ordering::SeqCst),
            "two scans ran at once"
        );
        // The last pass to run began once every ask had been made: no ask went unanswered.
        assert_eq!(
            20,
            began_after.load(Ordering::SeqCst),
            "the last request ran before the last ask"
        );
    }
}

#[test]
fn a_scan_asked_for_while_one_dies_still_runs_after_it() {
    // A pass that panicked freed the flag and left the scan asked for meanwhile in the
    // runner, unrun: an import committed during it stayed out of the index.
    use leaf_server::scan::runner::ScanRunner;
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Arc;
    use std::time::{Duration, Instant};

    let runner = Arc::new(ScanRunner::default());
    let (gate, wait) = std::sync::mpsc::channel::<()>();
    assert!(runner.start("Mourant", move || {
        let _ = wait.recv();
        panic!("the scanner fell over");
    }));
    let passes = Arc::new(AtomicUsize::new(0));
    let counted = Arc::clone(&passes);
    runner.start_or_again("Suivant", move || {
        counted.fetch_add(1, Ordering::SeqCst);
        Ok(Default::default())
    });
    let _ = gate.send(());

    let deadline = Instant::now() + Duration::from_secs(30);
    while passes.load(Ordering::SeqCst) == 0 {
        assert!(Instant::now() < deadline, "the scan asked for never ran");
        std::thread::sleep(Duration::from_millis(5));
    }
}

// -------------------------------------------------------- is it the same volume

#[test]
fn two_files_carrying_one_id_are_the_same_volume_whatever_else_they_say() {
    use leaf_server::api::intake::same_volume;
    use leaf_server::metadata::sidecars::EntryJson;

    let stamped = |id: &str, title: &str| EntryJson {
        leaf: Some(1),
        id: Some(id.into()),
        work: Some("Bleach".into()),
        title: Some(title.into()),
        ..Default::default()
    };
    // The stamp is the identity: it is put there so a file that leaves can find its way
    // home, and a title edited on the way out changes nothing about which volume it is.
    assert!(same_volume(
        Some(&stamped("v1", "Tome 1")),
        Some(&stamped("v1", "Autre"))
    ));
    assert!(!same_volume(
        Some(&stamped("v1", "Tome 1")),
        Some(&stamped("v2", "Tome 1"))
    ));
}

#[test]
fn a_file_that_names_no_work_cannot_be_shown_to_be_the_same_as_anything() {
    use leaf_server::api::intake::same_volume;
    use leaf_server::metadata::sidecars::EntryJson;

    // Silence is never a match. The answer to "I cannot tell" is to keep both, not to write
    // one over the other and find out afterwards.
    let quiet = EntryJson {
        leaf: Some(1),
        number: Some(1.0),
        ..Default::default()
    };
    let named = EntryJson {
        leaf: Some(1),
        work: Some("Bleach".into()),
        number: Some(1.0),
        ..Default::default()
    };
    assert!(!same_volume(Some(&quiet), Some(&named)));
    assert!(!same_volume(Some(&quiet), Some(&quiet)));
    assert!(!same_volume(None, Some(&named)));
    assert!(!same_volume(Some(&named), None));
}

// ---------------------------------------------------------------- odds and ends

#[test]
fn a_universe_whose_name_is_only_punctuation_hides_nothing() {
    use leaf_server::store::text::composed_name;
    // The needle folds to nothing. An empty needle would match every title rather than
    // none, so a universe called "···" must not swallow the whole shelf.
    assert_eq!("··· · Bleach", composed_name(Some("···"), "Bleach", None));
    assert_eq!(
        "Terres d'Arran · Elfes",
        composed_name(Some("Terres d'Arran"), "Elfes", None)
    );
    // The universe is dropped when the work already repeats it.
    assert_eq!(
        "Bleach · Poche",
        composed_name(Some("Bleach"), "Bleach", Some("Poche"))
    );
}

#[test]
fn a_document_that_is_not_xml_at_all_is_nothing() {
    use leaf_server::metadata::legacy_comic_info::read;
    // Not "half a document": a prefix that parses and then stops is exactly what a sidecar
    // being written by an edit looks like from a scan reading it at the same moment.
    assert!(read(b"<ComicInfo><Title>Bleach</Title></Comic Info>").is_none());
    assert!(read(b"<<<>>>").is_none());
    assert!(read(b"<ComicInfo attr=unquoted></ComicInfo>").is_none());
}

#[test]
fn an_archive_that_cannot_be_opened_says_which_archive_and_which_member() {
    use leaf_server::archive::cbz::extract;
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("Tome 1.cbz");
    // A zip whose directory is corrupt: not "the member is not there", which is an answer,
    // but "this is not an archive", which is a failure worth naming.
    std::fs::write(&path, b"PK\x03\x04 and then nothing that follows").unwrap();
    let refused = extract(&path, "entry.json").unwrap_err().to_string();
    assert!(refused.contains("Tome 1.cbz"), "{refused}");
}

// Mode bits on a folder, which Windows does not have.
#[cfg(unix)]
#[test]
fn a_cache_folder_that_cannot_be_walked_is_said_and_left_alone() {
    if !common::permissions_bind() {
        // `root` walks through a closed folder: nothing here could be refused.
        return;
    }
    use leaf_server::api::cache_budget::enforce;
    let dir = tempfile::tempdir().unwrap();
    let cache = dir.path().join("cache");
    std::fs::create_dir(&cache).unwrap();
    std::fs::write(cache.join("a"), vec![0u8; 4096]).unwrap();
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&cache, std::fs::Permissions::from_mode(0o000)).unwrap();
        // It exists and cannot be read: said out loud rather than treated as empty, which
        // would look exactly like a cache that already fits.
        enforce(&cache, 1);
    }
    // However the folder was shut, put back to where `TempDir` can delete it.
    writable(&cache);
    assert!(
        cache.join("a").is_file(),
        "nothing may be deleted on a guess"
    );
}

// -------------------------------------------------------------- the private key's mode

#[test]
#[cfg(unix)]
fn only_0600_and_0400_shut_a_private_key_to_everyone_but_its_owner() {
    use leaf_server::net::tls::reachable_by_others;

    // A mode a key is actually written or hardened to (0600, the server's own; 0400, an
    // operator's stricter one) against every neighbour that leaves one bit of group or
    // other read, write or execute set — the cases `close_private` was rewritten once to
    // tell apart, see its comment on `reachable_by_others`.
    for closed in [0o600, 0o400] {
        assert!(
            !reachable_by_others(closed),
            "{closed:04o} must shut out everyone but the owner"
        );
    }
    for open in [0o644, 0o640, 0o604, 0o660, 0o606, 0o777] {
        assert!(
            reachable_by_others(open),
            "{open:04o} must be reachable by others"
        );
    }
}

#[test]
fn scan_findings_omit_empty_fields_and_serialize_nonzero_counts() {
    use leaf_server::scan::report::ScanReport;
    let empty = serde_json::to_value(ScanReport::default().findings()).unwrap();
    assert!(empty.get("chaptersWithoutStartPage").is_none());
    assert!(empty.get("findings").is_none());
    assert!(empty.get("failure").is_none());

    let report = ScanReport {
        chapters_without_start_page: vec!["Tome 1 → Chapitre 1".into()],
        errors: (0..20).map(|n| format!("file {n}")).collect(),
        ..Default::default()
    };
    let found = serde_json::to_value(report.findings()).unwrap();
    assert_eq!(1, found["chaptersWithoutStartPage"]);
    assert_eq!(20, found["findings"][0]["total"]);
    assert_eq!(16, found["findings"][0]["items"].as_array().unwrap().len());
}

#[test]
fn a_database_parent_that_is_a_file_is_reported() {
    use leaf_server::store::Db;
    let dir = tempfile::tempdir().unwrap();
    let parent = dir.path().join("file");
    std::fs::write(&parent, "occupied").unwrap();
    let error = Db::open(&parent.join("index.sqlite"))
        .err()
        .expect("not a directory");
    assert!(error.to_string().contains("creating"), "{error:#}");
}

#[test]
fn a_database_path_that_is_a_directory_is_reported() {
    use leaf_server::store::Db;
    let dir = tempfile::tempdir().unwrap();
    let error = Db::open(dir.path()).err().expect("not a database file");
    assert!(error.to_string().contains("opening"), "{error:#}");
}

// ------------------------------------------------------------------ attempts

fn a_brake_of_three() -> std::sync::Arc<leaf_server::api::throttle::Throttle> {
    use std::time::Duration;
    std::sync::Arc::new(
        leaf_server::api::throttle::Throttle::new(
            3,
            Duration::from_secs(300),
            Duration::from_secs(900),
        )
        .counting("wrong codes"),
    )
}

#[test]
fn guesses_in_flight_count_before_they_are_judged() {
    let brake = a_brake_of_three();
    let held: Vec<_> = (0..3).map(|_| brake.attempt("d").expect("room")).collect();
    // The fourth is refused while three are still being hashed, before any has failed.
    assert!(brake.attempt("d").is_err());
    assert!(brake.attempt("other").is_ok(), "only that caller");
    for attempt in held {
        attempt.failed();
    }
    assert!(brake.blocked_for("d").is_some());
}

#[test]
fn a_right_guess_does_not_lift_a_block_its_neighbours_earned() {
    let brake = a_brake_of_three();
    let right = brake.attempt("d").unwrap();
    let wrong: Vec<_> = (0..2).map(|_| brake.attempt("d").unwrap()).collect();
    brake.record_failure("d");
    for attempt in wrong {
        attempt.failed();
    }
    assert!(brake.blocked_for("d").is_some());
    right.succeeded();
    assert!(brake.blocked_for("d").is_some(), "still blocked");
}

#[test]
fn a_right_guess_clears_the_count_when_nothing_is_blocked() {
    let brake = a_brake_of_three();
    brake.attempt("d").unwrap().failed();
    brake.attempt("d").unwrap().failed();
    brake.attempt("d").unwrap().succeeded();
    brake.attempt("d").unwrap().failed();
    brake.attempt("d").unwrap().failed();
    assert!(brake.blocked_for("d").is_none());
}

#[test]
fn an_abandoned_guess_counts_and_gives_its_slot_back() {
    let brake = a_brake_of_three();
    // A request dropped mid-hash: neither kept for ever nor let off.
    drop(brake.attempt("d").unwrap());
    drop(brake.attempt("d").unwrap());
    assert!(brake.blocked_for("d").is_none());
    drop(brake.attempt("d").unwrap());
    assert!(
        brake.blocked_for("d").is_some(),
        "three dropped are three failed"
    );
}

#[test]
fn a_guess_that_judged_nothing_gives_its_slot_back_uncounted() {
    let brake = a_brake_of_three();
    for _ in 0..10 {
        brake.attempt("d").unwrap().void();
    }
    assert!(brake.blocked_for("d").is_none());
    assert!(brake.attempt("d").is_ok());
}

// ----------------------------------------------------------- the name of a copy

mod copy_names {
    use leaf_server::store::naming::{file_name, Parts};

    fn parts<'a>(universe: Option<&'a str>, work: &'a str) -> Parts<'a> {
        Parts {
            universe,
            work,
            edition: None,
            editions: 1,
            chapter: false,
            number: Some(1.0),
            title: None,
            file: "Tome 3.CBZ",
        }
    }

    #[test]
    fn a_volume_says_its_series_and_its_number_in_three_digits() {
        let mut p = parts(None, "Les Chevaliers du Zodiaque");
        p.number = Some(12.0);
        assert_eq!("chevaliers-du-zodiaque_tome_012.cbz", file_name(&p));
    }

    #[test]
    fn a_number_that_rounds_up_to_the_next_whole_is_named_for_it() {
        let mut p = parts(None, "Les Chevaliers du Zodiaque");
        p.number = Some(12.9996);
        assert_eq!("chevaliers-du-zodiaque_tome_013.cbz", file_name(&p));
    }

    #[test]
    fn a_series_named_like_its_universe_is_said_once() {
        let mut p = parts(Some("Dragon Ball"), "Dragon Ball");
        p.edition = Some("Perfect Edition");
        p.editions = 2;
        p.number = Some(3.0);
        assert_eq!("dragon-ball_perfect-edition_tome_003.cbz", file_name(&p));
    }

    #[test]
    fn a_series_that_contains_its_universe_keeps_its_own_name_so_two_series_never_meet() {
        let sub = parts(Some("Naruto"), "Naruto Shippuden");
        let main = parts(Some("Naruto"), "Naruto");
        assert_eq!("naruto-shippuden_tome_001.cbz", file_name(&sub));
        assert_eq!("naruto_tome_001.cbz", file_name(&main));
    }

    #[test]
    fn a_universe_is_not_found_inside_a_longer_word() {
        let p = parts(Some("Ham"), "Hamlet");
        assert_eq!("ham_hamlet_tome_001.cbz", file_name(&p));
    }

    #[test]
    fn elisions_and_apostrophes_are_words_apart() {
        let mut p = parts(None, "L'Attaque des Titans");
        p.chapter = true;
        p.number = Some(139.5);
        assert_eq!("attaque-des-titans_chapitre_0139.5.cbz", file_name(&p));
        let q = parts(Some("Les Terres d'Arran"), "Elfes");
        assert_eq!("terres-d-arran_elfes_tome_001.cbz", file_name(&q));
    }

    #[test]
    fn a_name_that_is_only_an_article_or_starts_with_i_keeps_it() {
        assert_eq!("le_tome_001.cbz", file_name(&parts(None, "Le")));
        assert_eq!(
            "i-am-a-hero_tome_001.cbz",
            file_name(&parts(None, "I Am a Hero"))
        );
    }

    #[test]
    fn the_edition_is_said_only_beside_another() {
        let mut p = parts(None, "Death Note");
        p.edition = Some("Black Edition");
        assert_eq!("death-note_tome_001.cbz", file_name(&p));
        p.editions = 2;
        assert_eq!("death-note_black-edition_tome_001.cbz", file_name(&p));
    }

    #[test]
    fn a_side_story_is_marked_negative_and_zero_is_a_number() {
        let mut p = parts(None, "Death Note");
        p.number = Some(-1.0);
        assert_eq!("death-note_tome_m001.cbz", file_name(&p));
        p.number = Some(0.0);
        assert_eq!("death-note_tome_000.cbz", file_name(&p));
    }

    #[test]
    fn a_book_with_no_number_goes_by_its_title_then_by_its_old_name() {
        let mut p = parts(None, "Akira Artbook");
        p.number = None;
        p.title = Some("Le Grand Livre");
        assert_eq!("akira-artbook_grand-livre.cbz", file_name(&p));
        p.title = None;
        p.file = "Hors Série Spécial.cbz";
        assert_eq!("akira-artbook_hors-serie-special.cbz", file_name(&p));
    }

    #[test]
    fn a_script_without_latin_letters_is_kept_and_stays_inside_a_file_name() {
        let p = parts(None, "進撃の巨人");
        assert_eq!("進撃の巨人_tome_001.cbz", file_name(&p));
        let long = "あ".repeat(100);
        assert!(file_name(&parts(Some(&long), &long)).len() < 255);
    }
}

// ------------------------------------------------------- the name of a folder

mod folder_names {
    use leaf_server::store::naming::folder_name;

    #[test]
    fn a_folder_keeps_the_accents_of_its_name() {
        assert_eq!(
            "Les Chroniques d'Arran Ⅱ",
            folder_name("Les Chroniques d'Arran Ⅱ")
        );
        assert_eq!("Élève modèle", folder_name("Élève modèle"));
    }

    #[test]
    fn a_slash_in_a_title_does_not_make_a_subfolder() {
        assert_eq!("Fate-Zero", folder_name("Fate/Zero"));
        assert_eq!("Re-Zero", folder_name("Re:Zero ? *"));
    }

    #[test]
    fn a_name_made_of_dots_is_not_a_traversal() {
        assert_eq!("Sans nom", folder_name(".."));
        assert_eq!("Sans nom", folder_name("."));
        assert_eq!("Bleach", folder_name("Bleach..."));
    }

    #[test]
    fn a_long_name_is_cut_on_a_character() {
        let long = "é".repeat(200);
        let cut = folder_name(&long);
        assert!(cut.len() <= 120);
        assert!(cut.chars().all(|c| c == 'é') && !cut.is_empty());
    }

    #[test]
    fn a_reserved_name_is_not_left_alone() {
        assert_eq!("CON_", folder_name("CON"));
        assert_eq!("lpt1_", folder_name("lpt1"));
        assert_eq!("Console", folder_name("Console"));
    }

    #[test]
    fn an_empty_name_has_a_fallback() {
        assert_eq!("Sans nom", folder_name(""));
        assert_eq!("Sans nom", folder_name("   "));
        assert_eq!("Sans nom", folder_name("???"));
    }

    #[test]
    fn spaces_are_folded_and_the_ends_trimmed() {
        assert_eq!("Dragon Ball Z", folder_name("  Dragon   Ball \t Z "));
    }
}
