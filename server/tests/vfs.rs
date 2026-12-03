//! Where a path leads: the disk as ever, or a sealed library mounted at a path that is no place
//! on a disk.

use std::io::{Cursor, Read, Seek, SeekFrom};
use std::path::Path;
use std::sync::Arc;

use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::objects::Store;
use leaf_server::store::files::write_whole;
use leaf_server::store::vfs;

const NOW: i64 = 1_790_000_000_000;

fn sealed(dir: &Path) -> Arc<Store> {
    let store = Arc::new(Store::open(dir, &MasterKey::from_bytes([3; 32])).unwrap());
    store
        .put(
            "Série/Tome 1.cbz",
            &mut Cursor::new(b"un volume".to_vec()),
            NOW,
        )
        .unwrap();
    store
        .put("Série/work.json", &mut Cursor::new(b"{}".to_vec()), NOW)
        .unwrap();
    store
        .put(
            "Autre/Tome 1.cbz",
            &mut Cursor::new(b"un autre".to_vec()),
            NOW,
        )
        .unwrap();
    store
}

#[test]
fn a_mounted_library_answers_as_folders_and_files_and_the_disk_as_it_always_did() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let root = mount.root().to_path_buf();

    let mut shelves: Vec<_> = vfs::read_dir(&root)
        .unwrap()
        .into_iter()
        .map(|p| p.file_name().unwrap().to_string_lossy().to_string())
        .collect();
    shelves.sort();
    assert_eq!(shelves, ["Autre", "Série"]);
    assert!(vfs::is_dir(root.join("Série")));
    assert!(vfs::is_file(root.join("Série/Tome 1.cbz")));
    assert!(!vfs::exists(root.join("Série/absent.cbz")));
    assert!(!vfs::is_dir(root.join("Série/Tome 1.cbz")));
    assert_eq!(
        vfs::metadata(root.join("Série/Tome 1.cbz")).unwrap().len(),
        9
    );
    assert_eq!(vfs::read(root.join("Série/work.json")).unwrap(), b"{}");
    assert!(vfs::read_dir(root.join("Rien")).is_err());

    // Opened to be sought in, as a zip reader does.
    let mut file = vfs::open(root.join("Série/Tome 1.cbz")).unwrap();
    file.seek(SeekFrom::Start(3)).unwrap();
    let mut rest = String::new();
    file.read_to_string(&mut rest).unwrap();
    assert_eq!(rest, "volume");

    // A path that is on the disk is still read from it.
    std::fs::write(dir.path().join("clair.txt"), b"clair").unwrap();
    assert_eq!(vfs::read(dir.path().join("clair.txt")).unwrap(), b"clair");
    assert!(vfs::is_dir(dir.path()));
}

#[test]
fn a_file_written_to_a_mounted_path_is_sealed_and_never_written_to_the_disk() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let target = mount.root().join("Série/work.json");
    write_whole(&target, b"{\"id\":\"x\"}").unwrap();
    assert_eq!(vfs::read(&target).unwrap(), b"{\"id\":\"x\"}");
    assert!(
        !Path::new(&target).exists(),
        "std sees no such path: it is not on a disk"
    );
}

#[test]
fn a_dropped_mount_is_no_path_any_more() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let root = mount.root().to_path_buf();
    assert!(vfs::exists(&root));
    drop(mount);
    assert!(!vfs::exists(&root));
    assert!(vfs::read_dir(&root).is_err());
}

#[test]
fn two_mounts_are_two_places() {
    let dir = tempfile::tempdir().unwrap();
    let first = vfs::mount(sealed(&dir.path().join("a"))).unwrap();
    let other =
        Arc::new(Store::open(&dir.path().join("b"), &MasterKey::from_bytes([4; 32])).unwrap());
    let second = vfs::mount(other).unwrap();
    assert_ne!(first.root(), second.root());
    assert!(vfs::exists(first.root().join("Série")));
    assert!(
        !vfs::exists(second.root().join("Série")),
        "another library has other shelves"
    );
}

#[test]
fn a_file_arriving_in_chunks_is_not_a_file_until_it_is_whole_and_is_never_on_a_disk() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let target = mount.root().join("inbox/s1/received/Tome 2.cbz");

    assert_eq!(vfs::write_at(&target, 0, b"un vol").unwrap().unwrap(), 6);
    // What has arrived is what the receiver is told to resume from; it is not yet a listed file.
    assert_eq!(vfs::metadata(&target).unwrap().len(), 6);
    assert!(vfs::finish_partial(mount.root().join("rien"))
        .unwrap()
        .is_err());
    // Past the end of what has arrived is refused: the client asked where to resume and was told.
    assert!(vfs::write_at(&target, 9, b"x").unwrap().is_err());
    // A resumed chunk lands where it says, and a repeated one does not double.
    assert_eq!(vfs::write_at(&target, 3, b"volume").unwrap().unwrap(), 9);
    vfs::finish_partial(&target).unwrap().unwrap();
    assert_eq!(vfs::read(&target).unwrap(), b"un volume");

    // Nothing but sealed objects on the disk: no file holds a byte of it in the clear.
    for entry in walk(dir.path()) {
        // The lock is held, and Windows lets nobody else read a locked file; it holds nothing.
        if entry.file_name().is_some_and(|n| n == ".lock") {
            assert_eq!(0, std::fs::metadata(&entry).unwrap().len());
            continue;
        }
        let bytes = std::fs::read(&entry).unwrap();
        assert!(!bytes.windows(9).any(|w| w == b"un volume"), "{entry:?}");
    }
    // And a path that is not under a mount is not for this to write.
    assert!(vfs::write_at(dir.path().join("clair"), 0, b"x").is_none());
}

#[test]
fn what_was_still_arriving_goes_with_the_mount() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let target = mount.root().join("inbox/s1/received/a.cbz");
    vfs::write_at(&target, 0, b"moitie").unwrap().unwrap();
    drop(mount);
    assert!(!vfs::exists(&target));
}

#[test]
fn a_sealed_library_is_moved_linked_and_emptied_like_a_folder() {
    let dir = tempfile::tempdir().unwrap();
    let mount = vfs::mount(sealed(&dir.path().join("sealed"))).unwrap();
    let root = mount.root().to_path_buf();

    vfs::create_dir_all(root.join("neuf/dossier")).unwrap();
    vfs::rename(root.join("Série/Tome 1.cbz"), root.join("neuf/Tome 1.cbz")).unwrap();
    assert!(!vfs::exists(root.join("Série/Tome 1.cbz")));
    assert_eq!(
        vfs::read(root.join("neuf/Tome 1.cbz")).unwrap(),
        b"un volume"
    );
    // Renaming onto a file that is there is refused, as a hard link would be.
    assert_eq!(
        vfs::rename(root.join("Autre/Tome 1.cbz"), root.join("neuf/Tome 1.cbz"))
            .unwrap_err()
            .kind(),
        std::io::ErrorKind::AlreadyExists
    );
    vfs::link(root.join("neuf/Tome 1.cbz"), root.join("copie/Tome 1.cbz")).unwrap();
    assert_eq!(
        vfs::read(root.join("copie/Tome 1.cbz")).unwrap(),
        b"un volume"
    );
    assert_eq!(
        vfs::link(root.join("neuf/Tome 1.cbz"), root.join("copie/Tome 1.cbz"))
            .unwrap_err()
            .kind(),
        std::io::ErrorKind::AlreadyExists
    );

    vfs::remove_dir_all(root.join("neuf")).unwrap();
    assert!(!vfs::exists(root.join("neuf/Tome 1.cbz")));
    // Only what is under it: a sibling whose name begins the same is another folder.
    assert!(vfs::exists(root.join("copie/Tome 1.cbz")));
    vfs::remove_file(root.join("copie/Tome 1.cbz")).unwrap();
    assert_eq!(
        vfs::remove_file(root.join("copie/Tome 1.cbz"))
            .unwrap_err()
            .kind(),
        std::io::ErrorKind::NotFound
    );
    // Between a sealed library and the disk, a rename is no move.
    assert!(vfs::rename(root.join("Autre/Tome 1.cbz"), dir.path().join("x")).is_err());
}

fn walk(folder: &Path) -> Vec<std::path::PathBuf> {
    let mut found = Vec::new();
    for entry in std::fs::read_dir(folder).unwrap().flatten() {
        let path = entry.path();
        if path.is_dir() {
            found.extend(walk(&path));
        } else {
            found.push(path);
        }
    }
    found
}

#[test]
fn the_budget_of_one_library_filling_does_not_refuse_the_sending_to_another() {
    let dir = tempfile::tempdir().unwrap();
    let first = vfs::mount(sealed(&dir.path().join("a"))).unwrap();
    let other =
        Arc::new(Store::open(&dir.path().join("b"), &MasterKey::from_bytes([4; 32])).unwrap());
    let second = vfs::mount(other).unwrap();
    let (per_mount, total) = (10, 100);
    let write = |mount: &vfs::Mount, name: &str, bytes: &[u8]| {
        vfs::write_at_within(mount.root().join(name), 0, bytes, per_mount, total).unwrap()
    };

    assert!(write(&first, "inbox/a.cbz", &[0; 8]).is_ok());
    assert!(
        write(&first, "inbox/b.cbz", &[0; 8]).is_err(),
        "the library's own budget is spent"
    );
    assert!(
        write(&second, "inbox/a.cbz", &[0; 8]).is_ok(),
        "another library's is not"
    );

    // And all of them together are held to the one ceiling.
    let refused = vfs::write_at_within(second.root().join("inbox/c.cbz"), 0, &[0; 2], 10, 17);
    assert!(refused.unwrap().is_err());
}
