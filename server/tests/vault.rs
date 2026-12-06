//! Which libraries are open for whom, and that nothing outlives the last session.

use std::sync::Arc;

use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::vault::Vault;

const NOW: i64 = 1_790_000_000_000;
const PERSONAL: &str = "personal:p1";

fn key(byte: u8) -> MasterKey {
    MasterKey::from_bytes([byte; 32])
}

#[test]
fn the_common_library_is_open_for_every_device_once_it_is_open() {
    let vault = Vault::new();
    assert!(
        vault.key_for("common", "d1", "p1", NOW).is_none(),
        "closed until opened"
    );
    vault.open_common("common", key(1));
    for device in ["d1", "d2"] {
        let held = vault.key_for("common", device, "anyone", NOW).unwrap();
        assert_eq!(held.as_bytes(), &[1u8; 32]);
    }
    // Opened again by the next device: the key held stays the one it was.
    vault.open_common("common", key(9));
    assert_eq!(
        vault.key_for("common", "d1", "p1", NOW).unwrap().as_bytes(),
        &[1u8; 32]
    );
}

#[test]
fn a_personal_library_opened_on_one_device_opens_nothing_on_another() {
    let vault = Vault::new();
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    assert!(vault.key_for(PERSONAL, "phone", "p1", NOW).is_some());
    assert!(
        vault.key_for(PERSONAL, "tablet", "p1", NOW).is_none(),
        "another device"
    );
    assert!(
        vault.key_for(PERSONAL, "phone", "p2", NOW).is_none(),
        "another profile"
    );
}

#[test]
fn a_device_that_switches_profile_leaves_the_personal_library_of_the_one_it_left() {
    let vault = Vault::new();
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    vault.open_personal("personal:p2", key(3), "phone", "p2", NOW);
    vault.switched("phone", Some("p2"));
    assert!(vault.key_for(PERSONAL, "phone", "p1", NOW).is_none());
    assert!(
        !vault.is_open(PERSONAL),
        "and nobody holding it, it is gone"
    );
    assert!(
        vault.key_for("personal:p2", "phone", "p2", NOW).is_some(),
        "the one it is now"
    );
}

#[test]
fn the_key_is_let_go_of_when_the_last_session_is() {
    let vault = Vault::new();
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    vault.open_personal(PERSONAL, key(2), "tablet", "p1", NOW);
    let watch = Arc::downgrade(&vault.key_for(PERSONAL, "phone", "p1", NOW).unwrap());
    vault.close_personal(PERSONAL, "phone", "p1");
    assert!(watch.upgrade().is_some(), "the tablet still holds it");
    vault.close_personal(PERSONAL, "tablet", "p1");
    assert!(
        watch.upgrade().is_none(),
        "and with nobody, it is dropped, and dropping overwrites"
    );
    assert!(!vault.is_open(PERSONAL));
}

#[test]
fn a_session_idle_for_too_long_is_closed_and_one_in_use_is_not() {
    let vault = Vault::new();
    let thirty = 30 * 60 * 1000;
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    vault.open_personal(PERSONAL, key(2), "tablet", "p1", NOW);
    // The phone is used twenty minutes in; the tablet is not.
    vault
        .key_for(PERSONAL, "phone", "p1", NOW + 20 * 60 * 1000)
        .unwrap();
    assert_eq!(vault.sweep(NOW + thirty + 1000, thirty), 1);
    assert!(vault
        .key_for(PERSONAL, "phone", "p1", NOW + thirty + 1000)
        .is_some());
    assert!(vault
        .key_for(PERSONAL, "tablet", "p1", NOW + thirty + 1000)
        .is_none());
    // And a sweep never touches the common library, which no one holds open.
    vault.open_common("common", key(1));
    vault.sweep(NOW + 100 * thirty, thirty);
    assert!(vault.is_open("common"));
}

#[test]
fn a_revoked_device_and_a_deleted_library_close_what_they_held() {
    let vault = Vault::new();
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    vault.open_personal("personal:p2", key(3), "phone", "p2", NOW);
    vault.open_personal("personal:p3", key(4), "tablet", "p3", NOW);
    vault.close_device("phone");
    assert!(!vault.is_open(PERSONAL) && !vault.is_open("personal:p2"));
    assert!(vault.is_open("personal:p3"));
    vault.close_library("personal:p3");
    assert_eq!(vault.open_personal_count(), 0);
}

/// What the idle watch asks of a session: whether it still has its seat. The common library has
/// none to lose, and a library nobody opened has no seat to be in.
#[test]
fn a_session_is_seated_only_in_a_library_it_opened() {
    let vault = Vault::new();
    assert!(!vault.is_seated(PERSONAL, "phone", "p1"), "nothing is open");
    vault.open_common("common", key(1));
    assert!(
        vault.is_seated("common", "any", "one"),
        "the common library has no seats"
    );
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    assert!(vault.is_seated(PERSONAL, "phone", "p1"));
    assert!(!vault.is_seated(PERSONAL, "tablet", "p1"), "another device");
    assert!(!vault.is_seated(PERSONAL, "phone", "p2"), "another profile");
}

/// The server's own work of bringing a library up needs its key whoever opened it, and a closed
/// library has none to give.
#[test]
fn the_key_of_an_open_library_is_given_to_the_server_whoever_holds_it() {
    let vault = Vault::new();
    assert!(vault.any_key(PERSONAL).is_none());
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    assert_eq!(vault.any_key(PERSONAL).unwrap().as_bytes(), &[2u8; 32]);
    vault.close_personal(PERSONAL, "phone", "p1");
    assert!(vault.any_key(PERSONAL).is_none());
}

/// Closing what was never open, or a seat that is not held, closes nothing and says nothing.
#[test]
fn closing_a_seat_that_is_not_held_changes_nothing() {
    let vault = Vault::new();
    vault.close_personal(PERSONAL, "phone", "p1");
    vault.open_personal(PERSONAL, key(2), "phone", "p1", NOW);
    vault.close_personal(PERSONAL, "tablet", "p1");
    assert!(vault.is_open(PERSONAL), "the phone still holds it");
}
