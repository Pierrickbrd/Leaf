//! The files of an encrypted library: what they are on a disk, and that a disk says nothing of
//! them, survives a crash and refuses what it was not given.

use std::io::{Cursor, Read, Seek, SeekFrom, Write};
use std::path::Path;

use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::objects::{RenameRefusal, Store};
use sha2::{Digest, Sha256};

const NOW: i64 = 1_790_000_000_000;

fn master(byte: u8) -> MasterKey {
    MasterKey::from_bytes([byte; 32])
}

/// Not a repeating pattern, so that a block read from the wrong place is a different block.
fn noise(len: usize, seed: u8) -> Vec<u8> {
    let mut state = u32::from(seed) + 1;
    (0..len)
        .map(|_| {
            state = state.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (state >> 24) as u8
        })
        .collect()
}

fn every_file(root: &Path) -> Vec<std::path::PathBuf> {
    let mut found = Vec::new();
    let mut folders = vec![root.to_path_buf()];
    while let Some(folder) = folders.pop() {
        for entry in std::fs::read_dir(folder).unwrap().flatten() {
            if entry.path().is_dir() {
                folders.push(entry.path());
            } else {
                found.push(entry.path());
            }
        }
    }
    found
}

fn objects(root: &Path) -> usize {
    every_file(&root.join("objects")).len()
}

#[test]
fn a_file_put_in_comes_out_the_same_and_the_directory_says_what_it_is() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let body = noise(200_000, 7);
    let item = store
        .put("Bleach/Tome 01.cbz", &mut Cursor::new(&body), NOW)
        .unwrap();
    assert_eq!(item.size, 200_000);
    assert_eq!(item.digest, format!("{:x}", Sha256::digest(&body)));
    assert_eq!(store.get("Bleach/Tome 01.cbz"), Some(item));

    let mut out = Vec::new();
    store
        .open_read("Bleach/Tome 01.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .unwrap();
    assert_eq!(out, body);
    // Read at random, as a page of a volume is.
    let mut opened = store.open_read("Bleach/Tome 01.cbz").unwrap();
    opened.seek(SeekFrom::Start(150_000)).unwrap();
    let mut part = vec![0u8; 1000];
    opened.read_exact(&mut part).unwrap();
    assert_eq!(part, body[150_000..151_000]);
}

#[test]
fn a_disk_holds_no_title_no_tree_and_none_of_the_content() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let marker = b"UNE-PHRASE-QUE-LE-DISQUE-NE-DOIT-PAS-CONTENIR";
    for (path, seed) in [
        ("Dragon Ball/Perfect/Tome 01.cbz", 1),
        ("Dragon Ball/Perfect/Tome 02.cbz", 2),
        ("Terres d'Arran/Elfes/Tome 01.cbz", 3),
    ] {
        let mut body = noise(70_000, seed);
        body.extend_from_slice(marker);
        store.put(path, &mut Cursor::new(body), NOW).unwrap();
    }
    let clear = [
        "Dragon", "Perfect", "Tome", "Arran", "Elfes", ".cbz", "Ball",
    ];
    for file in every_file(dir.path()) {
        let name = file
            .strip_prefix(dir.path())
            .unwrap()
            .to_string_lossy()
            .to_string();
        for word in clear {
            assert!(!name.contains(word), "a file is named {name}");
        }
        let bytes = std::fs::read(&file).unwrap();
        assert!(
            !bytes.windows(marker.len()).any(|w| w == marker),
            "{name} holds the content in the clear"
        );
        for word in clear {
            assert!(
                !bytes.windows(word.len()).any(|w| w == word.as_bytes()),
                "{name} spells {word}"
            );
        }
    }
    // Nor does the shape: the objects are flat, two levels under one folder.
    for file in every_file(&dir.path().join("objects")) {
        let relative = file.strip_prefix(dir.path().join("objects")).unwrap();
        assert_eq!(relative.components().count(), 2, "{relative:?}");
    }
}

#[test]
fn reopened_with_the_same_key_it_lists_the_same_and_with_another_it_does_not_open() {
    let dir = tempfile::tempdir().unwrap();
    {
        let store = Store::open(dir.path(), &master(1)).unwrap();
        store
            .put("a/b.cbz", &mut Cursor::new(noise(10, 1)), NOW)
            .unwrap();
        store
            .put("a/c.cbz", &mut Cursor::new(noise(20, 2)), NOW)
            .unwrap();
    }
    let again = Store::open(dir.path(), &master(1)).unwrap();
    let listed: Vec<String> = again.list().into_iter().map(|(path, _)| path).collect();
    assert_eq!(listed, ["a/b.cbz", "a/c.cbz"]);
    assert!(
        Store::open(dir.path(), &master(2)).is_err(),
        "another key opens nothing"
    );
}

#[test]
fn a_crash_between_the_object_and_the_directory_leaves_nothing_behind() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    assert_eq!(objects(dir.path()), 1);
    drop(store);
    // What a process that died would have left: an object written and never listed, and a file
    // half written.
    let stray = dir.path().join("objects/ab");
    std::fs::create_dir_all(&stray).unwrap();
    std::fs::write(
        stray.join("00000000000000000000000000000000.leaf"),
        b"orphan",
    )
    .unwrap();
    std::fs::write(dir.path().join("tmp/0123.part"), b"half").unwrap();

    let reopened = Store::open(dir.path(), &master(1)).unwrap();
    assert_eq!(
        objects(dir.path()),
        1,
        "the orphan is gone, the file is not"
    );
    assert!(!dir.path().join("tmp/0123.part").exists());
    let mut out = Vec::new();
    reopened
        .open_read("a.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .unwrap();
    assert_eq!(out, noise(100, 1));
}

#[test]
fn a_lost_directory_is_a_refusal_and_not_an_empty_library_swept_clean() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    drop(store);
    std::fs::remove_file(dir.path().join("manifest.leaf")).unwrap();
    assert!(Store::open(dir.path(), &master(1)).is_err());
    assert_eq!(
        objects(dir.path()),
        1,
        "and nothing was deleted to find out"
    );
}

#[test]
fn a_file_put_again_replaces_it_and_leaves_one_object() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let first = store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    let second = store
        .put("a.cbz", &mut Cursor::new(noise(300, 2)), NOW + 1)
        .unwrap();
    assert_eq!(
        first.object, second.object,
        "the same path, the same object"
    );
    assert_eq!(objects(dir.path()), 1);
    let mut out = Vec::new();
    store
        .open_read("a.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .unwrap();
    assert_eq!(out, noise(300, 2));
}

#[test]
fn a_rename_is_a_line_of_the_directory_and_the_old_name_can_be_used_again() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let a = store
        .put("a.cbz", &mut Cursor::new(noise(10, 1)), NOW)
        .unwrap();
    store.rename("a.cbz", "b.cbz").unwrap().unwrap();
    assert_eq!(
        store.get("b.cbz").unwrap().object,
        a.object,
        "the object did not move"
    );
    assert!(store.get("a.cbz").is_none());
    // A new « a.cbz » would hash to the object « b.cbz » holds: it draws another.
    let again = store
        .put("a.cbz", &mut Cursor::new(noise(10, 2)), NOW)
        .unwrap();
    assert_ne!(again.object, a.object);
    assert_eq!(objects(dir.path()), 2);
    assert_eq!(
        store.rename("a.cbz", "b.cbz").unwrap(),
        Err(RenameRefusal::TargetExists)
    );
    assert_eq!(
        store.rename("zz.cbz", "y.cbz").unwrap(),
        Err(RenameRefusal::NoSuchFile)
    );
}

#[test]
fn removing_a_file_takes_its_object_and_a_second_removal_says_so() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(10, 1)), NOW)
        .unwrap();
    assert!(store.remove("a.cbz").unwrap());
    assert_eq!(objects(dir.path()), 0);
    assert!(!store.remove("a.cbz").unwrap());
    assert!(store.open_read("a.cbz").is_err());
}

#[test]
fn a_path_that_leaves_the_library_or_means_something_to_a_disk_is_refused() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    for bad in [
        "",
        "/etc/passwd",
        "../out.cbz",
        "a/../../b",
        "a//b",
        "a/./b",
        "a\\b",
        "a\0b",
    ] {
        assert!(
            store.put(bad, &mut Cursor::new(b"x"), NOW).is_err(),
            "{bad:?} was accepted"
        );
    }
    assert_eq!(objects(dir.path()), 0);
}

#[test]
fn a_byte_changed_on_the_disk_is_an_error_when_it_is_read_and_not_another_page() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100_000, 1)), NOW)
        .unwrap();
    let object = every_file(&dir.path().join("objects")).remove(0);
    let mut bytes = std::fs::read(&object).unwrap();
    bytes[40_000] ^= 1;
    std::fs::write(&object, bytes).unwrap();
    let mut out = Vec::new();
    assert!(store
        .open_read("a.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .is_err());
}

#[test]
fn a_volume_is_read_through_it_by_the_zip_reader_without_being_opened_whole() {
    let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
    let options =
        zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Stored);
    for page in 1..=3u8 {
        zip.start_file(format!("{page:03}.jpg"), options).unwrap();
        zip.write_all(&noise(90_000, page)).unwrap();
    }
    let archive = zip.finish().unwrap().into_inner();

    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("Série/Tome 01.cbz", &mut Cursor::new(&archive), NOW)
        .unwrap();
    let mut volume = zip::ZipArchive::new(store.open_read("Série/Tome 01.cbz").unwrap()).unwrap();
    assert_eq!(volume.len(), 3);
    let mut page = Vec::new();
    volume
        .by_name("002.jpg")
        .unwrap()
        .read_to_end(&mut page)
        .unwrap();
    assert_eq!(page, noise(90_000, 2));
}

#[test]
fn an_object_moved_under_another_name_or_put_back_from_an_older_copy_does_not_open() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let a = store
        .put("a.cbz", &mut Cursor::new(noise(1000, 1)), NOW)
        .unwrap();
    let b = store
        .put("b.cbz", &mut Cursor::new(noise(1000, 2)), NOW)
        .unwrap();
    let object = |item: &leaf_server::crypto::objects::Item| {
        dir.path()
            .join("objects")
            .join(&item.object[..2])
            .join(format!("{}.leaf", item.object))
    };
    // Each object swapped for the other: both are valid sealed files under the same key.
    let (first, second) = (
        std::fs::read(object(&a)).unwrap(),
        std::fs::read(object(&b)).unwrap(),
    );
    std::fs::write(object(&a), &second).unwrap();
    std::fs::write(object(&b), &first).unwrap();
    assert!(
        store.open_read("a.cbz").is_err(),
        "b's bytes under a's name"
    );
    assert!(
        store.open_read("b.cbz").is_err(),
        "a's bytes under b's name"
    );
    std::fs::write(object(&a), &first).unwrap();
    std::fs::write(object(&b), &second).unwrap();
    assert!(
        store.open_read("a.cbz").is_ok(),
        "put back, they open again"
    );

    // An older copy of the same file, put back after it was replaced.
    store
        .put("a.cbz", &mut Cursor::new(noise(1000, 3)), NOW + 1)
        .unwrap();
    std::fs::write(object(&a), &first).unwrap();
    assert!(
        store.open_read("a.cbz").is_err(),
        "the replaced version is not the listed one"
    );
}
