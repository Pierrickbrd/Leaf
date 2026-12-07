//! The keys of a library, and the envelopes that keep them.
//!
//! A library has one **master key**, drawn at random, which seals nothing itself: the keys of the
//! files, of the names and of the index are derived from it, each by its own HKDF label, so that
//! one of them leaking is not the others leaking. The master key is never written down. What is
//! written is an **envelope**: the master key sealed by something that is not itself — a device's
//! key, a password, a recovery key. Any one envelope opens the library; none contains the key in
//! the clear.
//!
//! This is why a password changes, a device is linked or revoked, and a recovery key is drawn
//! anew without a single file being rewritten: only an envelope changes.
//!
//! Every envelope is sealed with its own library, kind and holder as associated data, so one
//! taken from the table and put under another library, or another device's name, does not open.

use anyhow::{anyhow, bail, Result};
use argon2::{Algorithm, Argon2, Params, Version};
use base64::engine::general_purpose::URL_SAFE_NO_PAD;
use base64::Engine;
use chacha20poly1305::aead::{Aead, KeyInit, Payload};
use chacha20poly1305::{ChaCha20Poly1305, Key, Nonce};
use hkdf::Hkdf;
use sha2::Sha256;
use zeroize::Zeroizing;

/// 64 MiB, three passes, one lane: the cost a password guess has to pay, written with every
/// password envelope so that it can be raised later without reading an old one wrongly.
pub const DEFAULT_ARGON: Argon = Argon {
    m: 64 * 1024,
    t: 3,
    p: 1,
};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Argon {
    /// Memory, in KiB.
    pub m: u32,
    pub t: u32,
    pub p: u32,
}

/// What a stored Argon2 cost may ask for: 1 GiB, ten passes, eight lanes. The default is
/// 64 MiB, three passes, one lane.
const MAX_MEMORY_KIB: u32 = 1 << 20;
const MAX_PASSES: u32 = 10;
const MAX_LANES: u32 = 8;

impl Argon {
    pub fn text(&self) -> String {
        format!("m={},t={},p={}", self.m, self.t, self.p)
    }

    pub fn parse(text: &str) -> Option<Argon> {
        let mut found = [None; 3];
        for part in text.split(',') {
            let (name, value) = part.split_once('=')?;
            let slot = match name {
                "m" => 0,
                "t" => 1,
                "p" => 2,
                _ => return None,
            };
            found[slot] = Some(value.parse().ok()?);
        }
        let (m, t, p) = (found[0]?, found[1]?, found[2]?);
        // The cost is read from a column or from `keys.leaf`, a file that can be put back from
        // anywhere: a figure past what a server could pay is a file made to exhaust it, and is
        // refused here as a text that is not an envelope's.
        if m > MAX_MEMORY_KIB || t > MAX_PASSES || p > MAX_LANES {
            return None;
        }
        Some(Argon { m, t, p })
    }
}

/// The key of one library.
pub struct MasterKey(Zeroizing<[u8; 32]>);

impl MasterKey {
    pub fn generate() -> Result<Self> {
        let mut bytes = Zeroizing::new([0u8; 32]);
        getrandom::fill(bytes.as_mut()).map_err(|e| anyhow!("no randomness: {e}"))?;
        Ok(MasterKey(bytes))
    }

    pub fn from_bytes(bytes: [u8; 32]) -> Self {
        MasterKey(Zeroizing::new(bytes))
    }

    pub fn as_bytes(&self) -> &[u8; 32] {
        &self.0
    }

    fn derive(&self, label: &str) -> Zeroizing<[u8; 32]> {
        let mut out = Zeroizing::new([0u8; 32]);
        Hkdf::<Sha256>::new(None, self.0.as_ref())
            .expand(label.as_bytes(), out.as_mut())
            .expect("32 bytes is a valid output length");
        out
    }

    /// The root of every file's own key (`container`).
    pub fn files(&self) -> Zeroizing<[u8; 32]> {
        self.derive("leaf/v1/files")
    }

    /// For the opaque names of objects.
    pub fn names(&self) -> Zeroizing<[u8; 32]> {
        self.derive("leaf/v1/names")
    }

    /// For the index and the reading progress.
    pub fn index(&self) -> Zeroizing<[u8; 32]> {
        self.derive("leaf/v1/index")
    }
}

/// What a library's key is kept by.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Device,
    Password,
    Recovery,
}

impl Kind {
    pub fn text(self) -> &'static str {
        match self {
            Kind::Device => "device",
            Kind::Password => "password",
            Kind::Recovery => "recovery",
        }
    }

    pub fn parse(text: &str) -> Option<Kind> {
        match text {
            "device" => Some(Kind::Device),
            "password" => Some(Kind::Password),
            "recovery" => Some(Kind::Recovery),
            _ => None,
        }
    }
}

/// The secret that opens an envelope, as it is held by whoever has it.
pub enum Secret<'a> {
    /// A device's key as the client sends it: base64url, 32 bytes.
    Device(&'a str),
    Password(&'a str),
    /// As it was shown, or typed back: dashes, spaces and case do not matter.
    Recovery(&'a str),
}

/// One way into a library, as it is stored.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Envelope {
    pub library: String,
    pub kind: Kind,
    /// The device's id; empty for a password and a recovery key.
    pub holder: String,
    pub salt: Vec<u8>,
    /// `m=…,t=…,p=…` for a password, empty otherwise.
    pub params: String,
    pub nonce: [u8; 12],
    pub wrapped: Vec<u8>,
}

/// The key did not open it. Never says which part was wrong.
#[derive(Debug, PartialEq, Eq)]
pub struct NotOpened;

impl std::fmt::Display for NotOpened {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str("that does not open the library")
    }
}

impl std::error::Error for NotOpened {}

fn aad(library: &str, kind: Kind, holder: &str) -> Vec<u8> {
    format!("leaf/v1/envelope|{library}|{}|{holder}", kind.text()).into_bytes()
}

fn hkdf_key(secret: &[u8], label: &str) -> Zeroizing<[u8; 32]> {
    let mut out = Zeroizing::new([0u8; 32]);
    Hkdf::<Sha256>::new(None, secret)
        .expand(label.as_bytes(), out.as_mut())
        .expect("32 bytes is a valid output length");
    out
}

fn argon_key(password: &str, salt: &[u8], cost: Argon) -> Result<Zeroizing<[u8; 32]>> {
    let params = Params::new(cost.m, cost.t, cost.p, Some(32))
        .map_err(|e| anyhow!("the password's cost is not valid: {e}"))?;
    let mut out = Zeroizing::new([0u8; 32]);
    Argon2::new(Algorithm::Argon2id, Version::V0x13, params)
        .hash_password_into(password.as_bytes(), salt, out.as_mut())
        .map_err(|e| anyhow!("the password could not be stretched: {e}"))?;
    Ok(out)
}

/// The key an envelope is sealed with, from what opens it. `salt` and `cost` matter only to a
/// password.
fn envelope_key(
    secret: &Secret,
    salt: &[u8],
    cost: Option<Argon>,
) -> Result<Option<Zeroizing<[u8; 32]>>> {
    Ok(match secret {
        Secret::Device(key) => {
            let bytes = URL_SAFE_NO_PAD
                .decode(key.trim())
                .ok()
                .filter(|b| b.len() >= 16);
            bytes.map(|b| hkdf_key(&b, "leaf/v1/kek/device"))
        }
        Secret::Password(password) => match cost {
            Some(cost) => Some(argon_key(password, salt, cost)?),
            None => None,
        },
        Secret::Recovery(typed) => {
            RecoveryKey::parse(typed).map(|k| hkdf_key(k.0.as_ref(), "leaf/v1/kek/recovery"))
        }
    })
}

impl Envelope {
    /// The master key, sealed by `secret`. For a password, `cost` is the Argon2id cost, which is
    /// written with the envelope.
    pub fn seal(
        library: &str,
        kind: Kind,
        holder: &str,
        master: &MasterKey,
        secret: &Secret,
        cost: Argon,
    ) -> Result<Envelope> {
        let mut salt = Vec::new();
        let mut params = String::new();
        if kind == Kind::Password {
            salt = vec![0u8; 16];
            getrandom::fill(&mut salt).map_err(|e| anyhow!("no randomness: {e}"))?;
            params = cost.text();
        }
        let key = envelope_key(secret, &salt, (kind == Kind::Password).then_some(cost))?
            .ok_or_else(|| anyhow!("that secret cannot seal a {} envelope", kind.text()))?;
        let mut nonce = [0u8; 12];
        getrandom::fill(&mut nonce).map_err(|e| anyhow!("no randomness: {e}"))?;
        let wrapped = ChaCha20Poly1305::new(Key::from_slice(key.as_ref()))
            .encrypt(
                Nonce::from_slice(&nonce),
                Payload {
                    msg: master.as_bytes(),
                    aad: &aad(library, kind, holder),
                },
            )
            .map_err(|_| anyhow!("the key could not be sealed"))?;
        Ok(Envelope {
            library: library.to_string(),
            kind,
            holder: holder.to_string(),
            salt,
            params,
            nonce,
            wrapped,
        })
    }

    /// The master key, if `secret` is what sealed this.
    pub fn open(&self, secret: &Secret) -> Result<MasterKey, NotOpened> {
        let cost = (self.kind == Kind::Password)
            .then(|| Argon::parse(&self.params))
            .flatten();
        let key = envelope_key(secret, &self.salt, cost)
            .ok()
            .flatten()
            .ok_or(NotOpened)?;
        let opened = ChaCha20Poly1305::new(Key::from_slice(key.as_ref()))
            .decrypt(
                Nonce::from_slice(&self.nonce),
                Payload {
                    msg: &self.wrapped,
                    aad: &aad(&self.library, self.kind, &self.holder),
                },
            )
            .map_err(|_| NotOpened)?;
        let bytes: [u8; 32] = opened.try_into().map_err(|_| NotOpened)?;
        Ok(MasterKey::from_bytes(bytes))
    }
}

/// Thirty-two symbols, without the ones that read as one another on a sheet of paper: no 0 against
/// O, no 1 against I and L, and no U (Crockford's alphabet).
const SYMBOLS: &[u8; 32] = b"0123456789ABCDEFGHJKMNPQRSTVWXYZ";

/// The key that opens a library when its password is lost: 32 random bytes, shown once, as
/// thirteen groups of four symbols.
pub struct RecoveryKey(Zeroizing<[u8; 32]>);

impl RecoveryKey {
    pub fn generate() -> Result<Self> {
        let mut bytes = Zeroizing::new([0u8; 32]);
        getrandom::fill(bytes.as_mut()).map_err(|e| anyhow!("no randomness: {e}"))?;
        Ok(RecoveryKey(bytes))
    }

    /// `XXXX-XXXX-…`, 52 symbols: 260 bits, the last four of which are zero.
    pub fn show(&self) -> String {
        let mut symbols = String::with_capacity(52);
        let mut buffer = 0u32;
        let mut bits = 0;
        for byte in self.0.iter() {
            buffer = (buffer << 8) | u32::from(*byte);
            bits += 8;
            while bits >= 5 {
                bits -= 5;
                symbols.push(SYMBOLS[((buffer >> bits) & 31) as usize] as char);
            }
        }
        if bits > 0 {
            symbols.push(SYMBOLS[((buffer << (5 - bits)) & 31) as usize] as char);
        }
        symbols
            .as_bytes()
            .chunks(4)
            .map(|group| std::str::from_utf8(group).expect("ascii"))
            .collect::<Vec<_>>()
            .join("-")
    }

    /// A key typed back: any case, any dashes or spaces, and O, I and L read as the 0, 1 and 1
    /// they were mistaken for. None if it is not a key.
    pub fn parse(typed: &str) -> Option<RecoveryKey> {
        let mut bytes = Zeroizing::new([0u8; 32]);
        let (mut buffer, mut bits, mut at) = (0u32, 0, 0);
        let mut count = 0;
        for c in typed.chars().filter(|c| *c != '-' && !c.is_whitespace()) {
            let c = match c.to_ascii_uppercase() {
                'O' => '0',
                'I' | 'L' => '1',
                other => other,
            };
            let value = SYMBOLS.iter().position(|s| *s as char == c)? as u32;
            count += 1;
            buffer = ((buffer << 5) | value) & 0xFFFF;
            bits += 5;
            if bits >= 8 {
                bits -= 8;
                if at == 32 {
                    return None;
                }
                bytes[at] = ((buffer >> bits) & 0xFF) as u8;
                at += 1;
            }
        }
        // 52 symbols, 32 bytes, and four bits left over that were written as zeros.
        if count != 52 || at != 32 || (buffer & ((1 << bits) - 1)) != 0 {
            return None;
        }
        Some(RecoveryKey(bytes))
    }
}

/// A password is held to a minimum, here and not at each caller: eight characters.
pub fn check_password(password: &str) -> Result<()> {
    if password.chars().count() < 8 {
        bail!("a password has at least eight characters");
    }
    Ok(())
}
