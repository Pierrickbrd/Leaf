//! `leaf-server library rotate`: the sealed common library, under a new key.
//!
//! Taking a device's envelope away (`library revoke`, `device revoke`) shuts it out of the
//! server, but the key that seals the objects is the same: a device that had already opened the
//! library has read that key, and a copy of the objects it kept still opens for it. The only
//! thing that ends that is a new key and every object sealed again — which is this command.
//!
//! **Beside, then swapped, never in place.** The new tree is built in `<sealed>.next` while the
//! old one stays whole and untouched, so a cut anywhere leaves the library as it was or as it
//! will be, never half of each. The order is the whole safety of it:
//!
//! 1. The old recovery key opens the old key; a new key and a new recovery key are drawn, and the
//!    new one is shown once and typed back, before a byte is written.
//! 2. `<sealed>.next` is made with its `keys.leaf` (the new recovery envelope) already in it, by
//!    a rename of a folder written whole: the folder either is there with its envelope or is not.
//!    From that moment a server refuses to start (`boot::open_index`): which tree is the truth
//!    depends on how far this got.
//! 3. Every object of the library, and of its drop box, is read from the old tree and put into
//!    the new one, then read back and compared by digest. What a cut run had already put is
//!    checked again and kept.
//! 4. Only then the envelopes in the index become the new ones — all of them: the device
//!    envelopes went with the old key, and each device is given a new one the first time the
//!    library is opened — and the folders are swapped by two renames. The old tree is `<sealed>.retired`,
//!    **never deleted**: it still opens with the old recovery key, and so does it for any device
//!    that kept the old key, so removing it is yours, once you have looked.
//!
//! Where a cut run stands is read from the disk and not remembered: the index holding the
//! envelopes of `<sealed>.next` says the copy was finished, the folders say how far the swap got.

use std::path::{Path, PathBuf};
use std::process::ExitCode;
use std::sync::Arc;

use anyhow::{anyhow, bail, Context, Result};

use super::device::Console;
use super::profile::read_without_echo;
use super::seal::{digest_of, free_bytes, resume_key};
use super::{become_owner, Settings};
use crate::config::Config;
use crate::crypto::keys::{Envelope, Kind, MasterKey, RecoveryKey, Secret, DEFAULT_ARGON};
use crate::crypto::objects::Store;
use crate::store::personal::{Libraries, Phase, COMMON};
use crate::store::Db;

/// What copying did.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Copied {
    /// Files sealed again and read back.
    pub files: usize,
    pub bytes: u64,
    /// Files a cut run had already sealed again, checked once more and kept.
    pub kept: usize,
}

fn beside(sealed: &Path, suffix: &str) -> PathBuf {
    let mut name = sealed
        .file_name()
        .map(std::ffi::OsStr::to_os_string)
        .unwrap_or_default();
    name.push(suffix);
    sealed.with_file_name(name)
}

/// Where the new tree is built.
pub fn next_of(sealed: &Path) -> PathBuf {
    beside(sealed, ".next")
}

/// Where the old tree goes: beside the library, never deleted.
pub fn retired_of(sealed: &Path) -> PathBuf {
    beside(sealed, ".retired")
}

fn partial_of(sealed: &Path) -> PathBuf {
    beside(sealed, ".next.partial")
}

/// A rotation was begun and not finished. A server does not start on it.
pub fn pending(sealed: &Path) -> bool {
    next_of(sealed).exists()
}

fn sync_parent(path: &Path) {
    if let Some(parent) = path.parent() {
        if let Ok(dir) = std::fs::File::open(parent) {
            let _ = dir.sync_all();
        }
    }
}

fn hex(bytes: &[u8]) -> String {
    use std::fmt::Write as _;
    bytes.iter().fold(String::new(), |mut out, b| {
        let _ = write!(out, "{b:02x}");
        out
    })
}

/// The two stores a sealed library is: its files, and its drop box inside.
fn folders(root: &Path) -> [PathBuf; 2] {
    [root.to_path_buf(), root.join("inbox")]
}

/// How many bytes sealing the library again will write, and so what the disk must hold beside it.
pub fn needed(old: &MasterKey, sealed: &Path) -> Result<u64> {
    let mut total = 0u64;
    for folder in folders(sealed) {
        let store = super::open_store(&folder, old)?;
        total += store.list().iter().map(|(_, item)| item.size).sum::<u64>();
    }
    Ok(total)
}

/// Draws the new key's way in and makes `<sealed>.next` with it. Nothing else is written.
pub fn start(sealed: &Path, new: &MasterKey, recovery: &RecoveryKey) -> Result<()> {
    let retired = retired_of(sealed);
    if retired.exists() {
        bail!(
            "{} existe déjà : c'est l'arbre d'une rotation précédente. Vérifiez-le, supprimez-le \
             vous-même, puis relancez la commande.",
            retired.display()
        );
    }
    let next = next_of(sealed);
    if next.exists() {
        bail!(
            "{} existe déjà : une rotation est en cours.",
            next.display()
        );
    }
    let partial = partial_of(sealed);
    // What a cut left here holds one envelope that was never accepted by anybody.
    if partial.exists() {
        std::fs::remove_dir_all(&partial)
            .with_context(|| format!("nettoyage de {}", partial.display()))?;
    }
    let envelope = Envelope::seal(
        COMMON,
        Kind::Recovery,
        "",
        new,
        &Secret::Recovery(&recovery.show()),
        DEFAULT_ARGON,
    )?;
    crate::crypto::keysfile::write(&partial, &[envelope])?;
    std::fs::rename(&partial, &next).with_context(|| format!("création de {}", next.display()))?;
    sync_parent(&next);
    Ok(())
}

fn envelopes_of_next(sealed: &Path) -> Result<Vec<Envelope>> {
    crate::crypto::keysfile::read(&next_of(sealed), COMMON)?
        .filter(|found| !found.is_empty())
        .ok_or_else(|| {
            anyhow!(
                "{} ne contient pas ses enveloppes : supprimez ce dossier et recommencez.",
                next_of(sealed).display()
            )
        })
}

/// The new key, from the new recovery key shown when the rotation began.
pub fn new_key(sealed: &Path, typed: &str) -> Result<MasterKey> {
    let key =
        RecoveryKey::parse(typed).ok_or_else(|| anyhow!("ce n'est pas une clé de secours."))?;
    envelopes_of_next(sealed)?
        .iter()
        .filter(|e| e.kind == Kind::Recovery)
        .find_map(|e| e.open(&Secret::Recovery(&key.show())).ok())
        .ok_or_else(|| anyhow!("cette clé de secours n'ouvre pas la nouvelle bibliothèque."))
}

/// Whether the index already holds the new envelopes: the copy was finished and what is left is
/// the swap of the folders.
pub fn switched(db: &Arc<Db>, sealed: &Path) -> Result<bool> {
    let held = Libraries::new(Arc::clone(db)).envelopes(COMMON)?;
    let new = envelopes_of_next(sealed)?;
    Ok(!held.is_empty() && held.iter().all(|e| new.contains(e)))
}

fn copy_store(old: &Store, new: &Store, done: &mut Copied) -> Result<()> {
    for (path, item) in old.list() {
        let held = new
            .get(&path)
            .filter(|there| there.size == item.size && there.digest == item.digest);
        if held.is_some()
            && new
                .open_read(&path)
                .ok()
                .and_then(|opened| digest_of(opened).ok())
                .map(|d| hex(&d))
                .as_deref()
                == Some(item.digest.as_str())
        {
            done.kept += 1;
            continue;
        }
        let mut source = old
            .open_read(&path)
            .with_context(|| format!("lecture de {path}"))?;
        let put = new.put(&path, &mut source, item.modified)?;
        // The digest of what was read from the old tree: an object that no longer says what its
        // directory says is not carried over as if it did.
        if put.digest != item.digest || put.size != item.size {
            bail!("{path} ne correspond plus à son empreinte dans l'ancienne bibliothèque : rien n'est changé.");
        }
        let back =
            digest_of(new.open_read(&path)?).with_context(|| format!("{path} ne se relit pas"))?;
        if hex(&back) != item.digest {
            bail!("{path} ne se relit pas à l'identique : la bibliothèque n'a pas changé de clé.");
        }
        done.files += 1;
        done.bytes += item.size;
    }
    // A file the old tree no longer has: a cut run can only have left what it copied from it, but
    // the new tree must be exactly the old one, not a superset of it.
    for (path, _) in new.list() {
        if old.get(&path).is_none() {
            new.remove(&path)?;
        }
    }
    Ok(())
}

/// Seals every object of `sealed`, and of its drop box, again under `new` into `<sealed>.next`,
/// and reads each back. The old tree is only read.
pub fn copy(old: &MasterKey, new: &MasterKey, sealed: &Path) -> Result<Copied> {
    let mut done = Copied::default();
    for (from, to) in folders(sealed).iter().zip(folders(&next_of(sealed))) {
        let from = super::open_store(from, old)?;
        let to = super::open_store(&to, new)?;
        copy_store(&from, &to, &mut done)?;
    }
    Ok(done)
}

/// The index takes the new envelopes and the folders are swapped. Run again where it stopped, it
/// does what is left. Returns where the old tree is.
pub fn commit(db: &Arc<Db>, sealed: &Path) -> Result<PathBuf> {
    let next = next_of(sealed);
    let retired = retired_of(sealed);
    let envelopes = envelopes_of_next(sealed)?;
    let libraries = Libraries::new(Arc::clone(db));
    libraries.replace_envelopes(COMMON, &envelopes)?;
    // The new tree is the old one sealed again, and starts counting from nothing: what was seen of
    // the old one would refuse it.
    libraries.forget_generation(COMMON)?;
    if sealed.exists() {
        if retired.exists() {
            bail!(
                "{} existe déjà : supprimez-le vous-même, puis relancez la commande.",
                retired.display()
            );
        }
        std::fs::rename(sealed, &retired)
            .with_context(|| format!("déplacement de {}", sealed.display()))?;
        sync_parent(sealed);
    }
    std::fs::rename(&next, sealed)
        .with_context(|| format!("mise en place de {}", next.display()))?;
    sync_parent(sealed);
    Ok(retired)
}

/// `leaf-server library rotate`.
pub fn run(console: &mut Console) -> Result<ExitCode> {
    let settings = Settings::read()?;
    let config = Config::read(|name| settings.get(name));
    become_owner(&config.db)?;
    let db = Arc::new(Db::open(&config.db).context("ouverture de l'index")?);
    let libraries = Libraries::new(Arc::clone(&db));
    let sealed = &config.sealed;

    match libraries.common_phase()? {
        Phase::Sealed => {}
        Phase::Clear => bail!(
            "la bibliothèque commune n'est pas scellée : `leaf-server library encrypt` d'abord."
        ),
        Phase::Sealing => bail!(
            "le scellement de la bibliothèque commune n'est pas fini : relancez \
             `leaf-server library encrypt`."
        ),
    }

    let resumed = pending(sealed);
    if resumed && switched(&db, sealed)? {
        writeln!(
            console.out,
            "Une rotation avait copié toute la bibliothèque : il reste à mettre le nouvel arbre en place."
        )?;
    } else {
        let (old, new, copied) = if resumed {
            writeln!(
                console.out,
                "Une rotation avait été commencée. Elle reprend où elle s'était arrêtée."
            )?;
            let typed = read_without_echo("Nouvelle clé de secours : ").context("lecture")?;
            let new = new_key(sealed, &typed)?;
            let typed = read_without_echo("Ancienne clé de secours : ").context("lecture")?;
            let old = resume_key(&db, &typed)?;
            let copied = copy(&old, &new, sealed)?;
            (old, new, copied)
        } else {
            let typed = read_without_echo("Clé de secours actuelle : ").context("lecture")?;
            let old = resume_key(&db, &typed)?;
            let wanted = needed(&old, sealed)?;
            let free = free_bytes(sealed)?;
            let wanted = wanted + wanted / 50 + (64 << 20);
            if free < wanted {
                bail!(
                    "il faut environ {wanted} octets libres à côté de la bibliothèque, il en reste \
                     {free} : rien n'a été écrit."
                );
            }
            let new = MasterKey::generate()?;
            let recovery = RecoveryKey::generate()?;
            writeln!(console.out, "Nouvelle clé de secours :")?;
            writeln!(console.out)?;
            writeln!(console.out, "    {}", recovery.show())?;
            writeln!(console.out)?;
            writeln!(
                console.out,
                "Elle n'est montrée qu'une fois, et elle remplace l'ancienne : l'ancienne n'ouvrira \
                 plus la bibliothèque. Notez-la, puis retapez-la."
            )?;
            let typed =
                read_without_echo("Retapez la nouvelle clé de secours : ").context("lecture")?;
            if RecoveryKey::parse(&typed).map(|k| k.show()) != Some(recovery.show()) {
                bail!("la clé retapée n'est pas la bonne : rien n'a été écrit.");
            }
            start(sealed, &new, &recovery)?;
            let copied = copy(&old, &new, sealed)?;
            (old, new, copied)
        };
        drop((old, new));
        writeln!(
            console.out,
            "{} fichier(s) scellé(s) de nouveau ({} octets), {} déjà refait(s) et vérifié(s).",
            copied.files, copied.bytes, copied.kept
        )?;
    }

    let retired = commit(&db, sealed)?;
    writeln!(
        console.out,
        "La bibliothèque est scellée sous la nouvelle clé. L'ancien arbre est dans {} : il s'ouvre \
         encore avec l'ancienne clé de secours. Vérifiez la bibliothèque, puis supprimez-le vous-même.",
        retired.display()
    )?;
    writeln!(
        console.out,
        "Au premier démarrage, un appareil ouvre la bibliothèque avec la nouvelle clé de secours ; \
         les suivants s'ouvrent seuls."
    )?;
    Ok(ExitCode::SUCCESS)
}
