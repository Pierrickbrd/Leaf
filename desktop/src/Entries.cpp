#include "Entries.h"
#include "Rearrange.h"

#include "Words.h"

#include <QDebug>
#include <QJsonArray>

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

/// One line of the panel, said only when it has something to say.
void addNamed(QVariantList &lines, const QString &name, const QString &value)
{
    if (!value.isEmpty())
        lines << QVariantMap{{u"name"_s, name}, {u"value"_s, value}};
}

/// What the panel of a volume says of it, in the order the reader's panel says the same things;
/// the file's own lines come after, since they are what the library knows and the reader does not.
QVariantList factLines(const Listing::Line &line, bool webtoon, bool started, bool finished)
{
    using Words::FileFact;
    using enum Words::ReaderFact;
    QVariantList lines;
    for (const Words::CreditLine &credit :
         Words::creditLines(line.file.credits.authors, line.file.credits.artists))
        addNamed(lines, credit.label, credit.names.join(u", "_s));
    const bool paged = !webtoon && line.file.pageCount > 0;
    addNamed(lines, Words::readerFact(Pages),
             paged ? QString::number(line.file.pageCount) : QString());
    addNamed(lines, Words::readerFact(Published),
             line.file.publishedOn ? Words::readerPublished(*line.file.publishedOn) : QString());
    addNamed(lines, Words::readerFact(Isbn), line.file.isbn.value_or(QString()));
    addNamed(lines, Words::readerFact(Read),
             started ? Words::readerReadAt(line.read->page, line.file.pageCount, finished, webtoon)
                     : QString());
    addNamed(lines, Words::fileFact(FileFact::File), line.file.file);
    addNamed(lines, Words::fileFact(FileFact::Size),
             line.file.size > 0 ? Words::size(line.file.size) : QString());
    addNamed(lines, Words::fileFact(FileFact::Added),
             line.file.addedAt.has_value() ? Words::moment(*line.file.addedAt) : QString());
    return lines;
}

/// « 54 p. » — what a file weighs in pages, and nothing at nought: a volume whose page count
/// was never read says so by saying nothing rather than by claiming none.
QString pagesOf(int pages)
{
    return pages > 0 ? u"%1 p."_s.arg(pages) : QString();
}

/// The separator an arc begins on: its name, its range in its own unit, and how deep it sits.
QVariant separatorRow(const Api::Arc &arc, int depth, Entries::Role role)
{
    using enum Entries::Role;
    switch (role) {
    case Title:
        return arc.name;
    case Detail:
        return Words::arcRange(arc.unit, arc.from, arc.to);
    case Kind_:
        return QVariant::fromValue(Entries::Kind::Arc);
    case Depth:
        return depth;
    default:
        return {};
    }
}

/// One of the two stretches of chapters either side of a frontier inside a volume.
QVariant stretchRow(const QString &range, Entries::Role role)
{
    using enum Entries::Role;
    switch (role) {
    case Detail:
        return range;
    case Kind_:
        return QVariant::fromValue(Entries::Kind::Range);
    default:
        return {};
    }
}

/// A hole where a volume is not: a number, a word, and nothing that can be opened.
QVariant gapRow(double number, Entries::Role role)
{
    using enum Entries::Role;
    switch (role) {
    case Number:
        return Words::number(number);
    case Title:
        return Words::missingLabel(1);
    case State_:
        return QVariant::fromValue(Entries::State::Missing);
    case Kind_:
        return QVariant::fromValue(Entries::Kind::Gap);
    case Caption:
        return Words::titled(Words::number(number), Words::missingLabel(1));
    default:
        return {};
    }
}

/// The title a file shows: its own, or for a chapter that has none the chapter's number.
QString titleShown(const Api::Entry &file)
{
    if (!file.title.has_value() && file.kind == Api::Entry::Kind::Chapter
        && file.sortKey.has_value())
        return Words::chapterNamed(*file.sortKey);
    return file.title.value_or(QString());
}

Entries::State stateRead(const std::optional<Api::Progress> &read)
{
    using enum Entries::State;
    if (!read.has_value())
        return NeverRead;
    // `finished` says where the reader stands now; a volume being read again is in
    // progress, whatever it has been before.
    if (read->finished)
        return Read;
    return read->page > 0 ? InProgress : NeverRead;
}

/// How far a file is read: all of it when finished, whatever the page count says (a finished
/// file whose count was lost read « 0 % » in the list and « all » in its card, from two copies
/// of this arithmetic), the share of its pages otherwise.
qreal fractionRead(const std::optional<Api::Progress> &read)
{
    if (!read.has_value())
        return 0.0;
    if (read->finished)
        return 1.0;
    if (read->pageCount <= 0)
        return 0.0;
    return std::clamp(qreal(read->page) / qreal(read->pageCount), qreal(0), qreal(1));
}

QString percentShown(const std::optional<Api::Progress> &read)
{
    if (!read.has_value() || read->finished || read->page <= 0 || read->pageCount <= 0)
        return QString();
    return Words::percentRead(qreal(read->page) / qreal(read->pageCount));
}

/// A file, and the record that may or may not stand beside it.
QVariant fileRow(const Api::Entry &file, const std::optional<Api::Progress> &read,
                 const QString &address, bool mixed, Entries::Role role)
{
    using enum Entries::Role;
    switch (role) {
    case EntryId:
        return file.id;
    case Cover:
        return address.isEmpty() ? QString()
                                 : Server::entryCover(address, file.id);
    case FileName:
        return file.file;
    case Chapters:
        return file.chapterCount;
    case Credits:
        return Words::volumeCredits(file);
    case Number:
        return file.number.has_value() ? Words::number(*file.number) : QString();
    case Title:
        return titleShown(file);
    case Pages:
        return pagesOf(file.pageCount);
    case Weight:
        return QVariant::fromValue(file.size);
    case State_:
        return QVariant::fromValue(stateRead(read));
    case HowFarRead:
        return fractionRead(read);
    case TimesFinished:
        return read.has_value() ? Words::timesFinished(read->timesFinished) : QString();
    case Kind_:
        return QVariant::fromValue(Entries::Kind::File);
    case Caption:
        return Words::tileCaption(file);
    case Borrowed:
        return file.borrowedCover;
    case CoverNumber: {
        const std::optional<double> shown = Api::numberOf(file);
        return shown.has_value() ? Words::number(*shown) : QString();
    }
    case KindWord:
        return mixed ? Words::coverWord(file.kind) : QString();
    case ReadPercent:
        return percentShown(read);
    case IsChapter:
        return file.kind == Api::Entry::Kind::Chapter;
    case Detail:
    case Depth:
        return {};
    }
    return {};
}

// The arcs woven into the list: `Listing`, in the header, says why these are not methods.
using Listing::Line;

/// The line an arc begins at, or -1 when no file of this edition reaches it.
qsizetype beginsAt(const QList<Line> &all, const Api::Arc &arc)
{
    // A volume range starts at the first file numbered that high; a chapter range starts
    // inside the last file whose own first chapter is below it — `sortKey` being « the first
    // chapter's number, otherwise the volume number ».
    const bool byVolume = arc.unit == Api::Arc::Unit::Volume;
    qsizetype at = -1;
    for (qsizetype i = 0; i < all.size(); ++i) {
        const Line &line = all.at(i);
        if (line.arc.has_value() || !line.range.isEmpty())
            continue;
        const std::optional<double> key = byVolume ? line.file.number : line.file.sortKey;
        if (!key.has_value())
            continue;
        if (byVolume && *key >= arc.from)
            return i;
        if (!byVolume && *key <= arc.from)
            at = i;
    }
    return at;
}

/// The first chapter of the file after this one, which is what bounds the stretch above it.
/// The last file of an edition has no neighbour, and its range is written open.
std::optional<double> nextKey(const QList<Line> &all, qsizetype after)
{
    for (qsizetype i = after + 1; i < all.size(); ++i) {
        const Line &line = all.at(i);
        if (line.arc.has_value() || !line.range.isEmpty() || line.missingNumber.has_value())
            continue;
        if (line.file.sortKey.has_value())
            return line.file.sortKey;
    }
    return std::nullopt;
}

/// Draws a frontier that falls *inside* a file: the file, then the stretch before it, the
/// separator, and the stretch after — `first` being that file's own first chapter.
void cutOpen(QList<Line> &all, qsizetype at, double first, const Api::Arc &arc,
             const Line &separator)
{
    // The frontier is inside a line, so it is inside the line that it is drawn: the file
    // keeps its place, and under it come the two stretches either side of the marker. Not
    // the chapters themselves — a range is not something one opens, and `startPage` is null
    // on most libraries.
    Line before;
    before.range = Words::chapterRange(first, arc.from - 1);
    Line after;
    const std::optional<double> next = nextKey(all, at);
    after.range = next.has_value() ? Words::chapterRange(arc.from, *next - 1)
                                   : Words::fromChapter(arc.from);
    all.insert(at + 1, after);
    all.insert(at + 1, separator);
    all.insert(at + 1, before);
}

/// Every separator put where its arc begins, and the one volume an arc runs through cut into
/// the two stretches either side of the frontier.
QList<Line> woven(const QList<Line> &files, const QList<Api::Arc> &arcs)
{
    QList<Line> all = files;
    if (arcs.isEmpty())
        return all;

    // A saga holds its arcs, and one level of indentation is drawn: past that the eye loses
    // the thread. The parent has to be one of this edition's arcs — the scan guarantees it,
    // and a link to nothing indents nothing.
    const auto declared = [&arcs](const QString &id) {
        return std::ranges::any_of(arcs, [&id](const Api::Arc &one) { return one.id == id; });
    };

    for (const Api::Arc &arc : arcs) {
        Line separator;
        separator.arc = arc;
        separator.depth = arc.parentId.has_value() && declared(*arc.parentId) ? 1 : 0;

        const qsizetype at = beginsAt(all, arc);
        if (at < 0)
            continue;
        const std::optional<double> key = arc.unit == Api::Arc::Unit::Volume
                                              ? all.at(at).file.number
                                              : all.at(at).file.sortKey;
        // A chapter range beginning above this file's own first chapter runs *through* it.
        // Anything else begins at a line, and the separator goes above that line.
        if (arc.unit == Api::Arc::Unit::Volume || !key.has_value() || *key >= arc.from) {
            all.insert(at, separator);
            continue;
        }
        cutOpen(all, at, *key, arc, separator);
    }
    return all;
}

/// The states of one answer, by the entry they belong to.
QHash<QString, Api::Progress> statesIn(const Server::Answer &answer)
{
    QHash<QString, Api::Progress> where;
    for (const QJsonValue &one : answer.body.array()) {
        if (!one.isObject())
            continue;
        const Api::Read<Api::Progress> read = Api::progress(one.toObject());
        if (read.ok())
            where.insert(read.value->entryId, *read.value);
    }
    return where;
}

/// Puts the reading states on the lines that are files: a gap has none to be read.
void applyStates(QList<Listing::Line> &lines, const QHash<QString, Api::Progress> &states)
{
    for (Listing::Line &line : lines) {
        if (line.missingNumber.has_value())
            continue;
        const auto found = states.constFind(line.file.id);
        if (found != states.constEnd())
            line.read = *found;
    }
}

/// The arcs of one answer, in their order. A refusal or an entry that does not read costs the
/// separators and nothing else.
QList<Api::Arc> arcsIn(const Server::Answer &answer)
{
    QList<Api::Arc> arcs;
    if (!answer.went() || !answer.body.isArray())
        return arcs;
    for (const QJsonValue &one : answer.body.array()) {
        if (!one.isObject())
            continue;
        if (const Api::Read<Api::Arc> read = Api::arc(one.toObject()); read.ok())
            arcs.append(*read.value);
    }
    std::ranges::stable_sort(arcs, {}, &Api::Arc::position);
    return arcs;
}

} // namespace

Entries *Entries::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — the volumes of a series "
                              "will stay empty");
    }
    return new Entries(server);
}

Entries::Entries(Server *server, QObject *parent)
    : QAbstractListModel(parent)
    , m_server(server)
{
    // One shot per pause in the typing, and the list is narrowed once the pause is over —
    // the arrangement `Shelf` uses for its own field, down to the number it waits.
    m_settling.setSingleShot(true);
    connect(&m_settling, &QTimer::timeout, this, &Entries::rebuild);
}

int Entries::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_shown.size());
}

QString Entries::readingEntry() const
{
    // The same rule as `reading`, over every file — numbered or not.
    for (const Line &line : m_files) {
        if (line.read.has_value() && !line.read->finished)
            return line.file.id;
    }
    return {};
}

double Entries::reading() const
{
    // A record exists only for a file somebody opened, so an unfinished record *is* the
    // volume being read. The first, because a reader is in one place: two open volumes is a
    // library where one was left behind, and the earlier one is where the story stands.
    for (const Line &line : m_files) {
        if (line.read.has_value() && !line.read->finished && line.file.number.has_value())
            return *line.file.number;
    }
    return std::numeric_limits<double>::quiet_NaN();
}

QVariant Entries::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_shown.size())
        return {};
    const Line &line = m_shown.at(index.row());
    const auto which = Role(role);

    // Four kinds of row and only one of them is a file. A separator, a stretch of chapters
    // and a gap each answer for themselves: none has an identifier, a weight or a mark, and
    // a delegate reading an empty identifier draws no menu on any of them. One function per
    // kind rather than four switches in a row, which is one function nobody could read.
    if (line.arc.has_value())
        return separatorRow(*line.arc, line.depth, which);
    if (!line.range.isEmpty())
        return stretchRow(line.range, which);
    if (line.missingNumber.has_value())
        return gapRow(*line.missingNumber, which);
    return fileRow(line.file, line.read, m_server == nullptr ? QString() : m_server->address(),
                   m_mixed, which);
}

QHash<int, QByteArray> Entries::roleNames() const
{
    QHash<int, QByteArray> named;
    using enum Role;
    // `entryId` and not `id`, for the reason the shelf gives: `id` is QML's own word for a
    // component's name, and a role called that is a trap laid for whoever writes the delegate.
    named.insert(qToUnderlying(EntryId), "entryId");
    named.insert(qToUnderlying(Number), "number");
    named.insert(qToUnderlying(Title), "title");
    named.insert(qToUnderlying(Pages), "pages");
    named.insert(qToUnderlying(Weight), "weight");
    named.insert(qToUnderlying(State_), "state");
    named.insert(qToUnderlying(HowFarRead), "howFarRead");
    named.insert(qToUnderlying(TimesFinished), "timesFinished");
    named.insert(qToUnderlying(Kind_), "kind");
    named.insert(qToUnderlying(Detail), "detail");
    named.insert(qToUnderlying(Depth), "depth");
    named.insert(qToUnderlying(Cover), "cover");
    named.insert(qToUnderlying(FileName), "fileName");
    named.insert(qToUnderlying(Chapters), "chapters");
    named.insert(qToUnderlying(Credits), "credits");
    named.insert(qToUnderlying(Caption), "caption");
    named.insert(qToUnderlying(Borrowed), "borrowed");
    named.insert(qToUnderlying(CoverNumber), "coverNumber");
    named.insert(qToUnderlying(KindWord), "kindWord");
    named.insert(qToUnderlying(ReadPercent), "readPercent");
    named.insert(qToUnderlying(IsChapter), "isChapter");
    return named;
}

void Entries::point(const QString &seriesId, const QVariantList &missing, int arcCount)
{
    m_settling.stop();
    m_id = seriesId;
    m_arcCount = arcCount;
    m_arcs.clear();
    m_missing.clear();
    m_missing.reserve(missing.size());
    for (const QVariant &one : missing)
        m_missing.append(one.toDouble());
    reload();
}

void Entries::follow(const QVariantList &missing, int arcCount)
{
    if (m_id.isEmpty() || !m_server)
        return;
    QList<double> gaps;
    gaps.reserve(missing.size());
    for (const QVariant &one : missing)
        gaps.append(one.toDouble());
    if (gaps == m_missing && arcCount == m_arcCount)
        return;
    m_missing = gaps;
    // The arcs are asked for again only when their number moved: a list with the same
    // count of them is the same arcs, and `woven` will use the ones it holds.
    if (arcCount != m_arcCount)
        m_arcs.clear();
    m_arcCount = arcCount;
    reload();
}

void Entries::forget()
{
    m_settling.stop();
    ++m_generation;
    m_entriesPending = false;
    m_progressPending = false;
    m_arcsPending = false;
    if (m_id.isEmpty() && m_all.isEmpty())
        return;
    m_id.clear();
    m_query.clear();
    m_trouble.clear();
    m_missing.clear();
    m_arcs.clear();
    m_arcCount = 0;
    m_files.clear();
    m_mixed = false;
    beginResetModel();
    m_all.clear();
    m_shown.clear();
    endResetModel();
    m_loading = false;
    emit changed();
}

void Entries::reload()
{
    ++m_generation;
    m_entriesPending = false;
    m_progressPending = false;
    m_arcsPending = false;
    m_haveStates = false;
    m_states.clear();
    m_trouble.clear();

    if (m_id.isEmpty() || !m_server) {
        beginResetModel();
        m_all.clear();
        m_shown.clear();
        endResetModel();
        m_loading = false;
        if (!m_server && !m_id.isEmpty())
            m_trouble = Words::notSetUp(Words::Asking::Shelf);
        emit changed();
        return;
    }

    // A series already seen is drawn from what it showed, at once, and the answer replaces it;
    // one never seen waits for its answer as before. Nothing is cleared otherwise: the list on
    // screen stays until the new one arrives.
    const auto kept = m_kept.constFind(m_id);
    const bool drawnAtOnce = kept != m_kept.constEnd();
    if (drawnAtOnce) {
        m_files = kept->files;
        // The arcs of a list that had as many of them: when `follow` saw their number move, the
        // ones kept are the old ones and were drawn again until the answer replaced them.
        m_arcs = kept->arcs.size() == m_arcCount ? kept->arcs : QList<Api::Arc>();
        m_mixed = kept->mixed;
        m_all = woven(m_files, m_arcs);
        rebuild();
    }
    m_loading = !drawnAtOnce;
    emit changed();

    // The three questions go out together: the states and the arcs do not depend on the list,
    // they are keyed by the identifier of each volume. Asked one after the other, each waited
    // for the one before it — three round trips before a line was drawn, which is the whole of
    // the pause on a server that is not next door. The list is drawn once all three answered.
    m_entriesPending = true;
    m_progressPending = true;
    m_arcsPending = m_arcCount > 0 && m_arcs.isEmpty();
    const int mine = m_generation;
    m_server->get(u"/series/"_s + Server::segment(m_id) + u"/entries"_s, this,
                  [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            tookEntries(answer);
    });
    m_server->get(u"/series/"_s + Server::segment(m_id) + u"/progress"_s, this,
                  [this, mine](const Server::Answer &states) {
        if (mine != m_generation)
            return;
        m_progressPending = false;
        if (states.went() && states.body.isArray()) {
            m_states = statesIn(states);
            m_haveStates = true;
            // Before the list, they wait for it; after it, they go on the lines it made.
            if (!m_entriesPending)
                applyStates(m_files, m_states);
        }
        settle();
    });
    if (!m_arcsPending)
        return;
    m_server->get(u"/series/"_s + Server::segment(m_id) + u"/arcs"_s, this,
                  [this, mine](const Server::Answer &ranges) {
        if (mine != m_generation)
            return;
        m_arcsPending = false;
        // A refusal costs the separators and nothing else. A list of volumes with no arc drawn
        // over it is still the list, and a banner would say the series could not be read.
        // Nothing was kept before: this is only asked when `m_arcs` is empty.
        m_arcs = arcsIn(ranges);
        settle();
    });
}

void Entries::tookEntries(const Server::Answer &answer)
{
    // Every way the list can fail ends the same: the generation moves on so the answers still on
    // their way are dropped, nothing is pending, and the trouble is the one thing left to show.
    const auto giveUp = [this](const QString &what) {
        ++m_generation;
        m_entriesPending = false;
        m_progressPending = false;
        m_arcsPending = false;
        m_loading = false;
        m_trouble = what;
        emit changed();
    };
    // A list that did not come leaves nothing to draw the states on: the other answers, still on
    // their way, are dropped with this generation.
    if (!answer.went()) {
        giveUp(answer.trouble);
        return;
    }
    if (!answer.body.isArray()) {
        giveUp(QStringLiteral("entries: expected an array"));
        return;
    }

    QList<Line> fresh;
    for (const QJsonValue &one : answer.body.array()) {
        if (!one.isObject()) {
            giveUp(QStringLiteral("entries: expected an object"));
            return;
        }
        const Api::Read<Api::Entry> read = Api::entry(one.toObject());
        if (!read.ok()) {
            giveUp(read.trouble);
            return;
        }
        Line file;
        file.file = *read.value;
        fresh.append(file);
    }

    // The gaps, woven in where their numbers put them. In reading order like everything else,
    // because a hole between the sixth and the eighth is where the seventh would have been.
    for (const double number : m_missing) {
        Line gap;
        gap.file.number = number;
        gap.missingNumber = number;
        const auto at = std::ranges::find_if(fresh, [number](const Line &line) {
            return line.file.number.has_value() && *line.file.number > number;
        });
        fresh.insert(at, gap);
    }

    m_files = fresh;
    // A gap is no kind of file and decides nothing.
    const auto holds = [this](Api::Entry::Kind kind) {
        return std::ranges::any_of(m_files, [kind](const Line &line) {
            return !line.missingNumber.has_value() && line.file.kind == kind;
        });
    };
    m_mixed = holds(Api::Entry::Kind::Volume) && holds(Api::Entry::Kind::Chapter);
    m_trouble.clear();

    // The states and the arcs were asked for with the list, and the list is drawn when all three
    // have answered, once. Drawn as each came, every volume read « Non lu » and then the true
    // states, and the separators pushed the lines down after that: three resets of the model,
    // every row built three times. A refusal of either costs the marks or the separators and
    // not the list: a page of volumes with no ring on any line is still the page, and a banner
    // over it would say the series could not be read at all.
    m_entriesPending = false;
    if (m_haveStates)
        applyStates(m_files, m_states);
    settle();
}

void Entries::settle()
{
    if (m_entriesPending || m_progressPending || m_arcsPending)
        return;
    m_loading = false;
    m_all = woven(m_files, m_arcs);
    rebuild();
    remember();
}

void Entries::remember()
{
    if (m_id.isEmpty())
        return;
    m_kept.insert(m_id, Kept{m_files, m_arcs, m_mixed});
}

void Entries::dropCache()
{
    m_kept.clear();
}

QVariantMap Entries::describe(const QString &entryId, bool webtoon) const
{
    for (const Line &line : m_files) {
        if (line.file.id != entryId)
            continue;
        const bool finished = line.read && line.read->finished;
        const bool started = line.read && (line.read->page > 0 || finished);
        const QVariantList lines = factLines(line, webtoon, started, finished);
        const qreal how = fractionRead(line.read);
        return {{u"lines"_s, lines},
                {u"copyName"_s, line.file.downloadName.isEmpty() ? line.file.file
                                                                 : line.file.downloadName},
                {u"cover"_s, m_server ? Server::entryCover(m_server->address(), line.file.id)
                                      : QString()},
                {u"summary"_s, line.file.summary.value_or(QString())},
                {u"started"_s, started},
                {u"finished"_s, finished},
                {u"howFarRead"_s, how}};
    }
    return {};
}

QVariantMap Entries::forEditing(const QString &entryId) const
{
    for (const Line &line : m_files) {
        if (line.file.id != entryId)
            continue;
        return {{u"number"_s, line.file.number.has_value() ? Words::number(*line.file.number)
                                                           : QString()},
                // A chapter on its own: it has no ISBN to offer and no number it must have.
                {u"chapter"_s, line.file.kind == Api::Entry::Kind::Chapter},
                {u"title"_s, line.file.title.value_or(QString())},
                {u"isbn"_s, line.file.isbn.value_or(QString())},
                {u"publishedOn"_s, line.file.publishedOn.value_or(QString())},
                {u"summary"_s, line.file.summary.value_or(QString())},
                // Counted from 1 as a reader counts, while the contract counts from 0: the
                // window speaks the first and the conversion lives here, once.
                {u"coverPage"_s, line.file.coverPage.has_value()
                                     ? QString::number(*line.file.coverPage + 1)
                                     : QString()},
                {u"pageCount"_s, line.file.pageCount},
                {u"coverImage"_s, line.file.coverImage},
                {u"cover"_s, m_server ? Server::entryCover(m_server->address(), line.file.id)
                                      : QString()},
                {u"pages"_s, m_server ? m_server->address() + u"/entries/"_s
                                            + Server::segment(line.file.id) + u"/pages/"_s
                                      : QString()},
                {u"file"_s, line.file.file},
                // The volume's own lists, empty when it draws on its series, and the names it
                // then draws: an own list is what the window edits, the other what it shows
                // greyed, and sending the second back as the first would tie the volume to
                // names its series may change.
                {u"authors"_s, line.file.authorsInherited ? QStringList()
                                                          : line.file.credits.authors},
                {u"artists"_s, line.file.artistsInherited ? QStringList()
                                                          : line.file.credits.artists},
                {u"seriesAuthors"_s, line.file.authorsInherited ? line.file.credits.authors
                                                                : QStringList()},
                {u"seriesArtists"_s, line.file.artistsInherited ? line.file.credits.artists
                                                                : QStringList()}};
    }
    return {};
}

void Entries::refreshProgress()
{
    if (m_id.isEmpty() || m_server == nullptr)
        return;

    // The generation is not bumped: this is not a new question about the list, and bumping
    // it would drop the answer to a `reload` still in flight.
    const int mine = m_generation;
    m_server->get(u"/series/"_s + Server::segment(m_id) + u"/progress"_s, this,
                  [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            tookProgressAgain(answer);
    });
}

void Entries::tookProgressAgain(const Server::Answer &answer)
{
    // A refusal changes nothing on screen. What is drawn is what the server last said, and
    // a state nobody could re-read is not a reason to blank a list that is still true.
    if (!answer.went() || !answer.body.isArray())
        return;

    const QHash<QString, Api::Progress> where = statesIn(answer);
    const auto put = [&where](Line &line) {
        // A gap has no file to be read, and a separator is an arc rather than a volume.
        if (line.missingNumber.has_value() || line.arc.has_value())
            return;
        const auto found = where.constFind(line.file.id);
        line.read = found != where.constEnd() ? std::optional(*found) : std::nullopt;
    };

    // All three, because they are copies of one another: `m_files` is what a later
    // `woven` builds from, `m_all` what a search filters, and `m_shown` what is drawn.
    // Putting it in one of them only leaves the next search showing the state before.
    for (Line &line : m_files) {
        put(line);
    }
    for (Line &line : m_all) {
        put(line);
    }
    for (Line &line : m_shown) {
        put(line);
    }

    remember();

    // One signal over the whole list rather than a reset: the delegates stay, so no cover is
    // decoded again and the grid does not jump. A row whose state did not move re-reads the
    // same values and draws the same thing.
    if (!m_shown.isEmpty()) {
        emit dataChanged(index(0), index(int(m_shown.size()) - 1));
    }
    emit changed();
}

void Entries::searchFor(const QString &query)
{
    const QString asked = query.trimmed();
    if (asked == m_query)
        return;

    m_query = asked;
    // What was typed, straight away: the field and the cross that clears it must not lag a
    // key behind. Only the list waits.
    emit changed();

    if (asked.isEmpty()) {
        // Clearing is not typing. The whole list comes back at once.
        m_settling.stop();
        rebuild();
        return;
    }

    m_settling.start(Settling::Milliseconds);
}

void Entries::rebuild()
{
    QList<Line> next;
    if (m_query.isEmpty()) {
        next = m_all;
    } else {
        for (const Line &line : m_all) {
            // Its number or its title — the two things written on the line. A gap is matched
            // on its number like any other: it is in the list, so it is searchable in it.
            const QString number = line.file.number.has_value()
                                       ? Words::number(*line.file.number)
                                       : QString();
            // The title as the line shows it: a chapter without one is found by « Chapitre 12 ».
            const QString title = titleShown(line.file);
            if (number.contains(m_query, Qt::CaseInsensitive)
                || title.contains(m_query, Qt::CaseInsensitive))
                next.append(line);
        }
    }

    // From one list to the next row by row, as the shelf does it: a list asked for again after
    // a mark, a scan, a deleted file keeps the rows that are still there — every cover already
    // decoded, the one under the pointer still the one under the pointer — and a reset is for a
    // list that comes from nothing or goes to nothing.
    const auto name = [](const Line &line) {
        if (line.arc.has_value())
            return u"arc:"_s + line.arc->id + line.range;
        if (line.missingNumber.has_value())
            return u"gap:"_s + QString::number(*line.missingNumber);
        return line.file.id + u"|"_s + line.range;
    };
    if (m_shown.isEmpty() || next.isEmpty()) {
        beginResetModel();
        m_shown = next;
        endResetModel();
        emit changed();
        return;
    }

    QStringList held;
    held.reserve(m_shown.size());
    for (const Line &line : m_shown)
        held << name(line);
    QStringList wanted;
    wanted.reserve(next.size());
    for (const Line &line : next)
        wanted << name(line);

    for (const Rearrange::Step &step : Rearrange::plan(held, wanted)) {
        using enum Rearrange::Step::Kind;

        switch (step.kind) {
        case Remove:
            beginRemoveRows({}, step.first, step.last);
            m_shown.remove(step.first, step.last - step.first + 1);
            endRemoveRows();
            break;
        case Move:
            beginMoveRows({}, step.from, step.from, {}, step.to);
            m_shown.move(step.from, step.to);
            endMoveRows();
            break;
        case Insert:
            beginInsertRows({}, step.to, step.to);
            m_shown.insert(step.to, next.at(step.to));
            endInsertRows();
            break;
        }
    }
    // The rows are where they belong; what is written on them may have moved.
    m_shown = next;
    emit dataChanged(index(0), index(int(m_shown.size()) - 1));
    emit changed();
}

QList<Api::Entry> Entries::files() const
{
    QList<Api::Entry> out;
    for (const Line &line : m_files)
        out << line.file;
    return out;
}
