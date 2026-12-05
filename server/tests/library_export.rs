//! `library export`: a personal library written out in the clear, from its sealed files and
//! nothing else, and never into a place that already holds something.

use std::sync::Arc;

mod common;

use leaf_server::cli::library::export_personal;
use leaf_server::crypto::keys::{Argon, Envelope, Kind, MasterKey, RecoveryKey, Secret};
use leaf_server::crypto::objects::Store;
use leaf_server::store::personal::{personal_id, Libraries};
use leaf_server::store::profiles::{NewProfile, Profiles, Rights, COLORS};
use leaf_server::store::Db;

const NOW: i64 = 1_790_000_000_000;
const CHEAP: Argon = Argon { m: 64, t: 1, p: 1 };

struct Made {
    _dir: tempfile::TempDir,
    db: Arc<Db>,
    personal: std::path::PathBuf,
    out: std::path::PathBuf,
    recovery: String,
}

fn made() -> Made {
    let dir = tempfile::tempdir().unwrap();
    let db = Arc::new(Db::open(&dir.path().join("leaf.sqlite")).unwrap());
    let profile = Profiles::new(db.clone())
        .create(
            NewProfile {
                name: "Marie".into(),
                color: COLORS[1].into(),
                restricted: false,
                max_age: None,
                born: None,
                rights: Rights {
                    import: true,
                    edit: false,
                    delete: false,
                },
            },
            NOW,
        )
        .unwrap()
        .unwrap();
    let master = MasterKey::generate().unwrap();
    let library = personal_id(&profile.id);
    let recovery = RecoveryKey::generate().unwrap().show();
    let envelopes = vec![
        Envelope::seal(
            &library,
            Kind::Password,
            "",
            &master,
            &Secret::Password("un mot de passe long"),
            CHEAP,
        )
        .unwrap(),
        Envelope::seal(
            &library,
            Kind::Recovery,
            "",
            &master,
            &Secret::Recovery(&recovery),
            CHEAP,
        )
        .unwrap(),
    ];
    Libraries::new(db.clone())
        .create_personal(&profile, "coral", &envelopes, NOW)
        .unwrap()
        .unwrap();
    let personal = dir.path().join("personal");
    let store = Store::open(&personal.join(&profile.id), &master).unwrap();
    for (name, bytes) in [
        ("Serie/Tome 1.cbz", vec![7u8; 200_000]),
        ("Serie/entry.json", b"{\"title\":\"un\"}".to_vec()),
        ("seul.txt", Vec::new()),
    ] {
        store.put(name, &mut bytes.as_slice(), NOW).unwrap();
    }
    Made {
        out: dir.path().join("export"),
        _dir: dir,
        db,
        personal,
        recovery,
    }
}

#[test]
fn the_password_writes_every_file_back_under_its_own_name() {
    let m = made();
    let done =
        export_personal(&m.db, &m.personal, "Marie", "un mot de passe long", &m.out).unwrap();
    assert_eq!(done.files, 3);
    assert_eq!(done.bytes, 200_000 + 14);
    assert_eq!(
        std::fs::read(m.out.join("Serie/Tome 1.cbz")).unwrap(),
        vec![7u8; 200_000]
    );
    assert_eq!(std::fs::read(m.out.join("seul.txt")).unwrap(), b"");
    assert!(!m.out.with_file_name("export.export-en-cours").exists());
}

#[test]
fn the_recovery_key_opens_it_when_the_password_is_lost() {
    let m = made();
    let done = export_personal(&m.db, &m.personal, "Marie", &m.recovery, &m.out).unwrap();
    assert_eq!(done.files, 3);
}

#[test]
fn a_wrong_secret_writes_nothing() {
    let m = made();
    let refused = export_personal(&m.db, &m.personal, "Marie", "pas le bon", &m.out);
    assert!(refused.is_err());
    assert!(!m.out.exists());
}

#[test]
fn a_folder_that_exists_is_never_written_into() {
    let m = made();
    std::fs::create_dir(&m.out).unwrap();
    std::fs::write(m.out.join("garde.txt"), b"a moi").unwrap();
    let refused = export_personal(&m.db, &m.personal, "Marie", "un mot de passe long", &m.out);
    assert!(refused.is_err());
    assert_eq!(std::fs::read(m.out.join("garde.txt")).unwrap(), b"a moi");
}

#[test]
fn an_unknown_profile_is_named_as_unknown_and_not_taken_for_a_bad_secret() {
    let m = made();
    let unknown = export_personal(&m.db, &m.personal, "Personne", "x", &m.out).unwrap_err();
    assert!(unknown.to_string().contains("aucun profil"), "{unknown}");
}

#[test]
fn what_is_written_out_is_readable_by_its_owner_alone() {
    let m = made();
    export_personal(&m.db, &m.personal, "Marie", "un mot de passe long", &m.out).unwrap();
    for written in [
        m.out.clone(),
        m.out.join("Serie"),
        m.out.join("Serie").join("Tome 1.cbz"),
    ] {
        assert!(common::private_to_owner(&written), "{}", written.display());
    }
}

// A link is made by any account on Unix, and only by an administrator or in developer mode on
// Windows, where the runner's account cannot.
#[cfg(unix)]
#[test]
fn a_staging_folder_planted_at_the_predictable_name_is_refused_not_written_through() {
    let m = made();
    let target = m._dir.path().join("ailleurs");
    std::fs::create_dir(&target).unwrap();
    std::os::unix::fs::symlink(&target, m.out.with_file_name("export.export-en-cours")).unwrap();
    let refused = export_personal(&m.db, &m.personal, "Marie", "un mot de passe long", &m.out);
    assert!(refused.is_err());
    assert_eq!(std::fs::read_dir(&target).unwrap().count(), 0);
}
