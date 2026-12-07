//! Getting one entry out of an archive.
//!
//! Listing and ordering the pages belongs to the scanner; this is what serving a page
//! needs, and nothing else.

use crate::store::vfs::{self, ReadSeek};
use std::io::Read;
use std::path::Path;
use std::sync::atomic::{AtomicU64, Ordering};

use anyhow::{Context, Result};

/// How many entry streams have been opened since the process started.
///
/// The same idea as counting statements in the database: opening an entry is a seek, and a
/// seek is what a scan of a large library is actually made of. Reading each page twice
/// returned exactly the same result as reading it once — it simply took 662 seconds instead
/// of 291, and no test could see the difference between them.
static OPENED: AtomicU64 = AtomicU64::new(0);

pub fn streams_opened() -> u64 {
    OPENED.load(Ordering::Relaxed)
}

/// How much of an entry is read to recognise it and measure it.
///
/// Sixteen bytes named the format, and the dimensions were then read from a second stream —
/// two seeks per page, 115 000 of them over a library of 57 686 pages, on a disk that gives
/// 38 MB/s and charges for every one. Measured over 2 769 real pages, 92 % have their
/// dimensions within the first kilobyte; the rest are JPEGs carrying an EXIF thumbnail, the
/// worst settled by 27 KB. Four kilobytes therefore answers nearly always in a single read,
/// and the few that need more are read again rather than guessed at.
const HEAD: usize = 4096;

/// Sidecars are few and small, so keeping them in memory is fine. Anything larger is not a
/// sidecar.
const MAX_SIDECAR: u64 = 4 * 1024 * 1024;

/// What all the sidecars of one archive may put in memory together. Each is bounded by
/// [`MAX_SIDECAR`], but a deflated member costs a thousandth of what it fills: a hundred of
/// them of a few hundred kilobytes were a file of twenty-five megabytes and twenty-five
/// gigabytes of memory during a scan, which the system ended — and the next scan began again
/// with the same file. Real sidecars (ComicInfo, entry.json) are a few kilobytes.
const MAX_SIDECARS: u64 = 16 * 1024 * 1024;

/// A ceiling on what one entry may put in memory.
///
/// A zip says how big each entry is *before* it is read, and that figure is written by
/// whoever made the file. `Vec::with_capacity(entry.size())` on an archive claiming a
/// hundred gigabytes asks the allocator for a hundred gigabytes, and Rust aborts the process
/// when that fails — no error, no log, the server simply gone.
///
/// A CBZ is not a trusted format and never was: these files are downloaded. Generous enough
/// that no real page comes near it — a 600 dpi A4 double-page spread is around forty
/// megabytes — and small enough that a bomb hits it instead of the machine.
const MAX_PAGE: u64 = 256 * 1024 * 1024;

/// What is inside an archive.
#[derive(Debug, Default)]
pub struct Content {
    pub pages: Vec<ArchivePage>,
    /// Whatever is not an image: ComicInfo.xml today, entry.json tomorrow.
    pub sidecars: Vec<(String, Vec<u8>)>,
    /// Two images sharing a name across folders: the global order is no longer defined.
    pub duplicate_names: Vec<String>,
}

impl Content {
    /// A sidecar by its bare name, whatever folder it was filed under.
    pub fn sidecar(&self, name: &str) -> Option<&[u8]> {
        self.sidecars
            .iter()
            .find(|(key, _)| {
                key.rsplit('/')
                    .next()
                    .is_some_and(|n| n.eq_ignore_ascii_case(name))
            })
            .map(|(_, bytes)| bytes.as_slice())
    }
}

#[derive(Debug, Clone)]
pub struct ArchivePage {
    /// Full path inside the archive, folders included.
    pub name: String,
    pub media_type: String,
    pub size: Option<u64>,
    pub dimension: Option<(u32, u32)>,
}

impl ArchivePage {
    /// The bare name, without its folder: that is what carries the order.
    pub fn short_name(&self) -> &str {
        self.name.rsplit('/').next().unwrap_or(&self.name)
    }
}

/// Everything inside an archive: the pages in reading order, and the sidecars.
///
/// Reading order follows the image **name**, not the folder tree. Pages may be filed into
/// chapter folders: those folders divide, they do not order. A 097.jpg under "Chapter 12"
/// reads before a 098.jpg under "Chapter 13", and the question of how to sort folders never
/// arises.
pub fn read(path: &Path, measure_dimensions: bool) -> Result<Content> {
    let file = vfs::open(path).with_context(|| format!("opening {}", path.display()))?;
    let mut archive =
        zip::ZipArchive::new(file).with_context(|| format!("reading {}", path.display()))?;

    let mut pages: Vec<ArchivePage> = Vec::new();
    let mut sidecars: Vec<(String, Vec<u8>)> = Vec::new();
    // Member index, name, and the slot of its page when it is one (`None`: a possible sidecar).
    // The slot is kept so that going back to a page is not a search through every page, which
    // made a volume of a few thousand pages cost a quadratic number of comparisons.
    let mut reread: Vec<(usize, String, Option<usize>)> = Vec::new();
    // Bytes of sidecars kept so far, against [`MAX_SIDECARS`].
    let mut kept: u64 = 0;

    for i in 0..archive.len() {
        let Some((name, size, head)) = head_of(&mut archive, i)? else {
            continue;
        };
        match classify(&name, size, &head, measure_dimensions) {
            Member::Ignored => {}
            Member::Later => reread.push((i, name, None)),
            Member::Sidecar(bytes) => {
                if kept + bytes.len() as u64 <= MAX_SIDECARS {
                    kept += bytes.len() as u64;
                    sidecars.push((name, bytes));
                }
            }
            Member::Page { page, again } => {
                if again {
                    reread.push((i, name, Some(pages.len())));
                }
                pages.push(page);
            }
        }
    }

    // The few that the head did not settle, read in full — up to the ceiling.
    for (index, name, slot) in reread {
        match slot {
            Some(slot) => {
                let bytes = whole(&mut archive, index, MAX_PAGE)?;
                pages[slot].dimension = crate::archive::images::dimension(&bytes);
            }
            None => {
                // The size a member declares is written by whoever made the file: what is
                // read is bounded, not what was announced, and a member that turns out
                // bigger than a sidecar is not one.
                let room = MAX_SIDECAR.min(MAX_SIDECARS - kept);
                let bytes = whole(&mut archive, index, room + 1)?;
                if bytes.len() as u64 <= room {
                    kept += bytes.len() as u64;
                    sidecars.push((name, bytes));
                }
            }
        }
    }

    pages.sort_by(page_order);

    Ok(Content {
        duplicate_names: duplicated(&pages),
        pages,
        sidecars,
    })
}

/// What one member of the archive turned out to be, from its first bytes alone.
enum Member {
    /// A page. `again` when the head did not hold its dimensions and the rest of it might.
    Page { page: ArchivePage, again: bool },
    /// A sidecar, whole, because it was smaller than the head that was read.
    Sidecar(Vec<u8>),
    /// Worth a second seek: a sidecar too big to have arrived with the head, or a page the
    /// head could not measure.
    Later,
    /// Neither, and not worth another seek — a stray video in a CBZ is not metadata.
    Ignored,
}

fn classify(name: &str, size: u64, head: &[u8], measure_dimensions: bool) -> Member {
    let Some(kind) = crate::archive::images::media_type(head) else {
        if size > MAX_SIDECAR {
            return Member::Ignored;
        }
        return if size <= head.len() as u64 {
            Member::Sidecar(head[..size as usize].to_vec())
        } else {
            Member::Later
        };
    };
    // From the bytes already in hand, and back to the archive only when they turned out
    // not to be enough.
    let dimension = measure_dimensions
        .then(|| crate::archive::images::dimension(head))
        .flatten();
    Member::Page {
        again: measure_dimensions && dimension.is_none() && size > head.len() as u64,
        page: ArchivePage {
            name: name.to_string(),
            media_type: kind.to_string(),
            size: Some(size),
            dimension,
        },
    }
}

/// By page name, folders ignored — see the note on `read`. The full name breaks the tie, so
/// that two pages of the same short name still land in a fixed order.
fn page_order(a: &ArchivePage, b: &ArchivePage) -> std::cmp::Ordering {
    crate::archive::natural_order::compare(a.short_name(), b.short_name())
        .then_with(|| crate::archive::natural_order::compare(&a.name, &b.name))
}

/// One member read whole, up to `ceiling` bytes.
fn whole(
    archive: &mut zip::ZipArchive<Box<dyn ReadSeek>>,
    index: usize,
    ceiling: u64,
) -> Result<Vec<u8>> {
    let entry = archive.by_index(index)?;
    OPENED.fetch_add(1, Ordering::Relaxed);
    let mut bytes = Vec::new();
    entry.take(ceiling).read_to_end(&mut bytes)?;
    Ok(bytes)
}

/// The name, the declared size, and the first bytes of one member — enough to say what it
/// is without reading it whole. `None` for a directory entry, which holds nothing.
fn head_of(
    archive: &mut zip::ZipArchive<Box<dyn ReadSeek>>,
    i: usize,
) -> Result<Option<(String, u64, Vec<u8>)>> {
    // A member the zip reader cannot open (an encrypted one, a method it does not know) is a
    // member left out, not an archive refused — but only those two answers: one password-protected `Thumbs.db` among two
    // hundred pages used to make the whole volume unreadable.
    let mut entry = match archive.by_index(i) {
        Ok(entry) => entry,
        // Left out: a member this reader does not support. Anything else (a header cut short, a
        // damaged directory, an I/O failure) is a bad archive, and saying so beats listing it
        // with a page missing.
        Err(
            zip::result::ZipError::UnsupportedArchive(_) | zip::result::ZipError::InvalidPassword,
        ) => return Ok(None),
        Err(e) => return Err(e.into()),
    };
    if entry.is_dir() {
        return Ok(None);
    }
    OPENED.fetch_add(1, Ordering::Relaxed);
    // `take` + `read_to_end` fills the head the way the loop did (a stream may give fewer bytes
    // than asked), without zeroing 4 KiB first for a member that is a handful of bytes.
    let mut head = Vec::with_capacity(HEAD);
    (&mut entry).take(HEAD as u64).read_to_end(&mut head)?;
    Ok(Some((entry.name().to_string(), entry.size(), head)))
}

/// The short names carried by more than one page — the same 001.jpg under two chapter
/// folders. Sorted, so that a scan report reads the same way twice.
fn duplicated(pages: &[ArchivePage]) -> Vec<String> {
    let mut counts: std::collections::HashMap<&str, usize> = std::collections::HashMap::new();
    for page in pages {
        *counts.entry(page.short_name()).or_default() += 1;
    }
    let mut names: Vec<String> = counts
        .into_iter()
        .filter(|(_, n)| *n > 1)
        .map(|(name, _)| name.to_string())
        .collect();
    names.sort();
    names
}

/// A page of an archive and the SHA-256 of its decompressed bytes, lowercase hex.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PageDigest {
    /// Full path inside the archive, folders included.
    pub name: String,
    pub checksum: String,
}

/// The digest of every page of the archive, in the order the archive lists them.
///
/// Of the **content**, never of the stored bytes and never keyed by the name: an import that
/// rewrites an archive copies its entries raw and may rename them (`splice_into` numbers every
/// page afresh), so the one thing that tells a page from another afterwards is what it
/// decompresses to. A page is what [`read`] calls one — recognised by its leading bytes —
/// so the two can never disagree about how many there are. Streamed in blocks: a page is
/// never held whole.
pub fn page_digests(path: &Path) -> Result<Vec<PageDigest>> {
    digests_within(path, MAX_PAGE)
}

/// [`page_digests`] with the most one member may decompress to. A zip declares its sizes
/// itself and a stream that expands a few kilobytes into gigabytes would otherwise be hashed
/// to the end: every other read of a member here stops at [`MAX_PAGE`], and the one that
/// hashes it all must not be the way round that ceiling. Past it the archive is refused,
/// like one that cannot be read.
fn digests_within(path: &Path, ceiling: u64) -> Result<Vec<PageDigest>> {
    use sha2::{Digest, Sha256};

    let file = vfs::open(path).with_context(|| format!("opening {}", path.display()))?;
    let mut archive =
        zip::ZipArchive::new(file).with_context(|| format!("reading {}", path.display()))?;
    let mut digests = Vec::new();
    let mut block = vec![0u8; 1 << 16];
    for i in 0..archive.len() {
        let mut entry = archive.by_index(i)?;
        if entry.is_dir() {
            continue;
        }
        OPENED.fetch_add(1, Ordering::Relaxed);
        let name = entry.name().to_string();
        let mut hasher = Sha256::new();
        // Filled, not read once: a stream may give fewer bytes than asked, and the
        // signature of a format is up to twelve.
        let mut filled = 0;
        while filled < HEAD {
            match entry
                .read(&mut block[filled..HEAD])
                .with_context(|| format!("reading {name} in {}", path.display()))?
            {
                0 => break,
                n => filled += n,
            }
        }
        let recognised = crate::archive::images::media_type(&block[..filled]).is_some();
        hasher.update(&block[..filled]);
        let mut total = filled as u64;
        loop {
            let read = entry
                .read(&mut block)
                .with_context(|| format!("reading {name} in {}", path.display()))?;
            if read == 0 {
                break;
            }
            total += read as u64;
            if total > ceiling {
                if !recognised {
                    // Not a page, so never hashed: a 300 MiB stray video in a volume is no
                    // reason to refuse the pages around it.
                    break;
                }
                anyhow::bail!(
                    "{name} in {} decompresses past the {ceiling} bytes allowed for one page",
                    path.display()
                );
            }
            hasher.update(&block[..read]);
        }
        if recognised {
            let checksum = crate::crypto::hex(&hasher.finalize());
            digests.push(PageDigest { name, checksum });
        }
    }
    Ok(digests)
}

/// One entry, by its full name inside the archive. `None` when it is not there.
pub fn extract(path: &Path, entry_name: &str) -> Result<Option<Vec<u8>>> {
    let file = vfs::open(path).with_context(|| format!("opening {}", path.display()))?;
    let mut archive =
        zip::ZipArchive::new(file).with_context(|| format!("reading {}", path.display()))?;

    OPENED.fetch_add(1, Ordering::Relaxed);
    let entry = match archive.by_name(entry_name) {
        Ok(entry) => entry,
        Err(zip::result::ZipError::FileNotFound) => return Ok(None),
        Err(e) => return Err(e).with_context(|| format!("{entry_name} in {}", path.display())),
    };

    // The declared size guides the allocation, it does not decide it: a header claiming
    // more than the ceiling gets the ceiling, and the read stops there too.
    let declared = entry.size();
    let mut bytes = Vec::with_capacity(declared.min(MAX_PAGE) as usize);
    entry
        .take(MAX_PAGE + 1)
        .read_to_end(&mut bytes)
        .with_context(|| format!("reading {entry_name}"))?;
    // One byte past the ceiling is the proof that the stream goes on: a header that declares
    // little and a stream that keeps going used to come back cut at the ceiling, as a page.
    if bytes.len() as u64 > MAX_PAGE {
        anyhow::bail!(
            "{entry_name} in {} runs past the {MAX_PAGE} bytes allowed for one page",
            path.display()
        );
    }
    Ok(Some(bytes))
}

#[cfg(test)]
mod tests {
    use std::io::Write;

    use super::*;

    /// The ceiling is cut down here and not the 256 MiB of the real one: a member of zeros
    /// weighs a few kilobytes deflated and three mebibytes once read, which is all a
    /// decompression bomb is.
    #[test]
    fn a_member_that_decompresses_past_the_ceiling_is_refused_not_read_to_its_end() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("bomb.cbz");
        let mut zip = zip::ZipWriter::new(std::fs::File::create(&path).unwrap());
        zip.start_file::<_, ()>(
            "001.jpg",
            zip::write::SimpleFileOptions::default()
                .compression_method(zip::CompressionMethod::Deflated),
        )
        .unwrap();
        let mut bomb = vec![0u8; 3 << 20];
        bomb[..3].copy_from_slice(&[0xFF, 0xD8, 0xFF]);
        zip.write_all(&bomb).unwrap();
        zip.finish().unwrap();

        let refused = digests_within(&path, 1 << 20).unwrap_err();
        assert!(
            refused.to_string().contains("allowed for one page"),
            "{refused:#}"
        );
        assert!(digests_within(&path, 4 << 20).is_ok());
    }

    fn zip_of(path: &Path, members: &[(&str, &[u8])]) {
        let mut zip = zip::ZipWriter::new(std::fs::File::create(path).unwrap());
        for (name, bytes) in members {
            zip.start_file::<_, ()>(
                *name,
                zip::write::SimpleFileOptions::default()
                    .compression_method(zip::CompressionMethod::Deflated),
            )
            .unwrap();
            zip.write_all(bytes).unwrap();
        }
        zip.finish().unwrap();
    }

    #[test]
    fn a_stray_member_past_the_ceiling_does_not_refuse_the_pages_around_it() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("volume.cbz");
        let page = [0xFF, 0xD8, 0xFF, 0xE0, 1, 2, 3, 4, 5, 6, 7, 8];
        zip_of(
            &path,
            &[("001.jpg", &page), ("extras.bin", &vec![7u8; 3 << 20])],
        );
        let digests = digests_within(&path, 1 << 20).unwrap();
        assert_eq!(digests.len(), 1);
        assert_eq!(digests[0].name, "001.jpg");
    }

    #[test]
    fn a_member_the_reader_cannot_open_leaves_the_rest_of_the_archive_readable() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("locked.cbz");
        let page = [0xFF, 0xD8, 0xFF, 0xE0, 1, 2, 3, 4, 5, 6, 7, 8];
        zip_of(&path, &[("001.jpg", &page), ("secret.txt", b"hello")]);
        // Bit 0 of the general-purpose flags says "encrypted"; the central directory entry
        // of the second member is the last occurrence of its name's header.
        let mut bytes = std::fs::read(&path).unwrap();
        let central: Vec<usize> = bytes
            .windows(4)
            .enumerate()
            .filter(|(_, w)| *w == b"PK\x01\x02")
            .map(|(i, _)| i)
            .collect();
        let second = *central.last().unwrap();
        bytes[second + 8] |= 1;
        std::fs::write(&path, &bytes).unwrap();

        let content = read(&path, false).unwrap();
        assert_eq!(content.pages.len(), 1);
        assert_eq!(content.pages[0].name, "001.jpg");
    }

    #[test]
    fn a_member_with_a_damaged_local_header_refuses_the_archive_and_is_not_skipped() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("damaged.cbz");
        let page = [0xFF, 0xD8, 0xFF, 0xE0, 1, 2, 3, 4, 5, 6, 7, 8];
        zip_of(&path, &[("001.jpg", &page), ("002.jpg", &page)]);
        let mut bytes = std::fs::read(&path).unwrap();
        let locals: Vec<usize> = bytes
            .windows(4)
            .enumerate()
            .filter(|(_, w)| *w == b"PK\x03\x04")
            .map(|(i, _)| i)
            .collect();
        // The signature of the second member's local header, which the central directory still
        // points at: the member exists, and cannot be read.
        bytes[locals[1]] = 0;
        std::fs::write(&path, &bytes).unwrap();

        assert!(read(&path, false).is_err());
    }

    #[test]
    fn a_page_that_runs_past_the_ceiling_is_refused_not_returned_cut() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("long.cbz");
        let mut page = vec![0u8; (MAX_PAGE as usize) + 16];
        page[..3].copy_from_slice(&[0xFF, 0xD8, 0xFF]);
        zip_of(&path, &[("001.jpg", &page)]);
        let refused = extract(&path, "001.jpg").unwrap_err();
        assert!(
            refused.to_string().contains("allowed for one page"),
            "{refused:#}"
        );
    }
}
