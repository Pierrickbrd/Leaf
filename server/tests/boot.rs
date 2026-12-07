//! Everything the server settles before it listens.
//!
//! These were lines inside `main`, where nothing could reach them. Each is a decision the
//! next edit could get wrong in silence — a default that stops defaulting, a refusal that
//! stops refusing.

use std::path::{Path, PathBuf};

use leaf_server::boot::{
    cache_ceiling, image_quality, retired_quality, split_volumes, tls_hosts, tls_paths, Device,
    Invocation, Outcome,
};
use leaf_server::config::Config;

mod common;

fn common_archive() -> Vec<u8> {
    common::archive_bytes(None)
}

/// Parses a line that is expected to run rather than to print usage or be refused.
fn asked(args: &[&str]) -> Invocation {
    match Invocation::of(args.iter().copied().map(String::from)).unwrap() {
        Outcome::Run(it) => it,
        Outcome::Usage(usage) => panic!("expected a run, got usage:\n{usage}"),
    }
}

/// The message a refused line was refused with.
fn refused(args: &[&str]) -> String {
    Invocation::of(args.iter().copied().map(String::from))
        .unwrap_err()
        .to_string()
}

#[test]
fn a_server_started_with_no_argument_serves() {
    let it = asked(&[]);
    assert_eq!("serve", it.command);
    assert!(!it.is_scan());
    assert!(it.requested.is_empty());
    assert!(it.all_dimensions);
}

#[test]
fn scan_is_the_other_mode_and_says_so() {
    assert!(asked(&["scan"]).is_scan());
    assert!(!asked(&["serve"]).is_scan());
}

#[test]
fn the_roots_are_the_ones_named() {
    let it = asked(&["scan", "/a", "/b"]);
    assert_eq!(it.requested, vec![PathBuf::from("/a"), PathBuf::from("/b")]);
    assert_eq!(
        it.roots(Path::new("/library")),
        vec![PathBuf::from("/a"), PathBuf::from("/b")]
    );
}

#[test]
fn naming_none_means_the_configured_library() {
    assert_eq!(
        asked(&["scan"]).roots(Path::new("/srv/leaf/library")),
        vec![PathBuf::from("/srv/leaf/library")]
    );
}

#[test]
fn an_option_is_never_read_as_a_root() {
    // `leaf scan --no-dimensions` used to scan a folder called "--no-dimensions" in every
    // version of this that filtered the arguments in only one of the two places.
    let it = asked(&["scan", "--no-dimensions"]);
    assert!(it.requested.is_empty());
    assert_eq!(
        it.roots(Path::new("/library")),
        vec![PathBuf::from("/library")]
    );
}

#[test]
fn the_dimensions_are_measured_unless_the_option_says_not_to() {
    assert!(asked(&["scan", "/a"]).all_dimensions);
    assert!(!asked(&["scan", "/a", "--no-dimensions"]).all_dimensions);
    // Wherever it sits: an option is an option, not a positional.
    assert!(!asked(&["serve", "--no-dimensions", "/a"]).all_dimensions);
}

#[test]
fn the_index_is_kept_unless_the_option_says_to_build_it_again() {
    assert!(!asked(&["scan"]).rebuild);
    assert!(!asked(&["serve", "/a"]).rebuild);
    let it = asked(&["serve", "--rebuild", "/a"]);
    assert!(it.rebuild);
    assert_eq!(
        it.requested,
        vec![PathBuf::from("/a")],
        "an option is not a root"
    );
}

#[test]
fn an_unknown_option_is_not_a_root_either() {
    // `leaf-server scan --quickly` used to run with `requested` silently empty, as though
    // nothing had been asked for — the option was dropped, not read as a root, but nothing
    // said it had been dropped either. It is refused now, so an unread option can no longer
    // be mistaken for "no roots were named."
    let message = refused(&["scan", "--quickly"]);
    assert!(message.contains("--quickly"), "{message}");
}

#[test]
fn an_unknown_command_is_refused_rather_than_served() {
    // `leaf-server sacn` used to serve, silently, because any first argument became
    // `command` and only `"scan"` was ever compared against it.
    let message = refused(&["sacn"]);
    assert!(message.contains("sacn"), "{message}");
    assert!(message.contains("scan"), "{message}");
    assert!(message.contains("serve"), "{message}");
}

#[test]
fn an_unknown_option_is_refused_and_named() {
    let message = refused(&["scan", "--upside-down"]);
    assert!(message.contains("--upside-down"), "{message}");
}

#[test]
fn a_near_miss_option_is_refused_rather_than_silently_ignored() {
    // The exact typo the old filter swallowed: it kept only the literal string
    // "--no-dimensions", so "--no-dimension" — singular — passed through as though it meant
    // nothing, and dimensions were measured anyway with nothing said about why.
    let message = refused(&["scan", "--no-dimension"]);
    assert!(message.contains("--no-dimension"), "{message}");
}

#[test]
fn help_is_a_question_not_a_mistake() {
    // Asked for the same way whether it comes before or after the command word — both
    // `leaf-server --help` and `leaf-server scan --help` served or scanned instead of
    // answering, in the deployment that found this.
    for args in [
        vec!["--help"],
        vec!["scan", "--help"],
        vec!["serve", "--help"],
    ] {
        match Invocation::of(args.iter().copied().map(String::from)).unwrap() {
            Outcome::Usage(usage) => {
                assert!(usage.contains("scan"), "{usage}");
                assert!(usage.contains("serve"), "{usage}");
            }
            Outcome::Run(_) => panic!("--help must not run anything, args: {args:?}"),
        }
    }
}

fn configured(pairs: &[(&str, &str)]) -> Config {
    let set: std::collections::HashMap<String, String> = pairs
        .iter()
        .map(|(k, v)| ((*k).to_string(), (*v).to_string()))
        .collect();
    Config::read(move |name| set.get(name).cloned())
}

#[test]
fn the_loopback_may_stay_plain_http() {
    // Nothing leaves the machine, and it is how a proxy or a tunnel on the same machine
    // talks to Leaf.
    for host in ["127.0.0.1", "::1", "localhost"] {
        assert_eq!(
            None,
            tls_paths(&configured(&[("LEAF_HOST", host)])),
            "{host}"
        );
    }
}

#[test]
fn any_other_host_is_served_over_tls_with_a_default_certificate() {
    for host in ["0.0.0.0", "192.168.1.20", "::", "127.0.0.2"] {
        let config = configured(&[("LEAF_HOST", host), ("LEAF_DB", "/x/leaf.sqlite")]);
        assert_eq!(
            Some((
                PathBuf::from("/x/tls/leaf.crt"),
                PathBuf::from("/x/tls/leaf.key")
            )),
            tls_paths(&config),
            "{host}"
        );
    }
}

#[test]
fn a_named_certificate_wins_over_the_default() {
    for host in ["0.0.0.0", "127.0.0.1"] {
        let config = configured(&[
            ("LEAF_HOST", host),
            ("LEAF_DB", "/x/leaf.sqlite"),
            ("LEAF_TLS_CERT", "/etc/leaf/mine.pem"),
        ]);
        assert_eq!(
            Some((
                PathBuf::from("/etc/leaf/mine.pem"),
                PathBuf::from("/etc/leaf/mine.key")
            )),
            tls_paths(&config),
            "{host}"
        );
    }
}

#[test]
fn the_image_quality_is_a_dial_that_stops_at_its_ends() {
    assert_eq!(75, image_quality(None));
    assert_eq!(75, image_quality(Some("0.75")));
    assert_eq!(100, image_quality(Some("1.0")));
    // Past either end, it stops at the end rather than refusing.
    assert_eq!(40, image_quality(Some("0.1")));
    assert_eq!(100, image_quality(Some("9")));
}

#[test]
fn a_quality_that_is_not_a_number_falls_back() {
    assert_eq!(75, image_quality(Some("haute")));
    assert_eq!(75, image_quality(Some("")));
}

/// A configuration file written for the JPEG still holds the old dial, and a dial that
/// silently stops working is one nobody knows to turn again.
#[test]
fn the_jpeg_quality_left_in_a_configuration_is_said_to_be_ignored() {
    assert_eq!(None, retired_quality(None));
    let said = retired_quality(Some("0.85")).expect("a warning");
    assert!(said.contains("LEAF_JPEG_QUALITY=0.85"), "{said}");
    assert!(said.contains("ignored"), "{said}");
    assert!(said.contains("LEAF_IMAGE_QUALITY"), "{said}");
}

#[test]
fn the_cache_ceiling_is_read_in_megabytes() {
    assert_eq!(cache_ceiling(None), 4096 * 1024 * 1024);
    assert_eq!(cache_ceiling(Some("1")), 1024 * 1024);
    assert_eq!(0, cache_ceiling(Some("0")));
    assert_eq!(cache_ceiling(Some("beaucoup")), 4096 * 1024 * 1024);
}

#[test]
fn a_certificate_names_the_host_it_was_bound_to_unless_told_otherwise() {
    assert_eq!(tls_hosts(&[], "leaf.home.arpa"), vec!["leaf.home.arpa"]);
    let named = vec!["leaf.home.arpa".to_string(), "192.168.1.20".to_string()];
    assert_eq!(tls_hosts(&named, "0.0.0.0"), named);
}

#[test]
fn two_folders_on_one_filesystem_are_not_split() {
    let dir = tempfile::tempdir().unwrap();
    let library = dir.path().join("library");
    let inbox = dir.path().join("inbox");
    std::fs::create_dir_all(&library).unwrap();
    std::fs::create_dir_all(&inbox).unwrap();
    assert!(!split_volumes(&library, &inbox));
}

/// The three assertions around it all expect `false`: a function that always answered `false`
/// passed them. Two folders on two devices is the one case that must say `true`.
#[cfg(target_os = "linux")]
#[test]
fn two_folders_on_two_filesystems_are_split() {
    let dir = tempfile::tempdir().unwrap();
    // `/proc` is never on the device a temporary directory is on.
    assert!(split_volumes(dir.path(), Path::new("/proc")));
}

#[test]
fn a_folder_that_is_not_there_yet_is_no_answer_rather_than_a_wrong_one() {
    // Warning at every first start, before the inbox has been created, would be noise.
    let dir = tempfile::tempdir().unwrap();
    assert!(!split_volumes(dir.path(), &dir.path().join("not yet")));
    assert!(!split_volumes(Path::new("/no/such/library"), dir.path()));
}

fn device_line(args: &[&str]) -> Device {
    asked(args).device.expect("a device command")
}

#[test]
fn device_names_what_to_do_to_a_device() {
    assert_eq!(
        device_line(&["device", "add"]),
        Device::Add {
            address: None,
            qr: None
        }
    );
    assert_eq!(
        device_line(&[
            "device",
            "add",
            "--qr",
            "Tailscale",
            "--address",
            "https://leaf.example.net"
        ]),
        Device::Add {
            address: Some("https://leaf.example.net".into()),
            qr: Some("Tailscale".into())
        }
    );
    assert_eq!(device_line(&["device", "list"]), Device::List);
    assert_eq!(
        device_line(&["device", "revoke", "PC du salon"]),
        Device::Revoke("PC du salon".into())
    );
    assert_eq!(
        device_line(&["device", "enroll", "PC du salon"]),
        Device::Enroll("PC du salon".into())
    );
    assert!(asked(&["scan"]).device.is_none());
}

#[test]
fn a_device_line_that_says_too_little_or_too_much_is_refused() {
    for (args, named) in [
        (vec!["device"], "add"),
        (vec!["device", "remove", "x"], "remove"),
        (vec!["device", "revoke"], "revoke"),
        (vec!["device", "enroll"], "enroll"),
        (vec!["device", "list", "extra"], "extra"),
        (vec!["device", "revoke", "a", "b"], "b"),
        (vec!["device", "add", "--address"], "--address"),
        (vec!["device", "add", "--qr"], "--qr"),
        (vec!["device", "add", "--bogus"], "--bogus"),
        (vec!["device", "list", "--qr", "x"], "--qr"),
        (vec!["scan", "--address", "x"], "--address"),
        (vec!["device", "add", "--no-dimensions"], "--no-dimensions"),
    ] {
        let message = refused(&args);
        assert!(message.contains(named), "{args:?}: {message}");
    }
}

#[test]
fn profile_reset_code_is_read_and_anything_else_under_profile_is_refused() {
    use leaf_server::boot::ProfileCommand;
    assert_eq!(
        asked(&["profile", "reset-code"]).profile,
        Some(ProfileCommand::ResetCode)
    );
    for args in [
        &["profile"][..],
        &["profile", "reset"],
        &["profile", "reset-code", "extra"],
    ] {
        assert!(
            Invocation::of(args.iter().copied().map(String::from)).is_err(),
            "{args:?}"
        );
    }
}

#[test]
fn library_export_takes_a_profile_and_a_folder_and_nothing_else() {
    use leaf_server::boot::LibraryCommand;
    assert_eq!(
        asked(&["library", "export", "Marie", "/tmp/out"]).library,
        Some(LibraryCommand::Export {
            profile: "Marie".into(),
            folder: "/tmp/out".into()
        })
    );
    for args in [
        &["library"][..],
        &["library", "export"],
        &["library", "export", "Marie"],
        &["library", "export", "Marie", "a", "b"],
        &["library", "import", "Marie", "a"],
    ] {
        assert!(
            Invocation::of(args.iter().copied().map(String::from)).is_err(),
            "{args:?}"
        );
    }
}

mod renames_left_by_a_cut {
    use std::sync::Arc;

    use leaf_server::boot::finish_interrupted_renames;
    use leaf_server::scan::scanner::Scanner;
    use leaf_server::store::renaming::{execute_until, plan_work, Overrides};
    use leaf_server::store::Db;

    /// A rename that the process died in the middle of is finished before the server listens,
    /// and before the first scan: that scan would meet the series half moved and prune the
    /// volumes that are between their old name and their new one.
    #[test]
    fn boot_finishes_the_rename_a_cut_interrupted() {
        let dir = tempfile::tempdir().unwrap();
        let library = dir.path().join("library/Bleach");
        std::fs::create_dir_all(&library).unwrap();
        std::fs::write(library.join("work.json"), r#"{"leaf":1,"title":"Bleach"}"#).unwrap();
        for n in 1..=3 {
            std::fs::write(
                library.join(format!("Tome {n}.cbz")),
                super::common_archive(),
            )
            .unwrap();
        }
        let db = Arc::new(Db::open(&dir.path().join("index.sqlite")).unwrap());
        let scanner = Scanner::new(Arc::clone(&db), true);
        scanner.scan(&[dir.path().join("library")]).unwrap();
        let work: String = db
            .read(|cx| cx.query_one("SELECT id FROM work", [], |r| r.get(0)))
            .unwrap()
            .unwrap();
        let plan = db
            .read(|cx| {
                plan_work(
                    cx,
                    &work,
                    &Overrides {
                        work_name: Some("Bleach Deluxe".into()),
                        ..Overrides::default()
                    },
                )
            })
            .unwrap()
            .expect("a plan");
        execute_until(&scanner, &db, &plan, 2).unwrap();
        assert!(dir.path().join("library/Bleach Deluxe/Tome 3.cbz").exists());

        let finished = finish_interrupted_renames(&scanner, &db).unwrap();

        assert_eq!(1, finished);
        for n in 1..=3 {
            assert!(dir
                .path()
                .join(format!(
                    "library/Bleach Deluxe/bleach-deluxe_tome_00{n}.cbz"
                ))
                .is_file());
        }
        // And a start with nothing left over does nothing.
        assert_eq!(0, finish_interrupted_renames(&scanner, &db).unwrap());
    }
}

#[test]
fn library_encrypt_takes_nothing_and_says_what_it_does_not() {
    use leaf_server::boot::LibraryCommand;
    assert_eq!(
        Some(LibraryCommand::Encrypt),
        asked(&["library", "encrypt"]).library
    );
    let refused = Invocation::of(["library", "encrypt", "now"]).expect_err("refused");
    assert!(format!("{refused}").contains("takes nothing"), "{refused}");
    let unknown = Invocation::of(["library", "seal"]).expect_err("refused");
    assert!(format!("{unknown}").contains("encrypt"), "{unknown}");
}

#[test]
fn library_rotate_takes_nothing_and_is_named_in_what_the_command_does() {
    use leaf_server::boot::LibraryCommand;
    assert_eq!(
        Some(LibraryCommand::Rotate),
        asked(&["library", "rotate"]).library
    );
    let refused = Invocation::of(["library", "rotate", "now"]).expect_err("refused");
    assert!(format!("{refused}").contains("takes nothing"), "{refused}");
    let unknown = Invocation::of(["library", "seal"]).expect_err("refused");
    assert!(format!("{unknown}").contains("rotate"), "{unknown}");
}

#[test]
fn a_quality_of_nan_falls_back_and_a_fraction_of_a_percent_rounds() {
    // `"NaN".parse::<f64>()` succeeds; clamped, it stayed NaN and cast to 0 — a dial at the
    // bottom for a value nobody typed as a number.
    assert_eq!(75, image_quality(Some("NaN")));
    assert_eq!(100, image_quality(Some("inf")));
    // 0.855 is 85.5: rounded, not cut to 85.
    assert_eq!(86, image_quality(Some("0.856")));
}

#[test]
fn a_cache_ceiling_too_large_to_be_meant_falls_back_instead_of_wrapping_or_unlimiting() {
    assert_eq!(cache_ceiling(Some("99999999999999999")), 4096 * 1024 * 1024);
    assert_eq!(cache_ceiling(Some("1048576")), 1_048_576 * 1024 * 1024);
}

#[test]
fn the_usage_lists_every_library_command() {
    match Invocation::of(["--help".to_string()]).unwrap() {
        Outcome::Usage(usage) => {
            for word in ["adopt", "export", "encrypt", "rotate"] {
                assert!(
                    usage.contains(&format!("library {word}")),
                    "{word}: {usage}"
                );
            }
        }
        _ => panic!("expected the usage"),
    }
}
