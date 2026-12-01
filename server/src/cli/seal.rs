//! `leaf-server library encrypt`: the common library, sealed.
//!
//! Every file of the library becomes an object that only a key reads (`crypto::objects`), the way
//! a personal library's already are; the clear tree is **moved aside, never deleted**, and the
//! index's titles are scrubbed out of the state file. It runs against the files, with the server
//! stopped: a server left running would go on serving a tree that is no longer there.
//!
//! **A cut anywhere is resumable.** The order is the whole safety of it:
//!
//! 1. The key is drawn, shown once and typed back — before anything is written, so that nobody
//!    is ever left holding a half-sealed library whose key was never seen.
//! 2. The recovery envelope, and `keys.leaf` beside the objects, are written and the library's
//!    row says `sealing`. A server started now refuses to run (`boot::open_index`): the clear
//!    tree is still the truth.
//! 3. Each file is put, then read back and compared with its source by digest. A file already
//!    there and identical is kept, which is what a resume does.
//! 4. Only when every object has been read back: the row says `sealed`, the state file is
//!    scrubbed (`Db::scrub_index`), and the clear tree is renamed to `<library>.clear`.
//!
//! No envelope is written for a device. The server keeps only a digest of a device's key, so an
//! offline command cannot seal anything with it: the first opening is by the recovery key, through
//! the route (`api::commune`), and the device envelopes are made from then on.

use std::fs::File;
use std::io::{self, Read};
use std::path::{Path, PathBuf};
use std::process::ExitCode;
use std::sync::Arc;

use anyhow::{anyhow, bail, Context, Result};
use sha2::{Digest, Sha256};

use super::device::Console;
use super::profile::read_without_echo;
use super::{become_owner, Settings};
use crate::config::Config;
use crate::crypto::keys::{Envelope, Kind, MasterKey, RecoveryKey, Secret, DEFAULT_ARGON};
use crate::crypto::objects::Store;
use crate::store::personal::{Libraries, Phase, COMMON};
use crate::store::Db;

/// What sealing the files did.
#[derive(Debug, PartialEq, Eq)]
pub struct Sealed {
    /// Files put into the sealed library, and read back.
    pub files: usize,
    pub bytes: u64,
    /// Files a previous, cut run had already sealed, checked again and kept.
    pub kept: usize,
    /// Entries that are not files (links, sockets) and so were not sealed. They stay in the clear
    /// tree that is moved aside.
    pub skipped: usize,
}

/// The key of the library, and the one that replaces a lost one. Nothing is written.
pub fn prepare() -> Result<(MasterKey, RecoveryKey)> {
    Ok((MasterKey::generate()?, RecoveryKey::generate()?))
}

/// The library is on its way to being sealed: its recovery envelope is in the index and, beside
/// the objects, in `keys.leaf`; its row says `sealing`.
pub fn start(
    db: &Arc<Db>,
    sealed: &Path,
    master: &MasterKey,
    recovery: &RecoveryKey,
    now: i64,
) -> Result<()> {
    let libraries = Libraries::new(Arc::clone(db));
    libraries.common(now)?;
    let envelope = Envelope::seal(
        COMMON,
        Kind::Recovery,
        "",
        master,
        &Secret::Recovery(&recovery.show()),
        DEFAULT_ARGON,
    )?;
    libraries
        .put_envelope(&envelope)?
        .map_err(|_| anyhow!("the common library has no row"))?;
    crate::crypto::keysfile::write(sealed, &libraries.envelopes(COMMON)?)?;
    libraries.set_common_phase(Phase::Sealing, now)
}

/// The key of a library that was being sealed, from the recovery key shown when it began.
pub fn resume_key(db: &Arc<Db>, typed: &str) -> Result<MasterKey> {
    let libraries = Libraries::new(Arc::clone(db));
    let key =
        RecoveryKey::parse(typed).ok_or_else(|| anyhow!("ce n'est pas une clé de secours."))?;
    libraries
        .envelopes(COMMON)?
        .iter()
        .filter(|e| e.kind == Kind::Recovery)
        .find_map(|e| e.open(&Secret::Recovery(&key.show())).ok())
        .ok_or_else(|| anyhow!("cette clé de secours n'ouvre pas la bibliothèque commune."))
}

/// Every regular file under `folder`, with its path from `folder`, and how many entries were not
/// files.
fn walk(folder: &Path) -> Result<(Vec<(PathBuf, String)>, usize)> {
    let mut files = Vec::new();
    let mut skipped = 0;
    let mut pending = vec![folder.to_path_buf()];
    while let Some(here) = pending.pop() {
        for entry in std::fs::read_dir(&here).with_context(|| here.display().to_string())? {
            let entry = entry?;
            let kind = entry.file_type()?;
            if kind.is_dir() {
                pending.push(entry.path());
            } else if kind.is_file() {
                let logical = entry
                    .path()
                    .strip_prefix(folder)?
                    .components()
                    .map(|c| c.as_os_str().to_string_lossy().into_owned())
                    .collect::<Vec<_>>()
                    .join("/");
                files.push((entry.path(), logical));
            } else {
                skipped += 1;
            }
        }
    }
    files.sort();
    Ok((files, skipped))
}

pub(crate) fn digest_of(mut source: impl Read) -> io::Result<[u8; 32]> {
    let mut hash = Sha256::new();
    let mut block = vec![0u8; 1 << 20];
    loop {
        let n = source.read(&mut block)?;
        if n == 0 {
            return Ok(hash.finalize().into());
        }
        hash.update(&block[..n]);
    }
}

/// Free bytes where `folder` is, or where its nearest parent that exists is.
pub(crate) fn free_bytes(folder: &Path) -> Result<u64> {
    use std::os::unix::ffi::OsStrExt;
    let mut at = folder;
    while !at.exists() {
        at = at.parent().ok_or_else(|| anyhow!("no folder to measure"))?;
    }
    let path = std::ffi::CString::new(at.as_os_str().as_bytes())?;
    let mut stat = std::mem::MaybeUninit::<libc::statvfs>::zeroed();
    // SAFETY: `path` is a NUL-terminated string that outlives the call, and `stat` is a buffer of
    // the size the call writes into.
    let rc = unsafe { libc::statvfs(path.as_ptr(), stat.as_mut_ptr()) };
    if rc != 0 {
        return Err(io::Error::last_os_error()).context("measuring the free space");
    }
    // SAFETY: the call succeeded, so it filled the buffer.
    let stat = unsafe { stat.assume_init() };
    // `u64` on Linux, `u32` where `statvfs` counts blocks in fewer bits.
    #[allow(clippy::useless_conversion)]
    Ok(u64::from(stat.f_bavail).saturating_mul(u64::from(stat.f_frsize)))
}

/// Puts every file of `library` into the sealed store at `sealed`, and reads each back.
///
/// Refused before a byte is written when the disk cannot hold the objects beside the clear tree,
/// which stays where it is until the end.
pub fn seal_files(master: &MasterKey, library: &Path, sealed: &Path) -> Result<Sealed> {
    if !library.is_dir() {
        bail!("{} n'existe pas : rien à sceller.", library.display());
    }
    let (files, skipped) = walk(library)?;
    let needed: u64 = files
        .iter()
        .map(|(path, _)| std::fs::metadata(path).map(|m| m.len()).unwrap_or(0))
        .sum();
    // A little over the clear size: each object carries a header and a tag per block.
    let wanted = needed + needed / 50 + (64 << 20);
    let free = free_bytes(sealed)?;
    if free < wanted {
        bail!(
            "il faut environ {wanted} octets libres pour sceller {needed} octets, il en reste \
             {free} : rien n'a été écrit."
        );
    }
    let store = Store::open(sealed, master)?;
    let mut done = Sealed {
        files: 0,
        bytes: 0,
        kept: 0,
        skipped,
    };
    for (path, logical) in &files {
        let source = digest_of(File::open(path)?)?;
        let size = std::fs::metadata(path)?.len();
        let held = store.get(logical).filter(|item| item.size == size);
        let identical = match held {
            Some(_) => {
                store
                    .open_read(logical)
                    .ok()
                    .and_then(|opened| digest_of(opened).ok())
                    == Some(source)
            }
            None => false,
        };
        if identical {
            done.kept += 1;
            continue;
        }
        let modified = std::fs::metadata(path)?
            .modified()
            .ok()
            .and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok())
            .map_or(0, |d| d.as_millis() as i64);
        store.put(logical, &mut File::open(path)?, modified)?;
        let back = digest_of(store.open_read(logical)?)
            .with_context(|| format!("{logical} ne se relit pas"))?;
        if back != source {
            bail!("{logical} ne se relit pas à l'identique : la bibliothèque n'est pas scellée.");
        }
        done.files += 1;
        done.bytes += size;
    }
    Ok(done)
}

/// Where the clear tree goes: beside the library, never inside it, never deleted.
pub fn aside_of(library: &Path) -> PathBuf {
    let mut name = library
        .file_name()
        .map(std::ffi::OsStr::to_os_string)
        .unwrap_or_default();
    name.push(".clear");
    library.with_file_name(name)
}

/// Every object read back: the library *is* its objects from here. The envelopes are written
/// beside them, the state file is scrubbed of the titles the index held, and the clear tree is
/// renamed out of the way. Run again on a library already sealed, it does what is left.
pub fn finish(db: &Arc<Db>, library: &Path, sealed: &Path, now: i64) -> Result<Option<PathBuf>> {
    let libraries = Libraries::new(Arc::clone(db));
    crate::crypto::keysfile::write(sealed, &libraries.envelopes(COMMON)?)?;
    libraries.set_common_phase(Phase::Sealed, now)?;
    db.scrub_index()?;
    if !library.exists() {
        return Ok(None);
    }
    let aside = aside_of(library);
    if aside.exists() {
        bail!(
            "{} existe déjà : la bibliothèque est scellée, mais l'arborescence en clair n'a pas \
             été déplacée. Déplacez ou supprimez {} vous-même, puis relancez la commande.",
            aside.display(),
            aside.display()
        );
    }
    std::fs::rename(library, &aside)
        .with_context(|| format!("déplacement de {}", library.display()))?;
    Ok(Some(aside))
}

/// Refuses while the clear drop box holds anything.
///
/// `LEAF_INBOX` is outside what this command seals, and once the library is sealed nothing reads it
/// again (the drop box lives in `<sealed>/inbox`): an upload caught half-way would sit in the clear
/// beside a sealed library, with nothing left to say it was there. Checked before the key is drawn,
/// so that a refusal costs nothing.
pub fn check_inbox_is_empty(inbox: &Path) -> Result<()> {
    let Ok(mut entries) = std::fs::read_dir(inbox) else {
        return Ok(());
    };
    if entries.next().is_some() {
        bail!(
            "{} n'est pas vide : un envoi y est peut-être en cours, et ses fichiers resteraient en clair. \
             Videz-la ou déplacez-la, puis relancez la commande.",
            inbox.display()
        );
    }
    Ok(())
}

fn now() -> i64 {
    crate::store::state::now_ms()
}

/// `leaf-server library encrypt`.
pub fn run(console: &mut Console) -> Result<ExitCode> {
    let settings = Settings::read()?;
    let config = Config::read(|name| settings.get(name));
    become_owner(&config.db)?;
    let db = Arc::new(Db::open(&config.db).context("ouverture de l'index")?);
    let libraries = Libraries::new(Arc::clone(&db));

    let master = match libraries.common_phase()? {
        Phase::Sealed => {
            let moved = finish(&db, &config.library, &config.sealed, now())?;
            match moved {
                Some(to) => writeln!(
                    console.out,
                    "La bibliothèque commune était déjà scellée ; l'arborescence en clair est maintenant dans {}.",
                    to.display()
                )?,
                None => writeln!(console.out, "La bibliothèque commune est déjà scellée.")?,
            }
            return Ok(ExitCode::SUCCESS);
        }
        Phase::Sealing => {
            writeln!(
                console.out,
                "Un scellement avait été commencé. Il reprend où il s'était arrêté."
            )?;
            let typed = read_without_echo("Clé de secours : ").context("lecture")?;
            resume_key(&db, &typed)?
        }
        Phase::Clear => {
            check_inbox_is_empty(&config.inbox)?;
            let (master, recovery) = prepare()?;
            writeln!(console.out, "Clé de secours de la bibliothèque commune :")?;
            writeln!(console.out)?;
            writeln!(console.out, "    {}", recovery.show())?;
            writeln!(console.out)?;
            writeln!(
                console.out,
                "Elle n'est montrée qu'une fois. Sans elle, et sans un appareil déjà lié à la \
                 bibliothèque, les fichiers scellés ne s'ouvrent plus. Notez-la, puis retapez-la."
            )?;
            let typed = read_without_echo("Retapez la clé de secours : ").context("lecture")?;
            if RecoveryKey::parse(&typed).map(|k| k.show()) != Some(recovery.show()) {
                bail!("la clé retapée n'est pas la bonne : rien n'a été écrit.");
            }
            start(&db, &config.sealed, &master, &recovery, now())?;
            master
        }
    };

    let sealed = seal_files(&master, &config.library, &config.sealed)?;
    let moved = finish(&db, &config.library, &config.sealed, now())?;
    writeln!(
        console.out,
        "{} fichier(s) scellé(s) ({} octets), {} déjà scellé(s) et vérifié(s), {} élément(s) qui ne sont pas des fichiers laissé(s) en clair.",
        sealed.files, sealed.bytes, sealed.kept, sealed.skipped
    )?;
    if let Some(to) = moved {
        writeln!(
            console.out,
            "L'arborescence en clair est dans {} : vérifiez la bibliothèque, puis supprimez-la vous-même.",
            to.display()
        )?;
    }
    writeln!(
        console.out,
        "Au premier démarrage, un appareil ouvre la bibliothèque avec la clé de secours ; les suivants s'ouvrent seuls."
    )?;
    Ok(ExitCode::SUCCESS)
}
