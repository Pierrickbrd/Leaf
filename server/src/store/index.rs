//! The index is a cache of the files, and can be thrown away.
//!
//! What a reader keeps does not hang off it (`store::state`), and neither does the one fact a
//! scan could not rebuild, when a volume arrived. So emptying the tables the scan fills and
//! scanning again gives back the same library: the same identifiers, every position, every
//! direction chosen, every date of arrival.
//!
//! The journals that name paths — what an import rewrote, what a reimport replaced, the plan of
//! a rename in progress — are not the index even though they are tables of it. They are what
//! happened to the files, not what is in them, and a scan cannot read them back.

use anyhow::Result;

use super::schema::{INDEX_TABLES, JOURNAL_TABLES};
use super::Db;

/// The tables a scan fills, and that [`forget`] empties.
pub fn rebuilt_tables() -> impl Iterator<Item = &'static str> {
    INDEX_TABLES
        .iter()
        .copied()
        .filter(|table| !JOURNAL_TABLES.contains(table))
}

/// Empties the index. A scan of the same files then fills it with the same identifiers.
pub fn forget(db: &Db) -> Result<()> {
    db.write(|cx| {
        // Children before parents is not needed (the cascade does it), but the search table has
        // no key to any of them and has to be named.
        for table in rebuilt_tables() {
            cx.run(&format!("DELETE FROM {table}"))?;
        }
        Ok(())
    })
}
