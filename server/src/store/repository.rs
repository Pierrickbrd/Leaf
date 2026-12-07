//! The read side of the API.
//!
//! A "series" in API terms is an edition — the level that carries chapters and progress.
//! Work and universe are display groupings only; they surface inside the composed name.
//!
//! The SQL is written out rather than generated: it is where the model lives, it has cost
//! tests behind it, and every shape in it was arrived at by fixing something.

use anyhow::Result;
use rusqlite::types::Value;
use rusqlite::Row;
use std::collections::HashMap;

use crate::store::naming::{file_name, Parts};
use crate::store::shapes::{
    ArcDto, ChapterDto, EntryDto, ExportedEntryDto, ExportedSeriesDto, FacetDto, FacetsDto,
    PageDto, ReadingExportDto, ReadingOrderDto, ReadingStepDto, SearchHitDto, SearchPageDto,
    SeriesDto, SeriesFilter, SeriesSort, SortDirection, UniverseDto,
};
use crate::store::text::{composed_name, gaps, nearest, search_key, tolerance};
use crate::store::{Cx, Db};

/// Where a reader stands in a series, worked out from the progress kept per volume.
///
/// Nothing started is UNREAD; every volume finished **at least once** is READ; anything
/// between is IN_PROGRESS. Written once and used three times — in the list, in the filter
/// and in the counts — so those three can never tell different stories about the same shelf.
///
/// A volume counts as started once a page has been turned or it has been finished: opening
/// a book and closing it on page zero is not reading it.
///
/// **`times_finished` and not `finished`**, because the two answer different questions.
/// `finished` says where the reader stands now, and a rewind clears it — so re-opening one
/// volume of a thirty-volume series you had finished dropped the whole series out of the
/// READ filter. Having finished a volume is something that happened, and nothing later
/// un-happens it. The per-volume mark keeps using `finished`, since a volume being re-read
/// *is* in progress: a series can be read while one of its files is not, and that is the
/// answer both were trying to give with one column.
///
/// **One profile's progress, never the table's.** Read across every profile, a volume a
/// parent had finished showed as read on the child's shelf, and the « Non lues » filter
/// hid it from the child — one reader's history passing for another's.
fn read_status(profile: &str) -> String {
    let profile = literal(profile);
    format!(
        "CASE
    WHEN (SELECT COUNT(*) FROM progress p
          WHERE p.edition_id = e.id AND p.profile_id = {profile}
            AND (p.times_finished > 0 OR p.page > 0)) = 0
         THEN 'UNREAD'
    WHEN (SELECT COUNT(*) FROM progress p
          WHERE p.edition_id = e.id AND p.profile_id = {profile} AND p.times_finished > 0)
         >= (SELECT COUNT(*) FROM entry x WHERE x.edition_id = e.id) THEN 'READ'
    ELSE 'IN_PROGRESS'
  END"
    )
}

/// The status of one file. `read_status` above answers for a whole edition — every volume
/// finished — which is not a question that can be asked of a single volume. A chapter takes
/// the status of the entry it lives in: opening a volume is opening the chapters in it.
fn file_read_status(profile: &str) -> String {
    let profile = literal(profile);
    format!(
        "CASE
    WHEN (SELECT COUNT(*) FROM progress p
          WHERE p.entry_id = search.entry_id AND p.profile_id = {profile}
            AND (p.finished = 1 OR p.page > 0)) = 0
         THEN 'UNREAD'
    WHEN (SELECT COUNT(*) FROM progress p
          WHERE p.entry_id = search.entry_id AND p.profile_id = {profile}
            AND p.finished = 1) > 0 THEN 'READ'
    ELSE 'IN_PROGRESS'
  END"
    )
}

/// A profile's id as an SQL string literal, its quotes doubled — SQLite has no other escape
/// inside one, so nothing in it can end the string early.
///
/// Written in rather than bound for the reason [`Ceiling`] is: these fragments are spliced
/// into statements whose positional parameters come from filters of varying length, some of
/// them several times over. An id is sixteen hex digits or `default`, drawn by this server;
/// the doubling is there so that safety does not depend on it staying so.
fn literal(text: &str) -> String {
    format!("'{}'", text.replace('\'', "''"))
}

fn read_facet(r: &Row) -> rusqlite::Result<FacetDto> {
    Ok(FacetDto {
        value: r.get::<_, String>(0)?.trim().to_string(),
        count: r.get(1)?,
    })
}

/// Well under SQLite's parameter ceiling, and above any page the API hands out.
const CHUNK: usize = 400;

/// The oldest a series may be rated for the caller to see it: `None` for no limit, `Some(n)`
/// for a restricted profile of `n`, who sees only the works whose `age` is known **and** at
/// most `n`. A work nobody rated has no age, and is hidden — the mistake this exists to
/// prevent is a child opening something no adult ever looked at.
///
/// Every function here that lists or reads a series, a work, an entry, a chapter, an arc or
/// a universe takes one, and the condition goes **into its query**. Filtered in Rust after
/// the fact, a page of a hundred would come back with eighty, `total` would count what the
/// page then hid, and a facet would still offer the author only hidden series carry.
///
/// The number is written into the SQL rather than bound. It is a `u8` read from the
/// profile, never text from the wire, so nothing can be injected through it; and binding it
/// would shift every positional parameter of the queries it is added to, which are built
/// from filters of varying length.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Ceiling(pub Option<u8>);

impl Ceiling {
    /// No limit: the principal, an old key, an open library — and the scanner and the write
    /// paths, which read the index for themselves and show nothing to anyone.
    pub const NONE: Ceiling = Ceiling(None);

    /// The condition on a query that already joins `work` under `work`, or nothing.
    fn on_work(&self, work: &str) -> Option<String> {
        self.0
            .map(|age| format!("{work}.age IS NOT NULL AND {work}.age <= {age}"))
    }

    /// `AND` the condition, for a query that joins `work` under `work`.
    pub(crate) fn and_work(&self, work: &str) -> String {
        self.on_work(work)
            .map(|c| format!(" AND {c}"))
            .unwrap_or_default()
    }

    /// `AND` the condition, for a query that knows only an edition's id — an entry, a
    /// chapter, a page, a row of the search index. A correlated `EXISTS` rather than a join,
    /// so the query keeps the shape and the rows it had without a ceiling.
    pub(crate) fn and_edition(&self, edition: &str) -> String {
        match self.on_work("ceiling_w") {
            None => String::new(),
            Some(condition) => format!(
                " AND EXISTS (SELECT 1 FROM edition ceiling_e
                              JOIN work ceiling_w ON ceiling_w.id = ceiling_e.work_id
                              WHERE ceiling_e.id = {edition} AND {condition})"
            ),
        }
    }
}

/// The rows of a LEFT JOIN from the thing asked for onto what it holds: no row at all when
/// the thing is not there — or not there for this caller — and one row of nothing when it is
/// there and empty. Which is how "is it there?" and "what does it hold?" are one question:
/// asked as two, each of these routes would pay a second statement on every call for the
/// rare one that answers 404.
fn held<T>(rows: Vec<Option<T>>) -> Option<Vec<T>> {
    if rows.is_empty() {
        return None;
    }
    Some(rows.into_iter().flatten().collect())
}

/// One row of such a join: `None` when the joined side is empty, which its first column
/// being NULL says.
fn joined<T>(
    r: &Row<'_>,
    map: impl Fn(&Row<'_>) -> rusqlite::Result<T>,
) -> rusqlite::Result<Option<T>> {
    if r.get_ref(0)? == rusqlite::types::ValueRef::Null {
        return Ok(None);
    }
    map(r).map(Some)
}

pub struct Repository<'a> {
    db: &'a Db,
}

/// A WHERE clause and the values it binds, built once and used by both the page and its
/// total — so the two cannot disagree about what they are counting.
struct Where {
    sql: String,
    args: Vec<Value>,
}

impl<'a> Repository<'a> {
    pub fn new(db: &'a Db) -> Self {
        Repository { db }
    }

    fn build_where(filter: &SeriesFilter, profile: &str, ceiling: &Ceiling) -> Where {
        let mut clauses: Vec<String> = Vec::new();
        let mut args: Vec<Value> = Vec::new();

        let mut keep = |column: &str, values: &[String]| {
            if values.is_empty() {
                return;
            }
            clauses.push(format!(
                "{column} COLLATE NOCASE IN ({})",
                marks(values.len())
            ));
            args.extend(values.iter().map(|v| Value::Text(v.clone())));
        };

        keep("e.id", &filter.ids);
        // The editions of one work — how "the other editions of this one" is asked for.
        keep("w.id", &filter.works);
        keep("u.name", &filter.universes);
        keep("COALESCE(e.medium, w.medium)", &filter.media);
        keep("COALESCE(e.status, w.status)", &filter.statuses);
        keep("e.language", &filter.languages);
        keep(&read_status(profile), &filter.read_statuses);
        keep("e.publisher", &filter.publishers);

        if !filter.genres.is_empty() {
            // Folded, because a genre is typed by a human somewhere: "Shônen" and "shonen"
            // are the same filter.
            clauses.push(format!(
                "EXISTS (SELECT 1 FROM work_genre g WHERE g.work_id = w.id AND g.key IN ({}))",
                marks(filter.genres.len())
            ));
            args.extend(filter.genres.iter().map(|g| Value::Text(search_key(g))));
        }
        if !filter.authors.is_empty() {
            // work.author held one string for the whole work; an author is now a row in its
            // own table, folded the same way a genre is — "Ōba" and "oba" are one filter.
            clauses.push(format!(
                "EXISTS (SELECT 1 FROM work_author a WHERE a.work_id = w.id AND a.key IN ({}))",
                marks(filter.authors.len())
            ));
            args.extend(filter.authors.iter().map(|a| Value::Text(search_key(a))));
        }
        if !filter.artists.is_empty() {
            // The facet of drawers was offered and choosing one filtered nothing.
            clauses.push(format!(
                "EXISTS (SELECT 1 FROM work_artist a WHERE a.work_id = w.id AND a.key IN ({}))",
                marks(filter.artists.len())
            ));
            args.extend(filter.artists.iter().map(|a| Value::Text(search_key(a))));
        }
        clauses.extend(ceiling.on_work("w"));

        Where {
            sql: if clauses.is_empty() {
                String::new()
            } else {
                format!("WHERE {}", clauses.join(" AND "))
            },
            args,
        }
    }

    /// How many series a filter matches, without building a single one of them.
    ///
    /// What lets a client show a page and still know what it has not asked for yet.
    pub fn count_series(
        &self,
        filter: &SeriesFilter,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<i64> {
        let w = Self::build_where(filter, profile, ceiling);
        let sql = format!(
            "SELECT COUNT(*) FROM edition e
             JOIN work w ON w.id = e.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             {}",
            w.sql
        );
        self.db.read(|cx| {
            Ok(cx
                .query_one(&sql, rusqlite::params_from_iter(w.args.iter()), |r| {
                    r.get::<_, i64>(0)
                })?
                .unwrap_or(0))
        })
    }

    /// The series, optionally narrowed, ordered and paged.
    ///
    /// Filtering happens here rather than in the client because the client would otherwise
    /// have to hold the whole library to filter it — which works at six series and stops
    /// working long before the library stops growing.
    ///
    /// `limit` of 0 asks for every match; anything else bounds what crosses the wire.
    pub fn series(
        &self,
        filter: &SeriesFilter,
        sort: SeriesSort,
        limit: i64,
        offset: i64,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<SeriesDto>> {
        self.series_ordered(
            filter,
            sort,
            sort.natural_direction(),
            limit,
            offset,
            profile,
            ceiling,
        )
    }

    /// Eight arguments since the profile and the ceiling joined the page: the shelf is now
    /// somebody's. Each is read off the request or the caller and passed through as it is.
    #[allow(clippy::too_many_arguments)]
    pub fn series_ordered(
        &self,
        filter: &SeriesFilter,
        sort: SeriesSort,
        direction: SortDirection,
        limit: i64,
        offset: i64,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<SeriesDto>> {
        let w = Self::build_where(filter, profile, ceiling);
        let read_status = read_status(profile);
        let mine = literal(profile);
        let mut args = w.args;
        let window = if limit <= 0 {
            String::new()
        } else {
            args.push(Value::Integer(limit));
            args.push(Value::Integer(offset.max(0)));
            "LIMIT ? OFFSET ?".to_string()
        };

        let sql = format!(
            "SELECT e.id, e.name AS edition, e.cover_file, COALESCE(e.status, w.status) AS status, e.volume_count,
                    e.publisher, e.language, e.collection, e.colour, e.cover_volume,
                    w.id AS work_id, w.name AS work,
                    w.declared_authors, w.declared_artists,
                    w.age_rating, COALESCE(e.summary, w.summary) AS summary, e.summary AS own_summary,
                    COALESCE(e.medium, w.medium) AS medium,
                    COALESCE(e.reading_direction, w.reading_direction) AS reading_direction,
                    rc.reading_direction AS reading_direction_chosen,
                    u.id AS universe_id, u.name AS universe,
                    {read_status} AS read_status,
                    (SELECT COUNT(*) FROM entry   x WHERE x.edition_id = e.id) AS entry_count,
                    -- A whole book, and the file to open. Guarded on holding exactly one
                    -- entry as well as on the declaration: an archive that says it is a
                    -- book while its edition holds three is not one, and a client must not
                    -- be handed one of the three as though it were the answer.
                    CASE WHEN e.one_shot = 1
                              AND (SELECT COUNT(*) FROM entry x WHERE x.edition_id = e.id) = 1
                         THEN (SELECT x.id FROM entry x WHERE x.edition_id = e.id)
                    END AS one_shot_entry,
                    -- How many of them are finished, and how far into the ones that are
                    -- not. Both in the same statement as the rest and not a question per
                    -- row: a shelf of two hundred series would be two hundred more reads
                    -- for one number, which is the shape `store/db.rs` counts statements to
                    -- make visible.
                    (SELECT COUNT(*) FROM progress p
                     WHERE p.edition_id = e.id AND p.profile_id = {mine}
                       AND p.finished = 1) AS read_entries,
                    -- Summed and not taken from the latest: a reader who left volume three
                    -- at its middle and went on to volume four is somewhere past four
                    -- volumes, and reading only the last position would put them at one.
                    -- Bounded at one apiece, because a page number past the last page is a
                    -- file that was replaced by a shorter one and not a reader who read
                    -- more of it than it holds.
                    (SELECT COALESCE(SUM(
                         CASE WHEN p.finished = 0 AND x.page_count > 0
                              THEN MIN(1.0, p.page * 1.0 / x.page_count)
                              ELSE 0 END), 0)
                     FROM progress p JOIN entry x ON x.id = p.entry_id
                     WHERE p.edition_id = e.id AND p.profile_id = {mine}) AS part_read,
                    (SELECT COUNT(*) FROM chapter c WHERE c.edition_id = e.id) AS chapter_count,
                    (SELECT COUNT(*) FROM arc     a WHERE a.edition_id = e.id) AS arc_count,
                    (SELECT MIN(x.added_at) FROM entry x WHERE x.edition_id = e.id) AS added_at,
                    (SELECT MAX(x.added_at) FROM entry x WHERE x.edition_id = e.id) AS last_added_at,
                    (SELECT MAX(p.updated_at) FROM progress p
                     WHERE p.edition_id = e.id AND p.profile_id = {mine}) AS last_read_at
             FROM edition e
             JOIN work w ON w.id = e.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             -- A join and not a subquery per row: the choice is one more column of the
             -- statement that already builds the shelf, not one more question per series.
             -- This profile's own: what anyone else chose is not on this shelf.
             LEFT JOIN profile_reading_choice rc
                    ON rc.edition_id = e.id AND rc.profile_id = {mine}
             {}
             ORDER BY {}
             {window}",
            w.sql,
            sort.sql(direction)
        );

        let rows = self.db.read(|cx| {
            cx.query(&sql, rusqlite::params_from_iter(args.iter()), |r| {
                let universe: Option<String> = r.get("universe")?;
                let work: String = r.get("work")?;
                let edition: Option<String> = r.get("edition")?;
                let colour: Option<i64> = r.get("colour")?;
                // The four collection facts, plus authors, artists, genres and tags, are
                // filled in below, once, for the whole page.
                Ok(SeriesDto {
                    id: r.get("id")?,
                    work_id: r.get("work_id")?,
                    name: composed_name(universe.as_deref(), &work, edition.as_deref()),
                    universe_id: r.get("universe_id")?,
                    one_shot_entry: r.get("one_shot_entry")?,
                    summary: r.get("summary")?,
                    own_summary: r.get("own_summary")?,
                    universe,
                    work,
                    edition,
                    author: None,
                    authors: Vec::new(),
                    artists: Vec::new(),
                    declared_authors: names(r.get("declared_authors")?),
                    declared_artists: names(r.get("declared_artists")?),
                    medium: r.get("medium")?,
                    reading_direction: r.get("reading_direction")?,
                    reading_direction_chosen: r.get("reading_direction_chosen")?,
                    cover_image: r
                        .get::<_, Option<String>>("cover_file")?
                        .is_some_and(|f| crate::scan::covers::is_own(&f)),
                    status: r.get("status")?,
                    read_status: r.get("read_status")?,
                    declared_volumes: r.get("volume_count")?,
                    owned_volumes: 0,
                    missing_volumes: Vec::new(),
                    missing_chapters: Vec::new(),
                    entry_count: r.get("entry_count")?,
                    read_entries: r.get("read_entries")?,
                    part_read: r.get("part_read")?,
                    chapter_count: r.get("chapter_count")?,
                    arc_count: r.get("arc_count")?,
                    genres: Vec::new(),
                    tags: Vec::new(),
                    age_rating: r.get("age_rating")?,
                    publisher: r.get("publisher")?,
                    collection: r.get("collection")?,
                    colour: colour.map(|c| c != 0),
                    cover_volume: r.get("cover_volume")?,
                    language: r.get("language")?,
                    added_at: r.get("added_at")?,
                    last_added_at: r.get("last_added_at")?,
                })
            })
        })?;

        if rows.is_empty() {
            return Ok(rows);
        }

        // Read in one go, after the rows and bounded by them: asking per series turned a
        // list of two hundred into two hundred and one queries, and reading the whole
        // chapter table to answer about one series was the same defect wearing the other
        // hat.
        let edition_ids: Vec<String> = rows.iter().map(|s| s.id.clone()).collect();
        let mut work_ids: Vec<String> = rows.iter().map(|s| s.work_id.clone()).collect();
        work_ids.sort();
        work_ids.dedup();

        let volumes = self.all_volume_numbers(&edition_ids)?;
        let claimed = self.claimed_volumes(&edition_ids)?;
        let chapter_gaps = self.missing_chapters(&edition_ids)?;
        let genres = self.genres_of(&work_ids)?;
        let authors = self.authors_of(&work_ids)?;
        let artists = self.artists_of(&work_ids)?;
        let tags = self.tags_of(&work_ids)?;

        Ok(rows
            .into_iter()
            .map(|mut s| {
                let owned = volumes.get(&s.id).cloned().unwrap_or_default();
                let none = Vec::new();
                s.missing_volumes = gaps(
                    &owned,
                    s.declared_volumes,
                    claimed.get(&s.id).unwrap_or(&none),
                );
                s.owned_volumes = owned.len() as i64;
                s.missing_chapters = chapter_gaps.get(&s.id).cloned().unwrap_or_default();
                s.genres = genres.get(&s.work_id).cloned().unwrap_or_default();
                s.authors = authors.get(&s.work_id).cloned().unwrap_or_default();
                s.artists = artists.get(&s.work_id).cloned().unwrap_or_default();
                s.tags = tags.get(&s.work_id).cloned().unwrap_or_default();
                // Kept for a client that has not been rebuilt: the writers, joined, the way
                // the single free-typed `author` string used to read.
                s.author = (!s.authors.is_empty()).then(|| s.authors.join(", "));
                s
            })
            .collect())
    }

    /// One series, asked for by id.
    ///
    /// Reached through the filter rather than by building every series and throwing all but
    /// one away — which is what this used to do, so opening a single series cost exactly as
    /// much as listing the whole library.
    pub fn one_series(
        &self,
        id: &str,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<Option<SeriesDto>> {
        Ok(self
            .series(
                &SeriesFilter::of(id),
                SeriesSort::Name,
                0,
                0,
                profile,
                ceiling,
            )?
            .into_iter()
            .next())
    }

    /// Remembers the way a profile chose to read an edition, or forgets it on `None`.
    ///
    /// Its own: another profile's choice for the same edition is neither read nor touched.
    /// `false` when the edition does not exist, so the route can say 404 instead of writing
    /// a row nothing points at. Forgetting is deleting: the absence of a row already means
    /// "by default", and a row holding a null would be a second way to say it.
    pub fn choose_reading_direction(
        &self,
        profile_id: &str,
        edition_id: &str,
        chosen: Option<&str>,
    ) -> Result<bool> {
        self.db.write(|cx| {
            cx.wrote_reading_of(profile_id);
            let exists = cx
                .query_one("SELECT 1 FROM edition WHERE id = ?1", [edition_id], |r| {
                    r.get::<_, i64>(0)
                })?
                .is_some();
            if !exists {
                return Ok(false);
            }
            match chosen {
                Some(direction) => cx.execute(
                    "INSERT INTO profile_reading_choice (profile_id, edition_id, reading_direction)
                     VALUES (?1, ?2, ?3)
                     ON CONFLICT(profile_id, edition_id)
                     DO UPDATE SET reading_direction = excluded.reading_direction",
                    (profile_id, edition_id, direction),
                )?,
                None => cx.execute(
                    "DELETE FROM profile_reading_choice WHERE profile_id = ?1 AND edition_id = ?2",
                    (profile_id, edition_id),
                )?,
            };
            Ok(true)
        })
    }

    /// The editions a filter admits — the set a search is then confined to.
    pub fn editions_matching(
        &self,
        filter: &SeriesFilter,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<String>> {
        let w = Self::build_where(filter, profile, ceiling);
        let sql = format!(
            "SELECT e.id FROM edition e
             JOIN work w ON w.id = e.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             {}",
            w.sql
        );
        self.db.read(|cx| {
            cx.query(&sql, rusqlite::params_from_iter(w.args.iter()), |r| {
                r.get::<_, String>(0)
            })
        })
    }

    /// The volumes loose chapters say they came from, per edition.
    fn claimed_volumes(&self, ids: &[String]) -> Result<Grouped<f64>> {
        self.grouped(ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT DISTINCT edition_id, volume FROM chapter
                     WHERE volume IS NOT NULL AND edition_id IN ({})",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, f64>(1)?)),
            )
        })
    }

    /// The chapters missing from the sequence, per edition.
    ///
    /// Once a volume can arrive as loose chapters, a gap has two granularities. A volume is
    /// only absent when neither it nor its chapters are here; and the chapters count
    /// themselves — 683, 684, 685, 687 says the 686 is missing, and says it without knowing
    /// anything about volumes.
    ///
    /// A false gap here is worth having: it means a volume you own declares no chapter
    /// markers, which is something to fix rather than to hide.
    fn missing_chapters(&self, ids: &[String]) -> Result<Grouped<f64>> {
        let numbers = self.grouped(ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT edition_id, number FROM chapter
                     WHERE number IS NOT NULL AND edition_id IN ({})",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, f64>(1)?)),
            )
        })?;
        Ok(numbers
            .into_iter()
            .map(|(id, values)| {
                let missing = gaps(&values, None, &[]);
                (id, missing)
            })
            .collect())
    }

    fn all_volume_numbers(&self, ids: &[String]) -> Result<Grouped<f64>> {
        let mut found = self.grouped(ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT edition_id, volume_number FROM entry
                     WHERE type = 'VOLUME' AND volume_number IS NOT NULL AND edition_id IN ({})",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, f64>(1)?)),
            )
        })?;
        for values in found.values_mut() {
            values.sort_by(|a, b| a.partial_cmp(b).expect("volume numbers are never NaN"));
        }
        Ok(found)
    }

    /// The genres of several works at once, from the table that also filters them.
    ///
    /// They used to be read from `work.genres`, a comma-joined copy kept beside this table:
    /// two records of one fact, and the copy was the one that showed. It went wrong exactly
    /// where you would expect — genres inherited from a ComicInfo reached the column and not
    /// the table, so they were displayed and could not be filtered on.
    ///
    /// Alphabetical, because a set has no order of its own once it is rows.
    fn genres_of(&self, work_ids: &[String]) -> Result<Grouped<String>> {
        self.grouped(work_ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT work_id, name FROM work_genre WHERE work_id IN ({}) ORDER BY name",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)),
            )
        })
    }

    /// The writers of several works at once, the same shape as [`Self::genres_of`] and for
    /// the same reason: one query for the whole page, not one per series.
    fn authors_of(&self, work_ids: &[String]) -> Result<Grouped<String>> {
        self.grouped(work_ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT work_id, name FROM work_author WHERE work_id IN ({}) ORDER BY name",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)),
            )
        })
    }

    /// The illustrators, the same way.
    fn artists_of(&self, work_ids: &[String]) -> Result<Grouped<String>> {
        self.grouped(work_ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT work_id, name FROM work_artist WHERE work_id IN ({}) ORDER BY name",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)),
            )
        })
    }

    /// The tags, beside genres and never merged into them.
    fn tags_of(&self, work_ids: &[String]) -> Result<Grouped<String>> {
        self.grouped(work_ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT work_id, name FROM work_tag WHERE work_id IN ({}) ORDER BY name",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)),
            )
        })
    }

    /// Runs a lookup for a list of ids and groups what comes back by that id.
    ///
    /// In chunks, because the list is a page of results and a statement carries a bounded
    /// number of parameters — a page of five hundred is fine, "give me everything" is not.
    fn grouped<T, F>(&self, ids: &[String], query: F) -> Result<Grouped<T>>
    where
        F: Fn(&Cx<'_>, &[String]) -> Result<Vec<(String, T)>>,
    {
        if ids.is_empty() {
            return Ok(Grouped::new());
        }
        self.db.read(|cx| {
            let mut out: Grouped<T> = Grouped::new();
            for part in ids.chunks(CHUNK) {
                for (key, value) in query(cx, part)? {
                    out.entry(key).or_default().push(value);
                }
            }
            Ok(out)
        })
    }

    // ------------------------------------------------------------------ facets

    /// The values worth offering as filters, each with the number of series behind it.
    ///
    /// Counted by the database rather than by building every series and grouping them in
    /// memory: a filter menu is asked for on every visit to the browsing screen, and it has
    /// no business reading the whole library to say that four series are science fiction.
    ///
    /// The expressions are the ones [`Repository::series`] filters on, COALESCE included, so
    /// a value can never be offered that the filter would then fail to match.
    /// Every universe, with the number of ways through it it declares.
    ///
    /// Under a ceiling, a universe is there only if one of its works can be seen, and an
    /// order counts only if one of its steps can: « Nuit » holding nothing but a series for
    /// adults is not a shelf to show a child empty, it is a name that says what is behind it.
    pub fn universes(&self, ceiling: &Ceiling) -> Result<Vec<UniverseDto>> {
        let sql = format!(
            "SELECT u.id, u.name,
                    (SELECT COUNT(*) FROM reading_order o
                     WHERE o.universe_id = u.id{orders}) AS order_count
             FROM universe u
             {universes}
             ORDER BY u.name COLLATE LEAF ASC, u.id ASC",
            orders = Self::visible_order(ceiling),
            universes = Self::visible_universe(ceiling, "WHERE"),
        );
        self.db.read(|cx| {
            cx.query(&sql, [], |r| {
                Ok(UniverseDto {
                    id: r.get("id")?,
                    name: r.get("name")?,
                    order_count: r.get("order_count")?,
                })
            })
        })
    }

    /// The orders of one universe, with their steps.
    ///
    /// Two queries whatever the answer holds, and never one per order: a universe with eight
    /// ways through it is the case this exists for, and asking per order is how a list that
    /// works on one becomes a list that crawls on eight.
    ///
    /// `None` for a universe that is not there, or that holds nothing the caller may see —
    /// the same answer, so a 404 says nothing about which. A universe that is there and
    /// declares no order is `Some` of nothing: the ordinary case, and true.
    pub fn orders_of_universe(
        &self,
        universe_id: &str,
        ceiling: &Ceiling,
    ) -> Result<Option<Vec<ReadingOrderDto>>> {
        let sql = format!(
            "SELECT o.id, o.declared_id, o.name, o.is_default
             FROM universe u
             LEFT JOIN reading_order o ON o.universe_id = u.id{orders}
             WHERE u.id = ?1{universe}
             ORDER BY o.position",
            orders = Self::visible_order(ceiling),
            universe = Self::visible_universe(ceiling, "AND"),
        );
        let orders = self.db.read(|cx| {
            cx.query(&sql, [universe_id], |r| {
                joined(r, |r| {
                    Ok((
                        r.get::<_, String>("id")?,
                        ReadingOrderDto {
                            id: r.get("declared_id")?,
                            name: r.get("name")?,
                            default: r.get::<_, i64>("is_default")? != 0,
                            steps: Vec::new(),
                        },
                    ))
                })
            })
        })?;
        let Some(orders) = held(orders) else {
            return Ok(None);
        };
        if orders.is_empty() {
            return Ok(Some(Vec::new()));
        }

        let sql = format!(
            "SELECT s.order_id, s.work_id, w.name AS work, s.unit,
                    s.edition_id, e.name AS edition, e.id AS series_id,
                    s.from_number, s.to_number
             FROM reading_order_step s
             JOIN reading_order o ON o.id = s.order_id
             JOIN work w ON w.id = s.work_id
             LEFT JOIN edition e ON e.id = s.edition_id
             WHERE o.universe_id = ?1{}
             ORDER BY s.order_id, s.position",
            ceiling.and_work("w")
        );
        let steps: Vec<(String, ReadingStepDto)> = self.db.read(|cx| {
            cx.query(&sql, [universe_id], |r| {
                let edition: Option<String> = r.get("edition")?;
                Ok((
                    r.get::<_, String>("order_id")?,
                    ReadingStepDto {
                        work_id: r.get("work_id")?,
                        work: r.get("work")?,
                        unit: r.get("unit")?,
                        series_id: r.get("series_id")?,
                        // An implicit edition carries no name of its own, so the work's
                        // is what a reader would call it.
                        series: match (r.get::<_, Option<String>>("series_id")?, edition) {
                            (Some(_), Some(name)) => Some(name),
                            (Some(_), None) => Some(r.get("work")?),
                            (None, _) => None,
                        },
                        from: r.get("from_number")?,
                        to: r.get("to_number")?,
                    },
                ))
            })
        })?;

        let mut by_order: HashMap<String, Vec<ReadingStepDto>> = HashMap::new();
        for (order_id, step) in steps {
            by_order.entry(order_id).or_default().push(step);
        }
        Ok(Some(
            orders
                .into_iter()
                .map(|(row_id, mut order)| {
                    order.steps = by_order.remove(&row_id).unwrap_or_default();
                    order
                })
                .collect(),
        ))
    }

    /// `AND` an order holding at least one step the caller may see, for a query naming the
    /// order `o` — or nothing, without a ceiling, where an order counts as it always did.
    fn visible_order(ceiling: &Ceiling) -> String {
        match ceiling.on_work("ow") {
            None => String::new(),
            Some(condition) => format!(
                " AND EXISTS (SELECT 1 FROM reading_order_step os
                              JOIN work ow ON ow.id = os.work_id
                              WHERE os.order_id = o.id AND {condition})"
            ),
        }
    }

    /// The universe `u` holding at least one work the caller may see, after `joiner`.
    fn visible_universe(ceiling: &Ceiling, joiner: &str) -> String {
        match ceiling.on_work("uw") {
            None => String::new(),
            Some(condition) => format!(
                " {joiner} EXISTS (SELECT 1 FROM work uw
                                   WHERE uw.universe_id = u.id AND {condition})"
            ),
        }
    }

    /// Under a ceiling, counted over what the caller may see: a value only hidden series
    /// carry is not offered, since offering « Bastien » to a child is saying that the
    /// library holds something by him.
    pub fn facets(&self, profile: &str, ceiling: &Ceiling) -> Result<FacetsDto> {
        Ok(FacetsDto {
            read_statuses: self.facet(&read_status(profile), ceiling)?,
            universes: self.facet("u.name", ceiling)?,
            authors: self.name_facet("work_author", ceiling)?,
            genres: self.name_facet("work_genre", ceiling)?,
            media: self.facet("COALESCE(e.medium, w.medium)", ceiling)?,
            statuses: self.facet("COALESCE(e.status, w.status)", ceiling)?,
            languages: self.facet("e.language", ceiling)?,
            publishers: self.facet("e.publisher", ceiling)?,
            tags: self.name_facet("work_tag", ceiling)?,
            artists: self.name_facet("work_artist", ceiling)?,
            collections: self.facet("e.collection", ceiling)?,
        })
    }

    /// The same axes, counted over files rather than over series.
    ///
    /// A row of pills above a list of sixty files that says « Non lues 5 » is counting
    /// something else than what is under it — five *series*, where the reader is looking at
    /// files and about to filter files. The count a pill shows has to be the number of rows
    /// that pill would leave.
    ///
    /// Every axis, so that a panel offering eight of them can be opened in the files scope
    /// and show the same word with the same number as the row above it. Counting only two
    /// here made « Non lues » read 5 in one place and 59 in the other, on one screen.
    pub fn file_facets(&self, query: &str, profile: &str, ceiling: &Ceiling) -> Result<FacetsDto> {
        const UNIVERSE: &str = "LEFT JOIN universe u ON u.id = w.universe_id";
        let c = ceiling;
        Ok(FacetsDto {
            read_statuses: self.file_facet(&file_read_status(profile), "", query, c)?,
            media: self.file_facet("COALESCE(e.medium, w.medium)", "", query, c)?,
            universes: self.file_facet("u.name", UNIVERSE, query, c)?,
            statuses: self.file_facet("COALESCE(e.status, w.status)", "", query, c)?,
            languages: self.file_facet("e.language", "", query, c)?,
            publishers: self.file_facet("e.publisher", "", query, c)?,
            authors: self.file_name_facet("work_author", query, c)?,
            genres: self.file_name_facet("work_genre", query, c)?,
            ..FacetsDto::default()
        })
    }

    /// Authors and genres live one row per name, so they are counted through their own table
    /// and grouped on the folded key — « Shônen » and « shonen » are one genre. Shown under
    /// the spelling the files use, which is what `MIN(name)` picks.
    fn file_name_facet(
        &self,
        table: &str,
        query: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<FacetDto>> {
        self.count_files(
            "MIN(t.name)",
            &format!("JOIN {table} t ON t.work_id = w.id"),
            "GROUP BY t.key",
            query,
            ceiling,
        )
    }

    /// The `AND search MATCH ?` a query adds, and the expression it binds — or neither, when
    /// nothing is being searched for and the count is over every file there is.
    fn file_narrowing(query: &str) -> (String, Option<String>) {
        // The same expression the list is built from, so the two cannot disagree.
        let terms = search_terms(query);
        let wanted = (!terms.is_empty()).then(|| match_expression(&terms));
        let narrowed = if wanted.is_none() {
            String::new()
        } else {
            "AND search MATCH ?".to_string()
        };
        (narrowed, wanted)
    }

    fn file_facet(
        &self,
        expression: &str,
        join: &str,
        query: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<FacetDto>> {
        // A file is an ENTRY or a CHAPTER; an EDITION hit is the series itself and is
        // counted by the other row. Both kinds carry the entry they live in, which is what
        // makes a chapter's read status the status of the volume holding it.
        self.count_files(
            expression,
            join,
            &format!("AND TRIM(COALESCE({expression}, '')) <> '' GROUP BY value"),
            query,
            ceiling,
        )
    }

    /// Files counted by `value`, the query both kinds of facet share: `select` names the
    /// value, `join` reaches it, `group` ends the WHERE and groups. Most frequent first.
    fn count_files(
        &self,
        select: &str,
        join: &str,
        group: &str,
        query: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<FacetDto>> {
        let (narrowed, wanted) = Self::file_narrowing(query);
        let visible = ceiling.and_work("w");
        let sql = format!(
            "SELECT {select} AS value, COUNT(*) AS n
             FROM search
             JOIN edition e ON e.id = search.edition_id
             JOIN work w ON w.id = e.work_id
             {join}
             WHERE search.kind IN ('ENTRY', 'CHAPTER') {narrowed}{visible}
             {group}
             ORDER BY n DESC, LOWER(value)"
        );
        self.db.read(|cx| {
            let rows = match wanted.as_deref() {
                None => cx.query(&sql, [], read_facet)?,
                Some(expression) => cx.query(&sql, [expression], read_facet)?,
            };
            Ok(rows)
        })
    }

    fn facet(&self, expression: &str, ceiling: &Ceiling) -> Result<Vec<FacetDto>> {
        let visible = ceiling.and_work("w");
        let sql = format!(
            "SELECT {expression} AS value, COUNT(*) AS n
             FROM edition e
             JOIN work w ON w.id = e.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             WHERE TRIM(COALESCE({expression}, '')) <> ''{visible}
             GROUP BY value
             ORDER BY n DESC, LOWER(value)"
        );
        self.db.read(|cx| {
            cx.query(&sql, [], |r| {
                Ok(FacetDto {
                    value: r.get::<_, String>(0)?.trim().to_string(),
                    count: r.get(1)?,
                })
            })
        })
    }

    /// Authors and genres, grouped on the folded key and shown under the spelling the files
    /// use. One function for both tables: they were two copies of the same statement, and
    /// the ceiling would have had to be remembered in each.
    fn name_facet(&self, table: &str, ceiling: &Ceiling) -> Result<Vec<FacetDto>> {
        let visible = ceiling.and_work("w");
        let sql = format!(
            "SELECT MIN(t.name) AS value, COUNT(*) AS n
             FROM {table} t
             JOIN edition e ON e.work_id = t.work_id
             JOIN work w ON w.id = t.work_id
             WHERE 1 = 1{visible}
             GROUP BY t.key
             ORDER BY n DESC, LOWER(value)"
        );
        self.db.read(|cx| cx.query(&sql, [], read_facet))
    }

    // ----------------------------------------------------------------- entries

    /// Ordered by sort key: the first chapter's number, otherwise the volume number.
    ///
    /// `None` when the series is not there for this caller, `Some` of nothing when it is and
    /// holds nothing yet. The same split runs through every reader below: a hidden series
    /// answers what an absent one does, a 404, and an empty one answers `[]`.
    pub fn entries(&self, edition_id: &str, ceiling: &Ceiling) -> Result<Option<Vec<EntryDto>>> {
        let sql = format!(
            "SELECT x.id AS present, x.*,
                    (SELECT COUNT(*) FROM chapter c WHERE c.entry_id = x.id) AS chapter_count,
                    {NAMING}, {}, {}
             FROM edition ed
             JOIN work w ON w.id = ed.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             LEFT JOIN entry x ON x.edition_id = ed.id
             WHERE ed.id = ?1{}
             ORDER BY x.sort_key, x.file",
            credits_of("x"),
            opening_of("x"),
            ceiling.and_work("w")
        );
        let rows = self
            .db
            .read(|cx| cx.query(&sql, [edition_id], |r| joined(r, to_entry)))?;
        Ok(held(rows))
    }

    /// Every series the caller may see with each of its files and the profile's place in it,
    /// in one statement however large the library: a statement per series is the cost that
    /// only shows on a library nobody tested.
    pub fn reading_export(
        &self,
        profile: &str,
        ceiling: &Ceiling,
        exported_at: i64,
    ) -> Result<ReadingExportDto> {
        let mine = literal(profile);
        let sql = format!(
            "SELECT ed.id, w.name, ed.name, u.name,
                    x.id, x.type, x.volume_number, x.title, x.page_count,
                    p.page, p.finished, p.times_finished, p.updated_at
             FROM edition ed
             JOIN work w ON w.id = ed.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             LEFT JOIN entry x ON x.edition_id = ed.id
             LEFT JOIN progress p ON p.entry_id = x.id AND p.profile_id = {mine}
             WHERE 1 = 1{}
             ORDER BY LOWER(w.name), LOWER(COALESCE(ed.name, '')), ed.id, x.sort_key, x.file",
            ceiling.and_work("w")
        );
        let rows = self.db.read(|cx| {
            cx.query(&sql, [], |r| {
                let entry = if r.get_ref(4)? == rusqlite::types::ValueRef::Null {
                    None
                } else {
                    let page = r.get::<_, Option<i64>>(9)?.unwrap_or(0);
                    let finished = r.get::<_, Option<bool>>(10)?.unwrap_or(false);
                    Some(ExportedEntryDto {
                        id: r.get(4)?,
                        kind: r.get(5)?,
                        number: r.get(6)?,
                        title: r.get(7)?,
                        page_count: r.get(8)?,
                        read_status: if finished {
                            "READ"
                        } else if page > 0 {
                            "IN_PROGRESS"
                        } else {
                            "UNREAD"
                        },
                        page,
                        times_finished: r.get::<_, Option<i64>>(11)?.unwrap_or(0),
                        updated_at: r.get(12)?,
                    })
                };
                Ok((
                    ExportedSeriesDto {
                        id: r.get(0)?,
                        work: r.get(1)?,
                        edition: r.get(2)?,
                        universe: r.get(3)?,
                        entries: Vec::new(),
                    },
                    entry,
                ))
            })
        })?;
        let mut series: Vec<ExportedSeriesDto> = Vec::new();
        for (head, entry) in rows {
            if series.last().map(|s| &s.id) != Some(&head.id) {
                series.push(head);
            }
            if let (Some(entry), Some(last)) = (entry, series.last_mut()) {
                last.entries.push(entry);
            }
        }
        Ok(ReadingExportDto {
            exported_at,
            series,
        })
    }

    /// The name a copy of one entry is offered under, for the download itself.
    pub fn download_name(&self, id: &str, ceiling: &Ceiling) -> Result<Option<String>> {
        Ok(self.entry(id, ceiling)?.map(|one| one.download_name))
    }

    pub fn entry(&self, id: &str, ceiling: &Ceiling) -> Result<Option<EntryDto>> {
        let sql = format!(
            "SELECT e.*, (SELECT COUNT(*) FROM chapter c WHERE c.entry_id = e.id) AS chapter_count,
                    {NAMING}, {}, {}
             FROM entry e
             JOIN edition ed ON ed.id = e.edition_id
             JOIN work w ON w.id = ed.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             WHERE e.id = ?1{}",
            credits_of("e"),
            opening_of("e"),
            ceiling.and_edition("e.edition_id")
        );
        self.db.read(|cx| cx.query_one(&sql, [id], to_entry))
    }

    /// A volume's markers, in reading order.
    pub fn chapters_of_entry(
        &self,
        entry_id: &str,
        ceiling: &Ceiling,
    ) -> Result<Option<Vec<ChapterDto>>> {
        let sql = format!(
            "SELECT c.id AS present, c.*
             FROM entry x
             LEFT JOIN chapter c ON c.entry_id = x.id
             WHERE x.id = ?1{}
             ORDER BY c.position",
            ceiling.and_edition("x.edition_id")
        );
        let rows = self
            .db
            .read(|cx| cx.query(&sql, [entry_id], |r| joined(r, to_chapter)))?;
        Ok(held(rows))
    }

    /// The whole edition sequence, volumes and standalone chapters alike.
    pub fn chapters_of_edition(
        &self,
        edition_id: &str,
        ceiling: &Ceiling,
    ) -> Result<Option<Vec<ChapterDto>>> {
        let sql = format!(
            "SELECT c.id AS present, c.*
             FROM edition ed
             JOIN work w ON w.id = ed.work_id
             LEFT JOIN chapter c ON c.edition_id = ed.id
             WHERE ed.id = ?1{}
             ORDER BY c.position",
            ceiling.and_work("w")
        );
        let rows = self
            .db
            .read(|cx| cx.query(&sql, [edition_id], |r| joined(r, to_chapter)))?;
        Ok(held(rows))
    }

    pub fn arcs(&self, edition_id: &str, ceiling: &Ceiling) -> Result<Option<Vec<ArcDto>>> {
        let sql = format!(
            "SELECT a.id AS present, a.*
             FROM edition ed
             JOIN work w ON w.id = ed.work_id
             LEFT JOIN arc a ON a.edition_id = ed.id
             WHERE ed.id = ?1{}
             ORDER BY a.position",
            ceiling.and_work("w")
        );
        let rows = self.db.read(|cx| {
            cx.query(&sql, [edition_id], |r| {
                joined(r, |r| {
                    Ok(ArcDto {
                        id: r.get("id")?,
                        parent_id: r.get("parent_id")?,
                        name: r.get("name")?,
                        unit: r.get("unit")?,
                        from: r.get("from_number")?,
                        to: r.get("to_number")?,
                        position: r.get("position")?,
                    })
                })
            })
        })?;
        Ok(held(rows))
    }

    pub fn pages(&self, entry_id: &str, ceiling: &Ceiling) -> Result<Option<Vec<PageDto>>> {
        let sql = format!(
            "SELECT p.number AS present, p.*
             FROM entry x
             LEFT JOIN page p ON p.entry_id = x.id
             WHERE x.id = ?1{}
             ORDER BY p.number",
            ceiling.and_edition("x.edition_id")
        );
        let rows = self.db.read(|cx| {
            cx.query(&sql, [entry_id], |r| {
                joined(r, |r| {
                    let width: Option<i64> = r.get("width")?;
                    let height: Option<i64> = r.get("height")?;
                    Ok(PageDto {
                        number: r.get("number")?,
                        name: r.get("entry_name")?,
                        media_type: r.get("media_type")?,
                        width,
                        height,
                        size: r.get("size")?,
                        spread: matches!((width, height), (Some(w), Some(h)) if w > h),
                    })
                })
            })
        })?;
        Ok(held(rows))
    }

    /// The work folder a series belongs to, so a rescan can be aimed at it rather than at
    /// the whole library.
    pub fn work_folder_of_series(&self, edition_id: &str) -> Result<Option<String>> {
        self.db.read(|cx| {
            cx.query_one(
                "SELECT w.path FROM edition e JOIN work w ON w.id = e.work_id WHERE e.id = ?1",
                [edition_id],
                |r| r.get::<_, String>(0),
            )
        })
    }

    /// Same, from an entry.
    pub fn work_folder_of_entry(&self, entry_id: &str) -> Result<Option<String>> {
        self.db.read(|cx| {
            cx.query_one(
                "SELECT w.path FROM entry x
                 JOIN edition e ON e.id = x.edition_id
                 JOIN work w ON w.id = e.work_id
                 WHERE x.id = ?1",
                [entry_id],
                |r| r.get::<_, String>(0),
            )
        })
    }

    pub fn entry_path(&self, id: &str, ceiling: &Ceiling) -> Result<Option<String>> {
        let sql = format!(
            "SELECT x.file FROM entry x WHERE x.id = ?1{}",
            ceiling.and_edition("x.edition_id")
        );
        self.db
            .read(|cx| cx.query_one(&sql, [id], |r| r.get::<_, String>(0)))
    }

    /// Every series' display name, in one query.
    ///
    /// Read once by the search rather than inside the row mapper: as a computed property
    /// this ran the whole series query again for every single hit.
    pub fn series_names(
        &self,
        ceiling: &Ceiling,
    ) -> Result<std::collections::HashMap<String, String>> {
        let sql = format!(
            "SELECT e.id, e.name AS edition, w.name AS work, u.name AS universe
             FROM edition e
             JOIN work w ON w.id = e.work_id
             LEFT JOIN universe u ON u.id = w.universe_id
             WHERE 1 = 1{}",
            ceiling.and_work("w")
        );
        self.db.read(|cx| {
            let rows = cx.query(&sql, [], |r| {
                let universe: Option<String> = r.get("universe")?;
                let work: String = r.get("work")?;
                let edition: Option<String> = r.get("edition")?;
                Ok((
                    r.get::<_, String>("id")?,
                    composed_name(universe.as_deref(), &work, edition.as_deref()),
                ))
            })?;
            Ok(rows.into_iter().collect())
        })
    }
}

type Grouped<T> = std::collections::HashMap<String, Vec<T>>;

/// The columns `to_entry` needs to name a copy, read in the same statement as the entry: a
/// separate question per entry would cost the list one more for each of its rows.
const NAMING: &str = "u.name AS n_universe, w.name AS n_work, ed.name AS n_edition,
                    (SELECT COUNT(*) FROM edition s WHERE s.work_id = w.id) AS n_editions";

/// Who wrote and who drew the entry under `alias`, read in the statement that reads it, in
/// the order the scan met them. A question per volume would make the list of a hundred
/// volumes a hundred questions longer than the list of two.
fn credits_of(alias: &str) -> String {
    let list = |table: &str| {
        format!(
            "(SELECT json_group_array(name) FROM
                (SELECT name FROM {table} WHERE entry_id = {alias}.id ORDER BY rowid))"
        )
    };
    format!(
        "{} AS c_authors, {} AS c_artists",
        list("entry_author"),
        list("entry_artist")
    )
}

/// The name the first page of the entry under `alias` has inside its archive, read in the
/// statement that reads it: whether the volume has a cover of its own is written in it
/// (`archive::opens_without_cover`), and a list asking that once per volume would ask a
/// hundred times for a hundred volumes.
fn opening_of(alias: &str) -> String {
    format!(
        "(SELECT p.entry_name FROM page p WHERE p.entry_id = {alias}.id AND p.number = 0)
            AS first_page_name"
    )
}

/// A list of names kept as JSON — a series' declared default, or a volume's credits.
/// Nothing, or something unreadable, is nobody.
fn names(json: Option<String>) -> Vec<String> {
    json.and_then(|j| serde_json::from_str(&j).ok())
        .unwrap_or_default()
}

fn to_entry(r: &Row<'_>) -> rusqlite::Result<EntryDto> {
    let file: String = r.get("file")?;
    Ok(EntryDto {
        id: r.get("id")?,
        kind: r.get("type")?,
        number: r.get("volume_number")?,
        title: r.get("title")?,
        sort_key: r.get("sort_key")?,
        page_count: r.get("page_count")?,
        chapter_count: r.get("chapter_count")?,
        // The file name alone, never a path: the client has no use for where it sits on
        // this machine, and it is not a thing to hand out. Cut by the system's own separators:
        // on Windows, cut at `/`, it was the whole path `C:\Users\…` that went out.
        file: std::path::Path::new(&file)
            .file_name()
            .map_or_else(|| file.clone(), |n| n.to_string_lossy().into_owned()),
        download_name: {
            let universe: Option<String> = r.get("n_universe")?;
            let work: String = r.get("n_work")?;
            let edition: Option<String> = r.get("n_edition")?;
            let number: Option<f64> = r.get("volume_number")?;
            let title: Option<String> = r.get("title")?;
            let kind: String = r.get("type")?;
            file_name(&Parts {
                universe: universe.as_deref(),
                work: &work,
                edition: edition.as_deref(),
                editions: r.get("n_editions")?,
                chapter: kind == "CHAPTER",
                number,
                title: title.as_deref(),
                file: &file,
            })
        },
        size: r.get("size")?,
        isbn: r.get("isbn")?,
        published_on: r.get("published_on")?,
        summary: r.get("summary")?,
        added_at: r.get("added_at")?,
        own_cover: r.get::<_, Option<String>>("cover_file")?.is_some(),
        cover_image: r
            .get::<_, Option<String>>("cover_file")?
            .is_some_and(|f| crate::scan::covers::is_own(&f)),
        cover_page: r.get("cover_page")?,
        // What `/entries/{id}/cover` does with the same three columns: nothing chosen and
        // a first page numbered `001` is the series' cover, shown in this volume's place.
        borrowed_cover: r.get::<_, Option<i64>>("cover_page")?.is_none()
            && r.get::<_, Option<String>>("cover_file")?.is_none()
            && crate::archive::opens_without_cover(
                r.get::<_, Option<String>>("first_page_name")?.as_deref(),
            ),
        authors: names(r.get("c_authors")?),
        artists: names(r.get("c_artists")?),
        authors_inherited: r.get("authors_inherited")?,
        artists_inherited: r.get("artists_inherited")?,
    })
}

fn to_chapter(r: &Row<'_>) -> rusqlite::Result<ChapterDto> {
    Ok(ChapterDto {
        id: r.get("id")?,
        raw: r.get("raw")?,
        label: r.get("label")?,
        number: r.get("number")?,
        title: r.get("title")?,
        kind: r.get("kind")?,
        position: r.get("position")?,
        start_page: r.get("start_page")?,
        entry_id: r.get("entry_id")?,
    })
}

/// As many placeholders as there are values, which is the only safe way to write an IN.
pub fn marks(count: usize) -> String {
    std::iter::repeat_n("?", count)
        .collect::<Vec<_>>()
        .join(",")
}

/// The most hits one page of a search holds. The routes allow as many as a page of anything else
/// (500); this stopped at 200, and a request for more was answered with 200 and a `size` that
/// said so, a page short of what it had been told it would get.
pub const MOST_SEARCH_PAGE: i64 = 500;

/// The three things a search can answer with. A universe and a work are not among them.
const KINDS: [&str; 3] = ["EDITION", "ENTRY", "CHAPTER"];

/// The FTS expression a typed query becomes: every folded term, each matched as a prefix,
/// and all of them required.
///
/// Shared, because it was written twice and the two spellings disagreed: the list matched
/// `"a"*` and found sixty files while the pills above it matched `a` and counted eleven. A
/// count that describes a different population than the rows under it is worse than none.
fn search_terms(query: &str) -> Vec<String> {
    search_key(query)
        .split(' ')
        .filter(|t| !t.is_empty())
        .map(str::to_string)
        .collect()
}

fn match_expression(terms: &[String]) -> String {
    terms
        .iter()
        .map(|t| format!("\"{t}\"*"))
        .collect::<Vec<_>>()
        .join(" AND ")
}

/// `search.name` and not `search.label`: the index already stores the folded spelling of
/// each row's own name, and `COLLATE NOCASE` only knows ASCII. Ordered by the raw label, « À
/// la verticale » and « Âmes sœurs » sorted *after* Z — so an alphabet ran A, B, …, Z, À, Â,
/// and turned round it opened on the accents. A French library cannot have an alphabet that
/// puts a fifth of its titles past the end.
fn search_order(sort: SeriesSort, direction: SortDirection, profile: &str) -> String {
    let way = direction.sql();
    // Only the leading value reverses; ties keep their stable alphabetical order.
    let value = match sort {
        // A file carries its own arrival; an edition borrows its latest entry's.
        SeriesSort::Added => "COALESCE(entry.added_at, (SELECT MAX(x.added_at) FROM entry x \
             WHERE x.edition_id = search.edition_id), 0)"
            .to_string(),
        // The caller's last reading, as on the shelf: another profile's evening is not when
        // this one last opened the series.
        SeriesSort::Read => format!(
            "COALESCE((SELECT MAX(p.updated_at) FROM progress p \
             WHERE p.edition_id = search.edition_id AND p.profile_id = {}), 0)",
            literal(profile)
        ),
        SeriesSort::Volumes => {
            "(SELECT COUNT(*) FROM entry x WHERE x.edition_id = search.edition_id)".to_string()
        }
        SeriesSort::Name => {
            return format!("search.name {way}, search.kind {way}, search.ref {way}");
        }
    };
    format!("{value} {way}, search.name ASC, search.kind ASC, search.ref ASC")
}

impl Repository<'_> {
    /// Find something by name.
    ///
    /// Every term has to appear, as a word or as the start of one, and results come back by
    /// relevance rather than by an arbitrary order.
    ///
    /// The terms are folded the same way the index was written — accents, case, apostrophes
    /// — so "ecarlate" reaches "écarlate" and "lattaque" reaches "L'Attaque". Each is turned
    /// into a prefix so that a half-typed word already finds something.
    ///
    /// Two things weigh on the ranking. A hit on a name counts far more than one buried in
    /// the rest of the text; and a level counts too, so that searching "Parasite" answers
    /// with the edition before the eleven chapters that happen to say the word. Relevance
    /// stays the primary signal — the level only tilts it.
    pub fn search(
        &self,
        query: &str,
        limit: i64,
        kinds: &[String],
        filter: &SeriesFilter,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<Vec<SearchHitDto>> {
        Ok(self
            .search_page(query, limit, 0, kinds, filter, profile, ceiling)?
            .items)
    }

    /// The same ranked search, one bounded window and its exact counts.
    ///
    /// Editions still travel with the page because they carry approximate suggestions;
    /// `file_total` separately counts the ENTRY and CHAPTER levels a file list draws.
    #[allow(clippy::too_many_arguments)]
    pub fn search_page(
        &self,
        query: &str,
        size: i64,
        page: i64,
        kinds: &[String],
        filter: &SeriesFilter,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<SearchPageDto> {
        self.search_page_ordered(query, size, page, kinds, filter, None, profile, ceiling)
    }

    /// Nine arguments since the profile and the ceiling joined them. Each is one thing the
    /// route read off the request or the caller, passed through untouched; a struct gathering
    /// them would be built in one place and taken apart in the other, and say nothing either
    /// does not.
    #[allow(clippy::too_many_arguments)]
    pub fn search_page_ordered(
        &self,
        query: &str,
        size: i64,
        page: i64,
        kinds: &[String],
        filter: &SeriesFilter,
        order: Option<(SeriesSort, SortDirection)>,
        profile: &str,
        ceiling: &Ceiling,
    ) -> Result<SearchPageDto> {
        let size = size.clamp(1, MOST_SEARCH_PAGE);
        let page = page.max(0);
        let offset = page.checked_mul(size).unwrap_or(i64::MAX);
        let terms = search_terms(query);
        if terms.is_empty() {
            return Ok(SearchPageDto {
                items: Vec::new(),
                total: 0,
                file_total: 0,
                page,
                size,
            });
        }
        let expression = match_expression(&terms);
        let wanted: Vec<String> = kinds
            .iter()
            .map(|k| k.to_uppercase())
            .filter(|k| KINDS.contains(&k.as_str()))
            .collect();

        // Every indexed row belongs to an edition — a work is not a result of its own — so
        // the filters apply by restricting which editions are allowed to answer.
        let within = if filter.is_empty() {
            None
        } else {
            let allowed = self.editions_matching(filter, profile, ceiling)?;
            if allowed.is_empty() {
                return Ok(SearchPageDto {
                    items: Vec::new(),
                    total: 0,
                    file_total: 0,
                    page,
                    size,
                });
            }
            Some(allowed)
        };

        // Read once, here, and not inside the row mapper: as a computed property this ran
        // the whole series query again for every single hit.
        let names = self.series_names(ceiling)?;

        let mut args: Vec<Value> = vec![Value::Text(expression)];
        let only_kinds = if wanted.is_empty() {
            String::new()
        } else {
            args.extend(wanted.iter().map(|k| Value::Text(k.clone())));
            format!("AND search.kind IN ({})", marks(wanted.len()))
        };
        let only_editions = match &within {
            None => String::new(),
            Some(ids) => {
                args.push(Value::Text(serde_json::to_string(ids)?));
                "AND search.edition_id IN (SELECT value FROM json_each(?))".to_string()
            }
        };
        // Even inside `within`: that list is empty when no filter was given, and the ceiling
        // holds whether or not anything else narrows the search.
        let only_visible = ceiling.and_edition("search.edition_id");

        let count_sql = format!(
            "SELECT COUNT(*),
                    COALESCE(SUM(CASE WHEN search.kind IN ('ENTRY','CHAPTER') THEN 1 ELSE 0 END), 0)
             FROM search
             WHERE search MATCH ? {only_kinds} {only_editions}{only_visible}"
        );
        // Ties are broken by kind and reference, as every other order here: with equal scores the
        // planner chose, and two windows of one search (`LIMIT .. OFFSET ..`) could each take the
        // same hit and skip another.
        let order_by = order
            .map(|(sort, direction)| search_order(sort, direction, profile))
            .unwrap_or_else(|| {
                "bm25(search, 10.0, 1.0) * CASE search.kind WHEN 'EDITION' THEN 3.0 \
                 WHEN 'ENTRY' THEN 1.5 ELSE 1.0 END, search.kind ASC, search.ref ASC"
                    .to_owned()
            });
        let sql = format!(
            "SELECT search.kind AS kind, search.ref AS ref, search.label AS label,
                    search.edition_id AS edition_id, search.entry_id AS entry_id,
                    entry.type AS entry_kind, entry.volume_number AS entry_number,
                    entry.title AS entry_title, entry.page_count AS entry_page_count,
                    chapter.number AS chapter_number, chapter.title AS chapter_title,
                    chapter.label AS chapter_label
             FROM search
             LEFT JOIN entry
               ON entry.id = COALESCE(search.entry_id,
                                      CASE WHEN search.kind = 'ENTRY' THEN search.ref END)
             LEFT JOIN chapter
               ON search.kind = 'CHAPTER' AND chapter.id = search.ref
             WHERE search MATCH ? {only_kinds} {only_editions}{only_visible}
             ORDER BY {order_by}
             LIMIT ? OFFSET ?"
        );

        let mut page_args = args.clone();
        page_args.push(Value::Integer(size));
        page_args.push(Value::Integer(offset));
        let ((total, file_total), hits) = self.db.read(|cx| {
            let counts = cx
                .query_one(&count_sql, rusqlite::params_from_iter(args.iter()), |r| {
                    Ok((r.get::<_, i64>(0)?, r.get::<_, i64>(1)?))
                })?
                .unwrap_or((0, 0));
            let hits = cx.query(&sql, rusqlite::params_from_iter(page_args.iter()), |r| {
                let kind: String = r.get("kind")?;
                let reference: String = r.get("ref")?;
                let edition_id: Option<String> = r.get("edition_id")?;
                // An edition wears the name the grid gives it — "Parasite · Édition Deluxe",
                // not the bare "Édition Deluxe" its folder is called. Read from the same
                // place the tiles are, so a result and the thing it opens are never
                // labelled differently.
                let label = if kind == "EDITION" {
                    names.get(&reference).cloned()
                } else {
                    None
                };
                Ok(SearchHitDto {
                    label: label.unwrap_or(r.get("label")?),
                    kind,
                    id: reference,
                    series_name: edition_id.as_ref().and_then(|e| names.get(e).cloned()),
                    series_id: edition_id,
                    entry_id: r.get("entry_id")?,
                    entry_kind: r.get("entry_kind")?,
                    entry_number: r.get("entry_number")?,
                    entry_title: r.get("entry_title")?,
                    entry_page_count: r.get("entry_page_count")?,
                    chapter_number: r.get("chapter_number")?,
                    chapter_title: r.get("chapter_title")?,
                    chapter_label: r.get("chapter_label")?,
                    approximate: false,
                })
            })?;
            Ok((counts, hits))
        })?;

        // A client that asked for chapters and got none wants "no chapters", not "here is
        // a series you might have meant". The guess is series-only by construction — it
        // reads what it compares, so what it reads has to stay bounded by the shelf — so it
        // is offered only when a series was among the things asked for.
        if total == 0 && (wanted.is_empty() || wanted.iter().any(|k| k == "EDITION")) {
            let guesses = self.approximate(&terms, &names, 20, within.as_deref(), ceiling)?;
            let total = guesses.len() as i64;
            let start = usize::try_from(offset).unwrap_or(usize::MAX);
            return Ok(SearchPageDto {
                items: guesses
                    .into_iter()
                    .skip(start)
                    .take(size as usize)
                    .collect(),
                total,
                file_total: 0,
                page,
                size,
            });
        }
        Ok(SearchPageDto {
            items: hits,
            total,
            file_total,
            page,
            size,
        })
    }

    /// What you might have meant, when nothing matched.
    ///
    /// Only ever reached on an empty result, so a search that works pays nothing for this.
    /// The words in the index are read once and compared to yours with a bounded edit
    /// distance — enough to carry "Ohba" to "Ōba", which the ordinary search cannot do since
    /// folding an accent is not the same as forgiving a letter.
    ///
    /// Series only, whatever was asked for. Two reasons, and they point the same way: a
    /// guess is worth offering about the series you were looking for, not about the fiftieth
    /// chapter that nearly spells it — and it means comparing your words against two hundred
    /// rows rather than fifty thousand. This pass has no index behind it; it reads what it
    /// compares, so what it reads has to stay bounded by the shelf.
    ///
    /// The answers come back marked, and they must stay marked. Mixed in unlabelled, a guess
    /// reads exactly like a match, and a search that quietly invents plausible answers is
    /// worse than one that admits it found nothing.
    fn approximate(
        &self,
        terms: &[String],
        names: &std::collections::HashMap<String, String>,
        limit: i64,
        within: Option<&[String]>,
        ceiling: &Ceiling,
    ) -> Result<Vec<SearchHitDto>> {
        if terms.iter().all(|t| tolerance(t) == 0) {
            return Ok(Vec::new());
        }

        let mut args: Vec<Value> = Vec::new();
        let only_editions = match within {
            None => String::new(),
            Some(ids) => {
                args.push(Value::Text(serde_json::to_string(ids)?));
                "AND edition_id IN (SELECT value FROM json_each(?))".to_string()
            }
        };
        let only_visible = ceiling.and_edition("search.edition_id");
        let sql = format!(
            "SELECT kind, ref, label, edition_id, entry_id, name, detail
             FROM search WHERE kind = 'EDITION' {only_editions}{only_visible}"
        );

        let rows = self.db.read(|cx| {
            cx.query(&sql, rusqlite::params_from_iter(args.iter()), |r| {
                let name: Option<String> = r.get("name")?;
                let detail: Option<String> = r.get("detail")?;
                Ok((
                    SearchHitDto {
                        kind: r.get("kind")?,
                        id: r.get("ref")?,
                        label: r.get("label")?,
                        series_id: r.get("edition_id")?,
                        series_name: None,
                        entry_id: r.get("entry_id")?,
                        entry_kind: None,
                        entry_number: None,
                        entry_title: None,
                        entry_page_count: None,
                        chapter_number: None,
                        chapter_title: None,
                        chapter_label: None,
                        approximate: true,
                    },
                    format!(
                        "{} {}",
                        name.unwrap_or_default(),
                        detail.unwrap_or_default()
                    ),
                ))
            })
        })?;

        let mut scored: Vec<(SearchHitDto, usize)> = rows
            .into_iter()
            .filter_map(|(hit, words)| {
                let candidates: Vec<&str> = words.split(' ').filter(|w| !w.is_empty()).collect();
                // Every term has to land somewhere, or it is not the same query at all.
                let mut cost = 0;
                for term in terms {
                    cost += nearest(term, candidates.iter().copied())?;
                }
                Some((hit, cost))
            })
            .collect();

        scored.sort_by_key(|(_, cost)| *cost);
        Ok(scored
            .into_iter()
            .take(limit.clamp(1, 20) as usize)
            .map(|(mut hit, _)| {
                hit.label = names.get(&hit.id).cloned().unwrap_or(hit.label);
                hit.series_name = hit.series_id.as_ref().and_then(|e| names.get(e).cloned());
                hit
            })
            .collect())
    }
}

impl Repository<'_> {
    /// The markers of several entries at once — what "up next" needs and asked for row by
    /// row.
    pub fn chapters_of_entries(
        &self,
        entry_ids: &[String],
        ceiling: &Ceiling,
    ) -> Result<Grouped<ChapterDto>> {
        let visible = ceiling.and_edition("chapter.edition_id");
        self.grouped(entry_ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT * FROM chapter WHERE entry_id IN ({}){visible} ORDER BY position",
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>("entry_id")?, to_chapter(r)?)),
            )
        })
    }

    /// Several entries at once, by id.
    pub fn entries_by_ids(
        &self,
        ids: &[String],
        ceiling: &Ceiling,
    ) -> Result<std::collections::HashMap<String, EntryDto>> {
        let visible = ceiling.and_edition("e.edition_id");
        let found = self.grouped(ids, |cx, part| {
            cx.query(
                &format!(
                    "SELECT e.*, (SELECT COUNT(*) FROM chapter c WHERE c.entry_id = e.id) AS chapter_count,
                            {NAMING}, {}, {}
                     FROM entry e
                     JOIN edition ed ON ed.id = e.edition_id
                     JOIN work w ON w.id = ed.work_id
                     LEFT JOIN universe u ON u.id = w.universe_id
                     WHERE e.id IN ({}){visible}",
                    credits_of("e"),
                    opening_of("e"),
                    marks(part.len())
                ),
                rusqlite::params_from_iter(part.iter()),
                |r| Ok((r.get::<_, String>("id")?, to_entry(r)?)),
            )
        })?;
        Ok(found
            .into_iter()
            .filter_map(|(id, mut entries)| entries.pop().map(|e| (id, e)))
            .collect())
    }
}
