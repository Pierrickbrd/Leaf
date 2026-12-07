//! Recognising an image, and measuring it without decoding it.

use std::io::Cursor;

/// Recognition by leading bytes.
///
/// A handful of signatures is enough to settle page / not-a-page, which is the only
/// question asked here — a general-purpose content detector would answer far more than
/// that, and everything here is already known to be an image inside a zip.
pub fn media_type(head: &[u8]) -> Option<&'static str> {
    const SIGNATURES: &[(&[u8], &str)] = &[
        (&[0xFF, 0xD8, 0xFF], "image/jpeg"),
        (
            &[0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A],
            "image/png",
        ),
        (b"GIF87a", "image/gif"),
        (b"GIF89a", "image/gif"),
    ];
    for (signature, kind) in SIGNATURES {
        if head.starts_with(signature) {
            return Some(kind);
        }
    }
    // `BM` alone is two bytes of ordinary text ("BM: notes"); a BMP also carries a file size and
    // a reserved zero pair, and its DIB header size sits at offset 14.
    if head.len() >= 18
        && head.starts_with(b"BM")
        && head[6..10] == [0, 0, 0, 0]
        && matches!(head[14], 12 | 40 | 52 | 56 | 64 | 108 | 124)
        && head[15..18] == [0, 0, 0]
    {
        return Some("image/bmp");
    }
    // RIFF and ISO-BMFF put their marker at an offset, so it has to be looked for there.
    if head.len() >= 12 {
        if head.starts_with(b"RIFF") && &head[8..12] == b"WEBP" {
            return Some("image/webp");
        }
        if &head[4..8] == b"ftyp" {
            return match &head[8..12] {
                b"avif" | b"avis" => Some("image/avif"),
                // `mif1` is the generic brand: an AVIF says so among the compatible ones.
                b"mif1" if is_avif(head) => Some("image/avif"),
                b"heic" | b"heix" | b"hevc" | b"mif1" => Some("image/heic"),
                _ => None,
            };
        }
    }
    None
}

/// Dimensions without decoding the image: the header is read and that is all.
pub fn dimension(bytes: &[u8]) -> Option<(u32, u32)> {
    if is_avif(bytes) {
        return avif_dimension(bytes);
    }
    image::ImageReader::new(Cursor::new(bytes))
        .with_guessed_format()
        .ok()?
        .into_dimensions()
        .ok()
}

/// Whether these bytes open an AVIF: `ftyp` naming `avif`/`avis` as the major brand, or among the
/// compatible ones when the major is the generic `mif1` that some encoders write.
fn is_avif(bytes: &[u8]) -> bool {
    if bytes.len() < 12 || &bytes[4..8] != b"ftyp" {
        return false;
    }
    let size = u32::from_be_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]) as usize;
    let end = size.clamp(12, bytes.len());
    // Major brand, then the minor version (four bytes), then the compatible brands.
    bytes[8..12] == *b"avif"
        || bytes[8..12] == *b"avis"
        || bytes.get(16..end).is_some_and(|brands| {
            brands
                .as_chunks::<4>()
                .0
                .iter()
                .any(|brand| brand == b"avif" || brand == b"avis")
        })
}

/// The size of an AVIF, read from its `ispe` boxes, which sit in the `meta` box at the head: no AV1 is
/// decoded.
///
/// An AVIF holds several (the picture, its alpha, sometimes a thumbnail), and the picture is the
/// largest of them. Only the `meta` box is looked into: the bytes of `ispe` can occur by chance in the
/// picture's own data, and the largest one wins.
fn avif_dimension(bytes: &[u8]) -> Option<(u32, u32)> {
    let meta = top_level_box(bytes, b"meta")?;
    let mut best: Option<(u32, u32)> = None;
    let mut from = 0;
    while let Some(at) = meta[from..].windows(4).position(|w| w == b"ispe") {
        let start = from + at + 4;
        // Version and flags, then width and height, four bytes each.
        if let Some(body) = meta.get(start + 4..start + 12) {
            let width = u32::from_be_bytes([body[0], body[1], body[2], body[3]]);
            let height = u32::from_be_bytes([body[4], body[5], body[6], body[7]]);
            if width > 0
                && height > 0
                && best.is_none_or(|(w, h)| {
                    u64::from(width) * u64::from(height) > u64::from(w) * u64::from(h)
                })
            {
                best = Some((width, height));
            }
        }
        from = start;
    }
    best
}

/// The content of the first box of this type at the top of an ISO file, as far as the bytes go (a head
/// read cuts the box short, and what it holds so far is what there is to look into).
fn top_level_box<'a>(bytes: &'a [u8], kind: &[u8; 4]) -> Option<&'a [u8]> {
    let mut at = 0usize;
    while let Some(head) = bytes.get(at..at + 8) {
        let size = u32::from_be_bytes([head[0], head[1], head[2], head[3]]) as usize;
        // 0 is « to the end of the file », 1 a 64-bit size that no header of a picture needs.
        let end = match size {
            0 => bytes.len(),
            1 => return None,
            n if n < 8 => return None,
            n => (at + n).min(bytes.len()),
        };
        if &head[4..8] == kind {
            return Some(&bytes[at + 8..end]);
        }
        at = end;
    }
    None
}

/// The most pixels an AVIF may announce before it is decoded. The decoder allocates the whole
/// picture, in 16 bits for a deep one and twice over while it is turned into pixels: a file of a
/// few hundred bytes announcing 65 535 × 65 535 would take gigabytes before it said anything was
/// wrong. `image` refuses the same way for the other formats (512 MB of allocation).
const AVIF_MAX_PIXELS: u64 = 100_000_000;

/// Decodes any page the library can hold: the formats `image` reads, and AVIF, which it was
/// built without so that the server stays one static file with no C in it.
pub fn decode(bytes: &[u8]) -> anyhow::Result<image::DynamicImage> {
    if is_avif(bytes) {
        match avif_dimension(bytes) {
            Some((w, h)) if u64::from(w) * u64::from(h) <= AVIF_MAX_PIXELS => {}
            Some(_) => anyhow::bail!("avif: too many pixels"),
            None => anyhow::bail!("avif: no size in its header"),
        }
        // The AVIF parser asserts on a file cut short, and an assertion is a panic: a page that is
        // broken must be served as it came, not take the request down with it.
        return std::panic::catch_unwind(|| decode_avif(bytes))
            .unwrap_or_else(|_| Err(anyhow::anyhow!("avif: the file is not complete")));
    }
    Ok(image::ImageReader::new(Cursor::new(bytes))
        .with_guessed_format()?
        .decode()?)
}

fn decode_avif(bytes: &[u8]) -> anyhow::Result<image::DynamicImage> {
    use avif_decode::Image;
    use image::DynamicImage as Out;
    let decoded = avif_decode::Decoder::from_avif(bytes)
        .map_err(|e| anyhow::anyhow!("avif: {e}"))?
        .to_image()
        .map_err(|e| anyhow::anyhow!("avif: {e}"))?;
    // Every variant is read pixel by pixel into the buffer `image` wants; none holds more than
    // the page, and the page is dropped as soon as it is shrunk.
    fn flat<T: Copy, S, const N: usize>(
        img: imgref::ImgVec<T>,
        parts: impl Fn(T) -> [S; N],
    ) -> (u32, u32, Vec<S>) {
        let (w, h) = (img.width() as u32, img.height() as u32);
        let mut out = Vec::with_capacity(w as usize * h as usize * N);
        for row in img.as_ref().rows() {
            out.extend(row.iter().flat_map(|px| parts(*px)));
        }
        (w, h, out)
    }
    /// Never refused in practice — `flat` writes exactly `w × h × N` values — but a length that
    /// disagreed would be an error here and not a panic in the page's request.
    fn buffer<P: image::Pixel>(
        (w, h, raw): (u32, u32, Vec<P::Subpixel>),
    ) -> anyhow::Result<image::ImageBuffer<P, Vec<P::Subpixel>>> {
        image::ImageBuffer::from_raw(w, h, raw)
            .ok_or_else(|| anyhow::anyhow!("avif: not a picture"))
    }
    Ok(match decoded {
        Image::Rgb8(img) => Out::ImageRgb8(buffer(flat(img, |p| [p.r, p.g, p.b]))?),
        Image::Rgba8(img) => Out::ImageRgba8(buffer(flat(img, |p| [p.r, p.g, p.b, p.a]))?),
        Image::Gray8(img) => Out::ImageLuma8(buffer(flat(img, |p| [p.value()]))?),
        Image::Rgb16(img) => Out::ImageRgb16(buffer(flat(img, |p| [p.r, p.g, p.b]))?),
        Image::Rgba16(img) => Out::ImageRgba16(buffer(flat(img, |p| [p.r, p.g, p.b, p.a]))?),
        Image::Gray16(img) => Out::ImageLuma16(buffer(flat(img, |p| [p.value()]))?),
    })
}
