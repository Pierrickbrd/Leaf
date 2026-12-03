//! `LEAFENC1`: one file sealed in blocks, each readable on its own.
//!
//! ```text
//! header, 32 bytes, in the clear
//!    0   8   "LEAFENC1"
//!    8   1   block size, log2 of bytes (16: 64 KiB)
//!    9   7   zero
//!   16  16   the file's salt, drawn at random
//! body, n ≥ 1 blocks
//!   each: ciphertext (at most one block of plaintext) ‖ Poly1305 tag, 16 bytes
//! ```
//!
//! **A key a file.** The key of a file is HKDF of the library's file key with the file's own
//! salt, so that no two files share one, and a nonce that is only a block number cannot be used
//! twice under the same key however large the file.
//!
//! **The last block signs itself as the last.** The nonce is the block number on eight bytes and
//! four more that are 0, or 1 for the last block: a file cut at a block boundary has a last block
//! that was sealed as an ordinary one, and does not open. Without that, the first half of a
//! volume was a perfectly valid, shorter, volume.
//!
//! **The header is authenticated** (as the associated data of every block), so that a block size
//! or a salt changed on the disk is not a different way to read the same file but no way at all.
//!
//! The reader is `Read + Seek`, which is what `zip` asks of a file, so that a CBZ is read through
//! it exactly as through a `File`. The writer is a plain `Write`; it cannot seek, and a zip is
//! written to memory or to a clear temporary file and sealed whole.

use std::io::{self, Read, Seek, SeekFrom, Write};

use chacha20poly1305::aead::{Aead, KeyInit, Payload};
use chacha20poly1305::{ChaCha20Poly1305, Key, Nonce};
use hkdf::Hkdf;
use sha2::Sha256;
use zeroize::Zeroizing;

pub const MAGIC: &[u8; 8] = b"LEAFENC1";
pub const HEADER_LEN: usize = 32;
/// 64 KiB: a page is a handful of blocks, and the overhead is sixteen bytes in 65 536.
pub const BLOCK_LOG2: u8 = 16;
pub const TAG_LEN: usize = 16;

const SALT_AT: usize = 16;

/// The key of one file: HKDF of the library's key for files, salted with the file's own.
fn file_key(files_key: &[u8; 32], salt: &[u8]) -> Zeroizing<[u8; 32]> {
    let mut key = Zeroizing::new([0u8; 32]);
    Hkdf::<Sha256>::new(Some(salt), files_key)
        .expand(b"file", key.as_mut())
        .expect("32 bytes is a valid output length");
    key
}

fn nonce(block: u64, last: bool) -> [u8; 12] {
    let mut nonce = [0u8; 12];
    nonce[..8].copy_from_slice(&block.to_be_bytes());
    nonce[8..].copy_from_slice(&u32::from(last).to_be_bytes());
    nonce
}

fn bad(why: &str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, why.to_string())
}

/// Whether the first bytes of a file are a sealed one's, for the caller that must tell the clear
/// library from the sealed without opening anything.
pub fn is_sealed(start: &[u8]) -> bool {
    start.starts_with(MAGIC)
}

/// What a sealed file of `plain` bytes weighs: the header, and a tag a block.
pub fn sealed_len(plain: u64) -> u64 {
    let block = 1u64 << BLOCK_LOG2;
    let blocks = plain.div_ceil(block).max(1);
    HEADER_LEN as u64 + plain + blocks * TAG_LEN as u64
}

/// A file being sealed, as it is written.
pub struct Sealer<W: Write> {
    inner: W,
    cipher: ChaCha20Poly1305,
    header: [u8; HEADER_LEN],
    /// The block being filled. It is sealed only when more arrives, or at `finish`, because
    /// whether it is the last is not known before.
    pending: Vec<u8>,
    next: u64,
}

impl<W: Write> Sealer<W> {
    pub fn new(mut inner: W, files_key: &[u8; 32]) -> io::Result<Self> {
        let mut header = [0u8; HEADER_LEN];
        header[..8].copy_from_slice(MAGIC);
        header[8] = BLOCK_LOG2;
        getrandom::fill(&mut header[SALT_AT..]).map_err(|e| io::Error::other(e.to_string()))?;
        inner.write_all(&header)?;
        let key = file_key(files_key, &header[SALT_AT..]);
        Ok(Sealer {
            inner,
            cipher: ChaCha20Poly1305::new(Key::from_slice(key.as_ref())),
            header,
            pending: Vec::with_capacity(1 << BLOCK_LOG2),
            next: 0,
        })
    }

    fn seal(&mut self, last: bool) -> io::Result<()> {
        let sealed = self
            .cipher
            .encrypt(
                Nonce::from_slice(&nonce(self.next, last)),
                Payload {
                    msg: &self.pending,
                    aad: &self.header,
                },
            )
            .map_err(|_| bad("a block could not be sealed"))?;
        self.inner.write_all(&sealed)?;
        self.pending.clear();
        self.next += 1;
        Ok(())
    }

    /// The last block, sealed as the last, and the writer given back. A file that was never
    /// written to is one empty block: there is always a last one to be signed.
    pub fn finish(mut self) -> io::Result<W> {
        self.seal(true)?;
        self.inner.flush()?;
        Ok(self.inner)
    }
}

impl<W: Write> Write for Sealer<W> {
    fn write(&mut self, mut bytes: &[u8]) -> io::Result<usize> {
        let block = 1usize << BLOCK_LOG2;
        let taken = bytes.len();
        while !bytes.is_empty() {
            if self.pending.len() == block {
                self.seal(false)?;
            }
            let room = block - self.pending.len();
            let now = room.min(bytes.len());
            self.pending.extend_from_slice(&bytes[..now]);
            bytes = &bytes[now..];
        }
        Ok(taken)
    }

    fn flush(&mut self) -> io::Result<()> {
        // Nothing to push out: the block in progress cannot be sealed before it is known to be
        // the last, and what has been sealed is already in `inner`.
        Ok(())
    }
}

/// A sealed file, opened for reading anywhere in it.
pub struct Opener<R: Read + Seek> {
    inner: R,
    cipher: ChaCha20Poly1305,
    header: [u8; HEADER_LEN],
    block: usize,
    blocks: u64,
    plain_len: u64,
    /// The block last opened, which is the one most often asked for again: a zip reads its
    /// directory and then a member next to it.
    cached: Option<(u64, Vec<u8>)>,
    at: u64,
}

impl<R: Read + Seek> Opener<R> {
    pub fn new(mut inner: R, files_key: &[u8; 32]) -> io::Result<Self> {
        let sealed_len = inner.seek(SeekFrom::End(0))?;
        inner.seek(SeekFrom::Start(0))?;
        let mut header = [0u8; HEADER_LEN];
        inner
            .read_exact(&mut header)
            .map_err(|_| bad("shorter than a sealed file's header"))?;
        if &header[..8] != MAGIC {
            return Err(bad("not a sealed file"));
        }
        let log2 = header[8];
        // 4 KiB to 16 MiB: anything else is a header that was not written by this code, and a
        // block size taken from it would be an allocation chosen by whoever wrote the file.
        if !(12..=24).contains(&log2) {
            return Err(bad("a block size this reader does not know"));
        }
        let block = 1usize << log2;
        let body = sealed_len
            .checked_sub(HEADER_LEN as u64)
            .filter(|body| *body >= TAG_LEN as u64)
            .ok_or_else(|| bad("a sealed file has at least one block"))?;
        let whole = (block + TAG_LEN) as u64;
        let blocks = body.div_ceil(whole);
        let last = body - (blocks - 1) * whole;
        if last < TAG_LEN as u64 {
            return Err(bad("a last block shorter than its tag"));
        }
        let plain_len = (blocks - 1) * block as u64 + (last - TAG_LEN as u64);
        let key = file_key(files_key, &header[SALT_AT..]);
        Ok(Opener {
            inner,
            cipher: ChaCha20Poly1305::new(Key::from_slice(key.as_ref())),
            header,
            block,
            blocks,
            plain_len,
            cached: None,
            at: 0,
        })
    }

    /// The length of what was sealed, not of the file.
    pub fn len(&self) -> u64 {
        self.plain_len
    }

    pub fn is_empty(&self) -> bool {
        self.plain_len == 0
    }

    fn load(&mut self, index: u64) -> io::Result<&[u8]> {
        if self.cached.as_ref().is_none_or(|(held, _)| *held != index) {
            let whole = (self.block + TAG_LEN) as u64;
            let last = index + 1 == self.blocks;
            self.inner
                .seek(SeekFrom::Start(HEADER_LEN as u64 + index * whole))?;
            let mut sealed = Vec::with_capacity(whole as usize);
            (&mut self.inner).take(whole).read_to_end(&mut sealed)?;
            let opened = self
                .cipher
                .decrypt(
                    Nonce::from_slice(&nonce(index, last)),
                    Payload {
                        msg: &sealed,
                        aad: &self.header,
                    },
                )
                .map_err(|_| bad("a block does not open: wrong key, or a file that was changed"))?;
            self.cached = Some((index, opened));
        }
        Ok(&self.cached.as_ref().expect("just loaded").1)
    }
}

impl<R: Read + Seek> Read for Opener<R> {
    fn read(&mut self, out: &mut [u8]) -> io::Result<usize> {
        if self.at >= self.plain_len || out.is_empty() {
            return Ok(0);
        }
        let block = self.block as u64;
        let index = self.at / block;
        let within = (self.at % block) as usize;
        let data = self.load(index)?;
        let now = out.len().min(data.len() - within);
        out[..now].copy_from_slice(&data[within..within + now]);
        self.at += now as u64;
        Ok(now)
    }
}

impl<R: Read + Seek> Seek for Opener<R> {
    fn seek(&mut self, to: SeekFrom) -> io::Result<u64> {
        let target = match to {
            SeekFrom::Start(n) => Some(n),
            SeekFrom::End(d) => self.plain_len.checked_add_signed(d),
            SeekFrom::Current(d) => self.at.checked_add_signed(d),
        };
        self.at = target.ok_or_else(|| bad("a seek before the start"))?;
        Ok(self.at)
    }
}
