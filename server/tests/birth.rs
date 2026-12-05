//! A restricted profile's age is worked out from the month it was born, so that it changes by
//! itself — and the profile is let go at eighteen, or at the highest age a work of the library
//! asks for if that is later, and held again the day a work asks for more.

use std::sync::Arc;

use leaf_server::store::profiles::{
    this_month, Born, CodeScope, Kind, NewProfile, Profile, ProfilePatch, ProfileRefusal, Profiles,
    Rights,
};
use leaf_server::store::Db;

const NOW: i64 = 1_790_000_000_000;

struct Fixture {
    _dir: tempfile::TempDir,
    db: Arc<Db>,
    profiles: Profiles,
}

impl Fixture {
    fn new() -> Self {
        let dir = tempfile::tempdir().expect("a directory");
        let db = Arc::new(Db::open(&dir.path().join("index.sqlite")).expect("opening"));
        let profiles = Profiles::new(db.clone());
        profiles
            .set_code("2468", CodeScope::Restricted)
            .unwrap()
            .unwrap();
        Fixture {
            _dir: dir,
            db,
            profiles,
        }
    }

    fn child(
        &self,
        name: &str,
        color: &str,
        born: Option<Born>,
    ) -> Result<Profile, ProfileRefusal> {
        self.profiles
            .create(
                NewProfile {
                    name: name.into(),
                    color: color.into(),
                    restricted: true,
                    max_age: None,
                    born,
                    rights: Rights::default(),
                },
                NOW,
            )
            .unwrap()
    }

    fn a_work_rated(&self, age: u8) {
        self.db
            .write(|cx| {
                cx.execute(
                    "INSERT INTO work (id, name, path, age) VALUES (?1, ?1, ?1, ?2)",
                    rusqlite::params![format!("w{age}"), age],
                )
            })
            .unwrap();
    }
}

/// The month that makes someone exactly `years` old today, and `extra` months more.
fn born_years_ago(years: u32, extra: u32) -> Born {
    let now = this_month();
    let months = now.year * 12 + now.month - 1 - years * 12 - extra;
    Born {
        year: months / 12,
        month: months % 12 + 1,
    }
}

#[test]
fn a_birth_month_is_read_only_as_year_dash_month() {
    assert_eq!(
        Born::parse("2016-03"),
        Some(Born {
            year: 2016,
            month: 3
        })
    );
    for wrong in [
        "2016-3",
        "16-03",
        "2016-13",
        "2016-00",
        "2016/03",
        "",
        "mars 2016",
        "2016-03-01",
    ] {
        assert_eq!(Born::parse(wrong), None, "{wrong}");
    }
    assert_eq!(
        Born {
            year: 2016,
            month: 3
        }
        .text(),
        "2016-03"
    );
}

#[test]
fn the_age_changes_at_the_month_and_not_before() {
    let born = Born {
        year: 2016,
        month: 3,
    };
    assert_eq!(
        born.age_in(Born {
            year: 2026,
            month: 2
        }),
        Some(9)
    );
    assert_eq!(
        born.age_in(Born {
            year: 2026,
            month: 3
        }),
        Some(10)
    );
    assert_eq!(
        born.age_in(Born {
            year: 2015,
            month: 12
        }),
        None
    );
}

#[test]
fn a_child_reads_under_the_age_its_birth_month_gives() {
    let f = Fixture::new();
    let child = f
        .child("Léo", "corail", Some(born_years_ago(10, 2)))
        .unwrap();
    assert_eq!(child.kind, Kind::Restricted);
    assert_eq!(child.max_age, Some(10));
    assert!(child.born.is_some());
    // Eleven months short of eleven: still ten.
    let almost = f
        .child("Zoé", "azur", Some(born_years_ago(10, 11)))
        .unwrap();
    assert_eq!(almost.max_age, Some(10));
}

#[test]
fn a_month_in_the_future_or_a_baby_is_refused() {
    let f = Fixture::new();
    let next_year = Born {
        year: this_month().year + 1,
        month: 1,
    };
    assert_eq!(
        f.child("A", "corail", Some(next_year)).unwrap_err(),
        ProfileRefusal::BadBorn
    );
    assert_eq!(
        f.child("B", "azur", Some(born_years_ago(1, 0)))
            .unwrap_err(),
        ProfileRefusal::BadBorn
    );
    assert_eq!(
        f.child("C", "prune", Some(born_years_ago(31, 0)))
            .unwrap_err(),
        ProfileRefusal::BadBorn
    );
}

#[test]
fn a_reader_has_no_birth_month() {
    let f = Fixture::new();
    let made = f.profiles.create(
        NewProfile {
            name: "Camille".into(),
            color: "prune".into(),
            restricted: false,
            max_age: None,
            born: Some(born_years_ago(10, 0)),
            rights: Rights::default(),
        },
        NOW,
    );
    assert_eq!(made.unwrap().unwrap_err(), ProfileRefusal::BadBorn);
}

#[test]
fn a_profile_is_let_go_at_eighteen_when_no_work_asks_more() {
    let f = Fixture::new();
    f.a_work_rated(16);
    let young = f
        .child("Léo", "corail", Some(born_years_ago(17, 11)))
        .unwrap();
    assert_eq!((young.kind, young.max_age), (Kind::Restricted, Some(17)));
    let grown = f.child("Max", "azur", Some(born_years_ago(18, 0))).unwrap();
    assert_eq!(grown.kind, Kind::Reader);
    assert!(grown.released);
    assert_eq!(grown.max_age, None);
}

#[test]
fn a_work_rated_above_keeps_it_restricted_until_that_age() {
    let f = Fixture::new();
    f.a_work_rated(12);
    f.a_work_rated(22);
    let at_nineteen = f
        .child("Léo", "corail", Some(born_years_ago(19, 0)))
        .unwrap();
    assert_eq!(
        (at_nineteen.kind, at_nineteen.max_age),
        (Kind::Restricted, Some(19))
    );
    let at_twenty_two = f.child("Max", "azur", Some(born_years_ago(22, 0))).unwrap();
    assert_eq!(at_twenty_two.kind, Kind::Reader);
}

#[test]
fn a_work_added_later_holds_a_released_profile_again_without_anything_written() {
    let f = Fixture::new();
    let grown = f.child("Max", "azur", Some(born_years_ago(20, 0))).unwrap();
    assert_eq!(grown.kind, Kind::Reader);
    f.a_work_rated(21);
    let held = f.profiles.get(&grown.id).unwrap().unwrap();
    assert_eq!((held.kind, held.max_age), (Kind::Restricted, Some(20)));
    assert!(!held.released);
    assert_eq!(
        f.profiles
            .list()
            .unwrap()
            .iter()
            .filter(|p| p.kind == Kind::Restricted)
            .count(),
        1
    );
}

#[test]
fn renaming_a_released_profile_does_not_release_it_for_good() {
    let f = Fixture::new();
    let grown = f.child("Max", "azur", Some(born_years_ago(20, 0))).unwrap();
    let renamed = f
        .profiles
        .update(
            &grown.id,
            ProfilePatch {
                name: Some("Maxime".into()),
                ..ProfilePatch::default()
            },
        )
        .unwrap()
        .unwrap();
    assert!(renamed.released);
    f.a_work_rated(25);
    let held = f.profiles.get(&grown.id).unwrap().unwrap();
    assert_eq!(
        (held.kind, held.name.as_str()),
        (Kind::Restricted, "Maxime")
    );
}

#[test]
fn renaming_a_child_keeps_its_birth_month_and_not_the_age_worked_out_from_it() {
    let f = Fixture::new();
    let child = f
        .child("Léo", "corail", Some(born_years_ago(10, 0)))
        .unwrap();
    let renamed = f
        .profiles
        .update(
            &child.id,
            ProfilePatch {
                name: Some("Léon".into()),
                ..ProfilePatch::default()
            },
        )
        .unwrap()
        .unwrap();
    assert_eq!(renamed.born, child.born);
}

#[test]
fn a_birth_month_replaces_the_fixed_age_and_the_fixed_age_replaces_it_back() {
    let f = Fixture::new();
    let child = f
        .profiles
        .create(
            NewProfile {
                name: "Léo".into(),
                color: "corail".into(),
                restricted: true,
                max_age: Some(9),
                born: None,
                rights: Rights::default(),
            },
            NOW,
        )
        .unwrap()
        .unwrap();
    assert_eq!((child.max_age, child.born), (Some(9), None));
    let born = f
        .profiles
        .update(
            &child.id,
            ProfilePatch {
                born: Some(born_years_ago(12, 0)),
                ..ProfilePatch::default()
            },
        )
        .unwrap()
        .unwrap();
    assert_eq!((born.max_age, born.born.is_some()), (Some(12), true));
    let fixed = f
        .profiles
        .update(
            &child.id,
            ProfilePatch {
                max_age: Some(8),
                ..ProfilePatch::default()
            },
        )
        .unwrap()
        .unwrap();
    assert_eq!((fixed.max_age, fixed.born), (Some(8), None));
}
