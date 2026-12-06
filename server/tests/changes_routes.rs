//! `GET /changes`: a screen is told that what it shows is no longer true, and not before, and
//! not about what it does not show.

mod common;

use std::io::Write;
use std::sync::Arc;
use std::time::{Duration, Instant};

use axum::body::Body;
use axum::http::StatusCode;
use common::{jpeg, json_body, request, Server};
use leaf_server::api::routes::AppState;
use leaf_server::metadata::sidecars::{self, EntryJson};
use leaf_server::store::profiles::{NewProfile, Profiles, Rights};
use serde_json::{json, Value};

const NOW: i64 = 1_790_000_000_000;

fn volume(number: f64) -> Vec<u8> {
    let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
    let options = zip::write::SimpleFileOptions::default();
    for page in 0..5 {
        zip.start_file::<_, ()>(format!("{page:03}.jpg"), options)
            .unwrap();
        zip.write_all(&jpeg()).unwrap();
    }
    zip.start_file::<_, ()>("entry.json", options).unwrap();
    zip.write_all(
        &sidecars::write(&EntryJson {
            leaf: Some(1),
            work: Some("Bleach".into()),
            number: Some(number),
            ..Default::default()
        })
        .unwrap(),
    )
    .unwrap();
    zip.finish().unwrap().into_inner()
}

/// A series of two volumes, a parent's laptop and a reader's tablet on another profile.
struct Home {
    server: Server,
    state: AppState,
    first: String,
    parent: String,
    reader: String,
}

fn a_home() -> Home {
    let server = Server::new();
    let folder = server.library().join("Bleach");
    std::fs::create_dir_all(&folder).unwrap();
    for number in [1.0, 2.0] {
        std::fs::write(folder.join(format!("Tome {number}.cbz")), volume(number)).unwrap();
    }
    server.scan();
    let profiles = Profiles::new(Arc::clone(&server.db));
    let ines = profiles
        .create(
            NewProfile {
                name: "Inès".into(),
                color: "bleu".into(),
                restricted: false,
                max_age: None,
                born: None,
                rights: Rights::default(),
            },
            NOW,
        )
        .unwrap()
        .unwrap();
    let parent = server.linked_device("Portable");
    let reader = server.linked_device("Tablette");
    let tablet: String = server
        .db
        .read(|cx| {
            cx.query_one("SELECT id FROM device WHERE name = 'Tablette'", [], |r| {
                r.get(0)
            })
        })
        .unwrap()
        .unwrap();
    profiles.place(&tablet, &ines.id, false).unwrap().unwrap();
    let first: String = server
        .db
        .read(|cx| {
            cx.query_one("SELECT id FROM entry ORDER BY sort_key LIMIT 1", [], |r| {
                r.get(0)
            })
        })
        .unwrap()
        .unwrap();
    // One state for the whole test: the long call and the write that wakes it must share a library.
    let state = server.state();
    Home {
        server,
        state,
        first,
        parent,
        reader,
    }
}

impl Home {
    async fn get(&self, uri: &str, key: &str) -> (StatusCode, Value) {
        self.server
            .send_to(
                self.state.clone(),
                request("GET", uri, key).body(Body::empty()).unwrap(),
            )
            .await
    }

    async fn read_page(&self, key: &str, page: i64) -> StatusCode {
        self.server
            .send_to(
                self.state.clone(),
                request("PATCH", &format!("/entries/{}/progress", self.first), key)
                    .header("Content-Type", "application/json")
                    .body(json_body(json!({ "page": page })))
                    .unwrap(),
            )
            .await
            .0
    }
}

fn token(said: &Value) -> String {
    said["token"].as_str().expect("a token").to_owned()
}

#[tokio::test]
async fn without_a_token_it_answers_at_once_with_where_things_stand() {
    let home = a_home();
    let started = Instant::now();
    let (status, said) = home.get("/changes", &home.parent).await;
    assert_eq!(status, StatusCode::OK);
    assert!(started.elapsed() < Duration::from_secs(2));
    for name in [
        "catalogue",
        "progress",
        "profiles",
        "devices",
        "libraries",
        "scan",
    ] {
        assert!(said["counters"][name].is_u64(), "{name} in {said}");
    }
}

#[tokio::test]
async fn a_token_that_is_behind_is_answered_at_once() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    assert_eq!(home.read_page(&home.parent, 2).await, StatusCode::OK);
    let started = Instant::now();
    let (status, said) = home
        .get(
            &format!("/changes?since={}&wait=20", token(&now)),
            &home.parent,
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    assert!(
        started.elapsed() < Duration::from_secs(2),
        "no waiting for what has already happened"
    );
    assert_ne!(token(&said), token(&now));
}

#[tokio::test]
async fn a_token_the_server_does_not_know_is_taken_for_a_change() {
    let home = a_home();
    let started = Instant::now();
    let (status, said) = home
        .get("/changes?since=from-before-a-restart&wait=20", &home.parent)
        .await;
    assert_eq!(status, StatusCode::OK);
    assert!(started.elapsed() < Duration::from_secs(2));
    assert!(said["token"].is_string());
}

#[tokio::test]
async fn a_quiet_library_is_answered_when_the_wait_is_over_with_the_same_token() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let started = Instant::now();
    let (status, said) = home
        .get(
            &format!("/changes?since={}&wait=1", token(&now)),
            &home.parent,
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    assert!(
        started.elapsed() >= Duration::from_millis(900),
        "it waited: {:?}",
        started.elapsed()
    );
    assert_eq!(token(&said), token(&now));
}

#[tokio::test]
async fn the_wait_is_cut_short_by_a_change_and_the_change_is_in_the_answer() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let url = format!("/changes?since={}&wait=20", token(&now));
    let waiting = home.get(&url, &home.parent);
    let writing = async {
        tokio::time::sleep(Duration::from_millis(300)).await;
        home.read_page(&home.parent, 3).await
    };
    let started = Instant::now();
    let ((status, said), written) = tokio::join!(waiting, writing);
    assert_eq!(written, StatusCode::OK);
    assert_eq!(status, StatusCode::OK);
    assert!(
        started.elapsed() < Duration::from_secs(5),
        "woken, not timed out: {:?}",
        started.elapsed()
    );
    assert!(said["counters"]["progress"].as_u64() > now["counters"]["progress"].as_u64());
}

#[tokio::test]
async fn what_another_profile_reads_does_not_wake_this_one() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.reader).await;
    let url = format!("/changes?since={}&wait=2", token(&now));
    let waiting = home.get(&url, &home.reader);
    let writing = async {
        tokio::time::sleep(Duration::from_millis(300)).await;
        home.read_page(&home.parent, 3).await
    };
    let started = Instant::now();
    let ((_, said), written) = tokio::join!(waiting, writing);
    assert_eq!(written, StatusCode::OK);
    assert!(
        started.elapsed() >= Duration::from_millis(1900),
        "it kept waiting: {:?}",
        started.elapsed()
    );
    assert_eq!(
        token(&said),
        token(&now),
        "nothing of the parent's reading reaches the reader"
    );
}

#[tokio::test]
async fn a_burst_of_writes_is_one_answer_that_holds_them_all() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let url = format!("/changes?since={}&wait=20", token(&now));
    let waiting = home.get(&url, &home.parent);
    let writing = async {
        tokio::time::sleep(Duration::from_millis(200)).await;
        for page in 0..5 {
            home.read_page(&home.parent, page).await;
        }
    };
    let ((_, said), ()) = tokio::join!(waiting, writing);
    let before = now["counters"]["progress"].as_u64().unwrap();
    assert_eq!(
        said["counters"]["progress"].as_u64().unwrap(),
        before + 5,
        "all five were seen when it answered"
    );
}

#[tokio::test]
async fn a_new_profile_is_told_to_every_device_and_not_to_the_catalogue() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    Profiles::new(Arc::clone(&home.server.db))
        .create(
            NewProfile {
                name: "Nouveau".into(),
                color: "ocre".into(),
                restricted: false,
                max_age: None,
                born: None,
                rights: Rights::default(),
            },
            NOW,
        )
        .unwrap()
        .unwrap();
    let (_, said) = home.get("/changes", &home.reader).await;
    assert!(said["counters"]["profiles"].as_u64() > now["counters"]["profiles"].as_u64());
    assert_eq!(said["counters"]["catalogue"], now["counters"]["catalogue"]);
}

#[tokio::test]
async fn a_scan_is_a_change_of_the_library() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let (status, _) = home
        .server
        .send_to(
            home.state.clone(),
            request("POST", "/scan", &home.parent)
                .body(Body::empty())
                .unwrap(),
        )
        .await;
    assert!(status.is_success(), "{status}");
    let (_, said) = home
        .get(
            &format!("/changes?since={}&wait=10", token(&now)),
            &home.parent,
        )
        .await;
    assert!(said["counters"]["scan"].as_u64() > now["counters"]["scan"].as_u64());
}

#[tokio::test]
async fn a_caller_without_a_key_is_refused_like_for_any_other_route() {
    let home = a_home();
    let (status, _) = home.get("/changes", "not-a-key-it-knows").await;
    assert!(
        status == StatusCode::UNAUTHORIZED || status == StatusCode::FORBIDDEN,
        "{status}"
    );
}

/// What an action says it changed: each route a screen shows the effect of, driven as a client
/// drives it, and the one domain that must move — and, by the same token, the others that must
/// not. A route that writes and moves nothing is a screen that stays old on every other device.
#[tokio::test]
async fn each_action_a_screen_shows_moves_the_domain_it_belongs_to() {
    let home = a_home();
    let series: String = home
        .server
        .db
        .read(|cx| cx.query_one("SELECT id FROM edition", [], |r| r.get(0)))
        .unwrap()
        .unwrap();
    let entry = home.first.clone();
    let (_, listed) = home.get("/profiles", &home.parent).await;
    let reader_id = listed["profiles"]
        .as_array()
        .and_then(|all| all.iter().find(|p| p["name"] == "Inès"))
        .map(|p| p["id"].as_str().unwrap().to_owned())
        .expect("the reader's profile");

    let table: Vec<(&str, String, Option<Value>, &str)> = vec![
        (
            "PATCH",
            format!("/entries/{entry}/progress"),
            Some(json!({"page": 1})),
            "progress",
        ),
        (
            "DELETE",
            format!("/entries/{entry}/progress"),
            None,
            "progress",
        ),
        (
            "PATCH",
            format!("/series/{series}/progress"),
            Some(json!({"finished": true})),
            "progress",
        ),
        (
            "DELETE",
            format!("/series/{series}/progress"),
            None,
            "progress",
        ),
        (
            "PUT",
            format!("/series/{series}/reading-direction"),
            Some(json!({"readingDirection": "RIGHT_TO_LEFT"})),
            "progress",
        ),
        (
            "PATCH",
            format!("/series/{series}"),
            Some(json!({"summary": "Un résumé"})),
            "catalogue",
        ),
        (
            "PATCH",
            format!("/entries/{entry}"),
            Some(json!({"title": "Un titre"})),
            "catalogue",
        ),
        (
            "POST",
            "/profiles".to_owned(),
            Some(json!({"name": "Camille", "color": "ocre", "kind": "reader"})),
            "profiles",
        ),
        (
            "PATCH",
            format!("/profiles/{reader_id}"),
            Some(json!({"name": "Inès B."})),
            "profiles",
        ),
        (
            "PUT",
            "/profile/reading".to_owned(),
            Some(json!({"fit": "width"})),
            "profiles",
        ),
        (
            "PATCH",
            "/device".to_owned(),
            Some(json!({"name": "Autre nom"})),
            "devices",
        ),
    ];
    for (method, uri, body, expected) in table {
        let (_, before) = home.get("/changes", &home.parent).await;
        let builder = request(method, &uri, &home.parent);
        let call = match body {
            Some(body) => builder
                .header("Content-Type", "application/json")
                .body(json_body(body))
                .unwrap(),
            None => builder.body(Body::empty()).unwrap(),
        };
        let (status, said) = home.server.send_to(home.state.clone(), call).await;
        assert!(
            status.is_success(),
            "{method} {uri} answered {status}: {said}"
        );
        let (_, after) = home.get("/changes", &home.parent).await;
        let moved: Vec<&str> = [
            "catalogue",
            "progress",
            "profiles",
            "devices",
            "libraries",
            "scan",
        ]
        .into_iter()
        .filter(|d| after["counters"][d] != before["counters"][d])
        .collect();
        assert!(
            moved.contains(&expected),
            "{method} {uri} should have moved {expected}, and moved {moved:?}"
        );
    }
}

#[tokio::test]
async fn a_device_that_asks_again_takes_the_place_of_its_last_question() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let url = format!("/changes?since={}&wait=20", token(&now));
    let first = home.get(&url, &home.parent);
    let second = async {
        tokio::time::sleep(Duration::from_millis(300)).await;
        // The second is the one that stays: it ends when a change comes, and not before.
        let waiting = home.get(&url, &home.parent);
        let writing = async {
            tokio::time::sleep(Duration::from_millis(700)).await;
            home.read_page(&home.parent, 2).await
        };
        tokio::join!(waiting, writing)
    };
    let started = Instant::now();
    let ((_, first_said), ((_, second_said), _)) = tokio::join!(first, second);
    assert!(started.elapsed() < Duration::from_secs(5));
    // The first was answered when the second arrived, with nothing changed yet; the second held
    // on until the write.
    assert_eq!(
        token(&first_said),
        token(&now),
        "answered with where things stood"
    );
    assert_ne!(token(&second_said), token(&now));
}

#[tokio::test]
async fn another_device_is_not_displaced_by_a_question_of_the_first() {
    let home = a_home();
    let (_, now) = home.get("/changes", &home.parent).await;
    let url = format!("/changes?since={}&wait=2", token(&now));
    let first = home.get(&url, &home.parent);
    let other = async {
        tokio::time::sleep(Duration::from_millis(300)).await;
        home.get(&url, &home.reader).await
    };
    let started = Instant::now();
    let _ = tokio::join!(first, other);
    // Both waited out their own two seconds: neither was cut short by the other.
    assert!(
        started.elapsed() >= Duration::from_millis(2200),
        "{:?}",
        started.elapsed()
    );
}
