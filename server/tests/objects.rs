//! The files of an encrypted library: what they are on a disk, and that a disk says nothing of
//! them, survives a crash and refuses what it was not given.

use std::io::{Cursor, Read, Seek, SeekFrom, Write};
use std::path::Path;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Arc;

use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::objects::{Anchor, Busy, RenameRefusal, Store};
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
    assert_eq!(200_000, item.size);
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
        // The lock is held, and Windows lets nobody else read a locked file; it holds nothing.
        if name.ends_with(".lock") {
            assert_eq!(0, std::fs::metadata(&file).unwrap().len());
            continue;
        }
        let bytes = std::fs::read(&file).unwrap();
        assert!(
            !bytes.windows(marker.len()).any(|w| w == marker),
            "{name} holds the content in the clear"
        );
        // Five bytes at least: a four-byte word turns up by chance in ~210 KB of random ciphertext
        // about once in three thousand runs, and a test that fails at random teaches nobody.
        for word in clear.iter().filter(|word| word.len() >= 5) {
            assert!(
                !bytes.windows(word.len()).any(|w| w == word.as_bytes()),
                "{name} spells {word}"
            );
        }
    }
    // Nor does the shape: the objects are flat, two levels under one folder.
    for file in every_file(&dir.path().join("objects")) {
        let relative = file.strip_prefix(dir.path().join("objects")).unwrap();
        assert_eq!(2, relative.components().count(), "{relative:?}");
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
    assert_eq!(1, objects(dir.path()));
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
        1,
        objects(dir.path()),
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
        1,
        objects(dir.path()),
        "and nothing was deleted to find out"
    );
}

#[test]
fn a_file_put_again_replaces_it_under_a_new_name_and_leaves_one_object() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    let first = store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    let second = store
        .put("a.cbz", &mut Cursor::new(noise(300, 2)), NOW + 1)
        .unwrap();
    assert_ne!(
        first.object, second.object,
        "the old object is never written over"
    );
    assert_eq!(1, objects(dir.path()));
    let mut out = Vec::new();
    store
        .open_read("a.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .unwrap();
    assert_eq!(out, noise(300, 2));
}

#[test]
fn a_replacement_the_directory_could_not_record_leaves_the_old_file_readable() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    // A folder where the directory file is: the directory can no longer be put in place, which
    // is what a cut between the object and the directory looks like from here.
    let manifest = dir.path().join("manifest.leaf");
    let sealed_directory = std::fs::read(&manifest).unwrap();
    std::fs::remove_file(&manifest).unwrap();
    std::fs::create_dir(&manifest).unwrap();
    assert!(store
        .put("a.cbz", &mut Cursor::new(noise(300, 2)), NOW + 1)
        .is_err());
    std::fs::remove_dir(&manifest).unwrap();
    std::fs::write(&manifest, sealed_directory).unwrap();

    let mut out = Vec::new();
    store
        .open_read("a.cbz")
        .unwrap()
        .read_to_end(&mut out)
        .unwrap();
    assert_eq!(out, noise(100, 1), "the old file is the one still there");
    assert_eq!(1, objects(dir.path()), "and the new object was taken back");
    drop(store);
    assert!(Store::open(dir.path(), &master(1)).is_ok());
}

#[test]
fn a_folder_open_in_one_store_is_refused_to_a_second_and_nothing_is_swept() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    // What a write in progress leaves in `tmp/`, which opening would empty.
    let in_progress = dir.path().join("tmp/work.part");
    std::fs::write(&in_progress, b"half a volume").unwrap();

    let refused = Store::open(dir.path(), &master(1)).err().expect("refused");
    assert!(refused.is::<Busy>(), "{refused:#}");
    assert!(in_progress.exists(), "the first store's work is untouched");
    assert_eq!(1, objects(dir.path()));

    drop(store);
    assert!(Store::open(dir.path(), &master(1)).is_ok());
}

/// What an index would remember, without one.
#[derive(Default)]
struct Remembered(AtomicU64);

impl Anchor for Remembered {
    fn seen(&self) -> anyhow::Result<u64> {
        Ok(self.0.load(Ordering::SeqCst))
    }
    fn keep(&self, generation: u64) {
        self.0.fetch_max(generation, Ordering::SeqCst);
    }
}

fn copy_tree(from: &Path, to: &Path) {
    std::fs::create_dir_all(to).unwrap();
    for entry in std::fs::read_dir(from).unwrap().flatten() {
        let target = to.join(entry.file_name());
        if entry.path().is_dir() {
            copy_tree(&entry.path(), &target);
        } else {
            std::fs::copy(entry.path(), target).unwrap();
        }
    }
}

#[test]
fn a_folder_put_back_from_an_older_copy_is_refused_where_an_anchor_has_seen_further() {
    let dir = tempfile::tempdir().unwrap();
    let copy = tempfile::tempdir().unwrap();
    let anchor = Arc::new(Remembered::default());
    let store = Store::open_anchored(dir.path(), &master(1), Some(anchor.clone())).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(100, 1)), NOW)
        .unwrap();
    copy_tree(dir.path(), copy.path());
    store
        .put("b.cbz", &mut Cursor::new(noise(100, 2)), NOW)
        .unwrap();
    drop(store);

    std::fs::remove_dir_all(dir.path()).unwrap();
    copy_tree(copy.path(), dir.path());
    let refused = Store::open_anchored(dir.path(), &master(1), Some(anchor.clone()))
        .err()
        .expect("refused");
    assert!(
        format!("{refused:#}").contains("put back from an older copy"),
        "{refused:#}"
    );
    assert_eq!(
        1,
        objects(dir.path()),
        "and nothing was removed to find out"
    );

    // Nothing has been seen: the copy is the library, and is anchored from here.
    let fresh = Arc::new(Remembered::default());
    let again = Store::open_anchored(dir.path(), &master(1), Some(fresh.clone())).unwrap();
    assert!(again.get("a.cbz").is_some());
    assert!(fresh.seen().unwrap() > 0);
}

#[test]
fn a_directory_written_before_generations_existed_opens_and_is_counted_from_there() {
    let dir = tempfile::tempdir().unwrap();
    drop(Store::open(dir.path(), &master(1)).unwrap());
    let anchor = Arc::new(Remembered::default());
    let store = Store::open_anchored(dir.path(), &master(1), Some(anchor.clone())).unwrap();
    let before = anchor.seen().unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(10, 1)), NOW)
        .unwrap();
    assert_eq!(anchor.seen().unwrap(), before + 1, "one write, one step");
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
    assert_eq!(2, objects(dir.path()));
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
    assert_eq!(0, objects(dir.path()));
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
    assert_eq!(0, objects(dir.path()));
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
    assert_eq!(3, volume.len());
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
    let replaced = store
        .put("a.cbz", &mut Cursor::new(noise(1000, 3)), NOW + 1)
        .unwrap();
    std::fs::write(object(&replaced), &first).unwrap();
    assert!(
        store.open_read("a.cbz").is_err(),
        "the replaced version is not the listed one"
    );
}

/// A series of two hundred volumes was two hundred sealings of a directory the size of the
/// library: one folder, one write.
#[test]
fn a_folder_is_removed_in_one_write_of_the_directory() {
    let dir = tempfile::tempdir().unwrap();
    let anchor = Arc::new(Remembered::default());
    let store = Store::open_anchored(dir.path(), &master(1), Some(anchor.clone())).unwrap();
    for i in 0..5 {
        store
            .put(
                &format!("Bleach/Tome {i}.cbz"),
                &mut Cursor::new(noise(50, i)),
                NOW,
            )
            .unwrap();
    }
    store
        .put("Naruto/Tome 1.cbz", &mut Cursor::new(noise(50, 9)), NOW)
        .unwrap();
    let before = anchor.seen().unwrap();

    assert_eq!(5, store.remove_folder("Bleach").unwrap());

    assert_eq!(before + 1, anchor.seen().unwrap());
    assert_eq!(1, store.list().len());
    assert_eq!(
        1,
        objects(dir.path()),
        "and the removed objects left the disk"
    );
    assert_eq!(0, store.remove_folder("Bleach").unwrap());
    assert_eq!(
        before + 1,
        anchor.seen().unwrap(),
        "nothing to remove writes nothing"
    );
}

#[test]
fn a_path_that_leaves_the_library_or_names_nothing_is_refused_by_put() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    for path in [
        "a/", ".", "..", "a/../b", "./a", "a//b", "/a", "a\\b", "", "a\0b",
    ] {
        assert!(
            store
                .put(path, &mut Cursor::new(noise(10, 1)), NOW)
                .is_err(),
            "{path:?}"
        );
    }
    assert_eq!(0, store.list().len());
}

/// An object cut short or padded is not the file that was put: opened and read to its end, it
/// says so rather than handing back a shorter volume.
#[test]
fn an_object_cut_short_or_padded_is_refused_when_it_is_read() {
    let dir = tempfile::tempdir().unwrap();
    let store = Store::open(dir.path(), &master(1)).unwrap();
    store
        .put("a.cbz", &mut Cursor::new(noise(300_000, 4)), NOW)
        .unwrap();
    let file = every_file(&dir.path().join("objects")).remove(0);
    let sealed = std::fs::read(&file).unwrap();

    let read_all = |store: &Store| -> anyhow::Result<Vec<u8>> {
        let mut out = Vec::new();
        store.open_read("a.cbz")?.read_to_end(&mut out)?;
        Ok(out)
    };
    assert!(read_all(&store).is_ok());

    std::fs::write(&file, &sealed[..sealed.len() - 5]).unwrap();
    assert!(read_all(&store).is_err(), "cut");

    let mut padded = sealed.clone();
    padded.extend_from_slice(&[0u8; 7]);
    std::fs::write(&file, &padded).unwrap();
    assert!(read_all(&store).is_err(), "padded");
}

#[test]
fn two_puts_of_one_path_at_once_leave_one_file_and_no_stray_object() {
    let dir = tempfile::tempdir().unwrap();
    let store = Arc::new(Store::open(dir.path(), &master(1)).unwrap());
    let threads: Vec<_> = (0..4u8)
        .map(|seed| {
            let store = Arc::clone(&store);
            std::thread::spawn(move || {
                store
                    .put("a.cbz", &mut Cursor::new(noise(50_000, seed)), NOW)
                    .unwrap();
            })
        })
        .collect();
    for thread in threads {
        thread.join().unwrap();
    }
    assert_eq!(1, store.list().len());
    assert_eq!(1, objects(dir.path()), "the replaced objects were removed");
}
