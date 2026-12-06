//! What comes back for a page that is not a JPEG.
//!
//! The library holds whatever a packer put in it, and the resize path has exactly one output
//! format. What each input becomes is therefore worth stating rather than discovering.

use std::io::Write;
use std::sync::Arc;

use leaf_server::api::pages::Pages;
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::repository::Ceiling;
use leaf_server::store::Db;

/// The bar pattern, plus a vertical rule every 300 pixels.
fn opaque(x: u32, y: u32) -> image::Rgb<u8> {
    if y % 120 < 30 || x % 300 < 6 {
        image::Rgb([20, 20, 20])
    } else {
        image::Rgb([250, 250, 250])
    }
}

/// The left third transparent, and black underneath it — which is what a PNG saved with a
/// transparent background actually holds.
fn translucent(x: u32, y: u32, width: u32) -> image::Rgba<u8> {
    if x < width / 3 {
        image::Rgba([0, 0, 0, 0])
    } else if y % 120 < 30 {
        image::Rgba([20, 20, 20, 255])
    } else {
        image::Rgba([250, 250, 250, 255])
    }
}

/// A page with a plain white background and a black bar, in whatever format is asked for.
fn drawn(format: image::ImageFormat, alpha: bool) -> Vec<u8> {
    let (w, h) = (900u32, 1200u32);
    let mut out = std::io::Cursor::new(Vec::new());
    let page = if alpha {
        image::DynamicImage::ImageRgba8(image::RgbaImage::from_fn(w, h, |x, y| {
            translucent(x, y, w)
        }))
    } else {
        image::DynamicImage::ImageRgb8(image::RgbImage::from_fn(w, h, opaque))
    };
    page.write_to(&mut out, format).unwrap();
    out.into_inner()
}

struct One {
    _dir: tempfile::TempDir,
    pages: Arc<Pages>,
    entry: String,
}

fn served(name: &str, bytes: &[u8]) -> One {
    let dir = tempfile::tempdir().unwrap();
    let folder = dir.path().join("library/Essai");
    std::fs::create_dir_all(&folder).unwrap();
    let mut zip = zip::ZipWriter::new(std::fs::File::create(folder.join("Tome 1.cbz")).unwrap());
    zip.start_file::<_, ()>(
        name,
        zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Stored),
    )
    .unwrap();
    zip.write_all(bytes).unwrap();
    zip.finish().unwrap();

    let db = Arc::new(Db::open(&dir.path().join("index.sqlite")).unwrap());
    Scanner::new(Arc::clone(&db), true)
        .scan(&[dir.path().join("library")])
        .unwrap();
    let entry = db
        .read(|cx| cx.query_one("SELECT id FROM entry", [], |r| r.get::<_, String>(0)))
        .unwrap()
        .expect("an entry");
    let pages = Arc::new(Pages::new(db, dir.path().join("cache"), 85, 64 << 20));
    pages.prepare();
    One {
        _dir: dir,
        pages,
        entry,
    }
}

#[test]
fn every_format_the_scanner_reads_can_also_be_served_and_shrunk() {
    for (name, format) in [
        ("000.png", image::ImageFormat::Png),
        ("000.webp", image::ImageFormat::WebP),
        ("000.gif", image::ImageFormat::Gif),
        ("000.bmp", image::ImageFormat::Bmp),
        ("000.jpg", image::ImageFormat::Jpeg),
    ] {
        let source = drawn(format, false);
        let one = served(name, &source);

        // Without a width the bytes go back exactly as they are, in their own format.
        let whole = one
            .pages
            .page(&one.entry, 0, None, &Ceiling::NONE)
            .unwrap()
            .expect("a page");
        assert_eq!(source, whole.bytes, "{name} must go back untouched");

        // With one, it is decoded, shrunk, and re-encoded — as a WebP, whatever it was. At a
        // step of 200, since that is what any width is served at.
        let small = one
            .pages
            .page(&one.entry, 0, Some(400), &Ceiling::NONE)
            .unwrap()
            .expect("a page");
        let back = image::load_from_memory(&small.bytes).unwrap();
        // Either it was shrunk, or the shrinking would have cost more bytes than it saved
        // and the original went back instead — which is a decision, and the only two
        // outcomes there are.
        let shrunk = back.width() == 400;
        assert!(
            shrunk || small.bytes == source,
            "{name}: neither shrunk nor left alone — {} wide, {} bytes",
            back.width(),
            small.bytes.len()
        );
        assert!(
            small.bytes.len() <= source.len(),
            "{name}: asking for less gave back more"
        );
        println!(
            "  {name:10} {:>6} Ko {:>4}px  →  {:>6} Ko {:>4}px  {:11} {}",
            source.len() / 1024,
            900,
            small.bytes.len() / 1024,
            back.width(),
            small.media_type,
            if shrunk {
                "réduit"
            } else {
                "source rendue telle quelle"
            }
        );
    }
}

/// Transparency is laid over white, and dropping it is not the same as flattening it.
///
/// A PNG saved with a transparent background holds black under the clear part, so the page
/// came back with ink where a reader expects paper.
#[test]
fn a_transparent_page_does_not_come_back_with_black_where_it_was_clear() {
    let source = drawn(image::ImageFormat::Png, true);
    let one = served("000.png", &source);

    let small = one
        .pages
        .page(&one.entry, 0, Some(300), &Ceiling::NONE)
        .unwrap()
        .expect("a page");
    let back = image::load_from_memory(&small.bytes).unwrap().into_rgb8();

    // The left third was transparent over black. A reader expects paper there, not ink.
    let corner = back.get_pixel(10, 10);
    assert!(
        corner.0.iter().all(|c| *c > 240),
        "the clear third came back as {:?} — dropping alpha is not flattening it",
        corner.0
    );
    // And the drawing on the opaque side is still there, so nothing was flattened that
    // should not have been.
    let ink = (0..300)
        .map(|y| back.get_pixel(200, y))
        .filter(|p| p.0[0] < 80)
        .count();
    assert!(
        ink > 20,
        "the ink went with the transparency: {ink} dark pixels"
    );
}

/// Most of a library converted from a web source is AVIF, which the server was built without a
/// decoder for: its pages went back in full size, unmeasured, whatever width was asked for.
#[test]
fn an_avif_page_is_measured_shrunk_and_served_as_a_webp() {
    let source = include_bytes!("fixtures/bars.avif");
    assert_eq!(
        Some("image/avif"),
        leaf_server::archive::images::media_type(&source[..64]),
        "the major brand here is the generic one, and `avif` is among the compatible ones"
    );
    assert_eq!(
        Some((900, 1200)),
        leaf_server::archive::images::dimension(&source[..1024.min(source.len())]),
        "the size is in the header and no AV1 is decoded for it"
    );

    let one = served("000.avif", source);
    let whole = one
        .pages
        .page(&one.entry, 0, None, &Ceiling::NONE)
        .unwrap()
        .expect("a page");
    assert_eq!(
        &source[..],
        &whole.bytes[..],
        "without a width it goes back untouched"
    );

    let small = one
        .pages
        .page(&one.entry, 0, Some(400), &Ceiling::NONE)
        .unwrap()
        .expect("a page");
    assert_eq!("image/webp", small.media_type);
    let back = image::load_from_memory(&small.bytes).unwrap();
    assert_eq!(400, back.width());
    // The bars survive the decode and the shrinking: dark where one was drawn, paper elsewhere.
    let at = |x: u32, y: u32| back.to_rgb8().get_pixel(x, y).0[0];
    assert!(at(100, 5) < 80, "a bar is dark");
    assert!(at(100, 80) > 200, "between two bars is paper");
}

/// A page that cannot be decoded is served as it came, and said so once, rather than failing.
#[test]
fn an_avif_that_cannot_be_decoded_is_served_as_it_came() {
    let mut broken = include_bytes!("fixtures/bars.avif").to_vec();
    let keep = broken.len() / 2;
    broken.truncate(keep);
    let one = served("000.avif", &broken);
    let page = one
        .pages
        .page(&one.entry, 0, Some(400), &Ceiling::NONE)
        .unwrap()
        .expect("a page");
    assert_eq!(broken, page.bytes);
}

/// An AVIF announces its size in a few bytes, and the decoder allocates the picture before it knows
/// whether the rest is true: a header claiming 65 535 × 65 535 would be gigabytes. It is refused on its
/// header, and served as it came.
#[test]
fn an_avif_that_announces_an_absurd_size_is_not_decoded() {
    let mut lying = include_bytes!("fixtures/bars.avif").to_vec();
    let at = lying
        .windows(4)
        .position(|w| w == b"ispe")
        .expect("an ispe box")
        + 8;
    lying[at..at + 4].copy_from_slice(&65_535u32.to_be_bytes());
    lying[at + 4..at + 8].copy_from_slice(&65_535u32.to_be_bytes());
    assert!(leaf_server::archive::images::decode(&lying).is_err());
}

/// The bytes `ispe` can occur by chance in the picture's data, and the largest size found wins: only
/// the `meta` box is looked into.
#[test]
fn a_size_hidden_in_the_picture_data_is_not_the_size_of_the_picture() {
    let mut tricked = include_bytes!("fixtures/bars.avif").to_vec();
    let mut fake = b"ispe\0\0\0\0".to_vec();
    fake.extend_from_slice(&60_000u32.to_be_bytes());
    fake.extend_from_slice(&60_000u32.to_be_bytes());
    tricked.extend_from_slice(&fake);
    assert_eq!(
        Some((900, 1200)),
        leaf_server::archive::images::dimension(&tricked)
    );
}

/// Every way an AVIF can hold its pixels — 8 or 10 bits, with or without alpha, colour or grey — comes
/// out as the buffer of the same kind, at its own size: one arm of the decoder each.
#[test]
fn an_avif_is_decoded_whatever_it_holds_its_pixels_as() {
    for (name, colour) in [
        ("rgb8", image::ColorType::Rgb8),
        ("rgba8", image::ColorType::Rgba8),
        ("gray8", image::ColorType::L8),
        ("rgb10", image::ColorType::Rgb16),
        ("rgba10", image::ColorType::Rgba16),
        ("gray10", image::ColorType::L16),
    ] {
        let bytes = std::fs::read(format!("tests/fixtures/small-{name}.avif")).unwrap();
        let page = leaf_server::archive::images::decode(&bytes).unwrap();
        assert_eq!(colour, page.color(), "{name}");
        assert_eq!((48, 32), (page.width(), page.height()), "{name}");
    }
}

/// An ISO box of this kind, this long as it says.
fn boxed(size: u32, kind: &[u8; 4], body: &[u8]) -> Vec<u8> {
    let mut out = size.to_be_bytes().to_vec();
    out.extend_from_slice(kind);
    out.extend_from_slice(body);
    out
}

/// What a head read can hand over: a box announcing the rest of the file, one cut short, a size that
/// cannot be one, the 64-bit size no header of a picture needs, and several sizes of which one is the
/// picture's — each answered with a size or with none, and never with a panic.
#[test]
fn the_size_of_an_avif_is_read_from_whatever_head_of_it_there_is() {
    let ftyp = boxed(16, b"ftyp", b"avif\0\0\0\0");
    // Version and flags, then width and height.
    let ispe = |w: u32, h: u32| {
        let mut body = b"ispe\0\0\0\0".to_vec();
        body.extend_from_slice(&w.to_be_bytes());
        body.extend_from_slice(&h.to_be_bytes());
        body
    };
    let file = |meta: Vec<u8>| [ftyp.clone(), meta].concat();
    let dimension = |bytes: &[u8]| leaf_server::archive::images::dimension(bytes);

    // 0: « to the end of the file ».
    assert_eq!(
        Some((30, 20)),
        dimension(&file(boxed(0, b"meta", &ispe(30, 20))))
    );
    // Cut short in the middle of the box: what is there is looked into.
    assert_eq!(
        Some((30, 20)),
        dimension(&file(boxed(500, b"meta", &ispe(30, 20))))
    );
    // The largest of several, and a size of nothing is not one.
    let several = [ispe(10, 10), ispe(0, 50), ispe(40, 30), ispe(20, 20)].concat();
    assert_eq!(
        Some((40, 30)),
        dimension(&file(boxed(0, b"meta", &several)))
    );
    // Another box first: it is stepped over.
    let other = boxed(12, b"free", b"abcd");
    assert_eq!(
        Some((30, 20)),
        dimension(&[ftyp.clone(), other, boxed(0, b"meta", &ispe(30, 20))].concat())
    );
    // A box that cannot be one, and the 64-bit size.
    assert_eq!(None, dimension(&file(boxed(4, b"meta", &ispe(30, 20)))));
    assert_eq!(None, dimension(&file(boxed(1, b"meta", &ispe(30, 20)))));
    // An `ispe` that stops before its size is finished.
    assert_eq!(
        None,
        dimension(&file(boxed(0, b"meta", b"ispe\0\0\0\0\0\0")))
    );
    // No `meta` at all.
    assert_eq!(None, dimension(&ftyp));
}
