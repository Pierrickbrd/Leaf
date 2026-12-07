//! The routes of the libraries: who sees a personal one, who makes, opens, closes, changes and
//! deletes it, and that a wrong password is a guess the brake counts.
//!
//! Argon2id runs at its real cost in these tests — a cheaper one would not be the one the
//! routes use — so each takes a moment, and none makes more envelopes than it needs.

mod common;

use std::sync::Arc;

use axum::body::Body;
use axum::http::{Request, StatusCode};
use common::{json_body, request, Server};
use http_body_util::BodyExt;
use leaf_server::api::routes::{router, AppState};
use leaf_server::store::profiles::{NewProfile, ProfilePatch, Profiles, Rights};
use serde_json::{json, Value};
use tower::ServiceExt;

const NOW: i64 = 1_790_000_000_000;
const PASSWORD: &str = "un mot de passe";

/// A principal on « Portable »; Camille, who may import, on « Liseuse » and on « Seconde »;
/// Dani, who may not, on « Tablette ».
struct Household {
    server: Server,
    state: AppState,
    principal: String,
    liseuse: String,
    seconde: String,
    tablette: String,
    camille: String,
}

fn device_id(server: &Server, name: &str) -> String {
    server
        .db
        .read(|cx| {
            cx.query_one("SELECT id FROM device WHERE name = ?1", [name], |r| {
                r.get::<_, String>(0)
            })
        })
        .unwrap()
        .expect("the device")
}

/// The server's own logging, on: without a subscriber every `tracing!` short-circuits before it
/// evaluates its arguments, so the line that says how long a library took to open never runs.
fn logging() {
    static ONCE: std::sync::Once = std::sync::Once::new();
    ONCE.call_once(|| {
        let _ = tracing_subscriber::fmt()
            .with_test_writer()
            .with_max_level(tracing::Level::DEBUG)
            .try_init();
    });
}

impl Household {
    fn new() -> Self {
        logging();
        let server = Server::new();
        let profiles = Profiles::new(Arc::clone(&server.db));
        let made = |name: &str, color: &str, import: bool| {
            profiles
                .create(
                    NewProfile {
                        name: name.into(),
                        color: color.into(),
                        restricted: false,
                        max_age: None,
                        born: None,
                        rights: Rights {
                            import,
                            edit: false,
                            delete: false,
                        },
                    },
                    NOW,
                )
                .unwrap()
                .unwrap()
                .id
        };
        let camille = made("Camille", "bleu", true);
        let dani = made("Dani", "corail", false);
        let principal = server.linked_device("Portable");
        let liseuse = server.linked_device("Liseuse");
        let seconde = server.linked_device("Seconde");
        let tablette = server.linked_device("Tablette");
        for (device, profile) in [
            ("Liseuse", &camille),
            ("Seconde", &camille),
            ("Tablette", &dani),
        ] {
            profiles
                .place(&device_id(&server, device), profile, false)
                .unwrap()
                .unwrap();
        }
        let state = server.state();
        Household {
            server,
            state,
            principal,
            liseuse,
            seconde,
            tablette,
            camille,
        }
    }

    async fn call(
        &self,
        method: &str,
        uri: &str,
        key: &str,
        body: Option<Value>,
    ) -> (StatusCode, Value) {
        let builder = request(method, uri, key);
        let request: Request<Body> = match body {
            Some(body) => builder
                .header("Content-Type", "application/json")
                .body(json_body(body))
                .unwrap(),
            None => builder.body(Body::empty()).unwrap(),
        };
        let response = router(self.state.clone())
            .oneshot(request)
            .await
            .expect("a response");
        let status = response.status();
        let bytes = response.into_body().collect().await.unwrap().to_bytes();
        let said = if bytes.is_empty() {
            Value::Null
        } else {
            serde_json::from_slice(&bytes).unwrap_or(Value::Null)
        };
        (status, said)
    }

    /// A call that names the library it is made in.
    async fn call_in(&self, uri: &str, key: &str, library: &str) -> (StatusCode, Value) {
        let request = request("GET", uri, key)
            .header("X-Leaf-Library", library)
            .body(Body::empty())
            .unwrap();
        let response = router(self.state.clone())
            .oneshot(request)
            .await
            .expect("a response");
        let status = response.status();
        let bytes = response.into_body().collect().await.unwrap().to_bytes();
        let said = serde_json::from_slice(&bytes).unwrap_or(Value::Null);
        (status, said)
    }

    /// What the library list says of the personal one, for this key: its state, if it is listed.
    async fn personal_state(&self, key: &str) -> Option<String> {
        let (status, said) = self.call("GET", "/libraries", key, None).await;
        assert_eq!(status, StatusCode::OK);
        said["libraries"]
            .as_array()
            .unwrap()
            .iter()
            .find(|l| l["kind"] == "personal")
            .map(|l| l["state"].as_str().unwrap().to_string())
    }

    async fn make(&self, key: &str) -> String {
        let (status, said) = self
            .call(
                "POST",
                "/libraries/personal",
                key,
                Some(json!({"password": PASSWORD, "color": "corail"})),
            )
            .await;
        assert_eq!(status, StatusCode::CREATED, "{said}");
        said["recoveryKey"].as_str().unwrap().to_string()
    }

    async fn unlock(&self, key: &str, password: &str) -> StatusCode {
        self.call(
            "POST",
            "/libraries/personal/unlock",
            key,
            Some(json!({ "password": password })),
        )
        .await
        .0
    }
}

#[tokio::test]
async fn everybody_sees_the_common_library_and_only_who_may_have_one_hears_of_the_other() {
    let h = Household::new();
    let (_, said) = h.call("GET", "/libraries", &h.tablette, None).await;
    assert_eq!(said["libraries"].as_array().unwrap().len(), 1);
    assert_eq!(said["libraries"][0]["id"], "common");
    assert_eq!(said["libraries"][0]["state"], "open");
    // Camille may import, and has none yet.
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("absent")
    );
    // The principal may, always.
    assert_eq!(
        h.personal_state(&h.principal).await.as_deref(),
        Some("absent")
    );
}

#[tokio::test]
async fn a_profile_without_the_right_to_import_is_refused_and_told_nothing() {
    let h = Household::new();
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            &h.tablette,
            Some(json!({"password": PASSWORD, "color": "corail"})),
        )
        .await;
    assert_eq!(status, StatusCode::FORBIDDEN);
    // Nor can it open, change or recover what it may not have: the same 403 whatever exists.
    for (method, uri, body) in [
        (
            "POST",
            "/libraries/personal/unlock",
            json!({"password": PASSWORD}),
        ),
        ("PUT", "/libraries/personal/color", json!({"color": "bleu"})),
    ] {
        let (status, _) = h.call(method, uri, &h.tablette, Some(body)).await;
        assert_eq!(status, StatusCode::FORBIDDEN, "{uri}");
    }
}

#[tokio::test]
async fn a_personal_library_is_made_once_and_is_open_when_it_is_made() {
    let h = Household::new();
    let key = h.make(&h.liseuse).await;
    assert_eq!(
        key.len(),
        52 + 12,
        "thirteen groups of four, joined by twelve dashes: {key}"
    );
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            &h.liseuse,
            Some(json!({"password": PASSWORD, "color": "bleu"})),
        )
        .await;
    assert_eq!(status, StatusCode::CONFLICT, "a profile has one");
    // A short password is a 400 and makes nothing.
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            &h.principal,
            Some(json!({"password": "court", "color": "bleu"})),
        )
        .await;
    assert_eq!(status, StatusCode::BAD_REQUEST);
    assert_eq!(
        h.personal_state(&h.principal).await.as_deref(),
        Some("absent")
    );
}

#[tokio::test]
async fn an_old_key_and_an_open_library_have_no_profile_and_so_no_personal_library() {
    let h = Household::new();
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            common::IMPORTER,
            Some(json!({"password": PASSWORD, "color": "bleu"})),
        )
        .await;
    assert_eq!(status, StatusCode::FORBIDDEN);
    let (status, said) = h.call("GET", "/libraries", common::IMPORTER, None).await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(said["libraries"].as_array().unwrap().len(), 1);
}

#[tokio::test]
async fn locking_closes_it_and_the_right_password_opens_it_again() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let (status, _) = h
        .call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
    assert_eq!(
        h.unlock(&h.liseuse, "pas le bon mot").await,
        StatusCode::UNAUTHORIZED
    );
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
}

#[tokio::test]
async fn opened_on_one_device_it_is_still_locked_on_the_other_of_the_same_profile() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    assert_eq!(
        h.personal_state(&h.seconde).await.as_deref(),
        Some("locked")
    );
    assert_eq!(h.unlock(&h.seconde, PASSWORD).await, StatusCode::NO_CONTENT);
    // Locking one leaves the other open: a session is a device's, not the profile's.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
    assert_eq!(h.personal_state(&h.seconde).await.as_deref(), Some("open"));
}

#[tokio::test]
async fn wrong_passwords_are_counted_and_a_blocked_device_is_not_even_answered_the_right_one() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    let mut blocked = false;
    for _ in 0..15 {
        if h.unlock(&h.liseuse, "toujours pas bon").await == StatusCode::TOO_MANY_REQUESTS {
            blocked = true;
            break;
        }
    }
    assert!(blocked, "the brake never held");
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::TOO_MANY_REQUESTS,
        "the right one is not tried while the brake holds"
    );
    // Another device is not the one that guessed.
    h.make(&h.principal).await;
    h.call("POST", "/libraries/personal/lock", &h.principal, None)
        .await;
    assert_eq!(
        h.unlock(&h.principal, PASSWORD).await,
        StatusCode::NO_CONTENT
    );
}

#[tokio::test]
async fn changing_the_password_needs_the_old_one_and_the_old_one_stops_working() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let change = |current: &str, next: &str| {
        h.call(
            "PUT",
            "/libraries/personal/password",
            &h.liseuse,
            Some(json!({"current": current, "next": next})),
        )
    };
    assert_eq!(
        change("pas le bon", "un autre mot de passe").await.0,
        StatusCode::UNAUTHORIZED
    );
    assert_eq!(change(PASSWORD, "court").await.0, StatusCode::BAD_REQUEST);
    assert_eq!(
        change(PASSWORD, "un autre mot de passe").await.0,
        StatusCode::NO_CONTENT
    );
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::UNAUTHORIZED
    );
    assert_eq!(
        h.unlock(&h.liseuse, "un autre mot de passe").await,
        StatusCode::NO_CONTENT
    );
}

#[tokio::test]
async fn the_recovery_key_sets_a_new_password_and_is_spent_by_it() {
    let h = Household::new();
    let key = h.make(&h.liseuse).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    let recover = |key: &str| {
        h.call(
            "POST",
            "/libraries/personal/recover",
            &h.liseuse,
            Some(json!({"recoveryKey": key, "password": "le nouveau mot de passe"})),
        )
    };
    // A key typed with the case and the dashes it was written with is the same key.
    let typed = key.to_lowercase().replace('-', " ");
    let (status, said) = recover(&typed).await;
    assert_eq!(status, StatusCode::OK, "{said}");
    let fresh = said["recoveryKey"].as_str().unwrap().to_string();
    assert_ne!(
        fresh, key,
        "a new key, since the old one was shown and used"
    );
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::UNAUTHORIZED
    );
    assert_eq!(
        h.unlock(&h.liseuse, "le nouveau mot de passe").await,
        StatusCode::NO_CONTENT
    );
    assert_eq!(
        recover(&key).await.0,
        StatusCode::UNAUTHORIZED,
        "the old key is spent"
    );
    assert_eq!(recover("pas une clé").await.0, StatusCode::BAD_REQUEST);
    assert_eq!(recover(&fresh).await.0, StatusCode::OK);
}

#[tokio::test]
async fn leaving_the_profile_closes_it_and_coming_back_asks_the_password_again() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let (status, _) = h
        .call(
            "PUT",
            "/profiles/active",
            &h.liseuse,
            Some(json!({"id": "default"})),
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    let (status, _) = h
        .call(
            "PUT",
            "/profiles/active",
            &h.liseuse,
            Some(json!({"id": h.camille})),
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
}

#[tokio::test]
async fn the_colour_is_the_owners_and_a_word_the_palette_can_hold() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let (status, _) = h
        .call(
            "PUT",
            "/libraries/personal/color",
            &h.liseuse,
            Some(json!({"color": "prune"})),
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    let (_, said) = h.call("GET", "/libraries", &h.liseuse, None).await;
    assert_eq!(said["libraries"][1]["color"], "prune");
    let (status, _) = h
        .call(
            "PUT",
            "/libraries/personal/color",
            &h.liseuse,
            Some(json!({"color": "Pas Un Mot!"})),
        )
        .await;
    assert_eq!(status, StatusCode::BAD_REQUEST);
}

#[tokio::test]
async fn only_the_principal_deletes_a_personal_library_and_it_goes_for_good() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let uri = format!("/libraries/personal/{}", h.camille);
    let (status, _) = h.call("DELETE", &uri, &h.liseuse, None).await;
    assert_eq!(
        status,
        StatusCode::FORBIDDEN,
        "not even its own owner: that is the principal's"
    );
    let (status, _) = h.call("DELETE", &uri, &h.principal, None).await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("absent")
    );
    let (status, _) = h.call("DELETE", &uri, &h.principal, None).await;
    assert_eq!(status, StatusCode::NOT_FOUND);
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NOT_FOUND);
    let _ = &h.server;
}

#[tokio::test]
async fn an_id_that_climbs_out_of_the_personal_root_deletes_nothing() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    // What sits beside the personal root is what `..` would have taken with it.
    let neighbour = h.server.dir.path().join("neighbour.txt");
    std::fs::write(&neighbour, b"not a library").unwrap();
    for id in ["%2E%2E", "%2e%2e%2Fpersonal", ".", "a%2Fb", "a%5Cb"] {
        let (status, _) = h
            .call(
                "DELETE",
                &format!("/libraries/personal/{id}"),
                &h.principal,
                None,
            )
            .await;
        assert_eq!(status, StatusCode::NOT_FOUND, "{id} names no library");
        assert!(neighbour.exists(), "{id} reached outside the personal root");
        assert!(
            h.server
                .dir
                .path()
                .join("personal")
                .join(&h.camille)
                .exists(),
            "{id} took a library with it"
        );
    }
}

#[tokio::test]
async fn a_library_left_open_stops_answering_when_the_right_to_import_is_taken_away() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let (status, _) = call_with(&h, "GET", "/series", &library, None).await;
    assert_eq!(status, StatusCode::OK, "open, and read");

    // The principal takes the right away while the session is still alive in the vault.
    let profiles = Profiles::new(Arc::clone(&h.server.db));
    profiles
        .update(
            &h.camille,
            ProfilePatch {
                name: None,
                color: None,
                restricted: None,
                max_age: None,
                born: None,
                rights: Some(Rights {
                    import: false,
                    edit: false,
                    delete: false,
                }),
            },
        )
        .unwrap()
        .unwrap();
    let (status, _) = call_with(&h, "GET", "/series", &library, None).await;
    assert_eq!(
        status,
        StatusCode::FORBIDDEN,
        "the key is still in memory, and is not used"
    );
}

#[tokio::test]
async fn the_envelopes_are_readable_by_their_owner_alone() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let folder = h.server.dir.path().join("personal").join(&h.camille);
    for inside in ["keys.leaf", "objects", "tmp"] {
        assert!(common::private_to_owner(&folder.join(inside)), "{inside}");
    }
}

fn camille_library(h: &Household) -> String {
    format!("personal:{}", h.camille)
}

#[tokio::test]
async fn a_personal_library_answers_from_its_own_index_and_never_from_the_commons() {
    let h = Household::new();
    common::a_volume(&h.server);
    h.server.scan();
    let (status, common) = h.call("GET", "/series", &h.liseuse, None).await;
    assert_eq!(status, StatusCode::OK);
    assert!(
        common["total"].as_i64().unwrap() >= 1,
        "the common library has a series"
    );

    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let (status, said) = h.call_in("/series", &h.liseuse, &library).await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(
        said["total"], 0,
        "a personal library starts empty, whatever the common holds"
    );
    for uri in ["/filters", "/universes"] {
        let (status, _) = h.call_in(uri, &h.liseuse, &library).await;
        assert_eq!(status, StatusCode::OK, "{uri}");
    }
    // Naming the common one is not naming nothing: it is the common one.
    let (_, named) = h.call_in("/series", &h.liseuse, "common").await;
    assert_eq!(named["total"], common["total"]);
}

#[tokio::test]
async fn a_closed_personal_library_is_locked_and_its_index_is_let_go_of() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::OK
    );
    assert_eq!(h.state.runtimes.count(), 1);
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::LOCKED
    );
    // The next scoped request sweeps what nobody holds open.
    h.make(&h.principal).await;
    let own = "personal:default";
    assert_eq!(
        h.call_in("/series", &h.principal, own).await.0,
        StatusCode::OK
    );
    assert_eq!(h.state.runtimes.count(), 1, "only the open one is kept");
    // And the other device of the same profile, which never opened it, is locked out too.
    assert_eq!(
        h.call_in("/series", &h.seconde, &library).await.0,
        StatusCode::LOCKED
    );
}

#[tokio::test]
async fn nobody_reaches_the_personal_library_of_another_profile_or_one_that_does_not_exist() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    // The principal does not read it, and a profile that may not have one is told the same.
    for key in [&h.principal, &h.tablette] {
        assert_eq!(
            h.call_in("/series", key, &library).await.0,
            StatusCode::FORBIDDEN
        );
    }
    // Whether it exists is not for a caller to learn from the answer.
    assert_eq!(
        h.call_in("/series", &h.principal, "personal:nobody")
            .await
            .0,
        StatusCode::FORBIDDEN
    );
    // An old key has no profile.
    assert_eq!(
        h.call_in("/series", common::IMPORTER, &library).await.0,
        StatusCode::FORBIDDEN
    );
}

/// The routes that belong to the household and not to a library answer whichever library the
/// header names. Two lists of them, one kept in `commune` and one in `scope`, had drifted: the
/// device's own routes were on one and not the other, and a client that sent its header on every
/// request was told 501 for renaming itself.
#[tokio::test]
async fn a_device_renames_itself_whichever_library_the_request_names() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let request = request("PATCH", "/device", &h.principal)
        .header("X-Leaf-Library", &library)
        .header("Content-Type", "application/json")
        .body(json_body(json!({"name": "Liseuse du salon"})))
        .unwrap();
    let response = router(h.state.clone()).oneshot(request).await.unwrap();
    assert_ne!(StatusCode::NOT_IMPLEMENTED, response.status());
    assert_eq!(StatusCode::OK, response.status());
    let (status, _) = h.call_in("/devices", &h.principal, &library).await;
    assert_ne!(StatusCode::NOT_IMPLEMENTED, status);
}

/// A server killed without a chance to drop a personal library left its pages, in the clear, in
/// memory until the machine restarted: only the common library's `leaf-common-<pid>-…` was ever
/// looked for by the next process.
#[cfg(target_os = "linux")]
#[tokio::test]
async fn opening_a_personal_library_sweeps_what_a_dead_process_left_and_names_its_own_by_process() {
    let memory = std::path::Path::new("/dev/shm");
    assert!(memory.is_dir(), "the machine has a folder in memory");
    // Above the largest process number a Linux kernel hands out: no such process exists.
    let dead = memory.join("leaf-personal-4194999-0123456789abcdef");
    let foreign = memory.join("leaf-personal-notanumber-0123456789abcdef");
    std::fs::create_dir_all(&dead).unwrap();
    std::fs::create_dir_all(&foreign).unwrap();

    let h = Household::new();
    h.make(&h.liseuse).await;

    let swept = !dead.exists();
    let kept = foreign.exists();
    let own = format!("leaf-personal-{}-", std::process::id());
    let named = std::fs::read_dir(memory)
        .unwrap()
        .flatten()
        .any(|e| e.file_name().to_string_lossy().starts_with(&own));
    let _ = std::fs::remove_dir_all(&dead);
    let _ = std::fs::remove_dir_all(&foreign);
    assert!(swept, "the folder of a process that is gone is removed");
    assert!(kept, "a name that does not say a process is left alone");
    assert!(
        named,
        "the open library keeps its pages under this process's number"
    );
}

#[tokio::test]
async fn a_route_that_is_not_scoped_refuses_a_personal_library_rather_than_answer_from_the_common_one(
) {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    for uri in ["/entries/x/file", "/series/x/folders", "/intake"] {
        let (status, _) = h.call_in(uri, &h.liseuse, &library).await;
        assert_eq!(status, StatusCode::NOT_IMPLEMENTED, "{uri}");
    }
    // Nor does a write reach a library that reads: a PATCH of a series is still the common one's.
    let request = request("PATCH", "/series/x", &h.liseuse)
        .header("X-Leaf-Library", &library)
        .header("Content-Type", "application/json")
        .body(json_body(json!({"name": "x"})))
        .unwrap();
    let response = router(h.state.clone()).oneshot(request).await.unwrap();
    assert_eq!(response.status(), StatusCode::NOT_IMPLEMENTED);
    // In the common library the same routes answer as ever.
    assert_eq!(
        h.call_in("/next", &h.liseuse, "common").await.0,
        StatusCode::OK
    );
}

#[tokio::test]
async fn the_principal_placing_a_device_elsewhere_closes_what_it_held_open() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let id = device_id(&h.server, "Liseuse");
    let (status, _) = h
        .call(
            "PATCH",
            &format!("/devices/{id}"),
            &h.principal,
            Some(json!({"profile": "default", "kept": false})),
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    let (status, _) = h
        .call(
            "PATCH",
            &format!("/devices/{id}"),
            &h.principal,
            Some(json!({"profile": h.camille, "kept": false})),
        )
        .await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked"),
        "back on its own profile, it asks the password again"
    );
}

/// A volume put in the personal library of Camille, the way an import will: sealed into its store,
/// then scanned in. Returns the id the index gave its series.
fn put_a_volume(h: &Household) {
    seal_a_volume(h);
    let personal = h
        .state
        .runtimes
        .get(&camille_library(h))
        .expect("the library is open");
    personal
        .scanner
        .scan(&[personal.root().to_path_buf()])
        .unwrap();
}

/// The same volume, sealed into the store and not scanned: what lands in a library from elsewhere.
fn seal_a_volume(h: &Household) {
    let personal = h
        .state
        .runtimes
        .get(&camille_library(h))
        .expect("the library is open");
    let volume = common::archive_bytes(Some(&leaf_server::metadata::sidecars::EntryJson {
        leaf: Some(1),
        work: Some("Bleach".into()),
        number: Some(1.0),
        ..Default::default()
    }));
    personal
        .store
        .put("Bleach/Tome 1.cbz", &mut std::io::Cursor::new(volume), NOW)
        .unwrap();
}

async fn bytes_in(h: &Household, uri: &str, key: &str, library: &str) -> (StatusCode, Vec<u8>) {
    let request = request("GET", uri, key)
        .header("X-Leaf-Library", library)
        .body(Body::empty())
        .unwrap();
    let response = router(h.state.clone()).oneshot(request).await.unwrap();
    let status = response.status();
    (
        status,
        response
            .into_body()
            .collect()
            .await
            .unwrap()
            .to_bytes()
            .to_vec(),
    )
}

fn every_byte_under(root: &std::path::Path) -> Vec<(String, Vec<u8>)> {
    let mut found = Vec::new();
    let mut folders = vec![root.to_path_buf()];
    while let Some(folder) = folders.pop() {
        for entry in std::fs::read_dir(folder).unwrap().flatten() {
            let path = entry.path();
            if path.is_dir() {
                folders.push(path);
            } else {
                let name = path
                    .strip_prefix(root)
                    .unwrap()
                    .to_string_lossy()
                    .to_string();
                // The lock is held, and Windows lets nobody else read a locked file; it is empty.
                if name.ends_with(".lock") {
                    assert_eq!(0, std::fs::metadata(&path).unwrap().len());
                    continue;
                }
                found.push((name, std::fs::read(&path).unwrap()));
            }
        }
    }
    found
}

#[tokio::test]
async fn a_volume_sealed_into_a_personal_library_is_scanned_listed_and_served_from_it() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);

    let (status, said) = h.call_in("/series", &h.liseuse, &library).await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(said["total"], 1, "{said}");
    let series = said["items"][0]["id"].as_str().unwrap().to_string();
    let (_, entries) = h
        .call_in(&format!("/series/{series}/entries"), &h.liseuse, &library)
        .await;
    let entry = entries[0]["id"].as_str().unwrap().to_string();
    let (_, pages) = h
        .call_in(&format!("/entries/{entry}/pages"), &h.liseuse, &library)
        .await;
    assert_eq!(pages.as_array().unwrap().len(), 1, "{pages}");
    // The page itself, read out of the sealed volume.
    let (status, page) = bytes_in(
        &h,
        &format!("/entries/{entry}/pages/0"),
        &h.liseuse,
        &library,
    )
    .await;
    assert_eq!(status, StatusCode::OK);
    assert_eq!(page, common::jpeg(), "the page is what was sealed");
    let (status, cover) =
        bytes_in(&h, &format!("/series/{series}/cover"), &h.liseuse, &library).await;
    assert_eq!(status, StatusCode::OK);
    assert!(!cover.is_empty());

    // The common library knows nothing of it, and the same ids ask nothing there.
    let (_, common) = h.call("GET", "/series", &h.liseuse, None).await;
    assert_eq!(common["total"], 0);
    let (status, _) = h
        .call("GET", &format!("/entries/{entry}/pages"), &h.liseuse, None)
        .await;
    assert_eq!(
        status,
        StatusCode::NOT_FOUND,
        "an id of the personal library is nothing in the common"
    );
}

#[tokio::test]
async fn nothing_on_the_disk_of_a_personal_library_says_what_is_in_it() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    // Read it all, so that whatever reading writes beside it is written.
    let (_, said) = h.call_in("/series", &h.liseuse, &library).await;
    let series = said["items"][0]["id"].as_str().unwrap().to_string();
    let (_, entries) = h
        .call_in(&format!("/series/{series}/entries"), &h.liseuse, &library)
        .await;
    let entry = entries[0]["id"].as_str().unwrap();
    bytes_in(
        &h,
        &format!("/entries/{entry}/pages/0?width=200"),
        &h.liseuse,
        &library,
    )
    .await;

    let root = h.server.dir.path().join("personal");
    let files = every_byte_under(&root);
    assert!(!files.is_empty());
    for (name, bytes) in files {
        for word in ["Bleach", "Tome", ".cbz"] {
            assert!(!name.contains(word), "{name} is named for the library");
            assert!(
                !bytes.windows(word.len()).any(|w| w == word.as_bytes()),
                "{name} spells {word}"
            );
        }
    }
}

#[tokio::test]
async fn locking_lets_go_of_the_mount_and_unlocking_reads_the_same_library_again() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    let root = h.state.runtimes.get(&library).unwrap().root().to_path_buf();
    assert!(leaf_server::store::vfs::exists(&root));
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.state.runtimes.count(),
        0,
        "the index is let go of with the last session"
    );
    assert!(
        !leaf_server::store::vfs::exists(&root),
        "and so is the mount"
    );

    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    let (_, said) = h.call_in("/series", &h.liseuse, &library).await;
    assert_eq!(said["total"], 1, "rebuilt from what was sealed");
}

#[tokio::test]
async fn the_search_of_a_personal_library_finds_what_it_holds_and_not_what_the_common_one_does() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    let find = |library: String, word: &'static str| {
        let h = &h;
        async move {
            let (status, said) = h
                .call_in(
                    &format!("/search?q={word}&page=0&size=40&kind=EDITION"),
                    &h.liseuse,
                    &library,
                )
                .await;
            assert_eq!(status, StatusCode::OK, "{said}");
            said["total"].as_i64().unwrap()
        }
    };
    // « Bleach » is only in the personal library, and answered 501 before the search was scoped.
    assert!(find(library.clone(), "Bleach").await >= 1);
    assert_eq!(0, find("common".to_string(), "Bleach").await);
}

async fn pages_of(h: &Household, library: &str) -> i64 {
    let (_, said) = h.call_in("/series", &h.liseuse, library).await;
    let series = said["items"][0]["id"].as_str().unwrap().to_string();
    let (_, entries) = h
        .call_in(&format!("/series/{series}/entries"), &h.liseuse, library)
        .await;
    entries[0]["pageCount"].as_i64().unwrap()
}

#[tokio::test]
async fn a_library_opened_again_from_what_its_archives_said_has_the_same_pages() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    let before = pages_of(&h, &library).await;
    assert!(before > 0);
    // Opened a second and a third time, the archives are no longer read: what they said is.
    for _ in 0..2 {
        h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
            .await;
        assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
        assert_eq!(before, pages_of(&h, &library).await);
    }
}

#[tokio::test]
async fn deleting_the_library_or_the_profile_takes_the_sealed_files() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let folder = h.server.dir.path().join("personal").join(&h.camille);
    assert!(folder.exists());
    let (status, _) = h
        .call(
            "DELETE",
            &format!("/libraries/personal/{}", h.camille),
            &h.principal,
            None,
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert!(
        !folder.exists(),
        "no object left for a library nobody can open"
    );

    // And a profile deleted with its library still in it.
    h.make(&h.principal).await;
    let principal_folder = h.server.dir.path().join("personal").join("default");
    assert!(principal_folder.exists());
    let other = Household::new();
    other.make(&other.liseuse).await;
    let kept = other
        .server
        .dir
        .path()
        .join("personal")
        .join(&other.camille);
    let (status, _) = other
        .call(
            "DELETE",
            &format!("/profiles/{}", other.camille),
            &other.principal,
            None,
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert!(!kept.exists());
}

/// One call of the folder import, made in a library.
async fn import_call(
    h: &Household,
    method: &str,
    uri: &str,
    library: &str,
    extra: Option<(&str, &str)>,
    body: Body,
    json: bool,
) -> (StatusCode, Value) {
    let mut builder = request(method, uri, &h.liseuse).header("X-Leaf-Library", library);
    if json {
        builder = builder.header("Content-Type", "application/json");
    }
    if let Some((name, value)) = extra {
        builder = builder.header(name, value);
    }
    let response = router(h.state.clone())
        .oneshot(builder.body(body).unwrap())
        .await
        .expect("a response");
    let status = response.status();
    let bytes = response.into_body().collect().await.unwrap().to_bytes();
    (
        status,
        serde_json::from_slice(&bytes).unwrap_or(Value::Null),
    )
}

#[tokio::test]
async fn a_folder_imported_into_a_personal_library_lands_in_it_and_never_in_the_clear() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let volume = common::archive_bytes(Some(&leaf_server::metadata::sidecars::EntryJson {
        leaf: Some(1),
        work: Some("Bleach".into()),
        number: Some(1.0),
        ..Default::default()
    }));
    let half = volume.len() / 2;

    let (status, opened) = import_call(
        &h,
        "POST",
        "/import",
        &library,
        None,
        json_body(json!({
            "root": "Bleach",
            "files": [{"path": "Tome 1.cbz", "size": volume.len()}],
        })),
        true,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{opened}");
    let id = opened["id"].as_str().expect("an id").to_string();

    // Half, then where it stopped, then the rest: what has arrived is held, and not on a disk.
    let (status, sent) = import_call(
        &h,
        "PUT",
        &format!("/import/{id}/file?path=Tome%201.cbz"),
        &library,
        None,
        Body::from(volume[..half].to_vec()),
        false,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{sent}");
    assert_eq!(sent["received"], half);
    let (_, state) = import_call(
        &h,
        "GET",
        &format!("/import/{id}"),
        &library,
        None,
        Body::empty(),
        false,
    )
    .await;
    assert_eq!(state["received"]["Tome 1.cbz"], half, "{state}");
    let range = format!("bytes {half}-{}/{}", volume.len() - 1, volume.len());
    let (status, sent) = import_call(
        &h,
        "PUT",
        &format!("/import/{id}/file?path=Tome%201.cbz"),
        &library,
        Some(("Content-Range", &range)),
        Body::from(volume[half..].to_vec()),
        false,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{sent}");

    let (status, result) = import_call(
        &h,
        "POST",
        &format!("/import/{id}/commit"),
        &library,
        None,
        Body::empty(),
        false,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{result}");
    assert_eq!(result["installed"], 1, "{result}");

    // It is in the personal library, and the common one knows nothing of it.
    let (_, shelf) = h.call_in("/series", &h.liseuse, &library).await;
    assert_eq!(shelf["total"], 1, "{shelf}");
    let (_, common) = h.call("GET", "/series", &h.liseuse, None).await;
    assert_eq!(common["total"], 0);
    assert!(!h.server.library().join("Bleach").exists());

    // Nothing the import touched is on a disk in the clear, neither the library nor its staging.
    let files = every_byte_under(&h.server.dir.path().join("personal"));
    assert!(!files.is_empty());
    for (name, bytes) in files {
        for word in ["Bleach", "Tome", ".cbz", "imp_", "PK\u{3}\u{4}"] {
            assert!(!name.contains(word), "{name} is named for the import");
            assert!(
                !bytes.windows(word.len()).any(|w| w == word.as_bytes()),
                "{name} spells {word}"
            );
        }
    }
    // And the inbox the common library uses was not used.
    assert!(
        every_byte_under(&h.server.dir.path().join("inbox"))
            .iter()
            .all(|(name, _)| !name.contains("imp_")),
        "the common inbox holds nothing of it"
    );
}

#[tokio::test]
async fn a_file_arriving_into_a_personal_library_cannot_outgrow_what_it_announced() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let (_, opened) = import_call(
        &h,
        "POST",
        "/import",
        &library,
        None,
        json_body(json!({"root": "Bleach", "files": [{"path": "Tome 1.cbz", "size": 8}]})),
        true,
    )
    .await;
    let id = opened["id"].as_str().unwrap().to_string();
    let (status, said) = import_call(
        &h,
        "PUT",
        &format!("/import/{id}/file?path=Tome%201.cbz"),
        &library,
        None,
        Body::from(vec![7u8; 9]),
        false,
    )
    .await;
    assert_ne!(status, StatusCode::OK, "{said}");
    let (_, state) = import_call(
        &h,
        "GET",
        &format!("/import/{id}"),
        &library,
        None,
        Body::empty(),
        false,
    )
    .await;
    assert!(
        state["received"]["Tome 1.cbz"].is_null() || state["received"]["Tome 1.cbz"] == 0,
        "a refused body leaves nothing held beyond the announcement: {state}"
    );
}

/// A call with a body in a named library, any method.
async fn call_with(
    h: &Household,
    method: &str,
    uri: &str,
    library: &str,
    body: Option<Value>,
) -> (StatusCode, Value) {
    let mut builder = request(method, uri, &h.liseuse).header("X-Leaf-Library", library);
    let body = match body {
        Some(body) => {
            builder = builder.header("Content-Type", "application/json");
            json_body(body)
        }
        None => Body::empty(),
    };
    let response = router(h.state.clone())
        .oneshot(builder.body(body).unwrap())
        .await
        .expect("a response");
    let status = response.status();
    let bytes = response.into_body().collect().await.unwrap().to_bytes();
    (
        status,
        serde_json::from_slice(&bytes).unwrap_or(Value::Null),
    )
}

async fn first_entry_of(h: &Household, library: &str) -> (String, String) {
    let (_, said) = h.call_in("/series", &h.liseuse, library).await;
    let series = said["items"][0]["id"].as_str().unwrap().to_string();
    let (_, entries) = h
        .call_in(&format!("/series/{series}/entries"), &h.liseuse, library)
        .await;
    (series, entries[0]["id"].as_str().unwrap().to_string())
}

#[tokio::test]
async fn where_a_reader_stopped_in_a_personal_library_is_kept_there_and_not_in_the_commons() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    let (_, entry) = first_entry_of(&h, &library).await;

    let (status, said) = call_with(
        &h,
        "PATCH",
        &format!("/entries/{entry}/progress"),
        &library,
        Some(json!({"page": 0, "finished": true})),
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{said}");
    let (status, said) = call_with(
        &h,
        "GET",
        &format!("/entries/{entry}/progress"),
        &library,
        None,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{said}");
    assert_eq!(said["finished"], true, "{said}");
    let (status, _) = call_with(&h, "GET", "/next", &library, None).await;
    assert_eq!(status, StatusCode::OK);

    // The common library does not know the entry, so it knows nothing of the place.
    let (status, _) = h
        .call(
            "GET",
            &format!("/entries/{entry}/progress"),
            &h.liseuse,
            None,
        )
        .await;
    assert_eq!(status, StatusCode::NOT_FOUND);

    // A direction chosen for the series is the reader's own, and kept like the place.
    let (series, _) = first_entry_of(&h, &library).await;
    let (status, said) = call_with(
        &h,
        "PUT",
        &format!("/series/{series}/reading-direction"),
        &library,
        Some(json!({"readingDirection": "RIGHT_TO_LEFT"})),
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{said}");

    // Locked, the index is let go of; opened again it is rebuilt from the files, and the place
    // and the direction are back — they are not in the files.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    // The ids are the index's, made anew at each opening: the volume is asked for again.
    let (series, entry) = first_entry_of(&h, &library).await;
    let (status, said) = call_with(
        &h,
        "GET",
        &format!("/entries/{entry}/progress"),
        &library,
        None,
    )
    .await;
    assert_eq!(status, StatusCode::OK, "{said}");
    assert_eq!(said["finished"], true, "the place survived a lock: {said}");
    let (_, one) = call_with(&h, "GET", &format!("/series/{series}"), &library, None).await;
    assert_eq!(
        one["readingDirectionChosen"], "RIGHT_TO_LEFT",
        "the direction survived a lock: {one}"
    );

    // And what was written down says nothing in the clear.
    let root = h.server.dir.path().join("personal");
    for (name, bytes) in every_byte_under(&root) {
        for word in ["finished", "RIGHT_TO_LEFT", "places"] {
            assert!(!name.contains(word), "{name}");
            assert!(
                !bytes.windows(word.len()).any(|w| w == word.as_bytes()),
                "{name} spells {word}"
            );
        }
    }
}

#[tokio::test]
async fn a_personal_library_left_idle_is_locked_and_one_in_use_stays_open() {
    use leaf_server::api::scope::IDLE_MS;
    let h = Household::new();
    h.make(&h.liseuse).await;
    h.make(&h.principal).await;
    let library = camille_library(&h);
    let own = "personal:default";
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::OK
    );
    assert_eq!(
        h.call_in("/series", &h.principal, own).await.0,
        StatusCode::OK
    );
    assert_eq!(h.state.runtimes.count(), 2);

    // Nothing moved for less than the delay: nothing closes.
    let now = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap()
        .as_millis() as i64;
    assert_eq!(
        h.state
            .runtimes
            .lock_idle(&h.state.vault, now + IDLE_MS - 60_000, IDLE_MS),
        0
    );
    assert_eq!(h.state.runtimes.count(), 2);

    // The principal's device asks something late; the liseuse says nothing.
    let later = now + IDLE_MS - 1_000;
    h.state
        .vault
        .key_for(own, &device_id(&h.server, "Portable"), "default", later);
    let closed = h
        .state
        .runtimes
        .lock_idle(&h.state.vault, now + IDLE_MS + 1_000, IDLE_MS);
    assert_eq!(closed, 1);
    assert_eq!(
        h.state.runtimes.count(),
        1,
        "the idle one's index is let go of"
    );
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::LOCKED
    );
}

#[tokio::test]
async fn the_folder_of_a_personal_library_carries_the_envelopes_that_open_it_without_the_database()
{
    use leaf_server::crypto::keys::{Kind, Secret};
    use leaf_server::crypto::keysfile;
    let h = Household::new();
    let shown = h.make(&h.liseuse).await;
    let folder = h.server.dir.path().join("personal").join(&h.camille);
    let library = format!("personal:{}", h.camille);
    let open_with = |kind: Kind, secret: &Secret| {
        keysfile::read(&folder, &library)
            .unwrap()
            .expect("keys.leaf is there")
            .iter()
            .find(|e| e.kind == kind)
            .and_then(|e| e.open(secret).ok())
            .is_some()
    };
    assert!(open_with(Kind::Password, &Secret::Password(PASSWORD)));
    assert!(open_with(Kind::Recovery, &Secret::Recovery(&shown)));

    // A new password replaces the old one in the file, and the old one opens nothing there.
    let (status, _) = h
        .call(
            "PUT",
            "/libraries/personal/password",
            &h.liseuse,
            Some(json!({"current": PASSWORD, "next": "un autre mot de passe"})),
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert!(!open_with(Kind::Password, &Secret::Password(PASSWORD)));
    assert!(open_with(
        Kind::Password,
        &Secret::Password("un autre mot de passe")
    ));

    // A recovery spends the key: the file holds the new one, not the one that was shown.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    let (status, said) = h
        .call(
            "POST",
            "/libraries/personal/recover",
            &h.liseuse,
            Some(json!({"recoveryKey": shown, "password": "encore un autre mot"})),
        )
        .await;
    assert_eq!(status, StatusCode::OK, "{said}");
    let fresh = said["recoveryKey"].as_str().unwrap().to_string();
    assert!(!open_with(Kind::Recovery, &Secret::Recovery(&shown)));
    assert!(open_with(Kind::Recovery, &Secret::Recovery(&fresh)));
    assert!(open_with(
        Kind::Password,
        &Secret::Password("encore un autre mot")
    ));
}

#[tokio::test]
async fn what_a_personal_library_calls_things_does_not_change_when_it_is_locked_and_opened() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    let before = first_entry_of(&h, &library).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(first_entry_of(&h, &library).await, before);
}

/// Wrong passwords at the library, from each device of the profile in turn.
async fn wrong_from(h: &Household, key: &str, times: usize) {
    for _ in 0..times {
        assert_eq!(h.unlock(key, "pas le bon").await, StatusCode::UNAUTHORIZED);
    }
}

#[tokio::test]
async fn the_devices_of_a_profile_share_the_tries_at_its_password() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    // Five from each of two devices: neither has reached ten, the library has.
    wrong_from(&h, &h.liseuse, 5).await;
    wrong_from(&h, &h.seconde, 5).await;
    assert_eq!(
        h.unlock(&h.seconde, PASSWORD).await,
        StatusCode::TOO_MANY_REQUESTS,
        "the right one is not tried while the library's brake holds"
    );
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::TOO_MANY_REQUESTS
    );
}

#[tokio::test]
async fn changing_the_password_closes_the_library_on_the_other_devices_and_keeps_this_one() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    assert_eq!(h.unlock(&h.seconde, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(h.personal_state(&h.seconde).await.as_deref(), Some("open"));
    let (status, _) = h
        .call(
            "PUT",
            "/libraries/personal/password",
            &h.liseuse,
            Some(json!({"current": PASSWORD, "next": "un autre mot de passe"})),
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
    assert_eq!(
        h.personal_state(&h.seconde).await.as_deref(),
        Some("locked"),
        "it opened with a password that is gone"
    );
    let camille = camille_library(&h);
    assert_eq!(
        h.call_in("/series", &h.seconde, &camille).await.0,
        StatusCode::LOCKED
    );
    assert_eq!(
        h.call_in("/series", &h.liseuse, &camille).await.0,
        StatusCode::OK
    );
}

#[tokio::test]
async fn recovering_the_library_closes_it_on_the_other_devices_and_keeps_this_one() {
    let h = Household::new();
    let key = h.make(&h.liseuse).await;
    assert_eq!(h.unlock(&h.seconde, PASSWORD).await, StatusCode::NO_CONTENT);
    let (status, said) = h
        .call(
            "POST",
            "/libraries/personal/recover",
            &h.liseuse,
            Some(json!({"recoveryKey": key, "password": "le nouveau mot de passe"})),
        )
        .await;
    assert_eq!(status, StatusCode::OK, "{said}");
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
    assert_eq!(
        h.personal_state(&h.seconde).await.as_deref(),
        Some("locked")
    );
}

#[tokio::test]
async fn a_library_that_was_made_and_could_not_be_opened_still_gives_its_recovery_key() {
    let h = Household::new();
    // Something that is not a folder where the library's folder goes: the files cannot be opened,
    // and the library is in the index all the same.
    let root = h.server.dir.path().join("personal");
    std::fs::create_dir_all(&root).unwrap();
    std::fs::write(root.join(&h.camille), b"not a folder").unwrap();

    let key = h.make(&h.liseuse).await;
    assert_eq!(key.len(), 52 + 12);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked"),
        "made, and not open"
    );
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            &h.liseuse,
            Some(json!({"password": PASSWORD, "color": "bleu"})),
        )
        .await;
    assert_eq!(status, StatusCode::CONFLICT, "it exists, and says so");

    std::fs::remove_file(root.join(&h.camille)).unwrap();
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(h.personal_state(&h.liseuse).await.as_deref(), Some("open"));
}

#[tokio::test]
async fn a_server_with_nowhere_to_keep_personal_libraries_makes_none() {
    let mut h = Household::new();
    h.state = AppState::new(Arc::clone(&h.server.db), common::keys())
        .with_cache_on_disk(cfg!(windows))
        .with_library(vec![h.server.library()], true);
    let (status, _) = h
        .call(
            "POST",
            "/libraries/personal",
            &h.liseuse,
            Some(json!({"password": PASSWORD, "color": "corail"})),
        )
        .await;
    assert_eq!(status, StatusCode::NOT_IMPLEMENTED);
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("absent"),
        "nothing was made before it was refused"
    );
}

async fn make_again(h: &Household, key: String) -> (StatusCode, Value) {
    h.call(
        "POST",
        "/libraries/personal",
        &key,
        Some(json!({"password": PASSWORD, "color": "bleu"})),
    )
    .await
}

#[tokio::test]
async fn a_profile_that_has_one_is_refused_before_any_seal_and_the_seals_are_bounded() {
    use std::time::Duration;
    let h = Household::new();
    h.make(&h.liseuse).await;
    // Every seal permit is taken: a call that had to seal would wait for one.
    let all = h
        .state
        .sealing
        .clone()
        .acquire_many_owned(leaf_server::api::libraries::SEALS_AT_ONCE as u32)
        .await
        .unwrap();
    let made = |key: String| make_again(&h, key);
    let (status, _) = tokio::time::timeout(Duration::from_secs(5), made(h.liseuse.clone()))
        .await
        .expect("refused without waiting for a seal");
    assert_eq!(status, StatusCode::CONFLICT);
    assert!(
        tokio::time::timeout(Duration::from_millis(300), made(h.principal.clone()))
            .await
            .is_err(),
        "one that has to seal waits its turn"
    );
    drop(all);
    assert_eq!(made(h.principal.clone()).await.0, StatusCode::CREATED);
}

#[tokio::test]
async fn a_server_with_no_memory_for_the_pages_does_not_open_a_personal_library() {
    use leaf_server::api::scope::{CacheParent, Runtimes};
    let mut h = Household::new();
    let nowhere = h.server.dir.path().join("no-shm");
    h.state.runtimes = Arc::new(Runtimes::with_cache(CacheParent::at(
        nowhere.clone(),
        false,
    )));
    h.make(&h.liseuse).await;
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::SERVICE_UNAVAILABLE
    );
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
    // Said by the operator, it opens.
    h.state.runtimes = Arc::new(Runtimes::with_cache(CacheParent::at(nowhere, true)));
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
}

#[tokio::test]
async fn the_scan_report_of_a_personal_library_counts_what_it_holds_and_not_the_common_one() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    put_a_volume(&h);
    let library = camille_library(&h);
    // Opened again, so that the scan it makes when it opens is the one that sees the volume.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    let (status, said) = h.call_in("/scan", &h.liseuse, &library).await;
    // Answered 501 before the route was scoped: the settings showed no counts at all in it.
    assert_eq!(status, StatusCode::OK, "{said}");
    assert!(
        said["report"]["counts"]["entries"].as_i64().unwrap_or(-1) >= 1,
        "{said}"
    );
    let (_, common) = h.call_in("/scan", &h.liseuse, "common").await;
    assert_ne!(
        said["report"], common["report"],
        "the common library's own report is not this one"
    );
}

#[tokio::test]
async fn a_scan_asked_in_a_personal_library_reads_that_library_and_keeps_what_it_found() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    assert_eq!(
        0,
        h.call_in("/series", &h.liseuse, &library).await.1["total"]
    );
    // A volume that arrives from elsewhere, sealed beside the library's files: only a scan finds it.
    seal_a_volume(&h);
    assert_eq!(
        0,
        h.call_in("/series", &h.liseuse, &library).await.1["total"]
    );
    let asked = request("POST", "/scan", &h.liseuse)
        .header("X-Leaf-Library", &library)
        .body(Body::empty())
        .unwrap();
    let response = router(h.state.clone()).oneshot(asked).await.unwrap();
    assert_eq!(response.status(), StatusCode::ACCEPTED);
    for _ in 0..100 {
        let (_, said) = h.call_in("/scan", &h.liseuse, &library).await;
        if said["state"] == "DONE" && said["finishedAt"] != said["startedAt"] {
            break;
        }
        tokio::time::sleep(std::time::Duration::from_millis(50)).await;
    }
    assert_eq!(
        1,
        h.call_in("/series", &h.liseuse, &library).await.1["total"]
    );
    // And written down, so that the next opening does not have to read the archive again.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(
        1,
        h.call_in("/series", &h.liseuse, &library).await.1["total"]
    );
    // The common library, meanwhile, was never scanned by it.
    assert_eq!(
        0,
        h.call_in("/series", &h.liseuse, "common").await.1["total"]
    );
}

/// Sixty gigabytes took two minutes to open, longer than a client waits for one answer: it timed
/// out, the server finished behind it, and the second try found the library open. The unlock now
/// answers when the password is right and says the library is still being opened.
#[tokio::test]
async fn an_unlock_that_the_opening_outlasts_is_answered_before_the_library_is_up() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );

    h.state.runtimes.set_unlock_wait(std::time::Duration::ZERO);
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::ACCEPTED,
        "a wrong password is still a 401, a right one is let in without waiting for the library"
    );

    // While it opens, the list says so and a request is told to come back; once up, both say open.
    let mut said = String::new();
    for _ in 0..200 {
        said = h.personal_state(&h.liseuse).await.unwrap();
        let (status, _) = h.call_in("/series", &h.liseuse, &library).await;
        assert!(
            status == StatusCode::SERVICE_UNAVAILABLE || status == StatusCode::OK,
            "{status} while it opens"
        );
        if said == "open" && status == StatusCode::OK {
            break;
        }
        assert!(said == "opening" || said == "open", "{said}");
        tokio::time::sleep(std::time::Duration::from_millis(25)).await;
    }
    assert_eq!("open", said);
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::OK
    );
}

#[tokio::test]
async fn an_unlock_with_the_wrong_password_is_refused_without_waiting_for_anything() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    h.state.runtimes.set_unlock_wait(std::time::Duration::ZERO);
    assert_eq!(
        h.unlock(&h.liseuse, "pas le bon").await,
        StatusCode::UNAUTHORIZED
    );
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
}

/// Two devices of one profile open one library: one index in memory, held for as long as either
/// has it open. Closing it on the computer must not close it under the phone, and the last to
/// close lets it go.
#[tokio::test]
async fn a_library_open_on_two_devices_is_one_index_and_closes_with_the_last() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    assert_eq!(h.state.runtimes.count(), 1);

    // The second device finds it up: answered at once, the same index, nothing built again.
    assert_eq!(h.unlock(&h.seconde, PASSWORD).await, StatusCode::NO_CONTENT);
    assert_eq!(h.state.runtimes.count(), 1);
    for key in [&h.liseuse, &h.seconde] {
        assert_eq!(h.call_in("/series", key, &library).await.0, StatusCode::OK);
    }

    // The first closes: the second still reads, and the list still says open for it alone.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.call_in("/series", &h.seconde, &library).await.0,
        StatusCode::OK
    );
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::LOCKED
    );
    assert_eq!(
        h.personal_state(&h.liseuse).await.as_deref(),
        Some("locked")
    );
    assert_eq!(h.personal_state(&h.seconde).await.as_deref(), Some("open"));

    // The last closes: the library is let go of, for both.
    h.call("POST", "/libraries/personal/lock", &h.seconde, None)
        .await;
    for key in [&h.liseuse, &h.seconde] {
        assert_eq!(
            h.call_in("/series", key, &library).await.0,
            StatusCode::LOCKED
        );
        assert_eq!(h.personal_state(key).await.as_deref(), Some("locked"));
    }
}

/// Two devices that unlock while the library is still being built wait on the same opening: one
/// index in the end, and both let in.
#[tokio::test]
async fn two_devices_unlocking_while_it_opens_share_the_one_opening() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    for key in [&h.liseuse, &h.seconde] {
        h.call("POST", "/libraries/personal/lock", key, None).await;
    }
    h.state.runtimes.set_unlock_wait(std::time::Duration::ZERO);
    let first = h.unlock(&h.liseuse, PASSWORD).await;
    let second = h.unlock(&h.seconde, PASSWORD).await;
    for answer in [first, second] {
        assert!(
            answer == StatusCode::ACCEPTED || answer == StatusCode::NO_CONTENT,
            "{answer}"
        );
    }
    for key in [&h.liseuse, &h.seconde] {
        for _ in 0..200 {
            if h.personal_state(key).await.as_deref() == Some("open") {
                break;
            }
            tokio::time::sleep(std::time::Duration::from_millis(25)).await;
        }
        assert_eq!(h.personal_state(key).await.as_deref(), Some("open"));
        assert_eq!(h.call_in("/series", key, &library).await.0, StatusCode::OK);
    }
    assert_eq!(h.state.runtimes.count(), 1);
}

/// A scan asked on one device is the library's, not that device's: the other device reads the same
/// report, and sees what the scan found.
#[tokio::test]
async fn a_scan_asked_on_one_device_is_seen_by_the_other_and_finds_for_both() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    assert_eq!(h.unlock(&h.seconde, PASSWORD).await, StatusCode::NO_CONTENT);
    seal_a_volume(&h);
    let asked = request("POST", "/scan", &h.liseuse)
        .header("X-Leaf-Library", &library)
        .body(Body::empty())
        .unwrap();
    let response = router(h.state.clone()).oneshot(asked).await.unwrap();
    assert_eq!(response.status(), StatusCode::ACCEPTED);

    // The other device asks the same library while it runs: told it is running, or that it is done.
    let mut seen = Value::Null;
    for _ in 0..100 {
        seen = h.call_in("/scan", &h.seconde, &library).await.1;
        if seen["state"] == "DONE" && seen["finishedAt"] != seen["startedAt"] {
            break;
        }
        tokio::time::sleep(std::time::Duration::from_millis(50)).await;
    }
    assert_eq!(seen["state"], "DONE", "{seen}");
    for key in [&h.liseuse, &h.seconde] {
        assert_eq!(
            1,
            h.call_in("/series", key, &library).await.1["total"],
            "what the scan found is in the one index both read"
        );
    }

    // A second scan asked while one runs is told so rather than queued, whoever asks.
    let again = request("POST", "/scan", &h.seconde)
        .header("X-Leaf-Library", &library)
        .body(Body::empty())
        .unwrap();
    let response = router(h.state.clone()).oneshot(again).await.unwrap();
    assert!(
        response.status() == StatusCode::ACCEPTED || response.status() == StatusCode::CONFLICT,
        "{}",
        response.status()
    );
}

/// Asking what changed is waiting, not reading: a phone left in a pocket asks every twenty-five
/// seconds, and a library that stayed open for that would never close on its own.
#[tokio::test]
async fn asking_what_changed_in_a_personal_library_does_not_keep_it_from_going_quiet() {
    use leaf_server::api::scope::IDLE_MS;
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::OK
    );
    let read_at = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap()
        .as_millis() as i64;
    tokio::time::sleep(std::time::Duration::from_millis(150)).await;
    let (status, _) = h.call_in("/changes", &h.liseuse, &library).await;
    assert_eq!(status, StatusCode::OK);
    // A moment after the last real reading plus the delay: had the question counted as one, the
    // session would have been used 150 ms after it and still be inside the delay.
    let closed = h
        .state
        .runtimes
        .lock_idle(&h.state.vault, read_at + IDLE_MS + 100, IDLE_MS);
    assert_eq!(closed, 1, "only what was read keeps a library open");
}

#[tokio::test]
async fn a_personal_library_has_counters_of_its_own_and_shares_the_households() {
    let h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    let (_, common_before) = h.call("GET", "/changes", &h.liseuse, None).await;
    let (status, personal_before) = h.call_in("/changes", &h.liseuse, &library).await;
    assert_eq!(status, StatusCode::OK);

    // A write to the personal index is its own change, and the common library's is not told.
    let personal = h.state.runtimes.get(&library).expect("it is open");
    personal
        .db
        .write(|cx| {
            cx.execute(
                "INSERT INTO work (id, name, path) VALUES ('w', 'W', '/w')",
                [],
            )?;
            Ok(())
        })
        .unwrap();
    let (_, common) = h.call("GET", "/changes", &h.liseuse, None).await;
    let (_, personal_after) = h.call_in("/changes", &h.liseuse, &library).await;
    assert_eq!(
        common["counters"]["catalogue"],
        common_before["counters"]["catalogue"]
    );
    assert!(
        personal_after["counters"]["catalogue"].as_u64()
            > personal_before["counters"]["catalogue"].as_u64()
    );

    // The household's profiles are the same list whichever library is asked from.
    assert_eq!(
        common["counters"]["profiles"],
        personal_after["counters"]["profiles"]
    );

    // A library that is shut says so, and does not open for being asked.
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    assert_eq!(
        h.call_in("/changes", &h.liseuse, &library).await.0,
        StatusCode::LOCKED
    );
    assert_eq!(h.state.runtimes.count(), 0);
}

/// What the list of libraries shows — made, open, shut, its colour — is told to every device,
/// though most of it is not in a table: whether a library is open is who holds its key.
#[tokio::test]
async fn making_opening_shutting_and_colouring_a_library_are_changes_of_the_list_of_libraries() {
    let h = Household::new();
    async fn libraries(h: &Household) -> u64 {
        let (status, said) = h.call("GET", "/changes", &h.seconde, None).await;
        assert_eq!(status, StatusCode::OK);
        said["counters"]["libraries"].as_u64().unwrap()
    }
    let start = libraries(&h).await;
    h.make(&h.liseuse).await;
    let made = libraries(&h).await;
    assert!(made > start, "making one");

    // Reading in it is not a change of the list.
    let library = camille_library(&h);
    assert_eq!(
        h.call_in("/series", &h.liseuse, &library).await.0,
        StatusCode::OK
    );
    assert_eq!(
        libraries(&h).await,
        made,
        "reading changes nothing in the list"
    );

    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    let shut = libraries(&h).await;
    assert!(shut > made, "shutting it");

    assert_eq!(h.unlock(&h.liseuse, PASSWORD).await, StatusCode::NO_CONTENT);
    let open = libraries(&h).await;
    assert!(open > shut, "opening it again");

    let (status, _) = h
        .call(
            "PUT",
            "/libraries/personal/color",
            &h.liseuse,
            Some(json!({"color": "ocre"})),
        )
        .await;
    assert_eq!(status, StatusCode::NO_CONTENT);
    assert!(libraries(&h).await > open, "its colour");
}

/// A server with no folder for personal libraries refuses to open one, and the session the
/// password has just seated is closed with it: nothing is left open that nothing backs.
#[tokio::test]
async fn an_unlock_on_a_server_with_no_personal_folder_leaves_nothing_open() {
    let mut h = Household::new();
    h.make(&h.liseuse).await;
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    h.state.personal_root = None;
    assert_eq!(
        h.unlock(&h.liseuse, PASSWORD).await,
        StatusCode::NOT_IMPLEMENTED
    );
    assert_eq!(h.state.vault.open_personal_count(), 0);
}

/// A session can outlive the library's memory — the server's runtimes were replaced, or an opening
/// failed behind it: the next request is told to come back, and brings it up again.
#[tokio::test]
async fn a_library_open_for_a_session_but_gone_from_memory_is_brought_up_again() {
    use leaf_server::api::scope::{CacheParent, Runtimes};
    let mut h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    // `Runtimes::new` looks for `/dev/shm`, which Windows has not: the pages' cache is put on the
    // disk, as `LEAF_SEALED_CACHE_ON_DISK` does there, or the opening fails and the answer is 423.
    let memory = h.server.dir.path().join("no-shm");
    h.state.runtimes = Arc::new(Runtimes::with_cache(CacheParent::at(memory, true)));
    let mut said = StatusCode::SERVICE_UNAVAILABLE;
    for _ in 0..200 {
        said = h.call_in("/series", &h.liseuse, &library).await.0;
        if said == StatusCode::OK {
            break;
        }
        assert_eq!(StatusCode::SERVICE_UNAVAILABLE, said, "told to come back");
        tokio::time::sleep(std::time::Duration::from_millis(25)).await;
    }
    assert_eq!(StatusCode::OK, said);
    assert_eq!(h.state.runtimes.count(), 1);
}

/// The opening goes on behind a request, and the session may be gone by the time it starts: with
/// no key held for the library there is nothing to open it with, and nothing is opened.
#[tokio::test]
async fn a_library_closed_before_its_opening_starts_is_not_opened() {
    use leaf_server::api::scope::{bring_up_behind, Runtimes};
    let mut h = Household::new();
    h.make(&h.liseuse).await;
    let library = camille_library(&h);
    h.call("POST", "/libraries/personal/lock", &h.liseuse, None)
        .await;
    h.state.runtimes = Arc::new(Runtimes::new());
    let root = h.server.dir.path().join("personal");
    let done = bring_up_behind(&h.state, &library, root, "device", &h.camille)
        .await
        .unwrap();
    assert!(done.is_ok());
    assert_eq!(h.state.runtimes.count(), 0);
}
