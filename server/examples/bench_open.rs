//! Where the time goes when a sealed library is opened: the index is rebuilt from the archives
//! each time, and this measures that rebuild against the same archives on a plain disk, and
//! against a second scan of an index already built.
//!
//!     cargo run --release --example bench_open -- <folder> [volumes] [pages]
//!
//! The folder is where the sealed objects and the plain copy are written, and is left for the caller
//! to remove: for anything near the real thing it holds gigabytes, and `/tmp` is memory.

use std::io::{Cursor, Write};
use std::path::PathBuf;
use std::sync::Arc;
use std::time::Instant;

use leaf_server::crypto::keys::MasterKey;
use leaf_server::crypto::objects::Store;
use leaf_server::scan::scanner::Scanner;
use leaf_server::store::{vfs, Db};

fn page(seed: u32) -> Vec<u8> {
    let (width, height) = (800u32, 1100u32);
    let mut buffer = image::RgbImage::new(width, height);
    for (x, y, pixel) in buffer.enumerate_pixels_mut() {
        let panel = x % 400 < 6 || y % 300 < 6;
        let stroke =
            ((x as i32 - y as i32 + seed as i32) % 97).abs() < 3 && (x / 40 + y / 60) % 3 == 0;
        *pixel = if panel || stroke {
            image::Rgb([20, 20, 20])
        } else {
            image::Rgb([248, 248, 248 - (seed % 7) as u8])
        };
    }
    let mut out = Cursor::new(Vec::new());
    image::DynamicImage::ImageRgb8(buffer)
        .write_to(&mut out, image::ImageFormat::Jpeg)
        .unwrap();
    out.into_inner()
}

fn archive(pages: &[Vec<u8>], count: usize, unique: u32) -> Vec<u8> {
    let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
    let options =
        zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Stored);
    for i in 0..count {
        zip.start_file::<_, ()>(format!("{i:03}.jpg"), options)
            .unwrap();
        let mut bytes = pages[i % pages.len()].clone();
        // Two pages are never the same bytes: a sealed store that shared what repeats would measure less.
        bytes.extend_from_slice(
            &unique
                .wrapping_mul(1000)
                .wrapping_add(i as u32)
                .to_le_bytes(),
        );
        zip.write_all(&bytes).unwrap();
    }
    zip.finish().unwrap().into_inner()
}

fn main() {
    let mut args = std::env::args().skip(1);
    let folder = PathBuf::from(args.next().expect("a folder to write into"));
    let volumes: usize = args.next().map_or(300, |v| v.parse().unwrap());
    let pages: usize = args.next().map_or(100, |v| v.parse().unwrap());
    let series = (volumes / 15).max(1);
    let sample: Vec<Vec<u8>> = (0..8).map(page).collect();
    println!(
        "{volumes} volumes of {pages} pages, {} bytes a page about",
        sample[0].len()
    );

    let sealed = folder.join("sealed");
    let plain = folder.join("plain");
    std::fs::create_dir_all(&plain).unwrap();
    let existing = sealed.exists();
    let store = Arc::new(Store::open(&sealed, &MasterKey::from_bytes([7; 32])).unwrap());
    let made = Instant::now();
    // A folder already written is measured again, not written again.
    for v in (0..volumes).filter(|_| !existing) {
        let bytes = archive(&sample, pages, v as u32);
        let name = format!("Serie {:03}/Tome {:03}.cbz", v % series, v / series + 1);
        store
            .put(&name, &mut Cursor::new(bytes.clone()), 1_790_000_000_000)
            .unwrap();
        let dir = plain.join(format!("Serie {:03}", v % series));
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join(format!("Tome {:03}.cbz", v / series + 1)), bytes).unwrap();
    }
    println!("written in {:.1}s", made.elapsed().as_secs_f64());
    drop(store);

    // The plain disk, as the common library is scanned.
    let db = Arc::new(Db::open_memory().unwrap());
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true)
        .scan(std::slice::from_ref(&plain))
        .unwrap();
    println!(
        "plain disk, first scan:   {:.2}s",
        started.elapsed().as_secs_f64()
    );
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true).scan(&[plain]).unwrap();
    println!(
        "plain disk, second scan:  {:.2}s",
        started.elapsed().as_secs_f64()
    );

    // The sealed library, as a personal one is opened.
    let started = Instant::now();
    let store = Arc::new(Store::open(&sealed, &MasterKey::from_bytes([7; 32])).unwrap());
    let mount = vfs::mount(store).unwrap();
    println!(
        "sealed, open the store:   {:.2}s",
        started.elapsed().as_secs_f64()
    );
    let db = Arc::new(Db::open_memory().unwrap());
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true)
        .scan(&[mount.root().to_path_buf()])
        .unwrap();
    println!(
        "sealed, first scan:       {:.2}s",
        started.elapsed().as_secs_f64()
    );
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true)
        .scan(&[mount.root().to_path_buf()])
        .unwrap();
    println!(
        "sealed, second scan:      {:.2}s",
        started.elapsed().as_secs_f64()
    );

    // The same, with what the archives said kept between two openings, as a personal library now does.
    let root = mount.root().to_path_buf();
    let readings = Arc::new(leaf_server::scan::readings::Readings::new(&root));
    let db = Arc::new(Db::open_memory().unwrap());
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true)
        .with_readings(Arc::clone(&readings))
        .scan(std::slice::from_ref(&root))
        .unwrap();
    println!(
        "sealed, first opening, readings kept: {:.2}s",
        started.elapsed().as_secs_f64()
    );
    let written = readings.to_bytes(true).unwrap();
    println!("readings written: {:.1} MB", written.len() as f64 / 1e6);
    let started = Instant::now();
    let again = Arc::new(leaf_server::scan::readings::Readings::load(&root, &written));
    let db = Arc::new(Db::open_memory().unwrap());
    println!(
        "readings loaded:          {:.2}s",
        started.elapsed().as_secs_f64()
    );
    let started = Instant::now();
    Scanner::new(Arc::clone(&db), true)
        .with_readings(again)
        .scan(&[root])
        .unwrap();
    println!(
        "sealed, next opening, readings used:  {:.2}s",
        started.elapsed().as_secs_f64()
    );
}
