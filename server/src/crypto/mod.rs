//! What keeps a library unreadable from outside Leaf.
//!
//! Nothing here knows what a library is. `container` seals and opens one file, block by block,
//! so that a page of a volume is read without opening the volume; `keys` makes the keys that
//! seal it and the envelopes that keep those keys. The rest of the server meets them through
//! `Read + Seek` and `Write`, which is all it asked of a `File`.

use std::fmt::Write as _;

pub mod container;
pub mod keys;
pub mod keysfile;
pub mod objects;
pub mod vault;

/// Lowercase hexadecimal, two characters a byte: how a digest and an identifier are written in
/// this server. One function for what had been copied into sixteen places, none of them quite
/// like the next.
pub fn hex(bytes: &[u8]) -> String {
    bytes
        .iter()
        .fold(String::with_capacity(bytes.len() * 2), |mut out, b| {
            let _ = write!(out, "{b:02x}");
            out
        })
}

/// `count` random bytes from the operating system, written as [`hex`].
pub fn random_hex(count: usize) -> std::io::Result<String> {
    let mut bytes = vec![0u8; count];
    getrandom::fill(&mut bytes).map_err(|e| std::io::Error::other(e.to_string()))?;
    Ok(hex(&bytes))
}
