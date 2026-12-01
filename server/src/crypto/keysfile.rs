//! `keys.leaf`: the envelopes of a personal library, kept in its own folder.
//!
//! The index lives in the server's database, and a database is not what a person copies when
//! they move or back up one library. Without its envelopes a copy of the sealed objects opens
//! with nothing: the password and the recovery key have nothing to unwrap. So the envelopes
//! that a password or a recovery key opens are written next to the objects, and a folder
//! copied on its own can be put back with them.
//!
//! Nothing here opens anything: an envelope is already sealed, and holds the master key only
//! as its own ciphertext. Device envelopes are not written — a personal library does not follow
//! devices, and a key of this server is no use on another.

use std::io::Write;
use std::path::Path;

use anyhow::{anyhow, Context, Result};
use base64::engine::general_purpose::URL_SAFE_NO_PAD as B64;
use base64::Engine;
use serde::{Deserialize, Serialize};

use super::keys::{Envelope, Kind};

pub const NAME: &str = "keys.leaf";
const VERSION: u32 = 1;

#[derive(Serialize, Deserialize)]
struct File {
    version: u32,
    envelopes: Vec<Row>,
}

#[derive(Serialize, Deserialize)]
struct Row {
    kind: String,
    salt: String,
    params: String,
    nonce: String,
    wrapped: String,
}

/// Writes the password and recovery envelopes of `library` into `folder`, whole or not at all:
/// a file cut short by a power failure would be worse than the previous one.
pub fn write(folder: &Path, envelopes: &[Envelope]) -> Result<()> {
    let file = File {
        version: VERSION,
        envelopes: envelopes
            .iter()
            .filter(|e| e.kind != Kind::Device)
            .map(|e| Row {
                kind: e.kind.text().to_string(),
                salt: B64.encode(&e.salt),
                params: e.params.clone(),
                nonce: B64.encode(e.nonce),
                wrapped: B64.encode(&e.wrapped),
            })
            .collect(),
    };
    private_folder(folder)?;
    let temporary = folder.join(format!("{NAME}.{}.tmp", std::process::id()));
    let put = || -> Result<()> {
        use std::os::unix::fs::OpenOptionsExt;
        // The password envelope is what an offline guess works on: readable by this account
        // only, whatever umask the service runs under.
        let mut out = std::fs::OpenOptions::new()
            .write(true)
            .create(true)
            .truncate(true)
            .mode(0o600)
            .open(&temporary)?;
        out.write_all(&serde_json::to_vec_pretty(&file)?)?;
        out.sync_all()?;
        std::fs::rename(&temporary, folder.join(NAME))?;
        Ok(())
    };
    // A half-written copy of the envelopes is as good a way in as the file itself: it goes
    // whenever the write does not reach the rename.
    if let Err(error) = put() {
        let _ = std::fs::remove_file(&temporary);
        return Err(error);
    }
    if let Ok(dir) = std::fs::File::open(folder) {
        let _ = dir.sync_all();
    }
    Ok(())
}

/// The envelopes `folder` holds for `library`. `None` when there is no such file.
pub fn read(folder: &Path, library: &str) -> Result<Option<Vec<Envelope>>> {
    let bytes = match std::fs::read(folder.join(NAME)) {
        Ok(bytes) => bytes,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(e) => return Err(e.into()),
    };
    let file: File = serde_json::from_slice(&bytes).with_context(|| format!("reading {NAME}"))?;
    if file.version != VERSION {
        return Err(anyhow!("{NAME} is of a version this server does not know"));
    }
    let mut out = Vec::new();
    for row in file.envelopes {
        let kind = Kind::parse(&row.kind)
            .filter(|k| *k != Kind::Device)
            .ok_or_else(|| anyhow!("{NAME} holds an envelope of an unknown kind"))?;
        let nonce: [u8; 12] = B64
            .decode(&row.nonce)?
            .try_into()
            .map_err(|_| anyhow!("{NAME} holds a nonce of the wrong length"))?;
        out.push(Envelope {
            library: library.to_string(),
            kind,
            holder: String::new(),
            salt: B64.decode(&row.salt)?,
            params: row.params,
            nonce,
            wrapped: B64.decode(&row.wrapped)?,
        });
    }
    Ok(Some(out))
}

/// A folder made for this library's keys, and the folders above it that are not there yet:
/// private to this account. A shared umask (the service runs under 0002) would otherwise let
/// a group read what the envelopes are next to.
pub(crate) fn private_folder(folder: &Path) -> std::io::Result<()> {
    use std::os::unix::fs::DirBuilderExt;
    std::fs::DirBuilder::new()
        .recursive(true)
        .mode(0o700)
        .create(folder)
}
