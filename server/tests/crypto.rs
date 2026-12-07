//! The library's own encryption: one file sealed in blocks, and the keys that seal it.
//!
//! Each test is named for the thing that was once wrong, or would be if it were not held.

use std::io::{Cursor, Read, Seek, SeekFrom, Write};

use leaf_server::crypto::container::{self, Opener, Sealer, HEADER_LEN, TAG_LEN};
use leaf_server::crypto::keys::{
    check_password, Argon, Envelope, Kind, MasterKey, RecoveryKey, Secret,
};

const BLOCK: usize = 1 << container::BLOCK_LOG2;

fn key() -> [u8; 32] {
    [7u8; 32]
}

fn bytes(n: usize) -> Vec<u8> {
    (0..n).map(|i| (i * 31 % 251) as u8).collect()
}

fn seal(plain: &[u8]) -> Vec<u8> {
    let mut sealer = Sealer::new(Vec::new(), &key()).unwrap();
    sealer.write_all(plain).unwrap();
    sealer.finish().unwrap()
}

fn open(sealed: Vec<u8>) -> std::io::Result<Opener<Cursor<Vec<u8>>>> {
    Opener::new(Cursor::new(sealed), &key())
}

#[test]
fn every_size_around_a_block_comes_back_as_it_went() {
    for n in [
        0,
        1,
        15,
        16,
        BLOCK - 1,
        BLOCK,
        BLOCK + 1,
        2 * BLOCK,
        2 * BLOCK + 5,
        5 * BLOCK + 17,
    ] {
        let plain = bytes(n);
        let sealed = seal(&plain);
        assert_eq!(
            sealed.len() as u64,
            container::sealed_len(n as u64),
            "weight of {n}"
        );
        let mut opener = open(sealed).unwrap();
        assert_eq!(opener.len(), n as u64, "length of {n}");
        let mut back = Vec::new();
        opener.read_to_end(&mut back).unwrap();
        assert_eq!(back, plain, "content of {n}");
    }
}

#[test]
fn a_read_far_into_a_file_opens_only_the_block_it_is_in() {
    let plain = bytes(40 * BLOCK + 123);
    let mut opener = open(seal(&plain)).unwrap();
    opener.seek(SeekFrom::Start(33 * BLOCK as u64 + 7)).unwrap();
    let mut got = [0u8; 100];
    opener.read_exact(&mut got).unwrap();
    assert_eq!(&got[..], &plain[33 * BLOCK + 7..33 * BLOCK + 107]);
    // And across a boundary, backwards from where it was.
    opener.seek(SeekFrom::Start(BLOCK as u64 - 10)).unwrap();
    opener.read_exact(&mut got).unwrap();
    assert_eq!(&got[..], &plain[BLOCK - 10..BLOCK + 90]);
    opener.seek(SeekFrom::End(-5)).unwrap();
    let mut tail = Vec::new();
    opener.read_to_end(&mut tail).unwrap();
    assert_eq!(tail, &plain[plain.len() - 5..]);
}

#[test]
fn a_file_cut_at_a_block_boundary_does_not_open() {
    // The first half of a volume was a valid, shorter, volume until the last block signed itself.
    let sealed = seal(&bytes(4 * BLOCK + 10));
    let whole = BLOCK + TAG_LEN;
    let cut = sealed[..HEADER_LEN + 2 * whole].to_vec();
    let mut opener = open(cut).unwrap();
    let mut back = Vec::new();
    assert!(opener.read_to_end(&mut back).is_err());
}

#[test]
fn a_flipped_bit_anywhere_in_a_block_is_refused() {
    let plain = bytes(3 * BLOCK);
    let sealed = seal(&plain);
    for at in [
        HEADER_LEN,
        HEADER_LEN + 1000,
        HEADER_LEN + BLOCK + TAG_LEN + 5,
        sealed.len() - 1,
    ] {
        let mut changed = sealed.clone();
        changed[at] ^= 1;
        let mut back = Vec::new();
        assert!(
            open(changed).unwrap().read_to_end(&mut back).is_err(),
            "a bit at {at}"
        );
    }
}

#[test]
fn a_changed_header_is_no_way_to_read_the_same_file() {
    let sealed = seal(&bytes(BLOCK + 3));
    // The salt, which is also the key's.
    let mut changed = sealed.clone();
    changed[20] ^= 1;
    assert!(open(changed).unwrap().read_to_end(&mut Vec::new()).is_err());
    // The block size, which the associated data holds.
    let mut changed = sealed;
    changed[8] = 15;
    let reader = open(changed);
    assert!(reader.is_err() || reader.unwrap().read_to_end(&mut Vec::new()).is_err());
}

#[test]
fn another_key_does_not_open_it() {
    let sealed = seal(&bytes(100));
    let mut wrong = Opener::new(Cursor::new(sealed), &[8u8; 32]).unwrap();
    assert!(wrong.read_to_end(&mut Vec::new()).is_err());
}

#[test]
fn two_files_of_the_same_bytes_share_nothing_on_the_disk() {
    let plain = bytes(2 * BLOCK);
    let (a, b) = (seal(&plain), seal(&plain));
    assert_ne!(a[16..32], b[16..32], "the salt is drawn anew");
    assert_ne!(
        a[HEADER_LEN..HEADER_LEN + 64],
        b[HEADER_LEN..HEADER_LEN + 64]
    );
}

#[test]
fn a_header_that_asks_for_a_gigabyte_block_is_not_followed() {
    let mut sealed = seal(&bytes(10));
    sealed[8] = 30;
    assert!(open(sealed).is_err());
    assert!(open(vec![0u8; 5]).is_err());
    assert!(open(b"not a sealed file at all, but long enough to have a header".to_vec()).is_err());
}

#[test]
fn nothing_that_was_written_can_be_read_in_what_is_on_the_disk() {
    let secret = b"A VERY RECOGNISABLE TITLE THAT SHOULD NEVER APPEAR";
    let mut plain = Vec::new();
    for _ in 0..100 {
        plain.extend_from_slice(secret);
    }
    let sealed = seal(&plain);
    assert!(!sealed.windows(secret.len()).any(|w| w == secret));
}

#[test]
fn a_zip_is_read_through_a_sealed_file_as_through_a_file() {
    let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
    let options =
        zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Stored);
    for i in 0..30 {
        zip.start_file(format!("{i:03}.jpg"), options).unwrap();
        zip.write_all(&bytes(30_000 + i)).unwrap();
    }
    let plain = zip.finish().unwrap().into_inner();
    let mut archive = zip::ZipArchive::new(open(seal(&plain)).unwrap()).unwrap();
    assert_eq!(30, archive.len());
    let mut page = Vec::new();
    archive
        .by_name("017.jpg")
        .unwrap()
        .read_to_end(&mut page)
        .unwrap();
    assert_eq!(page, bytes(30_017));
}

#[test]
fn a_sealed_file_says_so_in_its_first_bytes() {
    let sealed = seal(&bytes(3));
    assert!(container::is_sealed(&sealed));
    assert!(!container::is_sealed(b"PK\x03\x04"));
}

// ---- keys ------------------------------------------------------------------------------

const CHEAP: Argon = Argon { m: 64, t: 1, p: 1 };

#[test]
fn a_devices_key_opens_what_it_sealed_and_nothing_else_does() {
    let master = MasterKey::generate().unwrap();
    let device = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
    let envelope = Envelope::seal(
        "common",
        Kind::Device,
        "d1",
        &master,
        &Secret::Device(device),
        CHEAP,
    )
    .unwrap();
    assert_eq!(
        envelope.open(&Secret::Device(device)).unwrap().as_bytes(),
        master.as_bytes()
    );
    assert!(envelope
        .open(&Secret::Device(
            "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB"
        ))
        .is_err());
    assert!(envelope.open(&Secret::Device("short")).is_err());
    assert!(envelope.open(&Secret::Password(device)).is_err());
}

#[test]
fn the_master_key_is_not_in_its_envelope() {
    let master = MasterKey::generate().unwrap();
    let envelope = Envelope::seal(
        "common",
        Kind::Recovery,
        "",
        &master,
        &Secret::Recovery(&RecoveryKey::generate().unwrap().show()),
        CHEAP,
    )
    .unwrap();
    assert!(!envelope.wrapped.windows(32).any(|w| w == master.as_bytes()));
    assert_eq!(48, envelope.wrapped.len());
}

#[test]
fn an_envelope_moved_to_another_library_or_holder_does_not_open() {
    let master = MasterKey::generate().unwrap();
    let device = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
    let envelope = Envelope::seal(
        "common",
        Kind::Device,
        "d1",
        &master,
        &Secret::Device(device),
        CHEAP,
    )
    .unwrap();
    let mut elsewhere = envelope.clone();
    elsewhere.library = "personal:p1".into();
    assert!(elsewhere.open(&Secret::Device(device)).is_err());
    let mut other = envelope;
    other.holder = "d2".into();
    assert!(other.open(&Secret::Device(device)).is_err());
}

#[test]
fn a_password_opens_with_the_cost_written_beside_it_and_not_with_a_wrong_one() {
    let master = MasterKey::generate().unwrap();
    let envelope = Envelope::seal(
        "personal:p1",
        Kind::Password,
        "",
        &master,
        &Secret::Password("correct horse battery"),
        CHEAP,
    )
    .unwrap();
    assert_eq!("m=64,t=1,p=1", envelope.params);
    assert_eq!(16, envelope.salt.len());
    assert_eq!(
        envelope
            .open(&Secret::Password("correct horse battery"))
            .unwrap()
            .as_bytes(),
        master.as_bytes()
    );
    assert!(envelope
        .open(&Secret::Password("correct horse batterz"))
        .is_err());
    // The same password twice is two different envelopes: the salt is drawn anew.
    let again = Envelope::seal(
        "personal:p1",
        Kind::Password,
        "",
        &master,
        &Secret::Password("correct horse battery"),
        CHEAP,
    )
    .unwrap();
    assert_ne!(envelope.salt, again.salt);
    assert_ne!(envelope.wrapped, again.wrapped);
}

#[test]
fn the_subkeys_of_one_master_key_are_four_different_keys() {
    let master = MasterKey::from_bytes([1u8; 32]);
    let all = [
        *master.files(),
        *master.names(),
        *master.index(),
        *master.as_bytes(),
    ];
    for i in 0..all.len() {
        for j in i + 1..all.len() {
            assert_ne!(all[i], all[j], "{i} and {j}");
        }
    }
    assert_eq!(*master.files(), *MasterKey::from_bytes([1u8; 32]).files());
}

#[test]
fn a_recovery_key_is_shown_in_thirteen_groups_and_read_back_whatever_the_typing() {
    let key = RecoveryKey::generate().unwrap();
    let shown = key.show();
    assert_eq!(shown.len(), 52 + 12);
    assert_eq!(13, shown.split('-').count());
    assert!(shown.split('-').all(|g| g.len() == 4));
    assert!(!shown.contains(['U', 'I', 'L', 'O']));
    // Opens what the same key sealed, however it comes back.
    let master = MasterKey::generate().unwrap();
    let envelope = Envelope::seal(
        "common",
        Kind::Recovery,
        "",
        &master,
        &Secret::Recovery(&shown),
        CHEAP,
    )
    .unwrap();
    for typed in [
        shown.clone(),
        shown.to_lowercase(),
        shown.replace('-', " "),
        shown.replace('-', ""),
        shown.replace('0', "O").replace('1', "l"),
    ] {
        assert_eq!(
            envelope.open(&Secret::Recovery(&typed)).unwrap().as_bytes(),
            master.as_bytes(),
            "{typed}"
        );
    }
    // Not a key.
    for typed in [
        "",
        "ABCD",
        &shown[..shown.len() - 5],
        &format!("{shown}0"),
        &shown.replacen(&shown[..1], "U", 1),
    ] {
        assert!(RecoveryKey::parse(typed).is_none(), "{typed}");
    }
}

#[test]
fn a_password_is_held_to_eight_characters() {
    assert!(check_password("1234567").is_err());
    assert!(check_password("éééééééé").is_ok());
}

#[test]
fn the_argon_cost_is_written_and_read_back() {
    assert_eq!(
        Argon::parse(
            &Argon {
                m: 65536,
                t: 3,
                p: 1
            }
            .text()
        ),
        Some(Argon {
            m: 65536,
            t: 3,
            p: 1
        })
    );
    assert_eq!(None, Argon::parse("m=1,t=2"));
    assert_eq!(None, Argon::parse("x=1,m=1,t=1,p=1"));
}

#[test]
fn an_argon_cost_beyond_what_a_server_could_pay_is_not_an_envelope() {
    // A `keys.leaf` put back from anywhere carries its own cost: a figure like this one would
    // ask a gigabyte or more of every guess.
    for text in [
        "m=4194304,t=3,p=1",
        "m=65536,t=11,p=1",
        "m=65536,t=3,p=9",
        "m=4294967295,t=4294967295,p=4294967295",
    ] {
        assert_eq!(None, Argon::parse(text), "{text}");
    }
    assert!(
        Argon::parse("m=1048576,t=10,p=8").is_some(),
        "the ceiling itself"
    );
}

#[test]
fn a_recovery_key_pasted_with_tabs_or_line_breaks_is_read() {
    let key = RecoveryKey::generate().unwrap();
    let shown = key.show();
    for typed in [
        shown.replace('-', "\t"),
        shown.replace('-', "\n"),
        format!(" {shown}\r\n"),
    ] {
        let again = RecoveryKey::parse(&typed).expect(&typed);
        assert_eq!(again.show(), shown);
    }
}

/// What an envelope is bound to is checked by opening it, field by field: the sealed key, the
/// nonce, the library and the holder named in it, and — for a password — the salt and the cost.
#[test]
fn an_envelope_altered_in_any_field_does_not_open() {
    let master = MasterKey::generate().unwrap();
    let secret = Secret::Password("a long enough password");
    let sealed = Envelope::seal("common", Kind::Password, "", &master, &secret, CHEAP).unwrap();
    assert!(sealed.open(&secret).is_ok());

    let mut cases: Vec<(&str, Envelope)> = Vec::new();
    let mut e = sealed.clone();
    e.wrapped[0] ^= 1;
    cases.push(("wrapped", e));
    let mut e = sealed.clone();
    e.wrapped.pop();
    cases.push(("wrapped, cut", e));
    let mut e = sealed.clone();
    e.nonce[0] ^= 1;
    cases.push(("nonce", e));
    let mut e = sealed.clone();
    e.salt[0] ^= 1;
    cases.push(("salt", e));
    let mut e = sealed.clone();
    e.library = "personal".into();
    cases.push(("library", e));
    let mut e = sealed.clone();
    e.holder = "someone".into();
    cases.push(("holder", e));
    let mut e = sealed.clone();
    e.params = Argon {
        m: CHEAP.m + 8,
        ..CHEAP
    }
    .text();
    cases.push(("params", e));
    for (field, altered) in cases {
        assert!(altered.open(&secret).is_err(), "{field}");
    }
}

#[test]
fn a_file_cut_inside_a_block_does_not_open_whole() {
    let sealed = seal(&bytes(3 * BLOCK + 10));
    for cut in [
        HEADER_LEN + 7,
        HEADER_LEN + BLOCK + TAG_LEN + 100,
        sealed.len() - 3,
    ] {
        let truncated = sealed[..cut].to_vec();
        let outcome = open(truncated).and_then(|mut o| {
            let mut back = Vec::new();
            o.read_to_end(&mut back)
        });
        assert!(outcome.is_err(), "cut at {cut}");
    }
}

#[test]
fn two_valid_blocks_swapped_are_refused() {
    let plain = bytes(3 * BLOCK);
    let mut sealed = seal(&plain);
    let whole = BLOCK + TAG_LEN;
    let first = HEADER_LEN..HEADER_LEN + whole;
    let second = HEADER_LEN + whole..HEADER_LEN + 2 * whole;
    let a = sealed[first.clone()].to_vec();
    let b = sealed[second.clone()].to_vec();
    sealed[first].copy_from_slice(&b);
    sealed[second].copy_from_slice(&a);
    let mut back = Vec::new();
    let outcome = open(sealed).and_then(|mut o| o.read_to_end(&mut back));
    assert!(outcome.is_err());
}
