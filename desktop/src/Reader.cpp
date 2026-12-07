#include "Reader.h"

#include "Library.h"
#include "Preferences.h"
#include "Words.h"

#include <QDebug>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

/// One second without turning before a position is written: leafing through twenty pages
/// is one request, not twenty (spec §08).
constexpr int Delay = 1000;

/// The step the width asked of the server goes up by. Asked at the exact width, every change
/// of the window — a drag, the panel opened, full screen — was a new address for every page
/// on screen, which went blank and was fetched again for a copy a few pixels off the one
/// drawn. Two hundred pixels is at most a fifth more than a page of a thousand needs, which
/// the scaling down hides, and a window dragged across the screen crosses a step a handful of
/// times instead of at every pixel.
constexpr int WidthStep = 200;

/// Three pages from the end is where what follows starts to matter: its cover has to be
/// there whole when the end card comes up (spec §10).
constexpr int NearTheEnd = 3;
/// The pages of the next chapter fetched before it opens: the first screen and a little more
/// of a strip whose pages are long.
constexpr int AheadOfAChapter = 3;

static_assert(std::to_underlying(Reader::Direction::LeftToRight)
                      == std::to_underlying(Api::ReadingDirection::LeftToRight)
                  && std::to_underlying(Reader::Direction::RightToLeft)
                         == std::to_underlying(Api::ReadingDirection::RightToLeft)
                  && std::to_underlying(Reader::Direction::Vertical)
                         == std::to_underlying(Api::ReadingDirection::Vertical),
              "QML compares Reader.direction with Reader.Direction: the two must agree");

/// Every element of an array answer, or the first reason one of them is not what it says.
template <typename T>
QString readAll(const QJsonDocument &body, Api::Read<T> (*one)(const QJsonObject &),
                QList<T> &into)
{
    if (!body.isArray())
        return u"expected an array"_s;
    into.clear();
    for (const QJsonValue &value : body.array()) {
        if (!value.isObject())
            return u"expected an object"_s;
        const Api::Read<T> read = one(value.toObject());
        if (!read.ok())
            return read.trouble;
        into.append(*read.value);
    }
    return {};
}

/// `/entries/{id}` and `/series/{id}`, the id percent-encoded. An id is the server's word and
/// may hold anything a path does not: a `#` left as it was ended the path there — the request
/// went out for a shorter id with a fragment the server never saw — and a `/` was a step.
/// The output is ASCII, so reading it as UTF-8 is exact.
QString entryPath(const QString &id)
{
    return u"/entries/"_s + Server::segment(id);
}

QString seriesPath(const QString &id)
{
    return u"/series/"_s + Server::segment(id);
}

QString entryName(const Api::Entry &one)
{
    if (!one.number.has_value())
        return one.title.value_or(QString());
    return one.kind == Api::Entry::Kind::Chapter ? Words::readerChapter(*one.number)
                                                 : Words::readerVolume(*one.number);
}

/// The width most pages have, the wider on a tie: one credits page narrower than the rest
/// does not set the width of a chapter, nor one double page wider than it.
int commonWidthOf(const QList<Api::PageInfo> &pages)
{
    QHash<int, int> seen;
    for (const Api::PageInfo &page : pages) {
        if (page.width.has_value() && *page.width > 0)
            ++seen[*page.width];
    }
    int common = 0;
    int most = 0;
    // Constant iterators, not `asKeyValueRange()`: Qt 6.4's range is no standard range, so it
    // cannot be piped into `std::views::as_const`, and the build there refused it.
    for (auto it = seen.constKeyValueBegin(); it != seen.constKeyValueEnd(); ++it) {
        const auto &[width, count] = *it;
        if (count > most || (count == most && width > common)) {
            common = width;
            most = count;
        }
    }
    return common;
}

} // namespace

Reader *Reader::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — the reader will open "
                              "nothing");
    }
    auto *library = engine->singletonInstance<Library *>(qmlTypeId("Leaf", 1, 0, "Library"));
    auto *preferences =
        engine->singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    return new Reader(server, library, preferences);
}

ReaderPages::ReaderPages(Server *server, Preferences *preferences, QObject *parent)
    : ReaderBook(server, parent)
{
    laid().preferences = preferences;
}

Reader::Reader(Server *server, Library *library, Preferences *preferences, QObject *parent)
    : ReaderPages(server, preferences, parent)
    , m_library(library)
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(Delay);
    connect(&m_delay, &QTimer::timeout, this, &Reader::write);
    // The layout is chosen in the reader's own card, over the page: the change has to show
    // behind the card at once, not at the next page turned.
    if (laid().preferences) {
        connect(laid().preferences, &Preferences::changed, this, [this] {
            if (book().pages.isEmpty())
                return;
            lay();
            emit changed();
        });
    }
}

Reader::~Reader()
{
    // A last attempt, and not the one that counts: by the time the engine tears this down
    // the event loop has stopped, and a request queued now rarely leaves. Closing the window
    // is what writes a page turned less than a second ago (spec §08): `Main.qml` holds the
    // close until the write it sends is answered.
    flush();
}

QString ReaderBook::seriesName() const
{
    return book().series ? book().series->name : QString();
}

QString ReaderBook::entryLabel() const
{
    if (!book().entry)
        return {};
    // A chapter that arrived on its own is called what its chapter is called, « Chap. 13 »
    // or « Level.01 », and not « Chapitre 13 » made up here from its number: the bar read
    // « Chapitre 13 · Chap. 13 » of one file.
    if (book().entry->kind == Api::Entry::Kind::Chapter && book().chapters.size() == 1
        && !book().chapters.front().label.trimmed().isEmpty())
        return book().chapters.front().label;
    return entryName(*book().entry);
}

int ReaderBook::firstPage() const
{
    return book().displays.isEmpty() ? -1 : book().displays.at(book().display).first;
}

int ReaderBook::secondPage() const
{
    return book().displays.isEmpty() ? -1 : book().displays.at(book().display).second.value_or(-1);
}

int ReaderBook::direction() const
{
    if (book().series && book().series->reading.chosen)
        return std::to_underlying(*book().series->reading.chosen);
    if (book().series && book().series->reading.files)
        return std::to_underlying(*book().series->reading.files);
    return std::to_underlying(Api::ReadingDirection::LeftToRight);
}

int ReaderBook::declaredDirection() const
{
    return book().series && book().series->reading.files
               ? std::to_underlying(*book().series->reading.files)
               : -1;
}

int ReaderBook::chosenDirection() const
{
    return book().series && book().series->reading.chosen
               ? std::to_underlying(*book().series->reading.chosen)
               : -1;
}

bool ReaderBook::webtoon() const
{
    return book().series && book().series->medium == Api::Medium::Webtoon;
}

int ReaderBook::noun() const
{
    if (!book().entry)
        return std::to_underlying(Words::Noun::Volume);
    return std::to_underlying(
        Words::nounOf(book().entry->kind, book().series ? book().series->medium : std::nullopt));
}

bool ReaderBook::chapterEntry() const
{
    return book().entry && book().entry->kind == Api::Entry::Kind::Chapter;
}

QVariantList ReaderBook::chapters() const
{
    const int current = chapterAt(firstPage());
    QVariantList all;
    for (int i = 0; i < book().chapters.size(); ++i) {
        const Api::Chapter &one = book().chapters.at(i);
        all.append(QVariantMap{{u"label"_s, one.label},
                               {u"title"_s, one.title.value_or(QString())},
                               {u"startPage"_s, one.startPage.value_or(-1)},
                               {u"current"_s, i == current}});
    }
    return all;
}

QVariantMap ReaderBook::volume() const
{
    if (!book().entry || !book().server)
        return {};
    const int shown = std::max(firstPage(), secondPage());
    const bool finished = book().finishedBefore && !book().moved;
    qreal howFar = 0.0;
    if (finished)
        howFar = 1.0;
    else if (pageCount() > 0)
        howFar = std::clamp(qreal(std::max(0, shown)) / pageCount(), 0.0, 1.0);
    QVariantMap about{{u"cover"_s, Server::entryCover(book().server->address(), book().entry->id)},
                      {u"pageCount"_s, pageCount()},
                      {u"page"_s, firstPage() + 1},
                      {u"started"_s, book().hadProgress || book().moved},
                      {u"finished"_s, finished},
                      // The shelf's own count (`Entries`): the page index over the pages, and
                      // full once finished — so the bar here and the row on the series page
                      // never disagree by a page about one record.
                      {u"howFarRead"_s, howFar}};
    const auto when = [&about](const QString &key, const std::optional<QString> &value) {
        if (value && !value->isEmpty())
            about.insert(key, *value);
    };
    when(u"title"_s, book().entry->title);
    // A chapter has no ISBN of its own: one in its file is the volume's it was cut from, and
    // the panel would offer to copy the number of another book.
    if (book().entry->kind != Api::Entry::Kind::Chapter)
        when(u"isbn"_s, book().entry->isbn);
    when(u"publishedOn"_s, book().entry->publishedOn);
    when(u"summary"_s, book().entry->summary);
    // Who made this volume, a line a role, every name: the card said the series and never the
    // people, and Takeshi Obata, who drew every page of Death Note, was nowhere on it.
    QVariantList credits;
    for (const Words::CreditLine &line :
         Words::creditLines(book().entry->credits.authors, book().entry->credits.artists))
        credits << QVariantMap{{u"name"_s, line.label}, {u"value"_s, line.names.join(u", "_s)}};
    about.insert(u"credits"_s, credits);

    // The stretch the chapters cover, from their numbers: a chapter that names none says
    // nothing about it, and a volume none of whose chapters does has no stretch.
    std::optional<double> from;
    std::optional<double> to;
    for (const Api::Chapter &one : book().chapters) {
        if (!one.number.has_value())
            continue;
        from = from.has_value() ? std::min(*from, *one.number) : *one.number;
        to = to.has_value() ? std::max(*to, *one.number) : *one.number;
    }
    // A file that is itself a chapter has no stretch of chapters to name: it would give its
    // own number back as if it were a span.
    if (from.has_value() && to.has_value() && !chapterEntry())
        about.insert(u"chapters"_s, Words::readerChapterSpan(*from, *to));
    return about;
}

QVariantMap ReaderBook::next() const
{
    if (!book().next || !book().server)
        return {};
    const bool chapter = book().next->kind == Api::Entry::Kind::Chapter;
    return {{u"entryId"_s, book().next->id},
            {u"label"_s, entryName(*book().next)},
            {u"cover"_s, Server::entryCover(book().server->address(), book().next->id)},
            {u"kind"_s, chapter ? u"Chapter"_s : u"Volume"_s},
            {u"number"_s,
             book().next->number.has_value() ? Words::number(*book().next->number) : QString()},
            {u"caption"_s, Words::nextEntryCaption(book().next->kind)},
            {u"action"_s,
             book().next->number.has_value() ? Words::readOn(book().next->kind, *book().next->number)
                            : Words::readOnNamed(entryName(*book().next))}};
}

QString ReaderBook::ending() const
{
    if (!book().entry)
        return {};
    // Only once the series has answered: before that, no suite is not yet the same fact as
    // nothing after this one.
    if (!book().entry->number.has_value())
        return Words::endingUnnumbered(book().entry->kind, lastOfSeries());
    return Words::ending(book().entry->kind, *book().entry->number, lastOfSeries());
}

void Reader::open(const QString &seriesId, const QString &entryId)
{
    openAt(seriesId, entryId, false);
}

void Reader::openAt(const QString &seriesId, const QString &entryId, bool atTheEnd)
{
    // Moving on from the end card is leaving this volume: its last page is written before
    // the next one replaces it, or the delay would write it under the wrong entry.
    flush();

    ++m_generation;
    book().seriesId = seriesId;
    book().entryId = entryId;
    book().series.reset();
    book().entry.reset();
    book().pages.clear();
    book().chapters.clear();
    book().displays.clear();
    book().display = 0;
    book().common = 0;
    laid().strip = {};
    // The copy kept larger belongs to the volume it was asked for; this one starts from the
    // window it opens in, and asks its list of pages at that width.
    laid().asked = 0;
    reach();
    m_rewind = false;
    m_held = 0;
    m_unsent = false;
    book().atTheEnd = false;
    m_wayOnAsked = false;
    book().wayOnKnown = false;
    book().next.reset();
    book().previous.reset();
    book().entryPosition = 0;
    book().entryCount = 0;
    laid().backOwed = false;
    m_landAtTheEnd = atTheEnd;
    m_trouble.clear();

    if (!book().server) {
        m_loading = false;
        m_trouble = Words::notSetUp(Words::Asking::Reader);
        emit changed();
        return;
    }

    m_loading = true;
    m_arriving = {};
    m_arriving.waiting = 5;
    emit changed();

    // Five questions at once rather than one after another: each one waited for would be a
    // round trip more before the first page, and none of them depends on another.
    const QString entry = entryPath(entryId);
    ask(entry, {}, [this](const Server::Answer &answer) {
        if (!answer.body.isObject())
            return u"entry: expected an object"_s;
        const Api::Read<Api::Entry> read = Api::entry(answer.body.object());
        if (read.ok())
            m_arriving.entry = read.value;
        return read.trouble;
    });
    // The width tells the server what the first pages will be asked for at, so it prepares
    // them while this is still being laid out. Unknown, nothing is said: a guessed width is
    // work thrown away.
    QUrlQuery sized;
    if (laid().asked > 0)
        sized.addQueryItem(u"width"_s, QString::number(laid().asked));
    ask(entry + u"/pages"_s, sized, [this](const Server::Answer &answer) {
        QList<Api::PageInfo> pages;
        const QString why = readAll(answer.body, &Api::pageInfo, pages);
        if (why.isEmpty())
            m_arriving.pages = pages;
        return why;
    });
    ask(entry + u"/chapters"_s, {}, [this](const Server::Answer &answer) {
        QList<Api::Chapter> chapters;
        const QString why = readAll(answer.body, &Api::chapter, chapters);
        if (why.isEmpty())
            m_arriving.chapters = chapters;
        return why;
    });
    ask(entry + u"/progress"_s, {}, [this](const Server::Answer &answer) {
        // Never opened: an answer, and the cover is where it starts.
        if (answer.status == 204) {
            m_arriving.progress = std::optional<Api::Progress>();
            return QString();
        }
        if (!answer.body.isObject())
            return u"progress: expected an object"_s;
        const Api::Read<Api::Progress> read = Api::progress(answer.body.object());
        if (read.ok())
            m_arriving.progress = read.value;
        return read.trouble;
    });
    ask(seriesPath(seriesId), {}, [this](const Server::Answer &answer) {
        if (!answer.body.isObject())
            return u"series: expected an object"_s;
        const Api::Read<Api::Series> read = Api::series(answer.body.object());
        if (read.ok())
            m_arriving.series = read.value;
        return read.trouble;
    });
}

void Reader::ask(const QString &path, const QUrlQuery &query,
                 const std::function<QString(const Server::Answer &)> &take)
{
    const int mine = m_generation;
    book().server->get(path, query, this, [this, mine, take](const Server::Answer &answer) {
        if (mine != m_generation)
            return;
        if (!answer.went()) {
            stopOpening(answer.trouble);
            return;
        }
        if (const QString why = take(answer); !why.isEmpty()) {
            stopOpening(why);
            return;
        }
        arrived();
    });
}

void Reader::stopOpening(const QString &why)
{
    // The first refusal is the one said; the four answers still out belong to nobody now.
    ++m_generation;
    m_loading = false;
    m_trouble = why;
    emit changed();
}

void Reader::arrived()
{
    if (--m_arriving.waiting > 0)
        return;

    book().entry = m_arriving.entry;
    book().series = m_arriving.series;
    book().pages = m_arriving.pages.value_or(QList<Api::PageInfo>());
    book().chapters = m_arriving.chapters.value_or(QList<Api::Chapter>());
    book().common = commonWidthOf(book().pages);
    laid().strip = laid().preferences ? laid().preferences->strip(book().seriesId, book().entryId) : Preferences::Strip{};
    const std::optional<Api::Progress> where =
        m_arriving.progress.value_or(std::optional<Api::Progress>());
    m_arriving = {};

    // A finished volume opened again is a volume read again: it starts at the cover, and
    // its first write is below the page the server holds, so it says `rewind` (`write`).
    const bool finished = where && where->finished;
    m_held = where ? where->page : 0;
    book().hadProgress = where.has_value();
    book().finishedBefore = finished;
    book().moved = false;
    int page = 0;
    if (m_landAtTheEnd)
        page = int(book().pages.size()) - 1;
    else if (where.has_value() && !finished)
        // Within the pages the file has now: a position kept for a volume that was replaced by a
        // shorter one pointed past its last page, and the display looked up for it was nothing.
        page = std::clamp(where->page, 0, std::max(0, int(book().pages.size()) - 1));
    m_landAtTheEnd = false;

    lay();
    book().display = std::max(0, Spreads::displayOf(book().displays, page));
    m_loading = false;
    emit changed();
    // A webtoon's band names the chapter among the others and steps to its neighbours from
    // the first screen, not only near the end.
    if (webtoon() || nearTheEnd())
        askTheWayOn();
}

Spreads::Layout ReaderPages::layout() const
{
    // Two pages only where a book is read page by page across: a vertical one turns down,
    // and a webtoon is one strip (spec §04).
    if (webtoon() || direction() == std::to_underlying(Api::ReadingDirection::Vertical) || !laid().preferences)
        return Spreads::Layout::Single;
    return laid().preferences->layoutFor(laid().window);
}

int ReaderPages::pageWidth() const
{
    if (laid().window.width() <= 0)
        return 0;
    const qreal room = laid().window.width();
    const qreal slot = layout() == Spreads::Layout::Double ? room / 2 : room;
    return int(std::ceil(slot));
}

void ReaderPages::lay()
{
    // The page being read is what stays: a window turned on its side changes how many
    // screens there are, so the screen's index means nothing across the change.
    const int keep = firstPage();
    book().displays = Spreads::lay(book().pages, layout());
    book().display = keep < 0 ? 0 : std::max(0, Spreads::displayOf(book().displays, keep));
    reach();
}

void ReaderPages::reach()
{
    // Narrower keeps the larger copy, scaled down: what was drawn stays drawn, and nothing
    // is asked again for a window that will likely be widened back — full screen left, a
    // window dragged back.
    const int drawn = pageWidth();
    const int step = drawn > 0 ? (drawn + WidthStep - 1) / WidthStep * WidthStep : 0;
    laid().asked = std::max(laid().asked, step);
}

void ReaderPages::relayout(QSizeF window)
{
    laid().window = window;
    reach();
    if (book().pages.isEmpty())
        return;
    lay();
    emit changed();
}

void ReaderPages::show(int display)
{
    book().display = display;
    book().moved = true;
    book().atTheEnd = false;
    laid().backOwed = false;
    turned();
}

void Reader::turned()
{
    m_delay.start();
    emit changed();
    if (nearTheEnd())
        askTheWayOn();
}

bool Reader::close()
{
    const bool sent = flush();
    // Closed is closed: an opening still answering, or a choice still out, belongs to a
    // screen nobody is looking at any more and must not bring it back.
    m_delay.stop();
    ++m_generation;
    if (m_loading) {
        m_loading = false;
        emit changed();
    }
    return sent;
}

bool Reader::flush()
{
    return (m_delay.isActive() || m_unsent) && write();
}

void ReaderPages::forward()
{
    if (book().displays.isEmpty())
        return;
    if (book().display + 1 < book().displays.size()) {
        show(book().display + 1);
        return;
    }
    if (!book().atTheEnd) {
        book().atTheEnd = true;
        emit changed();
        askTheWayOn();
        return;
    }
    // Once the card is up, turning the page does what its button does (spec §07).
    if (book().next)
        openAt(book().seriesId, book().next->id, false);
    else
        // The way on failed, or is still out: a turn is the reader asking again. A no-op
        // while one is out or once answered.
        askTheWayOn();
}

void ReaderPages::backward()
{
    if (book().displays.isEmpty())
        return;
    if (book().atTheEnd) {
        book().atTheEnd = false;
        emit changed();
        return;
    }
    if (book().display > 0) {
        show(book().display - 1);
        return;
    }
    // Back from the first page is the end of the volume before, as forward from the last is
    // the start of the next: tried by hand on 22/10/2026, the back button on a first page
    // did nothing, where a reader paging back through a series expected the previous tome.
    // What precedes comes from the same list as what follows, asked now if it was not.
    if (book().wayOnKnown) {
        if (book().previous)
            openAt(book().seriesId, book().previous->id, true);
        return;
    }
    laid().backOwed = true;
    askTheWayOn();
}

void Reader::goToPage(int page)
{
    const int display = Spreads::displayOf(book().displays, page);
    if (display >= 0)
        show(display);
}

void Reader::scrolledTo(int page)
{
    // Single layout in a webtoon, so a page is a display. Anything else is a strip that
    // reported before the book was laid out, or past it.
    const int display = Spreads::displayOf(book().displays, page);
    if (display < 0 || display == book().display)
        return;
    show(display);
}

void Reader::nextChapter()
{
    const int here = firstPage();
    std::optional<int> target;
    for (const Api::Chapter &one : std::as_const(book().chapters)) {
        // No start page is no jump: « I do not know » is not the cover.
        if (one.startPage.has_value() && *one.startPage > here
            && (!target.has_value() || *one.startPage < *target))
            target = one.startPage;
    }
    if (target.has_value())
        goToPage(*target);
}

void Reader::previousChapter()
{
    const int here = firstPage();
    std::optional<int> target;
    for (const Api::Chapter &one : std::as_const(book().chapters)) {
        if (one.startPage.has_value() && *one.startPage < here
            && (!target.has_value() || *one.startPage > *target))
            target = one.startPage;
    }
    if (target.has_value())
        goToPage(*target);
}

void Reader::openNextEntry()
{
    if (book().next)
        open(book().seriesId, book().next->id);
}

void Reader::openPreviousEntry()
{
    if (book().previous)
        open(book().seriesId, book().previous->id);
}

int ReaderBook::chapterAt(int page) const
{
    // The server's own rule, so the reader and the resume band name the same chapter: a
    // file holding one chapter is that chapter, and otherwise the last mark at or before
    // the page — a mark with no start page never answers.
    if (book().chapters.size() == 1)
        return 0;
    int found = -1;
    for (int i = 0; i < book().chapters.size(); ++i) {
        const std::optional<int> start = book().chapters.at(i).startPage;
        if (start && *start <= page
            && (found < 0 || *start > *book().chapters.at(found).startPage))
            found = i;
    }
    return found;
}

void Reader::chooseDirection(int direction)
{
    if (!book().server || !book().series || webtoon() || direction < -1
        || direction > std::to_underlying(Api::ReadingDirection::Vertical))
        return;
    // `null` and not an absent field: « Par défaut » is taking the choice away.
    const QJsonValue said =
        direction < 0 ? QJsonValue(QJsonValue::Null)
                      : QJsonValue(Api::spell(Api::ReadingDirection(direction)));
    const QByteArray body =
        QJsonDocument(QJsonObject{{u"readingDirection"_s, said}}).toJson(QJsonDocument::Compact);
    const int mine = m_generation;
    // The last click wins, and not the last answer: two choices in flight come back in the
    // network's order, and the older one landing second put the series back on the direction
    // the reader had just left.
    const int latest = ++m_choice;
    const QString seriesId = book().seriesId;
    book().server->set(seriesPath(seriesId) + u"/reading-direction"_s, body, this,
                  [this, mine, latest, seriesId](const Server::Answer &answer) {
                      if (mine != m_generation || latest != m_choice)
                          return;
                      if (!answer.went() || !answer.body.isObject()) {
                          emit refused(answer.went() ? u"series: expected an object"_s
                                                     : answer.trouble);
                          return;
                      }
                      const Api::Read<Api::Series> read = Api::series(answer.body.object());
                      if (!read.ok()) {
                          emit refused(read.trouble);
                          return;
                      }
                      book().series = read.value;
                      // A series turned vertical has no second page any more.
                      lay();
                      emit changed();
                      if (m_library)
                          m_library->touched(seriesId);
                  });
}

bool Reader::write()
{
    m_delay.stop();
    if (!book().server || book().displays.isEmpty())
        return false;
    // A pair counts as its later page: that is how far reading went (spec §08).
    const int page = Spreads::lastPageOf(book().displays.at(book().display));
    QJsonObject body{{u"page"_s, page}};
    // The page shown is the page recorded, backwards too. Tried by hand on 22/10/2026: a
    // reader gone back from page 46 to 40 and leaving found the shelf, and the next opening,
    // still at 46 — the server keeps the higher page unless told `rewind`, which was said
    // only once, after reopening a finished volume. Now any page below the one the server
    // holds says it.
    const bool rewind = m_rewind || page < m_held;
    if (page >= book().pages.size() - 1)
        body[u"finished"_s] = true;
    else if (rewind)
        // A volume read to its end and paged back must not stay « Lu » on the shelf at page
        // 40. The server clears `finished` on a rewind below the last page, as the contract
        // says — it did not until the test of 22/10/2026 — and this says it outright as
        // well, so the write means the same thing whatever the server makes of a rewind:
        // `finished` is where the reader stands now, `timesFinished` keeps that the end was
        // reached.
        body[u"finished"_s] = false;
    if (rewind)
        body[u"rewind"_s] = true;
    m_held = rewind ? page : std::max(m_held, page);
    m_rewind = false;
    m_unsent = false;

    // Bound to the server rather than to this reader: a write sent from the destructor still
    // has a series to refresh when it lands.
    QPointer<Library> library = m_library;
    QPointer<Reader> self = this;
    const QString seriesId = book().seriesId;
    const QString entryId = book().entryId;
    const int mine = m_generation;
    book().server->patch(entryPath(entryId) + u"/progress"_s,
                    QJsonDocument(body).toJson(QJsonDocument::Compact), nullptr,
                    [library, self, seriesId, entryId, mine, rewind](
                        const Server::Answer &answer) {
                        if (answer.went()) {
                            // One question for the series touched, and everything drawing it
                            // follows: the shelf, the series page, the resume band.
                            if (library)
                                library->touched(seriesId);
                            if (self)
                                emit self->recorded(seriesId);
                            return;
                        }
                        if (!self)
                            return;
                        // Still owed, and still owed a `rewind`: lost, the server keeps the
                        // old position and ignores every lower page of the re-read after it.
                        // The next screen writes again, still after the delay.
                        if (self->m_generation == mine && self->book().entryId == entryId) {
                            self->m_unsent = true;
                            self->m_rewind = self->m_rewind || rewind;
                        }
                        emit self->refused(answer.trouble);
                    });
    return true;
}

bool ReaderPages::nearTheEnd() const
{
    if (book().displays.isEmpty())
        return false;
    return book().pages.size() - 1 - Spreads::lastPageOf(book().displays.at(book().display)) <= NearTheEnd;
}

void Reader::askTheWayOn()
{
    // Once per volume, and only near its end or on a turn back from its first page: most
    // volumes opened are not read to either end in one sitting, and the rest of the series
    // is a list of every entry in it.
    if (m_wayOnAsked || !book().server || book().seriesId.isEmpty())
        return;
    m_wayOnAsked = true;
    const int mine = m_generation;
    book().server->get(seriesPath(book().seriesId) + u"/entries"_s, this,
                  [this, mine](const Server::Answer &answer) {
                      if (mine == m_generation)
                          wayOnHeard(answer);
                  });
}

void Reader::wayOnHeard(const Server::Answer &answer)
{
    QList<Api::Entry> all;
    // Unanswered is not « nothing follows »: asked again on the next screen.
    if (!answer.went() || !readAll(answer.body, &Api::entry, all).isEmpty()) {
        m_wayOnAsked = false;
        return;
    }
    // The entries on either side of this one in the order received,
    // which is the edition's: the client never re-sorts what the server
    // ordered.
    book().entryCount = int(all.size());
    for (int i = 0; i < all.size(); ++i) {
        if (all.at(i).id != book().entryId)
            continue;
        book().entryPosition = i + 1;
        if (i + 1 < all.size())
            book().next = all.at(i + 1);
        if (i > 0)
            book().previous = all.at(i - 1);
        break;
    }
    book().wayOnKnown = true;
    emit changed();
    // Still on the first page, and still going back: nothing turned since.
    if (laid().backOwed) {
        laid().backOwed = false;
        if (book().previous && book().display == 0 && !book().atTheEnd)
            openAt(book().seriesId, book().previous->id, true);
    }
}

QString ReaderPages::pageUrl(int page, int width) const
{
    if (!book().server || book().entryId.isEmpty() || page < 0 || page >= book().pages.size())
        return {};
    QString url = book().server->address() + entryPath(book().entryId) + u"/pages/"_s
                  + QString::number(page);
    if (width > 0)
        url += u"?width="_s + QString::number(width);
    return url;
}

void ReaderPages::startStrip(qreal width)
{
    if (!webtoon() || width <= 0 || laid().strip.width > 0)
        return;
    keepStrip({width, width, laid().strip.chapter});
}

void ReaderPages::zoomStrip(qreal drawn, qreal to, qreal native)
{
    if (!webtoon() || drawn <= 0 || to <= 0 || native <= 0)
        return;
    // A quarter of its files to four times: below, a column of thumbnails nobody reads.
    const qreal target = std::clamp(to, native / 4, native * 4);
    // Half a pixel: a width read back from the file, or rounded on the way, is the same one.
    constexpr qreal Pixel = 0.5;
    Preferences::Strip kept = laid().strip;
    if (kept.width <= 0)
        kept = {drawn, drawn, kept.chapter};
    if (kept.chapter > 0 || kept.width > native + Pixel)
        kept.chapter = target;
    else if (target <= native + Pixel)
        kept.width = target;
    else if (drawn < native - Pixel)
        // Up to the files' own width and no further: the step that would go past it stops on
        // the sharpest width there is, and only the next one asks for the blur.
        kept.width = native;
    else
        kept.chapter = target;
    keepStrip(kept);
}

void ReaderPages::resetStrip()
{
    if (!webtoon())
        return;
    Preferences::Strip kept = laid().strip;
    if (kept.chapter > 0)
        kept.chapter = 0;
    else
        kept.width = kept.base;
    keepStrip(kept);
}

void ReaderPages::keepStrip(const Preferences::Strip &kept)
{
    if (qFuzzyCompare(1 + kept.width, 1 + laid().strip.width)
        && qFuzzyCompare(1 + kept.base, 1 + laid().strip.base)
        && qFuzzyCompare(1 + kept.chapter, 1 + laid().strip.chapter))
        return;
    laid().strip = kept;
    if (laid().preferences)
        laid().preferences->keepStrip(book().seriesId, book().entryId, kept);
    emit stripChanged();
}

qreal ReaderPages::pageRatio(int page) const
{
    if (page < 0 || page >= book().pages.size())
        return 0;
    const Api::PageInfo &one = book().pages.at(page);
    return one.width.has_value() && one.height.has_value() && *one.width > 0
               ? qreal(*one.height) / *one.width
               : 0;
}

int ReaderPages::pageNativeWidth(int page) const
{
    if (page < 0 || page >= book().pages.size())
        return 0;
    return book().pages.at(page).width.value_or(0);
}

QStringList ReaderPages::ahead(int width) const
{
    QStringList wanted;
    if (book().displays.isEmpty())
        return wanted;
    // A strip holds its own pages, three screens round the view; what it cannot hold is the
    // next chapter, fetched as this one ends so that it opens on pages already there, with
    // the cover its offer shows.
    if (webtoon()) {
        if (!nearTheEnd() || !book().next || !book().server)
            return wanted;
        for (int page = 0; page < AheadOfAChapter; ++page)
            wanted << book().server->address() + entryPath(book().next->id) + u"/pages/"_s
                          + QString::number(page);
        wanted << next().value(u"cover"_s).toString();
        return wanted;
    }
    const auto pagesOf = [this, width, &wanted](qsizetype display) {
        if (display < 0 || display >= book().displays.size())
            return;
        const Spreads::Display &one = book().displays.at(display);
        wanted << pageUrl(one.first, width);
        if (one.second.has_value())
            wanted << pageUrl(*one.second, width);
    };
    // Two screens forward so that turning never shows a gap, one back so that turning back
    // is instant (spec §10).
    pagesOf(book().display + 1);
    pagesOf(book().display + 2);
    pagesOf(book().display - 1);
    if (nearTheEnd() && book().next)
        wanted << next().value(u"cover"_s).toString();
    return wanted;
}
