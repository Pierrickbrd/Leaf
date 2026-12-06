//! `library adopt`: a personal library's folder copied back to a server whose index does not
//! know it, opened again with the password it always had, from the `keys.leaf` beside it.

use std::sync::Arc;

use leaf_server::cli::library::{adopt_personal, export_personal};
use leaf_server::crypto::keys::{Argon, Envelope, Kind, MasterKey, Secret};
use leaf_server::crypto::keysfile;
use leaf_server::crypto::objects::Store;
use leaf_server::store::personal::{personal_id, Libraries};
use leaf_server::store::profiles::{NewProfile, Profiles, Rights, COLORS};
use leaf_server::store::Db;

const NOW: i64 = 1_790_000_000_000;
const CHEAP: Argon = Argon { m: 64, t: 1, p: 1 };

fn server_with_a_profile(dir: &std::path::Path) -> (Arc<Db>, String) {
    let db = Arc::new(Db::open(&dir.join("leaf.sqlite")).unwrap());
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
    (db, profile.id)
}

#[test]
fn a_folder_whose_index_row_is_lost_is_opened_again_by_its_password() {
    // A library's sealed files and the keys beside them, and an index that knows the profile but
    // not the library: a restored backup of the folder, or a database lost.
    let dir = tempfile::tempdir().unwrap();
    let (db, profile) = server_with_a_profile(dir.path());
    let master = MasterKey::generate().unwrap();
    let sealed = Envelope::seal(
        &personal_id(&profile),
        Kind::Password,
        "",
        &master,
        &Secret::Password("un mot de passe long"),
        CHEAP,
    )
    .unwrap();
    let root = dir.path().join("personal");
    let store = Store::open(&root.join(&profile), &master).unwrap();
    store
        .put("Serie/Tome 1.cbz", &mut &b"pages"[..], NOW)
        .unwrap();
    // Closed, as the server that made it is when a command runs beside it.
    drop(store);
    keysfile::write(&root.join(&profile), &[sealed]).unwrap();
    assert!(Libraries::new(db.clone())
        .get(&personal_id(&profile))
        .unwrap()
        .is_none());

    adopt_personal(&db, &root, "Marie", NOW).unwrap();

    let out = dir.path().join("export");
    export_personal(&db, &root, "Marie", "un mot de passe long", &out).unwrap();
    assert_eq!(
        std::fs::read(out.join("Serie/Tome 1.cbz")).unwrap(),
        b"pages"
    );
}

#[test]
fn adopting_without_keys_or_twice_changes_nothing() {
    let dir = tempfile::tempdir().unwrap();
    let (db, profile) = server_with_a_profile(dir.path());
    let root = dir.path().join("personal");
    let said = adopt_personal(&db, &root, "Marie", NOW)
        .unwrap_err()
        .to_string();
    assert!(said.contains("keys.leaf"), "{said}");

    let master = MasterKey::generate().unwrap();
    let envelope = Envelope::seal(
        &personal_id(&profile),
        Kind::Password,
        "",
        &master,
        &Secret::Password("un mot de passe long"),
        CHEAP,
    )
    .unwrap();
    keysfile::write(&root.join(&profile), &[envelope]).unwrap();
    adopt_personal(&db, &root, "Marie", NOW).unwrap();
    let again = adopt_personal(&db, &root, "Marie", NOW)
        .unwrap_err()
        .to_string();
    assert!(again.contains("already"), "{again}");
}

#[test]
fn a_write_that_fails_leaves_no_temporary_copy_of_the_envelopes() {
    let dir = tempfile::tempdir().unwrap();
    let folder = dir.path().join("p");
    std::fs::create_dir_all(&folder).unwrap();
    // A directory where the file must go: the rename fails after the temporary was written.
    std::fs::create_dir_all(folder.join(keysfile::NAME).join("occupied")).unwrap();
    let master = MasterKey::generate().unwrap();
    let envelope = Envelope::seal(
        "personal:p",
        Kind::Password,
        "",
        &master,
        &Secret::Password("un mot de passe long"),
        CHEAP,
    )
    .unwrap();
    assert!(keysfile::write(&folder, &[envelope]).is_err());
    let stray: Vec<_> = std::fs::read_dir(&folder)
        .unwrap()
        .flatten()
        .filter(|e| e.file_name().to_string_lossy().ends_with(".tmp"))
        .collect();
    assert!(stray.is_empty(), "{stray:?}");
}
