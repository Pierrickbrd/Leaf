//! What was done to the files of a sealed library, kept sealed beside it.
//!
//! The index of a sealed library lives in memory only, and a scan rebuilds it. The four tables
//! that are a record of what happened to the files and not of what is in them
//! (`schema::JOURNAL_TABLES`: what an import rewrote, what a reimport replaced, the plan of a
//! rename in progress) cannot be read back from the files, so they go to one sealed file —
//! written when they changed, at the latest two seconds after, and again when the server stops —
//! and are put back after the scan that follows an opening.
//!
//! **The rename plan matters most.** A cut in the middle of a rename leaves a library half moved;
//! the journal is how the next start finishes it. So the plan is written *before* its first step
//! is carried out (`renaming`), not left to the next tick.
//!
//! The file is one JSON object: table name → rows, each row an object of column → value, a blob
//! as `{"blob": "<base64>"}`. Written from the table's own columns, so a column added to one of
//! the four by a migration is carried without this file being touched.

use anyhow::{Context, Result};
use base64::engine::general_purpose::STANDARD;
use base64::Engine;
use rusqlite::types::{Value, ValueRef};
use serde_json::{json, Map, Value as Json};

use super::schema::JOURNAL_TABLES;
use super::Db;

/// Its name in the library's second store.
pub const NAME: &str = "journal.json";

fn to_json(value: ValueRef<'_>) -> Json {
    match value {
        ValueRef::Null => Json::Null,
        ValueRef::Integer(n) => json!(n),
        ValueRef::Real(x) => json!(x),
        ValueRef::Text(t) => json!(String::from_utf8_lossy(t)),
        ValueRef::Blob(b) => json!({ "blob": STANDARD.encode(b) }),
    }
}

fn from_json(value: &Json) -> Result<Value> {
    Ok(match value {
        Json::Null => Value::Null,
        Json::Number(n) => match n.as_i64() {
            Some(i) => Value::Integer(i),
            None => Value::Real(n.as_f64().context("a number that is neither")?),
        },
        Json::String(s) => Value::Text(s.clone()),
        Json::Object(o) => {
            let encoded = o
                .get("blob")
                .and_then(Json::as_str)
                .context("an object that is not a blob")?;
            Value::Blob(STANDARD.decode(encoded)?)
        }
        Json::Bool(_) | Json::Array(_) => anyhow::bail!("a value no column holds"),
    })
}

/// The four journals, as bytes to be sealed.
pub fn export(db: &Db) -> Result<Vec<u8>> {
    let tables = db.read(|cx| {
        let mut tables = Map::new();
        for table in JOURNAL_TABLES {
            let rows = cx.query(&format!("SELECT * FROM {table}"), [], |row| {
                let names = row.as_ref().column_names();
                let mut out = Map::new();
                for (i, name) in names.iter().enumerate() {
                    out.insert((*name).to_string(), to_json(row.get_ref(i)?));
                }
                Ok(Json::Object(out))
            })?;
            tables.insert((*table).to_string(), Json::Array(rows));
        }
        Ok(tables)
    })?;
    Ok(serde_json::to_vec(&Json::Object(tables))?)
}

/// What [`export`] wrote, put back. A table it names that this build has no longer, or a column
/// it no longer has, is skipped: a journal is a record, and one written by an older build is not
/// a reason to refuse to open.
pub fn import(db: &Db, bytes: &[u8]) -> Result<()> {
    let kept: Map<String, Json> = serde_json::from_slice(bytes).context("reading the journal")?;
    db.write(|cx| {
        for table in JOURNAL_TABLES {
            let Some(Json::Array(rows)) = kept.get(*table) else {
                continue;
            };
            let known: Vec<String> = cx.query(
                &format!("SELECT name FROM pragma_table_info('{table}')"),
                [],
                |r| r.get(0),
            )?;
            for row in rows {
                let Json::Object(columns) = row else { continue };
                let (names, values): (Vec<&str>, Vec<Value>) = columns
                    .iter()
                    .filter(|(name, _)| known.iter().any(|k| k == *name))
                    .map(|(name, value)| Ok((name.as_str(), from_json(value)?)))
                    .collect::<Result<Vec<_>>>()?
                    .into_iter()
                    .unzip();
                if names.is_empty() {
                    continue;
                }
                let marks = vec!["?"; names.len()].join(", ");
                cx.execute(
                    &format!(
                        "INSERT OR REPLACE INTO {table} ({}) VALUES ({marks})",
                        names.join(", ")
                    ),
                    rusqlite::params_from_iter(values),
                )?;
            }
        }
        Ok(())
    })
}
