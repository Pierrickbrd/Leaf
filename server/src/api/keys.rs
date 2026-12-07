//! The old way in: a secret string each device knows, compared against the ones in
//! `LEAF_KEYS`. Still honoured, with exactly the rights each key was written with, so that
//! nothing configured before linked devices stops working — but a new device is linked
//! (`store::devices`) and given a key of its own, which can be removed by name without
//! editing this file or restarting.
//!
//! The key is not compiled into the applications — it is pasted once, into settings.
//! Otherwise anyone unpacking the APK could read it, and changing it would mean rebuilding
//! everything.
//!
//! And keys do not carry the same rights: the desktop imports, the phone only reads. Lose
//! the phone and whoever finds it gets to look at comics, not to choose what is written to the
//! disk. One write follows a read all the same: the first download of a volume stamps its
//! identity into the file (`Records::stamp_entry`), so that it can find its way home. It is
//! the library's own write, always the same one, and not something the key decides.
//!
//! ```text
//! LEAF_KEYS="desktop:8f3a92c1…:read,import,delete  phone:2b71ef04…:read"
//!
//! Three rights and not two: `delete` erases from the disk and there is no trash, so a
//! key that was written before it existed says `read,import` and cannot do it. Closed
//! until somebody opens it, which is the only default worth having for that one.
//! ```

use std::collections::BTreeSet;

use anyhow::{bail, Result};
use sha2::{Digest, Sha256};

pub const HEADER: &str = "X-Leaf-Key";

/// What the client says it is — `desktop` or `phone` — beside its key. Only ever read for a
/// device that has not said yet.
pub const KIND_HEADER: &str = "X-Leaf-Kind";

/// Sixteen characters of random is already far past guessing; below that is a word.
pub const MINIMUM_SECRET: usize = 16;

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Permission {
    Read,
    Import,
    /// Erasing from the library, which is erasing from the disk — there is no trash in this
    /// model. Apart from `Import` and not folded into it: adding files and unmaking them are
    /// not the same power, and a key that fills a shelf has no business emptying it unless
    /// somebody said so. A key written before this right existed carries `read,import` and
    /// therefore cannot delete, which is the answer that fails closed.
    Delete,
}

impl Permission {
    pub fn name(self) -> &'static str {
        match self {
            Permission::Read => "read",
            Permission::Import => "import",
            Permission::Delete => "delete",
        }
    }
}

#[derive(Debug, Clone)]
pub struct Key {
    pub name: String,
    digest: [u8; 32],
    pub permissions: BTreeSet<Permission>,
}

#[derive(Debug, Clone, Default)]
pub struct Keys {
    keys: Vec<Key>,
}

impl Keys {
    /// True when nothing is configured. The library is then open only while it is also on
    /// the loopback with no device linked — the guard in `routes` decides, not this.
    pub fn open(&self) -> bool {
        self.keys.is_empty()
    }

    /// Reads the whole configuration, one key per line. Refuses only when it holds nothing
    /// usable — see `one_key` for what a single line is allowed to get away with.
    pub fn parse(configuration: Option<&str>) -> Result<Self> {
        let mut keys = Vec::new();
        let mut malformed = 0usize;
        for line in configuration
            .unwrap_or_default()
            .split([' ', '\t', '\n', '\r'])
            .map(str::trim)
            .filter(|l| !l.is_empty())
        {
            match one_key(line)? {
                Some(key) => keys.push(key),
                None => malformed += 1,
            }
        }

        // Configured and yet empty: every line was malformed. Refused rather than
        // warned about, because the two ways to have no keys are not the same thing —
        // "I did not set any" is a choice, "I set some and they were all typos" is a
        // server that silently accepts everyone when it was told not to.
        if malformed > 0 && keys.is_empty() {
            bail!(
                "LEAF_KEYS holds {malformed} entr{} and not one usable key. \
                 The form is name:secret:rights, separated by spaces.",
                if malformed == 1 { "y" } else { "ies" }
            );
        }

        let keys = Keys { keys };
        keys.announce();
        Ok(keys)
    }

    /// Says at startup what the server will accept, which is the one moment where saying so
    /// still helps.
    fn announce(&self) {
        if self.open() {
            tracing::warn!(
                "No LEAF_KEYS configured: open on the loopback until a device is linked, \
                 closed anywhere else."
            );
            return;
        }
        for key in &self.keys {
            let rights: Vec<&str> = key.permissions.iter().map(|p| p.name()).collect();
            tracing::info!(key = %key.name, rights = %rights.join(", "), "Key");
        }
    }

    /// Every configured key, by name and rights — the secret is only ever held as a digest,
    /// so there is nothing here that could print it. `device list` shows these.
    pub fn iter(&self) -> impl Iterator<Item = &Key> {
        self.keys.iter()
    }

    /// The key behind a secret, or nothing.
    ///
    /// Compares digests rather than strings: fixed length, so neither the time taken nor an
    /// early exit says anything about the secret — not even how long it is.
    pub fn recognise(&self, secret: Option<&str>) -> Option<&Key> {
        let secret = secret?;
        if secret.trim().is_empty() {
            return None;
        }
        let offered = digest(secret);
        self.keys
            .iter()
            .find(|k| careful_equals(&k.digest, &offered))
    }
}

fn digest(value: &str) -> [u8; 32] {
    let mut hasher = Sha256::new();
    hasher.update(value.as_bytes());
    hasher.finalize().into()
}

/// Constant time over the whole thing: no early exit to time.
fn careful_equals(a: &[u8; 32], b: &[u8; 32]) -> bool {
    let mut difference = 0u8;
    for i in 0..32 {
        difference |= a[i] ^ b[i];
    }
    difference == 0
}

/// The right a word of a key's rights names, in any case.
fn permission_named(word: &str) -> Option<Permission> {
    match word.to_ascii_lowercase().as_str() {
        "read" => Some(Permission::Read),
        "import" => Some(Permission::Import),
        "delete" => Some(Permission::Delete),
        _ => None,
    }
}

/// One `name:secret:rights` line. `None` when it is not one — which is warned about and
/// counted, not refused: a single typo in a configuration file should not stop a server
/// that has other, usable keys.
///
/// A short secret is refused outright, because it is not a key: it is a password someone
/// will guess. The throttle slows an attacker down; it does not make `phone:a:read` safe.
fn one_key(line: &str) -> Result<Option<Key>> {
    let parts: Vec<&str> = line.split(':').collect();
    if parts.len() < 2 {
        // Said without its text: a secret pasted without its `name:` is a malformed line, and
        // twelve characters of it in the journal are twelve characters of a key. Its length is
        // enough to recognise it in the file.
        tracing::warn!(length = line.chars().count(), "malformed key, ignored");
        return Ok(None);
    }
    // A secret may hold a colon. With three parts the line is the documented
    // `name:secret:rights`; with more, the last part is the rights when it is nothing but
    // rights and the secret runs up to it, and otherwise it is all secret. Cut at the second
    // colon whatever follows, `phone:a:b:c:read` was a key whose secret was `a` — refused
    // for being short, or worse, accepted as `a` — and a secret from a password manager is
    // full of them.
    let spelled_rights = |part: &str| {
        part.split(',')
            .all(|word| permission_named(word.trim()).is_some())
    };
    let (secret, rights) = match parts.as_slice() {
        [_, secret] => (secret.to_string(), ""),
        [_, secret, rights] => (secret.to_string(), *rights),
        [_, middle @ .., last] if spelled_rights(last) => (middle.join(":"), *last),
        [_, rest @ ..] => (rest.join(":"), ""),
        [] => unreachable!("a line split on a colon has one part at least"),
    };
    let (name, secret) = (parts[0], secret.as_str());
    // A key with no name cannot be told from another in `device list`, in a log line or in the
    // name of the one that made a code: `:secret…` is a line somebody forgot a word of.
    if name.trim().is_empty() {
        tracing::warn!(length = line.chars().count(), "a key with no name, ignored");
        return Ok(None);
    }
    if secret.chars().count() < MINIMUM_SECRET {
        bail!(
            "the key \"{name}\" has a secret of {} characters, {MINIMUM_SECRET} are needed",
            secret.chars().count()
        );
    }

    let mut permissions: BTreeSet<Permission> = rights
        .split(',')
        .filter_map(|p| permission_named(p.trim()))
        .collect();
    if permissions.is_empty() {
        permissions.insert(Permission::Read);
    }

    Ok(Some(Key {
        name: name.to_string(),
        digest: digest(secret),
        permissions,
    }))
}
