// What the three halves of `Review` (the view, the ticks, the edits) read the same way: the
// helpers that used to share one anonymous namespace in a single 4 000-line file. They are
// `inline` and in a named namespace on purpose: an anonymous one would give each translation
// unit its own `spent()` and its own open `Pass`, and the cost counter would read zero in the
// file that did not do the work.
#pragma once

#include "Review.h"

#include "Aimed.h"
#include "Api.h"
#include "Card.h"
#include "Carrier.h"
#include "Facts.h"
#include "Fold.h"
#include "Imports.h"
#include "Orders.h"
#include "Sagas.h"
#include "Words.h"

#include <QDebug>
#include <QFileInfo>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <unordered_map>
#include <utility>

namespace ReviewInternals {

using Qt::StringLiterals::operator""_s;

using Facts::Field;
using Facts::Sheet;
using Manifest::Level;
using Filter = Review::Filter;

// `Review::Origin` is `Facts::Origin` said to QML: a value inserted in one and not the other
// would dress a guess as said.
static_assert(std::to_underlying(Review::Origin::Said) == std::to_underlying(Facts::Origin::Said));
static_assert(std::to_underlying(Review::Origin::Taken) == std::to_underlying(Facts::Origin::Taken));
static_assert(std::to_underlying(Review::Origin::Guessed) == std::to_underlying(Facts::Origin::Guessed));
static_assert(std::to_underlying(Review::Origin::Missing) == std::to_underlying(Facts::Origin::Missing));
// And `Review::Filter` is `Words::Reviewed`, for the label of each filter and each group.
static_assert(std::to_underlying(Review::Filter::All) == std::to_underlying(Words::Reviewed::All));
static_assert(std::to_underlying(Review::Filter::ToReview) == std::to_underlying(Words::Reviewed::ToReview));
static_assert(std::to_underlying(Review::Filter::Ready) == std::to_underlying(Words::Reviewed::Ready));
static_assert(std::to_underlying(Review::Filter::Identical) == std::to_underlying(Words::Reviewed::Identical));

/// `Review::cost`. Not atomic, and not to be: the frame is built on the thread that draws it
/// and on no other, so a plain count is exact there and nowhere else is it read.
inline Review::Cost &spent()
{
    static Review::Cost total;
    return total;
}

/// The rail's first line, the whole apport; not `Filter::All`, which is a tab.
const QString WholeNode = u"all"_s;
const QString Loose = u"loose"_s;
const QString ComicInfoXml = u"ComicInfo.xml"_s;

/// One thing of the frame: a sheet, and the card it belongs to.
struct Item {
    const Card *card = nullptr;
    const Sheet *sheet = nullptr;
};

/// A book is a file too: left out, a book at a universe's root was a container of nothing,
/// listed nowhere and counted identical while its `oneshot.json` was on its way.
inline bool isFile(Level level)
{
    using enum Manifest::Level;
    return level == Volume || level == Chapter || level == Book;
}

/// Whether `path` is `at` or lies under it. `""` is a card's own root, and holds everything.
inline bool under(const QString &path, const QString &at)
{
    // Without building `at + '/'`: this is asked tens of millions of times of a big drop.
    return at.isEmpty() || path == at
           || (path.size() > at.size() && path.at(at.size()) == u'/' && path.startsWith(at));
}

inline QString parentOf(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    return slash < 0 ? QString() : path.left(slash);
}

inline QString idOf(const Item &item)
{
    return QString::number(item.card->token) + u'/' + item.sheet->at;
}

inline const Field *fieldIn(const Sheet &sheet, const QString &key)
{
    const auto found = std::ranges::find(sheet.fields, key, &Field::key);
    return found == sheet.fields.end() ? nullptr : std::to_address(found);
}

/// The fields that hold a list of words, given as words and never typed with commas.
inline bool isListKey(const QString &key)
{
    return key == u"authors"_s || key == u"artists"_s || key == u"genres"_s || key == u"tags"_s;
}

/// The words a list field holds, trimmed, nothing when it is missing.
inline QStringList wordsOf(const Field *field)
{
    QStringList out;
    if (!field || field->origin == Facts::Origin::Missing)
        return out;
    for (const QJsonValue &one : field->value.toArray()) {
        if (const QString word = one.toString().trimmed(); !word.isEmpty())
            out << word;
    }
    return out;
}

/// The name a container goes by: what its sheet says it is called, its folder's otherwise.
inline QString nameOf(const Sheet &sheet)
{
    // A book has no number to be called by, and a title of its own.
    if (isFile(sheet.level) && sheet.level != Level::Book) {
        const Field *number = fieldIn(sheet, u"number"_s);
        const bool numbered = number && number->origin != Facts::Origin::Missing;
        const QString called =
            Words::fileTitle(sheet.level,
                             numbered ? std::optional(number->value.toDouble()) : std::nullopt,
                             sheet.name);
        // « Tome 1 · Son Gokû et ses amis »: the title when the volume has one.
        if (const Field *title = fieldIn(sheet, u"title"_s);
            title && title->origin != Facts::Origin::Missing
            && !title->value.toString().trimmed().isEmpty())
            return Words::titled(called, title->value.toString().trimmed());
        return called;
    }
    for (const QString &key : {u"title"_s, u"name"_s}) {
        if (const Field *field = fieldIn(sheet, key);
            field && field->origin != Facts::Origin::Missing && !field->value.toString().isEmpty())
            return field->value.toString();
    }
    return sheet.name;
}

/// The cards the frame shows: folders whose walk has ended. A file dropped alone keeps its
/// own road (`/preflight`) and has no sheet to show.
inline QList<const Card *> cardsOf(const Imports *imports)
{
    QList<const Card *> out;
    if (!imports)
        return out;
    for (const Card &card : imports->cards()) {
        if (card.folder && !card.road.sheets.isEmpty())
            out << &card;
    }
    return out;
}

inline bool held(const Card &card, const QString &path)
{
    return card.road.alreadyThere.contains(path);
}

/// What a pass over the frame asks of a card again and again, read once: what travels beneath
/// each container, the files and the editions under it, what it weighs.
///
/// A universe of a thousand series and twenty thousand volumes is one card of twenty-one
/// thousand sheets, and every question put to a series — its group, its editions, its files,
/// its weight — walked all of them: measured at eleven seconds for the list, six for the
/// counts and two for the tree, each time a letter was typed in the search or a line ticked.
/// Each sheet is now filed under every container above it in one walk, and a question is a
/// lookup.
///
/// Only while a `Pass` lives, and never kept: a sheet edited between two passes changes what
/// travels and what needs a look, and a cache that outlived the pass would answer for the
/// card as it was. A question asked outside any pass makes a pass of its own for its length,
/// which costs what the walk it replaces cost.
class Pass
{
public:
    struct Beneath {
        bool goes = false;
        bool reviewing = false;
    };

    /// Opens a pass, or joins the one that is open: the state is shared, and lives as long as
    /// the last `Pass` holding it — no address of a local is kept anywhere, and the next pass
    /// finds nothing of this one.
    Pass() : m_state(joinOrOpen()) {}

    Beneath beneath(const Card &card, const QString &at)
    {
        Parts &parts = partsOf(card);
        if (!parts.haveBeneath) {
            for (const Sheet &sheet : card.road.sheets) {
                const bool travels = Carrier::travels(card, sheet);
                const bool looks = travels && Facts::needsReview(sheet);
                eachAbove(sheet.at, [&parts, travels, looks](const QString &above) {
                    if (!travels)
                        return;
                    Beneath &held = parts.beneath[above];
                    held.goes = true;
                    held.reviewing = held.reviewing || looks;
                });
            }
            parts.haveBeneath = true;
        }
        return parts.beneath.value(at);
    }

    /// The file sheets under `at`, the walk's order, the container itself among them when it
    /// is one: callers that do not want it say so.
    const QList<const Sheet *> &files(const Card &card, const QString &at)
    {
        Parts &parts = partsOf(card);
        if (!parts.haveSheets)
            readSheets(card, parts);
        const auto found = parts.files.constFind(at);
        return found == parts.files.constEnd() ? none() : *found;
    }

    /// The editions that sit directly in the folder `at`.
    const QList<const Sheet *> &editions(const Card &card, const QString &at)
    {
        Parts &parts = partsOf(card);
        if (!parts.haveSheets)
            readSheets(card, parts);
        const auto found = parts.editions.constFind(at);
        return found == parts.editions.constEnd() ? none() : *found;
    }

    /// What the files the walk listed under `at` weigh.
    qint64 weight(const Card &card, const QString &at)
    {
        Parts &parts = partsOf(card);
        if (!parts.haveWeight) {
            for (const Manifest::Entry &file : card.road.tree.files) {
                ++spent().entries;
                eachAbove(file.path, [&parts, &file](const QString &above) {
                    parts.weight[above] += file.size;
                });
            }
            parts.haveWeight = true;
        }
        return parts.weight.value(at);
    }

private:
    struct Parts {
        bool haveBeneath = false;
        bool haveSheets = false;
        bool haveWeight = false;
        QHash<QString, Beneath> beneath;
        QHash<QString, QList<const Sheet *>> files;
        QHash<QString, QList<const Sheet *>> editions;
        QHash<QString, qint64> weight;
    };

    /// What every card has been asked, by card.
    using State = std::unordered_map<const Card *, Parts>;

    static std::shared_ptr<State> joinOrOpen()
    {
        thread_local std::weak_ptr<State> open;
        if (std::shared_ptr<State> live = open.lock())
            return live;
        auto fresh = std::make_shared<State>();
        open = fresh;
        return fresh;
    }

    static const QList<const Sheet *> &none()
    {
        static const QList<const Sheet *> nothing;
        return nothing;
    }

    /// The paths a path is under, itself first and the card's root (`""`) last.
    template <typename Visit>
    static void eachAbove(const QString &path, Visit visit)
    {
        QString above = path;
        for (;;) {
            visit(above);
            if (above.isEmpty())
                return;
            above = parentOf(above);
        }
    }

    static void readSheets(const Card &card, Parts &parts)
    {
        for (const Sheet &sheet : card.road.sheets) {
            if (isFile(sheet.level))
                eachAbove(sheet.at, [&parts, &sheet](const QString &above) {
                    parts.files[above] << &sheet;
                });
            else if (sheet.level == Level::Edition)
                parts.editions[parentOf(sheet.at)] << &sheet;
        }
        parts.haveSheets = true;
    }

    Parts &partsOf(const Card &card)
    {
        return (*m_state)[&card];
    }

    std::shared_ptr<State> m_state;
};

/// Identical, to review, or ready — the three groups, and what the filters count.
///
/// Identical is what reaches the library not at all (`Carrier::travels`): a file the server
/// already holds byte for byte, a container nothing of which travels, itself or beneath it —
/// a series held whole whose edition the server creates is not « rien à faire ». To review
/// is a sheet that travels and stops the step (`Facts::needsReview`), its own or one beneath
/// it. Ready is the rest. The same predicate as `Imports::confirm`'s: read apart, they
/// disagreed on a series held whole whose `work.json` would be written.
/// The look-alike the library holds of the series at `at` (relative to the card), when the
/// reader has not said a second one is wanted.
inline const Api::Resemblance *resemblanceAt(const Card &card, const QString &at)
{
    if (card.road.target)
        return nullptr;
    for (const Api::Resemblance &one : card.road.resembles) {
        if (one.at == at && !card.road.second.contains(at))
            return &one;
    }
    return nullptr;
}

/// Where the server says the files under a sheet will be filed — « Série › Édition » — or
/// nothing when it says none (an older server, or a sheet that carries no file).
inline QString filedFolderOf(const Card &card, const Sheet &sheet)
{
    for (const Api::Landing &one : card.road.landsAs) {
        if (sheet.at.isEmpty() || one.path == sheet.at || one.path.startsWith(sheet.at + u'/'))
            return one.folder;
    }
    return {};
}

inline Filter groupOf(const Item &item)
{
    using enum Review::Filter;
    const Card &card = *item.card;
    const Sheet &sheet = *item.sheet;
    // A card refused is read first, before what travels: nothing of it travels any more, and
    // read by that alone a series the library held was « Identique », one whose announcement
    // was refused « Prête » — both folded among what is fine, and neither ever going.
    if (card.stage == Card::Stage::Failed)
        return ToReview;
    if (isFile(sheet.level)) {
        if (!Carrier::travels(card, sheet))
            return Identical;
        return Facts::needsReview(sheet) ? ToReview : Ready;
    }
    if (resemblanceAt(card, sheet.at))
        return ToReview;
    Pass local;
    const Pass::Beneath below = local.beneath(card, sheet.at);
    const bool goes = below.goes;
    const bool reviewing = below.reviewing;
    if (!goes)
        return Identical;
    return reviewing ? ToReview : Ready;
}

/// The series of a card: those under it when it is a universe, the card itself otherwise —
/// an edition dropped on its own included, which the tree then shows as a series.
inline QList<Item> seriesOf(const Card &card)
{
    QList<Item> out;
    if (const Sheet &root = card.road.sheets.constFirst(); root.level != Level::Universe)
        return {Item{&card, &root}};
    for (const Sheet &sheet : card.road.sheets) {
        if (sheet.level == Level::Work)
            out << Item{&card, &sheet};
    }
    return out;
}

/// The editions a series declares. An implicit edition has no folder and no sheet, and is
/// the series itself: drawing a node for it would be a second line saying the same thing.
inline QList<Item> editionsOf(const Item &series)
{
    QList<Item> out;
    Pass local;
    for (const Sheet *sheet : local.editions(*series.card, series.sheet->at)) {
        if (sheet != series.sheet)
            out << Item{series.card, sheet};
    }
    return out;
}

inline QList<Item> filesOf(const Item &container)
{
    QList<Item> out;
    Pass local;
    for (const Sheet *sheet : local.files(*container.card, container.sheet->at)) {
        // Never the container itself: a sheet that is a file by its level would otherwise
        // appear among its own lines and count once more in « Tout ».
        if (sheet != container.sheet)
            out << Item{container.card, sheet};
    }
    return out;
}

/// What a container weighs, or a file — the size of each file read once per list.
///
/// A file was weighed by walking every file of its card, so a list of a thousand chapters
/// read a million and a half entries each time it was built, and it is built on every
/// change of the queue.
class Weights
{
public:
    qint64 of(const Item &item)
    {
        if (!isFile(item.sheet->level)) {
            Pass local;
            return local.weight(*item.card, item.sheet->at);
        }
        QHash<QString, qint64> &sizes = m_sizes[item.card];
        if (sizes.isEmpty()) {
            for (const Manifest::Entry &file : item.card->road.tree.files) {
                ++spent().entries;
                sizes.insert(file.path, file.size);
            }
        }
        return sizes.value(item.sheet->at);
    }

private:
    QHash<const Card *, QHash<QString, qint64>> m_sizes;
};

/// What a series holds, as its sentences count it: chapters only, volumes only, or either.
inline Words::Entries entriesHeld(const Sheet &sheet)
{
    return Words::entriesOf(sheet.entries.volumes, sheet.entries.chapters);
}

/// What a list of files is, in the same words: its chapters against everything else.
inline Words::Entries entriesOfFiles(const QList<Item> &files)
{
    const qint64 chapters = std::ranges::count_if(
        files, [](const Item &one) { return one.sheet->level == Level::Chapter; });
    return Words::entriesOf(files.size() - chapters, chapters);
}

/// What a line is worth a word for: the one field it lacks or doubts, by its name, or
/// « Manquant » when there are several. Nothing otherwise.
///
/// It used to say where its values were read — « Écrit », « Repris », « Deviné » — on every
/// line, and the one line that lacked a drawer wore a chip like the forty others.
inline std::pair<QString, Facts::Origin> chipOf(const Sheet &sheet)
{
    using enum Facts::Origin;
    QList<const Field *> asking;
    for (const Field &field : sheet.fields)
        if (Facts::lacks(sheet, field) || !field.doubt.isEmpty())
            asking << &field;
    if (asking.isEmpty())
        return {QString(), Said};
    if (asking.size() == 1)
        return {Words::fieldLabel(asking.constFirst()->key, sheet.level, entriesHeld(sheet)),
                Missing};
    return {Words::missing(), Missing};
}

/// What a field shows inside itself: the value as a reader writes it.
inline QString textOf(const Field &field)
{
    const QJsonValue &value = field.value;
    if (field.key == u"readingDirection"_s) {
        using enum Api::ReadingDirection;
        for (const Api::ReadingDirection one : {LeftToRight, RightToLeft, Vertical}) {
            if (Api::spell(one) == value.toString())
                return Words::readingDirection(one);
        }
    }
    if (field.key == u"status"_s && value.isString())
        return Words::editionStatus(value.toString());
    // A type the contract has a word for is said in French; one it has not is shown as it was
    // written, which is the file's own word and not a « Autre » the file never said.
    if (field.key == u"medium"_s && value.isString()) {
        for (const Api::Medium one : Api::Mediums) {
            if (Api::spell(one).compare(value.toString().trimmed(), Qt::CaseInsensitive) == 0)
                return Words::medium(one);
        }
        return value.toString();
    }
    if (value.isDouble())
        return Words::number(value.toDouble());
    if (value.isArray()) {
        QStringList parts;
        for (const QJsonValue &one : value.toArray())
            parts << (one.isObject() ? one.toObject().value(u"raw"_s).toString() : one.toString());
        // A comma, and not a « · »: a list of names, as a sentence writes one.
        return parts.join(u", "_s);
    }
    return value.toString();
}

/// What a field shows that it does not hold: a volume's credit its series gives it, an
/// edition's value its work gives it. Drawn greyed, and never written as the sheet's own.
struct InheritedValue {
    bool held = false;
    QString text;
    QStringList words;
};

inline InheritedValue inheritedOf(const Sheet &sheet, const Field &field)
{
    // `fallback` is set on a volume or a chapter alone (`weighCredits`), and stands for the
    // field only while the volume names nobody: ComicInfo fills the hole before it.
    if (const bool credit = field.key == u"authors"_s || field.key == u"artists"_s;
        credit && field.origin == Facts::Origin::Missing) {
        const QStringList &from =
            field.key == u"authors"_s ? sheet.credits.fallback.authors
                                      : sheet.credits.fallback.artists;
        if (!from.isEmpty())
            return {true, from.join(u", "_s), from};
    }
    // An edition's field read in `work.json` because its own sidecar said nothing: the sheet
    // showed it as the edition's, and nothing said that it would follow the series.
    if (sheet.level == Level::Edition && !field.edited
            && field.origin != Facts::Origin::Missing && field.from == u"work.json"_s)
        return {true, textOf(field), {}};
    // And the same value once the edition's own is emptied: the server reads it again.
    if (field.origin == Facts::Origin::Missing && !field.fromWork.isNull()) {
        Field given = field;
        given.value = field.fromWork;
        return {true, textOf(given), {}};
    }
    // A series that names no form for its chapters has the server's: an empty box said
    // nothing of what every chapter without a title would be called.
    if (field.key == u"chapterLabel"_s && field.origin == Facts::Origin::Missing)
        return {true, Words::defaultChapterLabel(), {}};
    return {};
}

/// The line under a series' Scénario and Dessin, what they are the default of, and under its
/// chapter label, how a form is written.
inline QString hintOf(const Sheet &sheet, const Field &field)
{
    if (sheet.level == Level::Work && field.key == u"chapterLabel"_s)
        return Words::chapterLabelHint();
    if (sheet.level != Level::Work || (field.key != u"authors"_s && field.key != u"artists"_s))
        return {};
    const std::optional<Api::Medium> medium =
        sheet.medium.isEmpty() ? std::nullopt : std::optional(Api::medium(sheet.medium));
    return Words::creditDefault(field.key == u"artists"_s, medium);
}

/// What the box of a field is: the sheet draws a summary as a text area, a date as a date, a
/// number as a short numeric line and the chapters as the list they are — all of them were
/// the same one-line box, which cut a summary at its first line and wrote the chapters out as
/// « , , , , , » since a chapter has a title and no `raw`.
inline QString kindOf(const QString &key)
{
    if (key == u"summary"_s)
        return u"long"_s;
    if (key == u"publishedOn"_s)
        return u"date"_s;
    if (key == u"number"_s || key == u"volumeCount"_s)
        return u"number"_s;
    if (key == u"chapters"_s)
        return u"chapters"_s;
    return u"line"_s;
}

/// One entry per chapter — its number, its title and the page it starts on — for the sheet to
/// draw as the list it is.
inline QVariantList chapterLines(const Field &field)
{
    QVariantList lines;
    for (const QJsonValue &one : field.value.toArray()) {
        const QJsonObject chapter = one.toObject();
        const QString number = chapter.value(u"number"_s).isDouble()
                                   ? Words::number(chapter.value(u"number"_s).toDouble())
                                   : QString();
        const QString title = chapter.value(u"title"_s).toString().trimmed();
        const QString page = chapter.value(u"startPage"_s).isDouble()
                                 ? Words::pageNumbered(chapter.value(u"startPage"_s).toInt())
                                 : QString();
        if (!number.isEmpty() || !title.isEmpty() || !page.isEmpty())
            lines << QVariantMap{{u"number"_s, number}, {u"title"_s, title}, {u"page"_s, page}};
    }
    return lines;
}

/// The edition a volume of `work` is in: the `at` of the nearest edition folder above it, or the
/// series' own `at` for a volume of the edition the series holds without declaring one.
inline QString editionOf(const Sheet &work, const QList<Sheet> &sheets, const Sheet &volume)
{
    QString nearest = work.at;
    for (const Sheet &sheet : sheets)
        if (sheet.level == Level::Edition && volume.at.startsWith(sheet.at + u'/')
            && sheet.at.size() > nearest.size())
            nearest = sheet.at;
    return nearest;
}

inline bool isVolumeOf(const Sheet &work, const Sheet &sheet)
{
    return sheet.level == Level::Volume
           && (work.at.isEmpty() || sheet.at.startsWith(work.at + u'/'));
}

/// The chapters a sheet's `entry.json` lists, in its order: their numbers and pages.
inline QList<Facts::Sheet::ChapterStart> chapterStartsOf(const Sheet &sheet)
{
    QList<Facts::Sheet::ChapterStart> out;
    const Field *chapters = fieldIn(sheet, u"chapters"_s);
    if (!chapters || chapters->origin == Facts::Origin::Missing)
        return out;
    for (const QJsonValue &one : chapters->value.toArray()) {
        const QJsonObject held = one.toObject();
        if (!held.value(u"number"_s).isDouble())
            continue;
        out << Facts::Sheet::ChapterStart{held.value(u"number"_s).toDouble(),
                                          held.value(u"startPage"_s).isDouble()
                                              ? std::optional(held.value(u"startPage"_s).toInt())
                                              : std::nullopt};
    }
    return out;
}

/// Where the arcs of `work` counted in chapters cross the chapters of `volume`, for its window:
/// one running when the volume opens, said with its span and the volumes of the edition that
/// hold it, and one opening at a chapter of it, said with that chapter's page. `at` is the
/// line of the volume's list the band goes over.
inline QVariantList arcsCrossing(const Sheet &work, const QList<Sheet> &sheets, const Sheet &volume)
{
    QVariantList out;
    const QList<Facts::Sheet::ChapterStart> held = chapterStartsOf(volume);
    const Field *arcs = fieldIn(work, u"arcs"_s);
    if (held.isEmpty() || !arcs || arcs->origin == Facts::Origin::Missing)
        return out;
    const auto [lowest, highest] = std::ranges::minmax(held, {}, &Facts::Sheet::ChapterStart::number);
    const QString edition = editionOf(work, sheets, volume);
    for (const QJsonValue &one : arcs->value.toArray()) {
        const QJsonObject arc = one.toObject();
        if (arc.value(u"unit"_s).toString() != u"CHAPTER"_s)
            continue;
        const double from = arc.value(u"from"_s).toDouble();
        const double to = arc.value(u"to"_s).toDouble();
        if (to < lowest.number || from > highest.number)
            continue;
        const bool starts = from >= lowest.number;
        QVariantMap band{{u"name"_s, arc.value(u"name"_s).toString()},
                         {u"starts"_s, starts},
                         {u"state"_s, Words::chaptersArcState(starts)}};
        if (starts) {
            const auto opening = std::ranges::find_if(
                held, [from](const Facts::Sheet::ChapterStart &one) { return one.number >= from; });
            band.insert(u"at"_s, int(opening - held.begin()));
            band.insert(u"said"_s, Words::chaptersArcStarts(from, opening->number == from
                                                                      ? opening->page
                                                                      : std::nullopt));
        } else {
            const auto holds = [&work, &sheets, &edition, from, to](const Sheet &sheet) {
                return isVolumeOf(work, sheet) && editionOf(work, sheets, sheet) == edition
                       && std::ranges::any_of(chapterStartsOf(sheet),
                                              [from, to](const Facts::Sheet::ChapterStart &chapter) {
                                                  return chapter.number >= from
                                                         && chapter.number <= to;
                                              });
            };
            band.insert(u"at"_s, 0);
            band.insert(u"said"_s, Words::chaptersArcRuns(from, to,
                                                          int(std::ranges::count_if(sheets, holds))));
        }
        out << band;
    }
    std::ranges::stable_sort(out, {}, [](const QVariant &one) { return one.toMap().value(u"at"_s).toInt(); });
    return out;
}

/// The editions of `work` that hold volumes, in the order of the tree: the columns its arcs are
/// placed in. The edition the series holds without declaring one carries the series' title.
inline QVariantList arcsEditions(const Sheet &work, const QList<Sheet> &sheets)
{
    QVariantList out;
    QSet<QString> seen;
    for (const Sheet &sheet : sheets) {
        if (!isVolumeOf(work, sheet))
            continue;
        const QString at = editionOf(work, sheets, sheet);
        if (seen.contains(at))
            continue;
        seen.insert(at);
        QString name = work.name;
        if (at != work.at) {
            const auto edition = std::ranges::find(sheets, at, &Sheet::at);
            name = edition->name;
        } else if (const Field *title = fieldIn(work, u"title"_s);
                   title && title->origin != Facts::Origin::Missing && !textOf(*title).isEmpty()) {
            name = textOf(*title);
        }
        out << QVariantMap{{u"at"_s, at}, {u"name"_s, name}};
    }
    return out;
}

/// Where a chapter falls: the volume holding it, and the page it starts on.
struct Place {
    QString volume;
    std::optional<int> page;
};

/// Where `chapter` falls among the volumes of the edition `edition` of `work`, from what their
/// `entry.json` lists; nothing when no volume lists it.
inline std::optional<Place> placeOfChapter(const Sheet &work, const QString &edition,
                                    const QList<Sheet> &sheets, int chapter)
{
    for (const Sheet &sheet : sheets) {
        const Field *chapters = fieldIn(sheet, u"chapters"_s);
        // The cheap question first: most sheets hold no chapters, and `editionOf` walks the
        // sheets above one to find its edition.
        if (!chapters || chapters->origin == Facts::Origin::Missing || !isVolumeOf(work, sheet)
            || editionOf(work, sheets, sheet) != edition)
            continue;
        for (const QJsonValue &one : chapters->value.toArray()) {
            const QJsonObject held = one.toObject();
            if (held.value(u"number"_s).toDouble(-1) != chapter)
                continue;
            const Field *number = fieldIn(sheet, u"number"_s);
            const QString volume =
                Words::fileTitle(sheet.level,
                                 number && number->origin != Facts::Origin::Missing
                                     ? std::optional(number->value.toDouble()) : std::nullopt,
                                 sheet.name);
            return Place{volume.toLower(), held.value(u"startPage"_s).isDouble()
                                               ? std::optional(held.value(u"startPage"_s).toInt())
                                               : std::nullopt};
        }
    }
    return std::nullopt;
}

/// Where the chapters of an arc fall among the volumes of one edition of the series, from what
/// their `entry.json` lists: the volume holding the chapter it opens on and the one holding the
/// chapter it ends on, each with the page that chapter starts on. Looked for in every volume of
/// the series, the first found was given, and a series of two editions said one edition's page
/// under the other's volume. Empty when no volume lists them — the volumes of a library read
/// without sidecars say nothing of chapters, and a guess here would be a place that is not there.
inline QString arcFalls(const Sheet &work, const QString &edition, const QList<Sheet> &sheets,
                 const QVariantMap &arc)
{
    const int from = arc.value(u"from"_s).toInt();
    const int to = arc.value(u"to"_s).toInt();
    if (arc.value(u"unit"_s).toString() == u"VOLUME"_s)
        return Words::arcsFallsInVolumes(from, to);
    const std::optional<Place> opens = placeOfChapter(work, edition, sheets, from);
    const std::optional<Place> ends = placeOfChapter(work, edition, sheets, to);
    if (!opens || !ends)
        return {};
    return Words::arcsFallsInChapters(opens->volume, opens->page, to, ends->volume, ends->page);
}

inline QVariantList choicesOf(const QString &key)
{
    QVariantList out;
    if (key == u"readingDirection"_s) {
        using enum Api::ReadingDirection;
        for (const Api::ReadingDirection one : {LeftToRight, RightToLeft, Vertical})
            out << QVariantMap{{u"value"_s, Api::spell(one)},
                               {u"label"_s, Words::readingDirection(one)}};
    } else if (key == u"medium"_s) {
        for (const Api::Medium one : Api::Mediums)
            out << QVariantMap{{u"value"_s, Api::spell(one)}, {u"label"_s, Words::medium(one)}};
    } else if (key == u"status"_s) {
        // The contract's four words, and `editionStatus`'s French for them — « En parution »
        // and not « En cours », which already says how far *you* have read.
        for (const QString &one : {u"ongoing"_s, u"completed"_s, u"hiatus"_s, u"cancelled"_s})
            out << QVariantMap{{u"value"_s, one}, {u"label"_s, Words::editionStatus(one)}};
    }
    return out;
}

/// Where a field said in `sheet` is said. An edited field is written into this sheet's own
/// file, and said there from now on — not in the ComicInfo.xml or the name it replaced.
inline QString whereSaid(const Sheet &sheet, const Field &field)
{
    if (!field.edited)
        return field.from;
    return isFile(sheet.level) ? u"entry.json"_s : QFileInfo(sheet.sidecar).fileName();
}

/// Where most of a sheet's values came from — said first on a tie, then taken.
inline QString subtitleOf(const Sheet &sheet)
{
    // What it is, and not where its values came from: « Tome » over a file the scan will not
    // read as one named it for what it would never be.
    if (sheet.role == Shape::Role::Unread)
        return Words::anArchive();
    using enum Facts::Origin;
    int said = 0;
    int taken = 0;
    int guessed = 0;
    QHash<QString, int> saidIn;
    for (const Field &field : sheet.fields) {
        if (field.origin == Said) {
            ++said;
            ++saidIn[whereSaid(sheet, field)];
        } else if (field.origin == Taken) {
            ++taken;
        } else if (field.origin == Guessed) {
            ++guessed;
        }
    }
    if (said > 0 && said >= taken && said >= guessed) {
        QString from;
        int most = 0;
        for (auto it = saidIn.cbegin(); it != saidIn.cend(); ++it) {
            if (it.value() > most || (it.value() == most && it.key() < from)) {
                from = it.key();
                most = it.value();
            }
        }
        return Words::sheetSubtitle(sheet.level, from, false);
    }
    if (taken > 0 && taken >= guessed)
        return Words::sheetSubtitle(sheet.level, ComicInfoXml, false);
    if (guessed > 0)
        return Words::sheetSubtitle(sheet.level, sheet.name, true);
    return Words::sheetSubtitle(sheet.level, {}, false);
}

/// Whether an item's own file reaches the library (`Carrier::travels`) — what is counted in
/// the footer and opened on: a series whose files are all there but whose `work.json`
/// would be written, and not one whose edition alone is.
inline bool doing(const Item &item)
{
    return Carrier::travels(*item.card, *item.sheet);
}

/// Whether anything of an item reaches the library, itself or beneath it — the groups'
/// predicate, so that a card whose only news is an edition created is still something to
/// import.
inline bool anythingGoes(const Item &item)
{
    // A card refused is to review and goes nowhere: counted as going, a frame left with
    // nothing else offered « Importer » over nothing, and no way to close it.
    return item.card->stage != Card::Stage::Failed && groupOf(item) != Filter::Identical;
}

/// Whether a line can be ticked: a series, not a universe (its series are ticked from its
/// node), that goes somewhere and can still be corrected — not an identical one, nothing
/// refused, nothing already let go. A value applied to any other would be written nowhere.
inline bool tickable(const Item &item)
{
    return item.sheet && item.sheet->level == Level::Work && item.card->folder
           && Carrier::correctable(*item.card) && anythingGoes(item);
}

/// Whether « Importer » sends `card` now: what `Imports::confirm` lets go and `Imports::send`
/// then starts — the whole queue, a file dropped alone included, and never what already
/// went or was already let go to wait its turn. Counted over the frame's folders alone, the
/// button said « Importer 6 tomes » for a second folder of three dropped while the first
/// was on its way, and « Fermer » over a file that it then sent.
inline bool goesNow(const Card &card)
{
    using enum Card::Stage;
    if (card.road.confirmed)
        return false;
    if (!card.folder)
        return card.stage == Ready && !card.chosen.isEmpty();
    if (card.road.sheets.isEmpty() || (card.stage != Ready && card.stage != Reviewing))
        return false;
    return anythingGoes(Item{&card, &card.road.sheets.constFirst()}) && !Carrier::heldBack(card);
}

/// The volumes « Importer » sends now: a folder's files the library does not hold, and one
/// for each file dropped alone.
///
/// Counted on the sheets and not on the walk's files: an archive no one will read is never
/// announced (`Facts::Composed::leftOut`), and counted from the walk the button said
/// « Importer 2 tomes » over a universe that sent one.
inline int travelling(const Imports *imports)
{
    int total = 0;
    if (!imports)
        return total;
    for (const Card &card : imports->cards()) {
        if (!goesNow(card))
            continue;
        total += card.folder ? int(std::ranges::count_if(card.road.sheets,
                                                         [&card](const Sheet &sheet) {
                                                             return isFile(sheet.level)
                                                                    && sheet.role
                                                                           != Shape::Role::Unread
                                                                    && !held(card, sheet.at);
                                                         }))
                             : 1;
    }
    return total;
}

/// Finds the item an id names, or nothing.
inline Item itemOf(const QList<const Card *> &cards, const QString &id)
{
    const qsizetype slash = id.indexOf(u'/');
    if (slash < 0)
        return {};
    bool ok = false;
    const quint64 token = id.left(slash).toULongLong(&ok);
    if (!ok)
        return {};
    const QString at = id.mid(slash + 1);
    for (const Card *card : cards) {
        if (card->token != token)
            continue;
        for (const Sheet &sheet : card->road.sheets) {
            if (sheet.at == at)
                return Item{card, &sheet};
        }
    }
    return {};
}

inline bool isUniverseCard(const Card &card)
{
    return card.road.sheets.constFirst().level == Level::Universe;
}

/// Whether an item is drawn in the tree: a universe, a series, a declared edition.
inline bool inTheRail(const Item &item)
{
    if (!item.sheet || isFile(item.sheet->level))
        return false;
    if (item.sheet->at.isEmpty())
        return true;
    return item.sheet->level == Level::Work || item.sheet->level == Level::Edition;
}

// ——— Roles, as the shape read them ——————————————————————————————————————————————————

const QString ShelfIds = u"drop/"_s;

/// Where a card's `at` sits in its drop: the card is rooted at `within`.
inline QString inTheDrop(const QString &within, const QString &at)
{
    if (within.isEmpty())
        return at;
    return at.isEmpty() ? within : within + u'/' + at;
}

inline QString shelfIdOf(quint64 drop, const QString &at)
{
    return ShelfIds + QString::number(drop) + u'/' + at;
}

/// The drop and the place a shelf's id names, or nothing for an id that is no shelf's.
inline std::optional<std::pair<quint64, QString>> shelfOf(const QString &id)
{
    if (!id.startsWith(ShelfIds))
        return std::nullopt;
    const QString rest = id.mid(ShelfIds.size());
    const qsizetype slash = rest.indexOf(u'/');
    bool ok = false;
    const quint64 drop = slash < 0 ? 0 : rest.left(slash).toULongLong(&ok);
    if (!ok)
        return std::nullopt;
    return std::pair{drop, rest.mid(slash + 1)};
}

inline const Manifest::Node *nodeIn(const Manifest::Node &folder, const QString &at)
{
    if (folder.at == at)
        return &folder;
    for (const Manifest::Node &child : folder.children) {
        if (at == child.at || at.startsWith(child.at + u'/'))
            return nodeIn(child, at);
    }
    return nullptr;
}

/// The drop a card was read out of, as it stands now (`Imports::dropOf`).
inline const Shape::Drop *dropOfCard(const Imports *imports, const Card &card)
{
    return imports ? imports->dropOf(card.road.drop) : nullptr;
}

/// The drop a card hangs under in the list: the one it is read out of, or the one it was read
/// out of before it failed — a refused series stays under its shelf, with its error.
inline quint64 shelfDropOf(const Card &card)
{
    return card.road.drop != 0 ? card.road.drop : card.road.satIn;
}

/// Whether a card sits under a shelf of its drop rather than being the folder dropped.
inline bool shelved(const Imports *imports, const Card &card)
{
    return !card.road.within.isEmpty() && imports && imports->dropOf(shelfDropOf(card));
}

/// The shelves the frame draws for one drop: every folder above one of its cards, the
/// dropped folder included. A shelf inside a card is no node — it is out of the model there,
/// and nothing of it is read.
inline QSet<QString> shelvesOf(const QList<const Card *> &cards, quint64 drop)
{
    QSet<QString> out;
    for (const Card *card : cards) {
        ++spent().looks;
        if (shelfDropOf(*card) != drop || card->road.within.isEmpty())
            continue;
        for (QString at = parentOf(card->road.within);; at = parentOf(at)) {
            out.insert(at);
            if (at.isEmpty())
                break;
        }
    }
    return out;
}

/// What the frame says of a role: its label, how surely it is known, and whether it is a
/// proposal — neither said by a file nor what the scan reads anyway.
struct RoleSaid {
    int role = -1;
    QString label;
    Review::Origin tone = Review::Origin::Said;
    bool proposed = false;
    /// The confidence a line's chip says, when the role is still a guess to confirm.
    std::optional<Shape::Confidence> asked;
    bool nameMissing = false;
};

/// How sure the reading that gave `at` its role is: its own suggestion's, or that of the
/// folder above whose reading decided it — an edition of a series « à confirmer » is as
/// unsure as that series. A folder decided by a file or a click asks nothing, nor does
/// anything read from it.
inline Shape::Confidence confidenceAt(const Shape::Drop &drop, const QString &at)
{
    for (QString where = at;; where = parentOf(where)) {
        ++spent().looks;
        if (const Shape::Origin origin = drop.roles.value(where).origin;
            origin == Shape::Origin::Said || origin == Shape::Origin::Chosen)
            return Shape::Confidence::Certain;
        if (const auto said = drop.suggestions.constFind(where); said != drop.suggestions.cend())
            return said->confidence;
        if (where.isEmpty())
            return Shape::Confidence::Certain;
    }
}

/// The tones are the palette's three: Said for a file's word, Guessed for what asks nothing
/// — « probable », the scan's own rule, a role chosen — and Missing for what still asks.
/// A role chosen is not dressed as said: nothing on the disk says it until it is written.
inline RoleSaid roleSaid(Shape::Role role, Shape::Origin origin, Shape::Confidence confidence,
                  bool nameMissing)
{
    using Tone = Review::Origin;
    RoleSaid said;
    said.role = std::to_underlying(role);
    said.label = Words::role(role);
    said.nameMissing = nameMissing;
    if (role == Shape::Role::Unread) {
        said.tone = Tone::Missing;
        said.proposed = origin != Shape::Origin::Said;
        return said;
    }
    switch (origin) {
    case Shape::Origin::Said:
        said.tone = Tone::Said;
        break;
    case Shape::Origin::Evident:
        said.tone = nameMissing ? Tone::Missing : Tone::Guessed;
        break;
    case Shape::Origin::Guessed:
        said.proposed = confidence != Shape::Confidence::Certain;
        if (said.proposed)
            said.asked = confidence;
        said.tone = nameMissing || confidence == Shape::Confidence::ToConfirm ? Tone::Missing
                                                                            : Tone::Guessed;
        break;
    case Shape::Origin::Chosen:
        said.proposed = true;
        said.tone = nameMissing ? Tone::Missing : Tone::Guessed;
        break;
    }
    return said;
}

/// A series called « Vrac » whose title nobody has typed yet.
inline bool nameMissing(const Card &card, const Sheet &sheet)
{
    if (!card.road.untitled.contains(sheet.at))
        return false;
    const Field *title = fieldIn(sheet, u"title"_s);
    return title && title->origin == Facts::Origin::Missing;
}

inline RoleSaid roleOfSheet(const Imports *imports, const Card &card, const Sheet &sheet)
{
    const Shape::Drop *drop = dropOfCard(imports, card);
    const Shape::Confidence confidence =
        drop ? confidenceAt(*drop, inTheDrop(card.road.within, sheet.at))
             : Shape::Confidence::Certain;
    return roleSaid(sheet.role, sheet.roleOrigin, confidence, nameMissing(card, sheet));
}

inline RoleSaid roleOfShelf(const Shape::Drop &drop, const QString &at)
{
    const Shape::Choice choice = drop.roles.value(at);
    return roleSaid(choice.role, choice.origin, confidenceAt(drop, at), false);
}

/// An archive sitting at a universe's root, where the scan reads books and nothing else.
inline bool atAUniverseRoot(const Item &item)
{
    return isFile(item.sheet->level) && !item.sheet->at.contains(u'/')
           && isUniverseCard(*item.card);
}

inline QList<Item> rootArchivesOf(const Card &card)
{
    QList<Item> out;
    if (!isUniverseCard(card))
        return out;
    for (const Sheet &sheet : card.road.sheets) {
        if (atAUniverseRoot(Item{&card, &sheet}))
            out << Item{&card, &sheet};
    }
    return out;
}

/// Whether a card's own line says its reading rather than its values: a role still a guess
/// to confirm, or a series whose name is still to give.
inline bool asksItsReading(const RoleSaid &said)
{
    return said.asked.has_value() || said.nameMissing;
}

/// Whether « Livre seul » cannot be written on this archive, and why: its `oneshot.json` did
/// not read, or the archive itself did not — `Facts` reads no book out of either.
inline QString bookRefused(const Sheet &sheet)
{
    if (!isFile(sheet.level))
        return {};
    if (sheet.oneShotUnreadable)
        return Words::oneShotUnreadableReason();
    return sheet.trouble;
}

/// The role menu of the folder or archive at `at` in `drop`, `sheet` its own when it has one
/// — what `ReviewEdits::roleOptions` hands the screen, and what the tree's `changeable` is read
/// from, so the two never disagree.
inline QVariantList optionsAt(const Shape::Drop &drop, const QString &at, const Sheet *sheet)
{
    const Shape::Role current = sheet ? sheet->role : drop.roles.value(at).role;
    const QString refused = sheet ? bookRefused(*sheet) : QString();
    QVariantList out;
    for (const Shape::Option &option : Shape::options(drop, at)) {
        bool possible = option.possible;
        QString detail = option.detail;
        // `Shape` opens no archive, so it cannot know that this one's `oneshot.json` did not
        // read: written over, it would be replaced by a book nobody read.
        if (option.role == Shape::Role::Book && !refused.isEmpty()) {
            possible = false;
            detail = refused;
        }
        out << QVariantMap{{u"role"_s, std::to_underlying(option.role)},
                           {u"label"_s, Words::roleOption(option.role)},
                           {u"detail"_s, detail},
                           {u"possible"_s, possible},
                           {u"chosen"_s, option.role == current}};
    }
    return out;
}

/// `options` with each role the cards cannot take now greyed and saying so: offered, it was a
/// click that changed nothing and said nothing, while a card it touches was announced again.
inline QVariantList waiting(QVariantList options, const Imports *imports, quint64 drop,
                     const QString &at)
{
    if (!imports)
        return options;
    for (QVariant &one : options) {
        QVariantMap option = one.toMap();
        if (!option.value(u"possible"_s).toBool() || option.value(u"chosen"_s).toBool())
            continue;
        if (imports->roleWaits(drop, at, Shape::Role(option.value(u"role"_s).toInt()))) {
            option.insert(u"possible"_s, false);
            option.insert(u"detail"_s, Words::roleWaitsForTheCards());
            one = option;
        }
    }
    return options;
}

/// What a line's chip says of the roles at its place: whether another one can be chosen —
/// the ▾ — and, for a screen reader, the greyed ones with their reasons.
struct RoleChange {
    bool changeable = false;
    QString greyed;
};

inline RoleChange changeOf(const QVariantList &options)
{
    ++spent().looks;
    RoleChange out;
    QList<std::pair<QString, QString>> greyed;
    for (const QVariant &one : options) {
        const QVariantMap option = one.toMap();
        if (!option.value(u"possible"_s).toBool())
            greyed.append({option.value(u"label"_s).toString(),
                           option.value(u"detail"_s).toString()});
        else if (!option.value(u"chosen"_s).toBool())
            out.changeable = true;
    }
    out.greyed = Words::rolesGreyed(greyed);
    return out;
}

/// The frame's shelf at `at` of `drop`, when the id names one it draws.
inline bool isFrameShelf(const QList<const Card *> &cards, const Imports *imports, quint64 drop,
                  const QString &at)
{
    const Shape::Drop *kept = imports ? imports->dropOf(drop) : nullptr;
    return kept && kept->roles.value(at).role == Shape::Role::Shelf
           && shelvesOf(cards, drop).contains(at);
}

/// Whether one sheet holds `key` (`Fold::searchKey` of what was typed): in its name, its
/// folder's name, its title or one of its authors — folded the same way, so « Simón » is
/// found by « simon » and « MONSTER » finds « Monster ». Read and never written: a search
/// changes what is shown, not what any card says.
inline bool holds(const Item &item, const QString &key)
{
    ++spent().entries;
    const Sheet &sheet = *item.sheet;
    const QString folder =
        sheet.at.isEmpty() ? QFileInfo(item.card->path).fileName() : QFileInfo(sheet.at).fileName();
    QStringList said{nameOf(sheet), folder};
    if (const Field *title = fieldIn(sheet, u"title"_s);
        title && title->origin != Facts::Origin::Missing)
        said << title->value.toString();
    said << wordsOf(fieldIn(sheet, u"authors"_s));
    return std::ranges::any_of(said, [&key](const QString &one) {
        return Fold::searchKey(one).contains(key);
    });
}

/// Whether a line answers the search. A universe's line answers when one of its series
/// does: it is how the whole drop reaches them, and hidden it hid the series searched for.
inline bool answers(const Item &item, const QString &key)
{
    if (key.isEmpty() || holds(item, key))
        return true;
    if (item.sheet->level != Level::Universe)
        return false;
    return std::ranges::any_of(seriesOf(*item.card),
                               [&key](const Item &series) { return holds(series, key); });
}

/// The lines of `node` that answer the search `key`: what the list and its counters are
/// made of. The tree is not: it is how the drop is found again.
inline QList<Item> contentOf(const QList<const Card *> &cards, const QString &node,
                      const Imports *imports);
inline QList<Item> shownOf(const QList<const Card *> &cards, const QString &node,
                    const Imports *imports, const QString &key)
{
    QList<Item> items = contentOf(cards, node, imports);
    if (!key.isEmpty())
        items.removeIf([&key](const Item &item) { return !answers(item, key); });
    return items;
}

/// What the list of `frame` shows: its node's content, kept to its search.
inline QList<Item> shownIn(const Review::Frame &frame)
{
    return shownOf(cardsOf(frame.imports), frame.node, frame.imports, frame.searchKey);
}

/// The cards under the shelf at `at` of `drop`.
inline QList<Item> cardsOnShelf(const QList<const Card *> &cards, quint64 drop, const QString &at)
{
    QList<Item> out;
    for (const Card *card : cards) {
        const QString &within = card->road.within;
        if (shelfDropOf(*card) == drop && !within.isEmpty()
            && (at.isEmpty() || within.startsWith(at + u'/')))
            out << Item{card, &card->road.sheets.constFirst()};
    }
    return out;
}

/// The lines the chosen node holds: a universe its archives and its series, a series or an
/// edition its files, a shelf its cards, the whole drop and « Sans univers » their cards.
inline QList<Item> contentOf(const QList<const Card *> &cards, const QString &node,
                      const Imports *imports)
{
    QList<Item> out;
    if (node == WholeNode || node == Loose) {
        for (const Card *card : cards) {
            if (node == WholeNode || (!isUniverseCard(*card) && !shelved(imports, *card)))
                out << Item{card, &card->road.sheets.constFirst()};
        }
        return out;
    }
    if (const auto shelf = shelfOf(node))
        return cardsOnShelf(cards, shelf->first, shelf->second);
    const Item item = itemOf(cards, node);
    if (!item.sheet)
        return out;
    if (item.sheet->level == Level::Universe)
        return rootArchivesOf(*item.card) + seriesOf(*item.card);
    // A series lists its editions and not their volumes put end to end: 76 lines of two editions
    // could not be told apart, and the edition is what has an editor of its own. One goes down
    // into an edition for its volumes.
    if (item.sheet->level == Level::Work && !editionsOf(item).isEmpty()) {
        for (const Sheet &sheet : item.card->road.sheets) {
            if (sheet.level == Level::Edition && under(sheet.at, item.sheet->at))
                out << Item{item.card, &sheet};
        }
        return out;
    }
    return filesOf(item);
}

/// What a card read as a whole holds, folder by folder — for the line of a card whose
/// reading is asked: its counts are what tells two editions from two series at a glance.
inline QString heldBy(const Card &card)
{
    QList<std::pair<QString, qint64>> folders;
    for (const Manifest::Node &child : card.road.node.children) {
        const qint64 volumes = child.volumes();
        spent().entries += volumes;
        folders << std::pair{child.name, volumes};
    }
    spent().entries += card.road.node.files.size();
    return Words::foldersHeld(folders, card.road.node.files.size());
}

/// A declaration over one the library holds is written only when its box is ticked: the
/// count said `work.json` for a series whose box nobody had ticked, and the import wrote
/// none.
inline QSet<QString> untickedOf(const Card &card)
{
    QSet<QString> unticked;
    for (const Api::Declaration &one : card.road.declarations) {
        if (!card.road.declaring.contains(one.path))
            unticked.insert(one.path);
    }
    return unticked;
}

/// Whether a rewrite whose `entry.json` is `entryJson` writes one: not when it is the one
/// `sheet` already carries, sent back as it was.
inline bool rewritesEntry(const QByteArray &entryJson, const Sheet *sheet)
{
    if (entryJson.isEmpty())
        return false;
    if (!sheet || sheet->own.isEmpty())
        return true;
    return entryJson != QJsonDocument(sheet->own).toJson(QJsonDocument::Compact);
}

/// Where a sidecar's name stands in the model's order, top to bottom; after all of them for
/// any other name.
inline qsizetype rankOf(const QString &name)
{
    static const QStringList Order{u"universe.json"_s, u"work.json"_s, u"edition.json"_s,
                                   u"entry.json"_s, u"oneshot.json"_s};
    const qsizetype at = Order.indexOf(name);
    return at < 0 ? Order.size() : at;
}

/// « Ce qui sera écrit » under the folder at `at` of a card, counted by file name: every
/// sidecar created or changed, the `entry.json` and `oneshot.json` of every rewrite of a
/// file the library does not hold. An `entry.json` sent back as it was is not counted.
inline QVariantList writesOf(const Card &card, const Facts::Composed &composed, const QString &at)
{
    QHash<QString, QByteArray> before;
    for (const Manifest::Sidecar &one : card.road.tree.sidecars)
        before.insert(one.path, one.json);
    const QSet<QString> unticked = untickedOf(card);
    QHash<QString, int> counts;
    for (const Manifest::Sidecar &one : composed.sidecars) {
        if (!under(parentOf(one.path), at) || unticked.contains(one.path))
            continue;
        if (const auto was = before.constFind(one.path);
            was != before.cend() && *was == one.json)
            continue;
        ++counts[QFileInfo(one.path).fileName()];
    }
    QHash<QString, const Sheet *> sheets;
    for (const Sheet &sheet : card.road.sheets)
        sheets.insert(sheet.at, &sheet);
    for (auto it = composed.rewrites.cbegin(); it != composed.rewrites.cend(); ++it) {
        if (held(card, it.key()) || !under(it.key(), at))
            continue;
        if (rewritesEntry(it->entryJson, sheets.value(it.key())))
            ++counts[u"entry.json"_s];
        if (!it->oneShotJson.isEmpty())
            ++counts[u"oneshot.json"_s];
    }
    // The model's order, top to bottom, then whatever else in the order of its name.
    QStringList names = counts.keys();
    std::ranges::sort(names, [](const QString &one, const QString &other) {
        const qsizetype a = rankOf(one);
        if (const qsizetype b = rankOf(other); a != b)
            return a < b;
        return one < other;
    });
    QVariantList out;
    for (const QString &name : names)
        out << QVariantMap{{u"name"_s, name},
                           {u"count"_s, counts.value(name)},
                           {u"text"_s, Words::writtenTimes(name, counts.value(name))}};
    return out;
}

/// The readings of the folder at `at` of `drop` and why the first, into `sheet`. A reading
/// whose role the menu greys where the folder now stands is left out: offering it would
/// offer a click `Imports::setReading` refuses.
inline void readingsInto(QVariantMap &sheet, const Shape::Drop &drop, const QString &at,
                  bool nameToGive)
{
    const auto said = drop.suggestions.constFind(at);
    if (said == drop.suggestions.cend())
        return;
    const QList<Shape::Option> options = Shape::options(drop, at);
    QList<int> shown;
    for (int index = 0; index < said->readings.size(); ++index) {
        const Shape::Role role = said->readings.at(index).roles.value(at);
        if (std::ranges::any_of(options, [role](const Shape::Option &one) {
                return one.role == role && one.possible;
            }))
            shown << index;
    }
    QVariantList readings;
    for (const int index : std::as_const(shown)) {
        const Shape::Reading &reading = said->readings.at(index);
        // The folder's own role, and only it: a reading counts the roles below as it read
        // them, and one chosen down there since made every reading of the shelf above look
        // not in force.
        const bool chosen = drop.roles.value(at).role == reading.roles.value(at);
        // The first reading is the one proposed. A name to give is said before « Plus
        // probable »: whichever reading is confirmed, the name is still missing.
        QString badge;
        // Its look, as a number the screen dresses: a name to give is a fault to mend, in
        // the alert's tokens; « Plus probable » is a guess, in a guess's. Told apart here and
        // not by comparing French words in the QML.
        Review::Origin badgeTone = Review::Origin::Guessed;
        if (index == 0 && nameToGive) {
            badge = Words::nameToGive();
            badgeTone = Review::Origin::Missing;
        } else if (index == 0 && shown.size() >= 2) {
            badge = Words::mostLikely();
        }
        readings << QVariantMap{
            {u"index"_s, index},
            {u"label"_s, Words::readingName(reading.roles.value(at), reading.universes,
                                            reading.works, reading.editions)},
            {u"summary"_s, Words::readingSummary(reading.universes, reading.works,
                                                 reading.editions, reading.volumes)},
            {u"chosen"_s, chosen},
            {u"badge"_s, badge},
            {u"badgeTone"_s, std::to_underlying(badgeTone)}};
    }
    QVariantList clues;
    for (const Shape::Clue &clue : said->clues)
        clues << QVariantMap{{u"forIt"_s, clue.forIt}, {u"text"_s, clue.text}};
    sheet.insert(u"readings"_s, readings);
    sheet.insert(u"clues"_s, clues);
    QString cluesTitle;
    if (!clues.isEmpty())
        cluesTitle = shown.size() >= 2 ? Words::whyTheFirst() : Words::why();
    sheet.insert(u"cluesTitle"_s, cluesTitle);
}

/// Where an archive at a universe's root can go: a book, or a volume of a series — greyed,
/// since filing it means moving it.
inline QVariantList placeOf(const Shape::Drop &drop, const QString &at, const Sheet &sheet)
{
    using enum Shape::Role;
    const QList<Shape::Option> options = Shape::options(drop, at);
    QVariantList out;
    for (const Shape::Role role : {Book, Volume}) {
        const auto option = std::ranges::find(options, role, &Shape::Option::role);
        bool possible = option != options.cend() && option->possible;
        QString detail = option != options.cend() ? option->detail : QString();
        if (role == Book) {
            if (const QString refused = bookRefused(sheet); !refused.isEmpty()) {
                possible = false;
                detail = refused;
            } else if (possible && sheet.roleOrigin != Shape::Origin::Said) {
                detail = Words::declareABookDetail();
            }
        }
        out << QVariantMap{{u"role"_s, std::to_underlying(role)},
                           {u"label"_s, role == Book ? Words::declareABook()
                                                                  : Words::fileInASeries()},
                           {u"detail"_s, detail},
                           {u"chosen"_s, sheet.role == role},
                           {u"possible"_s, possible}};
    }
    return out;
}

/// Whether any role the frame draws is a proposal: its folders' — shelves above the cards
/// included — and, unless `foldersOnly`, its archives at a universe's root.
inline bool anyProposed(const QList<const Card *> &cards, const Imports *imports, bool foldersOnly)
{
    QSet<quint64> drops;
    for (const Card *card : cards) {
        for (const Sheet &sheet : card->road.sheets) {
            if (const Item item{card, &sheet};
                isFile(sheet.level) && (foldersOnly || !atAUniverseRoot(item)))
                continue;
            if (roleOfSheet(imports, *card, sheet).proposed)
                return true;
        }
        if (shelved(imports, *card))
            drops.insert(card->road.drop);
    }
    for (const quint64 drop : std::as_const(drops)) {
        const Shape::Drop *kept = imports->dropOf(drop);
        for (const QString &at : shelvesOf(cards, drop)) {
            if (roleOfShelf(*kept, at).proposed)
                return true;
        }
    }
    return false;
}

/// The fields whose words the field `key` offers. Whoever writes may draw, and the other way
/// round: « Toriyama » typed under the drawing was offered nothing, having been met only under
/// the writing.
inline QStringList wordKeysOf(const QString &key)
{
    const bool credit = key == u"authors"_s || key == u"artists"_s;
    return credit ? QStringList{u"authors"_s, u"artists"_s} : QStringList{key};
}

/// Counts the words `sheet` holds under `keys`, folded, into `counts`; a word met for the
/// first time joins `met`, and `spelling` keeps how it was spelt there.
inline void meetIn(const Sheet &sheet, const QStringList &keys, QHash<QString, int> &counts,
            QHash<QString, QString> &spelling, QStringList &met)
{
    for (const QString &each : keys) {
        for (const QString &word : wordsOf(fieldIn(sheet, each))) {
            const QString folded = Fold::searchKey(word);
            if (!counts.contains(folded)) {
                met << folded;
                spelling.insert(folded, word);
            }
            ++counts[folded];
        }
    }
}

/// The words the field `key` holds anywhere in the frame, the most frequent first and each
/// under the spelling met first: what a list field offers, so that a name typed once on a
/// volume is not typed again, differently, on the next.
///
/// Not kept: every sheet of the frame is walked again for each list field of the sheet shown,
/// four walks of the whole queue each time a sheet is drawn, counted in `Cost::vocabulary`.
///
/// Then the names the library already holds (`library`, `ReviewEdits::setLibraryWords`), each not
/// met in the frame: a series imported among ten others by the same author offered nothing
/// of him, and a name retyped with a typo is a second author.
inline QStringList vocabularyOf(const QList<const Card *> &cards, const QString &key,
                         const QVariantMap &library)
{
    QHash<QString, int> counts;
    QHash<QString, QString> spelling;
    QStringList met;
    const QStringList keys = wordKeysOf(key);
    for (const Card *card : cards) {
        for (const Sheet &sheet : card->road.sheets) {
            ++spent().vocabulary;
            meetIn(sheet, keys, counts, spelling, met);
        }
    }
    std::ranges::stable_sort(met, [&counts](const QString &one, const QString &other) {
        return counts.value(one) > counts.value(other);
    });
    QStringList out;
    for (const QString &one : std::as_const(met))
        out << spelling.value(one);
    for (const QString &each : keys) {
        for (const QString &word : library.value(each).toStringList()) {
            const QString folded = Fold::searchKey(word);
            if (!counts.contains(folded)) {
                counts.insert(folded, 0);
                out << word;
            }
        }
    }
    return out;
}

/// The reading orders a universe's sheet says, as the server will read them.
inline std::optional<Orders::Universe> ordersOf(const Sheet &sheet)
{
    const Field *orders = fieldIn(sheet, u"orders"_s);
    if (sheet.level != Level::Universe || !orders || orders->origin == Facts::Origin::Missing)
        return std::nullopt;
    QJsonObject said{{u"orders"_s, orders->value}};
    if (const Field *chosen = fieldIn(sheet, u"defaultOrder"_s);
        chosen && chosen->origin != Facts::Origin::Missing)
        said.insert(u"defaultOrder"_s, chosen->value);
    return Orders::read(said);
}

/// The orders of a universe another one reads: through one of its inclusions, or by writing
/// its steps again.
inline QSet<int> readByOthers(const Orders::Universe &universe, const Orders::Plan &plan,
                       const QList<Orders::Copy> &copies)
{
    QSet<int> read;
    for (int at = 0; at < universe.orders.size(); ++at) {
        for (int step = 0; step < universe.orders.at(at).steps.size(); ++step) {
            if (const int target = plan.target(at, step); target >= 0 && target != at)
                read.insert(target);
        }
    }
    for (const Orders::Copy &copy : copies) {
        if (copy.of != copy.order)
            read.insert(copy.of);
    }
    return read;
}

/// `{id, name, line, isDefault, subset}` for each order of a universe, and the note saying
/// that one of them writes again what another holds.
inline std::pair<QVariantList, QString> ordersSaid(const Orders::Universe &universe)
{
    const qint64 before = Orders::cost().looks;
    const Orders::Plan plan(universe);
    const QList<Orders::Copy> copies = Orders::copies(universe);
    const QSet<int> read = readByOthers(universe, plan, copies);
    const auto nameOf = [&universe](int at) {
        const Orders::Order &order = universe.orders.at(at);
        return order.name.isEmpty() ? Orders::declaredId(order, at) : order.name;
    };
    // Flattened as the scan flattens them, in turn and from one allowance: an order the
    // server keeps without steps is counted on the steps it writes, and costs no more.
    Orders::Budget budget;
    QVariantList out;
    for (int at = 0; at < universe.orders.size(); ++at) {
        const Orders::Order &order = universe.orders.at(at);
        const auto written = int(order.steps.size());
        // An order the scan disregards for its id is not flattened there, and costs the
        // others nothing of their allowance.
        const std::optional<QList<Orders::Step>> flat =
            at < Orders::MostOrders && !plan.disregarded(at) ? plan.flatten(at, &budget)
                                                              : std::nullopt;
        const int steps = flat ? int(flat->size()) : written;
        const auto includes = int(std::ranges::count_if(
            order.steps, [](const Orders::Step &step) { return !step.include.isEmpty(); }));
        // What the order does not write itself: the steps its inclusions read in place, or,
        // with none, the steps it writes again from another order.
        int copied = std::max(0, steps - (written - includes));
        if (includes == 0) {
            copied = 0;
            for (const Orders::Copy &copy : copies)
                copied += copy.order == at ? copy.count : 0;
        }
        const QString id = Orders::declaredId(order, at);
        out << QVariantMap{
            {u"id"_s, id},
            {u"name"_s, nameOf(at)},
            {u"line"_s, Words::orderLine(Orders::worksIn(flat.value_or(order.steps)), steps,
                                         copied, includes > 0)},
            {u"isDefault"_s, !universe.defaultOrder.isEmpty() && universe.defaultOrder == id},
            {u"subset"_s, read.contains(at)}};
    }
    spent().orders += Orders::cost().looks - before;
    const QString note = copies.isEmpty()
        ? QString()
        : Words::ordersCopied(nameOf(copies.constFirst().of), nameOf(copies.constFirst().order));
    return {out, note};
}

/// Where the values of the frame come from, as the line under the title names it.
inline Words::Source sourceOf(const QList<const Card *> &cards)
{
    bool leaf = false;
    bool comicInfo = false;
    for (const Card *card : cards) {
        for (const Sheet &sheet : card->road.sheets) {
            // A file says Leaf when it carries its `entry.json` or its `oneshot.json`; a
            // folder, when something in its sidecar was said there and not typed here.
            if (isFile(sheet.level)) {
                leaf = leaf || !sheet.own.isEmpty() || !sheet.oneShot.isEmpty();
                comicInfo = comicInfo || sheet.comicInfo.carried;
            } else {
                leaf = leaf || std::ranges::any_of(sheet.fields, [](const Field &field) {
                    return field.origin == Facts::Origin::Said && !field.edited;
                });
            }
        }
    }
    if (leaf && comicInfo)
        return Words::Source::Several;
    if (leaf)
        return Words::Source::Leaf;
    if (comicInfo)
        return Words::Source::ComicInfo;
    return Words::Source::Nothing;
}

/// The cards of the tree, in its order, by token: shelves first, then universes, then the
/// series outside any.
inline QList<quint64> tokensInOrder(const QVariantList &whole)
{
    QList<quint64> out;
    for (const QVariant &one : whole) {
        const QString id = one.toMap().value(u"id"_s).toString();
        if (!id.endsWith(u'/') || id.count(u'/') != 1)
            continue;
        bool ok = false;
        if (const quint64 token = id.chopped(1).toULongLong(&ok); ok && !out.contains(token))
            out << token;
    }
    return out;
}

/// A sheet of `card` that goes and still asks something, its containers or its files: what
/// the frame opens on, and what « Revoir la suivante » goes to.
inline std::optional<Item> stopOf(const Card &card, bool files)
{
    // Let go, a card asks nothing any more: half an import confirmed, closed and opened
    // again, opened on a series already on its way rather than on what was left.
    if (!Carrier::correctable(card))
        return std::nullopt;
    for (const Sheet &sheet : card.road.sheets) {
        const Item item{&card, &sheet};
        if (isFile(sheet.level) == files && doing(item) && Facts::needsReview(sheet))
            return item;
    }
    return std::nullopt;
}

/// What a card asks first: its refusal, else a container's sheet, else a file's — one
/// value said for a series is said for every volume in it. Nothing when it asks nothing.
inline std::optional<Item> firstToReview(const Card &card)
{
    if (card.stage == Card::Stage::Failed)
        return Item{&card, &card.road.sheets.constFirst()};
    if (std::optional<Item> container = stopOf(card, false))
        return container;
    return stopOf(card, true);
}

/// The node and the sheet the frame opens on for `item`.
inline std::pair<QString, QString> placeOfReview(const Imports *imports, const Item &item)
{
    const Card &card = *item.card;
    const Sheet &sheet = *item.sheet;
    QString node = WholeNode;
    if (!isFile(sheet.level)) {
        node = inTheRail(item) ? idOf(item) : WholeNode;
        // A card whose own reading is asked opens among the cards of its shelf, its readings
        // side by side: opened on its files, the list showed volumes while the question was
        // what the folder is.
        if (sheet.at.isEmpty() && shelved(imports, card)
            && asksItsReading(roleOfSheet(imports, card, sheet)))
            node = shelfIdOf(card.road.drop, parentOf(card.road.within));
    } else {
        // The list is the series the file belongs to, and the sheet the file — or the
        // universe, for an archive at its root.
        if (atAUniverseRoot(item))
            node = idOf(Item{&card, &card.road.sheets.constFirst()});
        for (const Item &series : seriesOf(card)) {
            if (under(sheet.at, series.sheet->at))
                node = idOf(series);
        }
    }
    return {node, idOf(item)};
}


/// Whether an id still names something the frame shows.
inline bool resolves(const Imports *imports, const QString &id)
{
    if (id == WholeNode || id == Loose)
        return true;
    const QList<const Card *> cards = cardsOf(imports);
    if (const auto shelf = shelfOf(id))
        return isFrameShelf(cards, imports, shelf->first, shelf->second);
    return itemOf(cards, id).sheet != nullptr;
}

/// The id of what stands at `at` of `drop` now: the card holding it, or the shelf it is.
inline QString idAt(const Imports *imports, quint64 drop, const QString &at)
{
    const QList<const Card *> cards = cardsOf(imports);
    for (const Card *card : cards) {
        const QString &within = card->road.within;
        if (card->road.drop != drop || !under(at, within))
            continue;
        const QString id = QString::number(card->token) + u'/'
                           + (within.isEmpty() ? at : at.mid(within.size() + 1));
        if (itemOf(cards, id).sheet)
            return id;
    }
    if (isFrameShelf(cards, imports, drop, at))
        return shelfIdOf(drop, at);
    return WholeNode;
}

} // namespace ReviewInternals

