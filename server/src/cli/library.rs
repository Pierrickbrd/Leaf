//! `leaf-server library export PROFILE FOLDER`: a personal library, written out in the clear.
//!
//! A library that only Leaf can open is a library its owner can lose with the program. This is
//! the way out that needs nothing but the password (or the recovery key) and the sealed files:
//! every file is read back, checked against the digest its directory line carries, and written
//! under its own name into a folder that did not exist. Nothing is deleted from the library, and
//! nothing is overwritten in the folder: an export into a folder that is already there is refused.
//!
//! **The password is never echoed**, as for `profile reset-code`, and nothing here logs: no
//! subscriber is installed on this path. It runs against the files, not the server: a library
//! can be exported while the server is stopped, from a copy of the sealed folder and of the index.

use std::io::{self, Read, Write};
use std::path::{Path, PathBuf};
use std::process::ExitCode;
use std::sync::Arc;

use anyhow::{anyhow, bail, Context, Result};
use sha2::{Digest, Sha256};

use super::device::Console;
use super::profile::read_without_echo;
use super::{become_owner, Settings};
use crate::config::Config;
use crate::crypto::keys::{Kind, RecoveryKey, Secret};
use crate::crypto::objects::Store;
use crate::store::personal::{personal_id, Libraries};
use crate::store::profiles::Profiles;
use crate::store::Db;

/// What an export did.
#[derive(Debug, PartialEq, Eq)]
pub struct Exported {
    pub files: usize,
    pub bytes: u64,
}

/// `leaf-server library adopt PROFILE`: the personal library whose folder was copied back, put
/// into the index again from the `keys.leaf` it carries. For a restored backup or a moved
/// server, where the folder is there and the database does not know it. Nothing is opened: the
/// envelopes are written as they were sealed, and the password or the recovery key still open
/// them. The colour is the profile's own, until its owner chooses one.
pub fn adopt_personal(db: &Arc<Db>, personal_root: &Path, profile: &str, now: i64) -> Result<()> {
    let known = Profiles::new(Arc::clone(db)).list()?;
    let profile = known
        .iter()
        .find(|p| p.id == profile || p.name == profile)
        .ok_or_else(|| anyhow!("aucun profil ne s'appelle « {profile} »."))?;
    let folder = personal_root.join(&profile.id);
    let id = personal_id(&profile.id);
    let envelopes = crate::crypto::keysfile::read(&folder, &id)?.ok_or_else(|| {
        anyhow!(
            "{} ne contient pas de {} : rien à rattacher.",
            folder.display(),
            crate::crypto::keysfile::NAME
        )
    })?;
    if !envelopes.iter().any(|e| e.kind == Kind::Password) {
        bail!("le fichier de clés ne contient pas d'enveloppe de mot de passe.");
    }
    match Libraries::new(Arc::clone(db)).create_personal(
        profile,
        &profile.color,
        &envelopes,
        now,
    )? {
        Ok(_) => Ok(()),
        Err(crate::store::personal::Refusal::AlreadyHasOne) => {
            bail!("ce profil a déjà une bibliothèque perso : rien n'a été changé.")
        }
        Err(_) => bail!("ce profil n'a pas droit à une bibliothèque perso."),
    }
}

pub fn run(profile: &str, folder: &Path, console: &mut Console) -> Result<ExitCode> {
    let settings = Settings::read()?;
    let config = Config::read(|name| settings.get(name));
    become_owner(&config.db)?;
    let db = Arc::new(Db::open(&config.db).context("ouverture de l'index")?);
    let typed = read_without_echo("Mot de passe, ou clé de secours : ").context("lecture")?;
    let done = export_personal(&db, &config.personal, profile, &typed, folder)?;
    drop(typed);
    writeln!(
        console.out,
        "{} fichier(s), {} octets, écrits dans {}. La bibliothèque n'a pas été modifiée.",
        done.files,
        done.bytes,
        folder.display()
    )?;
    Ok(ExitCode::SUCCESS)
}

/// Opens the personal library of `profile` with `typed` — its password, or failing that its
/// recovery key — and writes every file into `dest`, which must not exist yet.
pub fn export_personal(
    db: &Arc<Db>,
    personal_root: &Path,
    profile: &str,
    typed: &str,
    dest: &Path,
) -> Result<Exported> {
    if dest.exists() {
        bail!(
            "{} existe déjà : rien n'a été écrit. Donnez un dossier qui n'existe pas.",
            dest.display()
        );
    }
    // By name, as the owner knows it, or by id.
    let known = Profiles::new(Arc::clone(db)).list()?;
    let profile = known
        .iter()
        .find(|p| p.id == profile || p.name == profile)
        .map(|p| p.id.clone())
        .ok_or_else(|| anyhow!("aucun profil ne s'appelle « {profile} »."))?;
    let profile = profile.as_str();
    let id = personal_id(profile);
    let libraries = Libraries::new(Arc::clone(db));
    if libraries.get(&id)?.is_none() {
        bail!("ce profil n'a pas de bibliothèque perso.");
    }
    let envelopes = libraries.envelopes(&id)?;
    let by_password = envelopes
        .iter()
        .find(|e| e.kind == Kind::Password)
        .and_then(|e| e.open(&Secret::Password(typed)).ok());
    let master = match by_password {
        Some(master) => master,
        None => {
            let key = RecoveryKey::parse(typed);
            key.and_then(|key| {
                envelopes
                    .iter()
                    .find(|e| e.kind == Kind::Recovery)
                    .and_then(|e| e.open(&Secret::Recovery(&key.show())).ok())
            })
            .ok_or_else(|| anyhow!("ce n'est ni le mot de passe ni la clé de secours."))?
        }
    };
    let store = super::open_store(&personal_root.join(profile), &master)?;

    // Written beside, renamed at the end: a failure leaves no folder that looks like an export.
    let partial = partial_name(dest);
    let outcome = write_all(&store, &partial);
    match outcome {
        Ok(done) => {
            std::fs::rename(&partial, dest)
                .with_context(|| format!("déplacement vers {}", dest.display()))?;
            Ok(done)
        }
        Err(e) => {
            let _ = std::fs::remove_dir_all(&partial);
            Err(e)
        }
    }
}

/// A folder only its owner can enter. `single` refuses one that exists; otherwise the missing
/// parents are made too, each private.
fn private_dir(path: &Path, single: bool) -> Result<()> {
    use std::os::unix::fs::DirBuilderExt;
    let mut builder = std::fs::DirBuilder::new();
    builder.mode(0o700).recursive(!single);
    builder
        .create(path)
        .with_context(|| format!("création de {}", path.display()))
}

fn partial_name(dest: &Path) -> PathBuf {
    let mut name = dest
        .file_name()
        .map(std::ffi::OsStr::to_os_string)
        .unwrap_or_default();
    name.push(".export-en-cours");
    dest.with_file_name(name)
}

fn write_all(store: &Store, folder: &Path) -> Result<Exported> {
    // `create_dir`, not `create_dir_all`: a staging folder that already exists — left by a
    // cut, or planted at this predictable name as a link — is refused, never written into.
    // Private (0700) from the first byte: this is a library its owner sealed so that others
    // could not read it.
    private_dir(folder, true)?;
    let mut done = Exported { files: 0, bytes: 0 };
    for (logical, item) in store.list() {
        // A name from the directory is a path under `folder` or it is nothing.
        let relative = Path::new(&logical);
        if relative.is_absolute()
            || relative
                .components()
                .any(|c| !matches!(c, std::path::Component::Normal(_)))
        {
            bail!("{logical} n'est pas un nom de fichier sûr : l'export est abandonné.");
        }
        let target = folder.join(relative);
        if let Some(parent) = target.parent() {
            if !parent.is_dir() {
                private_dir(parent, false)?;
            }
        }
        let mut opened = store
            .open_read(&logical)
            .with_context(|| format!("lecture de {logical}"))?;
        // `create_new` and no following of a final link; readable by the owner alone.
        let mut out = {
            use std::os::unix::fs::OpenOptionsExt;
            std::fs::OpenOptions::new()
                .write(true)
                .create_new(true)
                .mode(0o600)
                .custom_flags(libc::O_NOFOLLOW)
                .open(&target)?
        };
        let mut digest = Sha256::new();
        let mut buffer = vec![0u8; 64 * 1024];
        let mut size = 0u64;
        loop {
            let n = opened.read(&mut buffer)?;
            if n == 0 {
                break;
            }
            digest.update(&buffer[..n]);
            out.write_all(&buffer[..n])?;
            size += n as u64;
        }
        out.sync_all()?;
        let found: String = digest
            .finalize()
            .iter()
            .map(|b| format!("{b:02x}"))
            .collect();
        if found != item.digest || size != item.size {
            return Err(io::Error::other(format!(
                "{logical} ne correspond pas à son empreinte : l'export est abandonné."
            ))
            .into());
        }
        done.files += 1;
        done.bytes += size;
    }
    Ok(done)
}

/// The command line's side of [`adopt_personal`].
pub fn adopt(profile: &str, console: &mut Console) -> Result<ExitCode> {
    let settings = Settings::read()?;
    let config = Config::read(|name| settings.get(name));
    become_owner(&config.db)?;
    let db = Arc::new(Db::open(&config.db).context("ouverture de l'index")?);
    let now = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_millis() as i64)
        .unwrap_or(0);
    adopt_personal(&db, &config.personal, profile, now)?;
    writeln!(
        console.out,
        "La bibliothèque perso est rattachée. Son mot de passe, ou sa clé de secours, l'ouvre comme avant."
    )?;
    Ok(ExitCode::SUCCESS)
}
