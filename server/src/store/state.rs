//! What a reader keeps, which is not what the library holds.
//!
//! A reading position and a direction chosen for a series belong to a profile and name an entry
//! or an edition by its identifier — nothing the scan rebuilds. They used to hang off `entry` and
//! `edition` by a foreign key with `ON DELETE CASCADE`, so deleting an entry took them with it,
//! and so the index could not be thrown away without throwing the readers' state with it.
//!
//! They name the entry without being tied to its row, and what the cascade did is done here, in
//! two ways that are not the same decision:
//!
//! * [`erase_orphans`] — *a person erased the volume.* The position goes with it, now.
//! * [`set_aside_orphans`] — *the scan did not find the volume.* A disk not mounted yet, a folder
//!   moved and put back, a backup restored: the position is set aside for [`KEEP_DAYS`] and
//!   brought back by the scan that meets the volume again. Keeping a row costs nothing and a
//!   reading position cannot be rebuilt, so the scan never forgets one on a single sighting.

use anyhow::Result;

use super::Cx;

/// How long a position whose volume is missing is kept before it is forgotten.
pub const KEEP_DAYS: i64 = 90;

const DAY_MS: i64 = 24 * 60 * 60 * 1000;

/// Milliseconds since the epoch.
pub fn now_ms() -> i64 {
    std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_millis() as i64)
        .unwrap_or(0)
}

/// Forgets, now, the positions and the directions whose entry or edition is not in the index:
/// for a deletion somebody asked for.
pub fn erase_orphans(cx: &Cx<'_>) -> Result<usize> {
    let positions = cx.execute(
        "DELETE FROM progress WHERE entry_id NOT IN (SELECT id FROM entry)",
        [],
    )?;
    let directions = cx.execute(
        "DELETE FROM profile_reading_choice WHERE edition_id NOT IN (SELECT id FROM edition)",
        [],
    )?;
    // An edition erased takes with it what was set aside for its volumes: nothing is left to
    // bring them back to. (Not the rows of a single volume erased from an edition that stays:
    // those belong to other volumes, missing for their own reasons, and wait for them.)
    let aside_positions = cx.execute(
        "DELETE FROM progress_orphan WHERE edition_id NOT IN (SELECT id FROM edition)",
        [],
    )?;
    let aside_directions = cx.execute(
        "DELETE FROM direction_orphan WHERE edition_id NOT IN (SELECT id FROM edition)",
        [],
    )?;
    // The arrival of a volume somebody erased: put back, the file is a new volume.
    cx.execute(
        "DELETE FROM entry_arrival WHERE entry_id NOT IN (SELECT id FROM entry)",
        [],
    )?;
    Ok(positions + directions + aside_positions + aside_directions)
}

/// What the scan does with state whose volume it did not meet: brings back what it meets again,
/// sets aside what is missing, and forgets what has been missing for [`KEEP_DAYS`]. Returns how
/// many positions and directions were set aside by this call.
pub fn set_aside_orphans(cx: &Cx<'_>, now: i64) -> Result<usize> {
    // Back first: a volume that came back while a newer position was recorded keeps the newer.
    cx.execute(
        "INSERT OR IGNORE INTO progress
           (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at)
         SELECT profile_id, entry_id, edition_id, page, finished, times_finished, updated_at
           FROM progress_orphan
          WHERE entry_id IN (SELECT id FROM entry) AND profile_id IN (SELECT id FROM profile)",
        [],
    )?;
    cx.execute(
        "DELETE FROM progress_orphan WHERE entry_id IN (SELECT id FROM entry)",
        [],
    )?;
    cx.execute(
        "INSERT OR IGNORE INTO profile_reading_choice (profile_id, edition_id, reading_direction)
         SELECT profile_id, edition_id, reading_direction
           FROM direction_orphan
          WHERE edition_id IN (SELECT id FROM edition) AND profile_id IN (SELECT id FROM profile)",
        [],
    )?;
    cx.execute(
        "DELETE FROM direction_orphan WHERE edition_id IN (SELECT id FROM edition)",
        [],
    )?;

    let positions = cx.execute(
        "INSERT OR REPLACE INTO progress_orphan
           (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at, orphaned_at)
         SELECT profile_id, entry_id, edition_id, page, finished, times_finished, updated_at, ?1
           FROM progress WHERE entry_id NOT IN (SELECT id FROM entry)",
        [now],
    )?;
    cx.execute(
        "DELETE FROM progress WHERE entry_id NOT IN (SELECT id FROM entry)",
        [],
    )?;
    let directions = cx.execute(
        "INSERT OR REPLACE INTO direction_orphan
           (profile_id, edition_id, reading_direction, orphaned_at)
         SELECT profile_id, edition_id, reading_direction, ?1
           FROM profile_reading_choice WHERE edition_id NOT IN (SELECT id FROM edition)",
        [now],
    )?;
    cx.execute(
        "DELETE FROM profile_reading_choice WHERE edition_id NOT IN (SELECT id FROM edition)",
        [],
    )?;

    // Set aside for a reader who is no longer there: nobody to bring it back to.
    cx.execute(
        "DELETE FROM progress_orphan WHERE profile_id NOT IN (SELECT id FROM profile)",
        [],
    )?;
    cx.execute(
        "DELETE FROM direction_orphan WHERE profile_id NOT IN (SELECT id FROM profile)",
        [],
    )?;
    let too_old = now - KEEP_DAYS * DAY_MS;
    cx.execute(
        "DELETE FROM progress_orphan WHERE orphaned_at < ?1",
        [too_old],
    )?;
    cx.execute(
        "DELETE FROM direction_orphan WHERE orphaned_at < ?1",
        [too_old],
    )?;

    // When each volume arrived, written down where an index thrown away does not take it.
    // Recorded for every volume the index holds, kept while the volume is missing, and
    // forgotten with the positions: a volume that comes back after the delay is a new one.
    cx.execute(
        "INSERT OR IGNORE INTO entry_arrival (entry_id, added_at)
         SELECT id, added_at FROM entry WHERE added_at IS NOT NULL",
        [],
    )?;
    cx.execute(
        "UPDATE entry_arrival SET missing_since = NULL
          WHERE missing_since IS NOT NULL AND entry_id IN (SELECT id FROM entry)",
        [],
    )?;
    cx.execute(
        "UPDATE entry_arrival SET missing_since = ?1
          WHERE missing_since IS NULL AND entry_id NOT IN (SELECT id FROM entry)",
        [now],
    )?;
    cx.execute(
        "DELETE FROM entry_arrival WHERE missing_since < ?1",
        [too_old],
    )?;
    Ok(positions + directions)
}

/// What one profile keeps, as it is written down between two openings of an index that is
/// rebuilt from the files each time (a personal library's): the positions, the directions, and
/// what has been set aside, each with the identifiers the files themselves carry.
#[derive(serde::Serialize, serde::Deserialize, Default, Debug, PartialEq, Eq)]
pub struct Kept {
    #[serde(default)]
    pub positions: Vec<Position>,
    #[serde(default)]
    pub directions: Vec<Direction>,
    #[serde(default)]
    pub set_aside_positions: Vec<(Position, i64)>,
    #[serde(default)]
    pub set_aside_directions: Vec<(Direction, i64)>,
    /// When each volume arrived. The library's, not the profile's: written once beside
    /// whoever's positions are, and read back whole.
    #[serde(default)]
    pub arrivals: Vec<Arrival>,
}

#[derive(serde::Serialize, serde::Deserialize, Debug, PartialEq, Eq, Clone)]
pub struct Arrival {
    pub entry: String,
    pub added_at: i64,
    #[serde(default)]
    pub missing_since: Option<i64>,
}

#[derive(serde::Serialize, serde::Deserialize, Debug, PartialEq, Eq, Clone)]
pub struct Position {
    pub entry: String,
    pub edition: String,
    pub page: i64,
    pub finished: i64,
    pub times_finished: i64,
    pub updated_at: i64,
}

#[derive(serde::Serialize, serde::Deserialize, Debug, PartialEq, Eq, Clone)]
pub struct Direction {
    pub edition: String,
    pub reading_direction: String,
}

/// Everything `profile` keeps.
pub fn export(cx: &Cx<'_>, profile: &str) -> Result<Kept> {
    let position = |r: &rusqlite::Row<'_>| -> rusqlite::Result<Position> {
        Ok(Position {
            entry: r.get(0)?,
            edition: r.get(1)?,
            page: r.get(2)?,
            finished: r.get(3)?,
            times_finished: r.get(4)?,
            updated_at: r.get(5)?,
        })
    };
    let direction = |r: &rusqlite::Row<'_>| -> rusqlite::Result<Direction> {
        Ok(Direction {
            edition: r.get(0)?,
            reading_direction: r.get(1)?,
        })
    };
    Ok(Kept {
        positions: cx.query(
            "SELECT entry_id, edition_id, page, finished, times_finished, updated_at
               FROM progress WHERE profile_id = ?1 ORDER BY entry_id",
            [profile],
            position,
        )?,
        directions: cx.query(
            "SELECT edition_id, reading_direction FROM profile_reading_choice
              WHERE profile_id = ?1 ORDER BY edition_id",
            [profile],
            direction,
        )?,
        set_aside_positions: cx.query(
            "SELECT entry_id, edition_id, page, finished, times_finished, updated_at, orphaned_at
               FROM progress_orphan WHERE profile_id = ?1 ORDER BY entry_id",
            [profile],
            |r| Ok((position(r)?, r.get::<_, i64>(6)?)),
        )?,
        set_aside_directions: cx.query(
            "SELECT edition_id, reading_direction, orphaned_at
               FROM direction_orphan WHERE profile_id = ?1 ORDER BY edition_id",
            [profile],
            |r| Ok((direction(r)?, r.get::<_, i64>(2)?)),
        )?,
        arrivals: cx.query(
            "SELECT entry_id, added_at, missing_since FROM entry_arrival ORDER BY entry_id",
            [],
            |r| {
                Ok(Arrival {
                    entry: r.get(0)?,
                    added_at: r.get(1)?,
                    missing_since: r.get(2)?,
                })
            },
        )?,
    })
}

/// Puts back what [`export`] wrote, then lets [`set_aside_orphans`] decide what the index it
/// has just been rebuilt into still holds: a position whose volume is there is a position, one
/// whose volume is not is set aside, and one that has waited long enough is forgotten.
pub fn import(cx: &Cx<'_>, profile: &str, kept: &Kept, now: i64) -> Result<()> {
    for p in &kept.positions {
        cx.execute(
            "INSERT OR IGNORE INTO progress
               (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at)
             VALUES (?1,?2,?3,?4,?5,?6,?7)",
            rusqlite::params![
                profile,
                p.entry,
                p.edition,
                p.page,
                p.finished,
                p.times_finished,
                p.updated_at
            ],
        )?;
    }
    for d in &kept.directions {
        cx.execute(
            "INSERT OR IGNORE INTO profile_reading_choice (profile_id, edition_id, reading_direction)
             VALUES (?1,?2,?3)",
            rusqlite::params![profile, d.edition, d.reading_direction],
        )?;
    }
    for (p, at) in &kept.set_aside_positions {
        cx.execute(
            "INSERT OR IGNORE INTO progress_orphan
               (profile_id, entry_id, edition_id, page, finished, times_finished, updated_at, orphaned_at)
             VALUES (?1,?2,?3,?4,?5,?6,?7,?8)",
            rusqlite::params![
                profile,
                p.entry,
                p.edition,
                p.page,
                p.finished,
                p.times_finished,
                p.updated_at,
                at
            ],
        )?;
    }
    for (d, at) in &kept.set_aside_directions {
        cx.execute(
            "INSERT OR IGNORE INTO direction_orphan
               (profile_id, edition_id, reading_direction, orphaned_at) VALUES (?1,?2,?3,?4)",
            rusqlite::params![profile, d.edition, d.reading_direction, at],
        )?;
    }
    // The earlier arrival wins: the index this is put back into was rebuilt a moment ago and
    // dated every volume it met with today.
    for a in &kept.arrivals {
        cx.execute(
            "INSERT INTO entry_arrival (entry_id, added_at, missing_since) VALUES (?1,?2,?3)
             ON CONFLICT(entry_id) DO UPDATE SET added_at = MIN(added_at, excluded.added_at)",
            rusqlite::params![a.entry, a.added_at, a.missing_since],
        )?;
    }
    cx.execute(
        "UPDATE entry SET added_at = (SELECT added_at FROM entry_arrival WHERE entry_id = entry.id)
          WHERE id IN (SELECT entry_id FROM entry_arrival)",
        [],
    )?;
    set_aside_orphans(cx, now)?;
    Ok(())
}
