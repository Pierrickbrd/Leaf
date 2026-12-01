#pragma once

// The book that is open: which pages are on screen, how far reading has gone, and what
// comes after it.
//
// One object for the whole reader screen, built like `Resume`: a `Server *` handed in, so a
// test drives it against a real socket and the application gets the singleton. What it
// writes is the reason it is C++ rather than QML — every page turned is a request, and the
// two ways that goes wrong cost nothing on screen: twenty writes for twenty pages leafed
// through, and a write that never leaves because the window was closed first. The first is
// counted in `holds_the_reader.cpp`; the second is `Main.qml`'s to prevent, and
// `crosses_the_seam.cpp`'s to watch.
//
// Pages are indexes from 0, the same number the server gives a page and the same one a
// progress record holds, so nothing here converts between them.

#include "Api.h"
#include "Preferences.h"
#include "Server.h"
#include "Spreads.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrlQuery>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <optional>

class Library;
class Preferences;

/// The book that is open, as facts: what it is, how it reads, where it is, and what follows it.
///
/// The lowest of three layers one `Reader` answers for. This holds what is known and says it;
/// `ReaderPages` lays it out and turns it; `Reader` asks the server for it and records how far
/// it was read. Seventy-seven methods and thirty-six fields in one class were Sonar's
/// `cpp:S1448` and `cpp:S1820`, and the screens read every member as `Reader.…` all the same.
/// Nothing here is asked, written or timed.
class ReaderBook : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString seriesId READ seriesId NOTIFY changed)
    Q_PROPERTY(QString entryId READ entryId NOTIFY changed)
    Q_PROPERTY(QString seriesName READ seriesName NOTIFY changed)
    /// « Tome 12 ».
    Q_PROPERTY(QString entryLabel READ entryLabel NOTIFY changed)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
    /// Which screen of the volume, from 0 — not a page: in two pages there are about half
    /// as many of them.
    Q_PROPERTY(int display READ display NOTIFY changed)
    Q_PROPERTY(int displayCount READ displayCount NOTIFY changed)
    Q_PROPERTY(int firstPage READ firstPage NOTIFY changed)
    /// −1 when the screen holds one page.
    Q_PROPERTY(int secondPage READ secondPage NOTIFY changed)
    /// The direction applied, as a `Direction`: the one chosen, else the one the files
    /// declare, else left to right.
    Q_PROPERTY(int direction READ direction NOTIFY changed)
    /// What the files say, −1 when they say nothing — the line under the choices.
    Q_PROPERTY(int declaredDirection READ declaredDirection NOTIFY changed)
    /// What was chosen for this series, −1 for « Par défaut ».
    Q_PROPERTY(int chosenDirection READ chosenDirection NOTIFY changed)
    Q_PROPERTY(bool webtoon READ webtoon NOTIFY changed)
    /// What the file being read is called — `Words::Noun` as an int — for the words that say
    /// « tome » of a chapter: the end of the bar, the panel, the keys.
    Q_PROPERTY(int noun READ noun NOTIFY changed)
    /// The file is a chapter of its own and not a volume: the panel lists no chapters of it,
    /// since the one it would list is the file itself.
    Q_PROPERTY(bool chapterEntry READ chapterEntry NOTIFY changed)
    /// The width most of this volume's pages are, in the file's own pixels, 0 when the server
    /// measured none. A webtoon's chapter is drawn from it, page by page in proportion, so a
    /// credits page narrower than the rest stays narrower instead of setting the width of all.
    Q_PROPERTY(int commonWidth READ commonWidth NOTIFY changed)
    /// Where this entry stands among the series', from 1, and how many there are; 0 until the
    /// series has answered. A webtoon asks at once: its band says « Chapitre 12 sur 120 ».
    Q_PROPERTY(int entryPosition READ entryPosition NOTIFY changed)
    Q_PROPERTY(int entryCount READ entryCount NOTIFY changed)
    /// An entry before this one is known: the band's step back has somewhere to go.
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY changed)
    /// `[{ label, title, startPage, current }]`, in reading order; `startPage` is −1 when the
    /// chapter does not say where it begins, which is no mark on the bar.
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY changed)
    /// What the panel beside the pages says of the open volume, and only what it has: `cover`,
    /// `pageCount`, `page` (from 1, the first on screen), `started`, `finished`, `howFarRead`
    /// always, then `title`, `isbn`, `publishedOn` (as the server wrote it), `summary` and
    /// `chapters` (« 98 à 106 ») when the volume carries them. A key that is missing is a
    /// line the panel does not draw. Empty until a volume is open.
    Q_PROPERTY(QVariantMap volume READ volume NOTIFY changed)
    /// The end card is up: the reader went forward from the last screen.
    Q_PROPERTY(bool atTheEnd READ atTheEnd NOTIFY changed)
    /// `{ entryId, label, cover, kind, action }`, empty when nothing follows or before the
    /// rest of the series has been asked for. `kind` is `Volume` or `Chapter`.
    Q_PROPERTY(QVariantMap next READ next NOTIFY changed)
    /// The rest of the series answered and nothing follows this entry: the one fact that
    /// lets the end card drop « Rester sur cette page ». Loading and failed are not it.
    Q_PROPERTY(bool lastOfSeries READ lastOfSeries NOTIFY changed)
    /// « Tome 12 terminé », and « · dernier tome de la série » after it once that is known.
    Q_PROPERTY(QString ending READ ending NOTIFY changed)

public:
    explicit ReaderBook(Server *server, QObject *parent = nullptr) : QObject(parent) { m_book.server = server; }

    QString seriesId() const { return book().seriesId; }
    QString entryId() const { return book().entryId; }
    QString seriesName() const;
    QString entryLabel() const;
    int pageCount() const { return int(book().pages.size()); }
    int display() const { return book().display; }
    int displayCount() const { return int(book().displays.size()); }
    int firstPage() const;
    int secondPage() const;
    int direction() const;
    int declaredDirection() const;
    int chosenDirection() const;
    bool webtoon() const;
    int noun() const;
    bool chapterEntry() const;
    int commonWidth() const { return book().common; }
    int entryPosition() const { return book().entryPosition; }
    int entryCount() const { return book().entryCount; }
    bool hasPrevious() const { return book().previous.has_value(); }
    QVariantList chapters() const;
    QVariantMap volume() const;
    bool atTheEnd() const { return book().atTheEnd; }
    QVariantMap next() const;
    QString ending() const;
    bool lastOfSeries() const { return book().wayOnKnown && !book().next; }
    /// Which of `chapters` a page belongs to, −1 for none: the chapter the bar names for the
    /// first page on screen, and the one the bubble over the progress bar names while it
    /// slides — one rule, so the two never disagree about a page.
    Q_INVOKABLE int chapterAt(int page) const;

signals:
    /// One signal for what a screen draws from the book: it fires on every transition of every
    /// property of the three layers that is not the strip's own.
    void changed();

protected:
    /// What the open book is, held in one place so that the layers above reach it through one door.
    struct Book {
        /// Guarded, unlike `Resume`'s: the destructor writes, and the engine tears its singletons
        /// down in an order nobody promised.
        QPointer<Server> server;
        QString seriesId;
        QString entryId;
        std::optional<Api::Series> series;
        std::optional<Api::Entry> entry;
        QList<Api::PageInfo> pages;
        QList<Api::Chapter> chapters;
        QList<Spreads::Display> displays;
        int display = 0;
        /// See `commonWidth` and `stripWidth`.
        int common = 0;
        /// See `entryPosition`.
        int entryPosition = 0;
        int entryCount = 0;
        /// A progress record existed when the volume opened, and whether it said finished; and
        /// whether a page has been turned since. « Never opened » is none of the three.
        bool hadProgress = false;
        bool finishedBefore = false;
        bool moved = false;
        bool atTheEnd = false;
        /// Answered: the rest of the series came back, whether or not anything follows.
        bool wayOnKnown = false;
        std::optional<Api::Entry> next;
        /// The entry before this one, from the same answer as `next`.
        std::optional<Api::Entry> previous;
    };
    Book &book() { return m_book; }
    const Book &book() const { return m_book; }

private:
    Book m_book;
};

/// How the open book is laid out on the window and turned: the screens, the page being shown,
/// the width asked of the server, the strip of a webtoon.
///
/// What a turn then costs — a position to write, the way on to ask for — is not decided here:
/// `turned`, `askTheWayOn` and `openAt` are the three things this layer asks of the one above.
class ReaderPages : public ReaderBook
{
    Q_OBJECT
    QML_ANONYMOUS

    /// The width one page is drawn in — the window's, or half of it in two pages.
    Q_PROPERTY(int pageWidth READ pageWidth NOTIFY changed)
    /// The width the images are asked at: `pageWidth` rounded up to a step, and never lower
    /// than it has been since the volume opened. It is what the list of pages was asked at
    /// and what `pageUrl` must be handed, so the screen asks the server's cache for the file
    /// it already prepared.
    Q_PROPERTY(int askedWidth READ askedWidth NOTIFY changed)
    /// What a webtoon's strip keeps on this device for this chapter (`Preferences::Strip`),
    /// in logical pixels, 0 before the series was ever opened here: the width it is drawn at
    /// — the chapter's own when it has one, `stripOwn` — and the width that is its 100 %.
    Q_PROPERTY(qreal stripWidth READ stripWidth NOTIFY stripChanged)
    Q_PROPERTY(qreal stripBase READ stripBase NOTIFY stripChanged)
    Q_PROPERTY(bool stripOwn READ stripOwn NOTIFY stripChanged)

public:
    ReaderPages(Server *server, Preferences *preferences, QObject *parent = nullptr);

    int pageWidth() const;
    int askedWidth() const { return laid().asked; }
    qreal stripWidth() const { return laid().strip.chapter > 0 ? laid().strip.chapter : laid().strip.width; }
    qreal stripBase() const { return laid().strip.base; }
    bool stripOwn() const { return laid().strip.chapter > 0; }
    /// In the direction of *reading*: the QML turns a click on the left of a manga into a
    /// `forward()`. On the last screen, the first `forward()` brings the end card and the
    /// second opens what follows; on the first, `backward()` opens what precedes, at its last
    /// page, and does nothing in the first volume of a series.
    Q_INVOKABLE void forward();
    Q_INVOKABLE void backward();
    /// The series' strip opened here for the first time, drawn `width` wide: that width is
    /// kept as the series' and as its 100 %. Nothing once the series has one.
    Q_INVOKABLE void startStrip(qreal width);
    /// A lasting zoom of the strip, from `drawn` to `to`, on a chapter whose files are `native`
    /// wide on this screen — all three in logical pixels. A chapter drawn at the series' width
    /// changes the series' width, up to its own files' and never past it; a chapter held
    /// narrower by its files, or zoomed past them, keeps a width of its own — the blur of an
    /// image drawn larger than it is was asked for, by this chapter only.
    Q_INVOKABLE void zoomStrip(qreal drawn, qreal to, qreal native);
    /// Ctrl 0: the chapter's own width forgotten, or else the series back at its 100 %.
    Q_INVOKABLE void resetStrip();
    /// The window the pages are drawn in. Lays them out again for it, keeping the page being
    /// read on screen. Nothing laid over the pages — the volume's panel — changes it.
    Q_INVOKABLE void relayout(QSizeF window);
    Q_INVOKABLE QString pageUrl(int page, int width) const;
    /// Height over width of a page as the server measured it, 0 when it did not: what the
    /// strip reserves for a page before its image arrives.
    Q_INVOKABLE qreal pageRatio(int page) const;
    /// Width in pixels of a page as the server measured it, 0 when it did not: what a strip
    /// at its original size is drawn at before the image has arrived to say so.
    Q_INVOKABLE int pageNativeWidth(int page) const;
    /// What to fetch before it is needed: the pages of the next two screens and of the one
    /// before, and the cover of what follows once the end is three pages away. For a webtoon,
    /// whose strip holds its own pages, the first pages of the next chapter and its cover.
    Q_INVOKABLE QStringList ahead(int width) const;

signals:
    /// What the strip keeps changed: its width, its 100 %, a chapter's own.
    void stripChanged();

protected:
    /// The screen shown changed by a turn: what a turn costs is the layer above's to say.
    virtual void turned() = 0;
    /// The list of the series' entries, once, for what follows this one and what precedes it.
    virtual void askTheWayOn() = 0;
    /// Opens another entry of the series; `atTheEnd` lands on its last page, going back.
    virtual void openAt(const QString &seriesId, const QString &entryId, bool atTheEnd) = 0;

    Spreads::Layout layout() const;
    void lay();
    /// `laid().asked` brought up to what the layout now draws, never down.
    void reach();
    void show(int display);
    bool nearTheEnd() const;
    /// Held, written to the preferences, and said — unless nothing changed.
    void keepStrip(const Preferences::Strip &kept);

    /// What the layout has been given and has asked for.
    struct Laid {
        QPointer<Preferences> preferences;
        QSizeF window;
        int asked = 0;
        Preferences::Strip strip;
        /// A turn back from the first page waiting for the rest of the series to say what precedes.
        bool backOwed = false;
    };
    Laid &laid() { return m_laid; }
    const Laid &laid() const { return m_laid; }

private:
    Laid m_laid;
};

class Reader final : public ReaderPages
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)

public:
    /// `Api::ReadingDirection`, for QML to compare against: `Reader.RightToLeft`.
    enum class Direction { LeftToRight, RightToLeft, Vertical };
    Q_ENUM(Direction)

    /// The library and the preferences may be null: a test that counts requests needs the
    /// first and not always the second, and a reader with neither still reads.
    Reader(Server *server, Library *library, Preferences *preferences,
           QObject *parent = nullptr);
    ~Reader() override;

    static Reader *create(QQmlEngine *engine, QJSEngine *);

    bool loading() const { return m_loading; }
    QString trouble() const { return m_trouble; }
    Q_INVOKABLE void open(const QString &seriesId, const QString &entryId);
    /// Leaving the reader: what the delay was holding is written now. True when that sent a
    /// write — the screens drawing the series then wait for `recorded` rather than asking
    /// at once, which the server could answer before it applied the write.
    Q_INVOKABLE bool close();
    Q_INVOKABLE void goToPage(int page);
    /// A webtoon is scrolled and not turned: the strip says which page crosses the middle of
    /// the view, or that its bottom is reached (the last page). Becomes the page shown and
    /// goes through the same delay as a turn. A page already shown changes nothing, since a
    /// scroll reports at every pixel.
    Q_INVOKABLE void scrolledTo(int page);
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    /// The entry after this one, or before it, opened where its reading stopped: a webtoon's
    /// chapters are its files, and its band steps from one to the next. Nothing when the
    /// series has not said what is there.
    Q_INVOKABLE void openNextEntry();
    Q_INVOKABLE void openPreviousEntry();
    /// −1 is « Par défaut ». Nothing happens for a webtoon, which has no direction to choose.
    Q_INVOKABLE void chooseDirection(int direction);

signals:
    /// Something the reader did was refused: a position not recorded, a direction not
    /// chosen. Not `trouble`, which says the book did not open — the book is open, and the
    /// screen says this in a bubble over it.
    void refused(const QString &why);
    /// A position reached the server and was kept. What draws the volume's state — its row,
    /// the band — asks again on this and not before, so it never reads the page before.
    void recorded(const QString &seriesId);

protected:
    void turned() override;
    void askTheWayOn() override;
    void openAt(const QString &seriesId, const QString &entryId, bool atTheEnd) override;

private:
    /// The five answers an opening waits for, kept until the last one is in.
    struct Arriving {
        std::optional<Api::Entry> entry;
        std::optional<QList<Api::PageInfo>> pages;
        std::optional<QList<Api::Chapter>> chapters;
        /// Present once answered; the inner value is absent for a volume never opened.
        std::optional<std::optional<Api::Progress>> progress;
        std::optional<Api::Series> series;
        int waiting = 0;
    };
    void ask(const QString &path, const QUrlQuery &query,
             const std::function<QString(const Server::Answer &)> &take);
    void arrived();
    void stopOpening(const QString &why);
    /// False when there was nothing to write to.
    bool write();
    bool flush();
    /// What the series' entries say of the ones either side of this one.
    void wayOnHeard(const Server::Answer &answer);

    QPointer<Library> m_library;
    bool m_loading = false;
    QString m_trouble;
    int m_generation = 0;
    /// Counts the directions chosen, so that an answer to anything but the latest is dropped.
    int m_choice = 0;
    Arriving m_arriving;
    /// The write waiting out its second, and a `rewind` still owed by a write that failed.
    QTimer m_delay;
    bool m_rewind = false;
    /// The page the server holds for this volume, as far as this reader knows: what it said
    /// at opening, then each page written since. A page below it is written with `rewind`.
    int m_held = 0;
    /// A write the server refused, still owed: the next one carries the page reached since.
    bool m_unsent = false;
    bool m_wayOnAsked = false;
    /// The volume opening is entered from its end: it lands on its last page.
    bool m_landAtTheEnd = false;
};
