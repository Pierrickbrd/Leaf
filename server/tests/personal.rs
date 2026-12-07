//! Who may have a personal library, and what the table keeps of it.

use std::sync::Arc;

use leaf_server::crypto::keys::{Argon, Envelope, Kind, MasterKey, Secret};
use leaf_server::store::personal::{may_have, personal_id, Libraries, Refusal, Standing, COMMON};
use leaf_server::store::profiles::{NewProfile, Profile, Profiles, Rights};
use leaf_server::store::schema::DEFAULT_PROFILE;
use leaf_server::store::Db;

const NOW: i64 = 1_790_000_000_000;
const CHEAP: Argon = Argon { m: 64, t: 1, p: 1 };

struct Fixture {
    _dir: tempfile::TempDir,
    db: Arc<Db>,
    profiles: Profiles,
    libraries: Libraries,
    made: std::cell::Cell<usize>,
}

fn fixture() -> Fixture {
    let dir = tempfile::tempdir().unwrap();
    let db = Arc::new(Db::open(&dir.path().join("leaf.sqlite")).unwrap());
    Fixture {
        profiles: Profiles::new(db.clone()),
        libraries: Libraries::new(db.clone()),
        db,
        made: std::cell::Cell::new(1),
        _dir: dir,
    }
}

impl Fixture {
    fn profile(&self, name: &str, restricted: bool, import: bool) -> Profile {
        // A colour each, the principal having the first: two profiles never share one.
        let color = leaf_server::store::profiles::COLORS[self.made.get()];
        self.made.set(self.made.get() + 1);
        self.profiles
            .create(
                NewProfile {
                    name: name.into(),
                    color: color.into(),
                    restricted,
                    max_age: restricted.then_some(8),
                    born: None,
                    rights: Rights {
                        import,
                        edit: false,
                        delete: false,
                    },
                },
                NOW,
            )
            .unwrap()
            .unwrap()
    }

    fn principal(&self) -> Profile {
        self.profiles.get(DEFAULT_PROFILE).unwrap().unwrap()
    }
}

fn envelopes_for(profile: &Profile) -> Vec<Envelope> {
    let master = MasterKey::generate().unwrap();
    let library = personal_id(&profile.id);
    vec![
        Envelope::seal(
            &library,
            Kind::Password,
            "",
            &master,
            &Secret::Password("long enough"),
            CHEAP,
        )
        .unwrap(),
        Envelope::seal(
            &library,
            Kind::Recovery,
            "",
            &master,
            &Secret::Recovery(
                &leaf_server::crypto::keys::RecoveryKey::generate()
                    .unwrap()
                    .show(),
            ),
            CHEAP,
        )
        .unwrap(),
    ]
}

#[test]
fn only_a_profile_that_may_import_and_is_not_restricted_may_have_one() {
    let f = fixture();
    assert!(may_have(&f.principal()), "the principal");
    assert!(
        may_have(&f.profile("Lecteur", false, true)),
        "a reader who imports"
    );
    assert!(
        !may_have(&f.profile("Simple", false, false)),
        "a reader who does not"
    );
    // A restricted profile's rights are all false whatever is stored, and it is a child's anyway.
    // (A household has a code before it has one.)
    f.profiles
        .set_code("1234", leaf_server::store::profiles::CodeScope::Restricted)
        .unwrap()
        .unwrap();
    assert!(
        !may_have(&f.profile("Petit", true, true)),
        "a restricted profile"
    );
}

#[test]
fn a_profile_that_may_not_has_nothing_to_make_and_hears_of_nothing() {
    let f = fixture();
    let simple = f.profile("Simple", false, false);
    assert_eq!(
        f.libraries.standing(&simple).unwrap(),
        Standing::Unavailable
    );
    let refused = f
        .libraries
        .create_personal(&simple, "azure", &envelopes_for(&simple), NOW)
        .unwrap();
    assert_eq!(refused, Err(Refusal::NotEntitled));
    assert!(f.libraries.personal_of(&simple.id).unwrap().is_none());
}

#[test]
fn a_personal_library_is_made_once_with_its_envelopes_and_never_twice() {
    let f = fixture();
    let reader = f.profile("Lecteur", false, true);
    assert_eq!(f.libraries.standing(&reader).unwrap(), Standing::Absent);
    let made = f
        .libraries
        .create_personal(&reader, "coral", &envelopes_for(&reader), NOW)
        .unwrap()
        .unwrap();
    assert_eq!(made.id, format!("personal:{}", reader.id));
    assert_eq!(made.color.as_deref(), Some("coral"));
    assert_eq!(f.libraries.standing(&reader).unwrap(), Standing::Held);
    let kinds: Vec<_> = {
        let mut kinds: Vec<_> = f
            .libraries
            .envelopes(&made.id)
            .unwrap()
            .iter()
            .map(|e| e.kind.text())
            .collect();
        kinds.sort();
        kinds
    };
    assert_eq!(kinds, ["password", "recovery"]);
    let again = f
        .libraries
        .create_personal(&reader, "azure", &envelopes_for(&reader), NOW)
        .unwrap();
    assert_eq!(again, Err(Refusal::AlreadyHasOne));
    // The refused second did not touch the first.
    assert_eq!(f.libraries.envelopes(&made.id).unwrap().len(), 2);
    assert_eq!(
        f.libraries
            .personal_of(&reader.id)
            .unwrap()
            .unwrap()
            .color
            .as_deref(),
        Some("coral")
    );
}

#[test]
fn losing_the_right_to_import_suspends_the_library_and_keeps_it() {
    let f = fixture();
    let reader = f.profile("Lecteur", false, true);
    let made = f
        .libraries
        .create_personal(&reader, "coral", &envelopes_for(&reader), NOW)
        .unwrap()
        .unwrap();
    let demoted = f
        .profiles
        .update(
            &reader.id,
            leaf_server::store::profiles::ProfilePatch {
                rights: Some(Rights::default()),
                ..Default::default()
            },
        )
        .unwrap()
        .unwrap();
    assert_eq!(f.libraries.standing(&demoted).unwrap(), Standing::Suspended);
    assert_eq!(
        f.libraries.envelopes(&made.id).unwrap().len(),
        2,
        "nothing was destroyed"
    );
    // And the right coming back brings it back.
    let restored = f
        .profiles
        .update(
            &reader.id,
            leaf_server::store::profiles::ProfilePatch {
                rights: Some(Rights {
                    import: true,
                    edit: false,
                    delete: false,
                }),
                ..Default::default()
            },
        )
        .unwrap()
        .unwrap();
    assert_eq!(f.libraries.standing(&restored).unwrap(), Standing::Held);
}

#[test]
fn an_envelope_is_replaced_by_one_of_its_own_kind_and_not_added_to_it() {
    let f = fixture();
    let reader = f.profile("Lecteur", false, true);
    let made = f
        .libraries
        .create_personal(&reader, "coral", &envelopes_for(&reader), NOW)
        .unwrap()
        .unwrap();
    let master = MasterKey::generate().unwrap();
    let fresh = Envelope::seal(
        &made.id,
        Kind::Password,
        "",
        &master,
        &Secret::Password("another password"),
        CHEAP,
    )
    .unwrap();
    f.libraries.put_envelope(&fresh).unwrap().unwrap();
    let all = f.libraries.envelopes(&made.id).unwrap();
    assert_eq!(all.len(), 2);
    let password = all.iter().find(|e| e.kind == Kind::Password).unwrap();
    assert_eq!(password, &fresh);
    let alien = Envelope::seal(
        "personal:nobody",
        Kind::Password,
        "",
        &master,
        &Secret::Password("another password"),
        CHEAP,
    )
    .unwrap();
    assert_eq!(
        f.libraries.put_envelope(&alien).unwrap(),
        Err(Refusal::NoSuchLibrary)
    );
}

#[test]
fn a_device_that_is_gone_takes_its_envelopes_with_it_and_only_its_own() {
    let f = fixture();
    let common = f.libraries.common(NOW).unwrap();
    assert_eq!(common.id, COMMON);
    let master = MasterKey::generate().unwrap();
    for holder in ["d1", "d2"] {
        let key = format!("{holder}AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
        let e = Envelope::seal(
            COMMON,
            Kind::Device,
            holder,
            &master,
            &Secret::Device(&key),
            CHEAP,
        )
        .unwrap();
        f.libraries.put_envelope(&e).unwrap().unwrap();
    }
    assert_eq!(f.libraries.forget_device("d1").unwrap(), 1);
    let left = f.libraries.envelopes(COMMON).unwrap();
    assert_eq!(left.len(), 1);
    assert_eq!(left[0].holder, "d2");
}

#[test]
fn the_common_library_is_there_from_the_first_ask_and_asked_twice_is_one() {
    let f = fixture();
    let first = f.libraries.common(NOW).unwrap();
    let second = f.libraries.common(NOW + 1000).unwrap();
    assert_eq!(first, second);
    assert!(first.profile_id.is_none() && first.color.is_none());
}

#[test]
fn deleting_a_personal_library_takes_its_envelopes_and_never_the_common_one() {
    let f = fixture();
    let reader = f.profile("Lecteur", false, true);
    let made = f
        .libraries
        .create_personal(&reader, "coral", &envelopes_for(&reader), NOW)
        .unwrap()
        .unwrap();
    f.libraries.common(NOW).unwrap();
    f.libraries.delete_personal(&reader.id).unwrap().unwrap();
    assert!(f.libraries.get(&made.id).unwrap().is_none());
    assert!(f.libraries.envelopes(&made.id).unwrap().is_empty());
    assert_eq!(f.libraries.standing(&reader).unwrap(), Standing::Absent);
    assert_eq!(
        f.libraries.delete_personal(&reader.id).unwrap(),
        Err(Refusal::NoSuchLibrary)
    );
    assert!(f.libraries.get(COMMON).unwrap().is_some());
    // And the colour of the common library is not a thing to set.
    assert_eq!(
        f.libraries.set_color(COMMON, "coral").unwrap(),
        Err(Refusal::NoSuchLibrary)
    );
}

#[test]
fn deleting_a_profile_takes_its_personal_library_and_its_envelopes_with_it() {
    let f = fixture();
    let reader = f.profile("Lecteur", false, true);
    let made = f
        .libraries
        .create_personal(&reader, "coral", &envelopes_for(&reader), NOW)
        .unwrap()
        .unwrap();
    f.libraries.common(NOW).unwrap();
    f.profiles.delete(&reader.id).unwrap().unwrap();
    assert!(
        f.libraries.get(&made.id).unwrap().is_none(),
        "no library naming nobody"
    );
    assert!(f.libraries.envelopes(&made.id).unwrap().is_empty());
    assert!(f.libraries.get(COMMON).unwrap().is_some());
}

#[test]
fn the_directory_of_a_library_put_back_is_refused_by_what_the_index_remembers_of_it() {
    use leaf_server::crypto::objects::Store;
    let f = fixture();
    let owner = f.profile("Camille", false, true);
    let id = personal_id(&owner.id);
    let envelope = Envelope::seal(
        &id,
        Kind::Password,
        "",
        &MasterKey::from_bytes([1; 32]),
        &Secret::Password("un mot de passe"),
        CHEAP,
    )
    .unwrap();
    f.libraries
        .create_personal(&owner, "corail", &[envelope], NOW)
        .unwrap()
        .unwrap();
    assert_eq!(f.libraries.generation(&id).unwrap(), 0);

    let folder = tempfile::tempdir().unwrap();
    let old = tempfile::tempdir().unwrap();
    let master = MasterKey::from_bytes([1; 32]);
    let store =
        Store::open_anchored(folder.path(), &master, Some(f.libraries.anchor(&id))).unwrap();
    let copy = |from: &std::path::Path, to: &std::path::Path| {
        std::fs::copy(from.join("manifest.leaf"), to.join("manifest.leaf")).unwrap();
    };
    store
        .put("a.cbz", &mut std::io::Cursor::new(vec![1u8; 10]), NOW)
        .unwrap();
    copy(folder.path(), old.path());
    store
        .put("b.cbz", &mut std::io::Cursor::new(vec![2u8; 10]), NOW)
        .unwrap();
    drop(store);

    // The index is told on a thread of its own: it is a moment behind.
    let until = std::time::Instant::now() + std::time::Duration::from_secs(10);
    while f.libraries.generation(&id).unwrap() < 3 {
        assert!(
            std::time::Instant::now() < until,
            "the generation was never kept"
        );
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    copy(old.path(), folder.path());
    let refused = Store::open_anchored(folder.path(), &master, Some(f.libraries.anchor(&id)))
        .err()
        .expect("refused");
    assert!(
        format!("{refused:#}").contains("put back from an older copy"),
        "{refused:#}"
    );
}

/// A generation given for each file a library is sealed with: thousands, each on its own thread
/// once, each one a statement for the single writer to wait on. One thread at a time, with the
/// highest it was given, writes a handful and ends on the last.
#[test]
fn a_burst_of_generations_is_written_as_a_handful_of_statements_ending_on_the_last() {
    let f = fixture();
    let owner = f.profile("Camille", false, true);
    let id = personal_id(&owner.id);
    let envelope = Envelope::seal(
        &id,
        Kind::Password,
        "",
        &MasterKey::from_bytes([1; 32]),
        &Secret::Password("un mot de passe"),
        CHEAP,
    )
    .unwrap();
    f.libraries
        .create_personal(&owner, "corail", &[envelope], NOW)
        .unwrap()
        .unwrap();

    let anchor = f.libraries.anchor(&id);
    let before = f.db.statements();
    for generation in 1..=3000u64 {
        anchor.keep(generation);
    }
    let until = std::time::Instant::now() + std::time::Duration::from_secs(20);
    while f.libraries.generation(&id).unwrap() < 3000 {
        assert!(std::time::Instant::now() < until, "the last was never kept");
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    let writes = f.db.statements() - before;
    assert!(
        writes < 1500,
        "{writes} statements for 3000 generations: one for each"
    );
}
