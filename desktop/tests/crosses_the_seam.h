// The seam between the QML that draws the window and the C++ that wires it up.
//
// Everything else in this block tests the C++ side directly and headless: the Navigation and
// Widths tests never write `import Leaf`. `tests/opens.sh` proves
// the real binary comes up at all, but it runs under `timeout` and expects to be killed —
// gcov writes nothing on a kill, and the script asserts only a log line, never an object. This
// is the one test that calls `Boot::run` — the same function `main` calls — against a real
// `QQmlApplicationEngine`, and reads the singletons back afterwards to prove `import Leaf`
// really reaches these objects rather than stand-ins compiled beside them.

#include "Boot.h"
#include "CardCaptions.h"
#include "Commands.h"
#include "CoverTone.h"
#include "DesktopText.h"
#include "ImportCaptions.h"
#include "ImportOffers.h"
#include "ImportQueue.h"
#include "ImportTally.h"
#include "Imports.h"
#include "Preferences.h"
#include "ReaderCaptions.h"
#include "Profiles.h"
#include "Reader.h"
#include "Carrier.h"
#include "Review.h"
#include "Toasts.h"
#include "Warnings.h"
#include "Entries.h"
#include "Erasure.h"
#include "Filters.h"
#include "Navigation.h"
#include "OrderEditor.h"
#include "Series.h"
#include "Server.h"
#include "Settings.h"
#include "Pretend.h"
#include "Zip.h"

#include <QDBusConnection>

#include <functional>
#include <memory>
#include "Shelf.h"
#include "Theme.h"
#include "Widths.h"
#include "Words.h"

#include <QAccessible>
#include <cmath>
#include <QBuffer>
#include <QClipboard>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QPointer>
#include <QScopeGuard>
#include <QSet>
#include <QSignalSpy>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTcpServer>
#include <QMutex>
#include <QNativeGestureEvent>
#include <QPointingDevice>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextLayout>
#include <QUrl>
#include <QWheelEvent>
#include <QWindow>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <vector>

using Qt::Literals::StringLiterals::operator""_s;


// Everything the cases of `CrossesTheSeam` share: the helpers that used to open one 22 000-line
// file, and the class whose slots are now defined in several files of the same executable
// (`crosses_the_seam.cpp` holds the process, the shares and the first cases). `inline` and not
// an anonymous namespace: the loop watch and the message handler are state, and a copy of them
// in each file would let the handler fill one list while `cleanup` read another.
namespace seam {
/// Holds `key` down until the strip has travelled `atLeast` (negative for upwards) or three
/// seconds have gone, then lets go, and says how far it went. A fixed half second asked the
/// render cadence for a distance: under `ctest -j3` a slow frame loop moved the strip less
/// than the bar and the test failed for a reason that was not the keys.
inline qreal heldUntilMoved(QWindow *window, Qt::Key key, const std::function<qreal()> &y, qreal atLeast)
{
    const qreal from = y();
    QTest::keyPress(window, key);
    // The caller reads the distance; a strip that never moved is reported by it, with the numbers.
    static_cast<void>(QTest::qWaitFor(
        [&] { return atLeast > 0 ? y() - from >= atLeast : y() - from <= atLeast; }, 3000));
    QTest::keyRelease(window, key);
    return y() - from;
}

/// True once the strip has stood on the same line for two readings 100 ms apart — it has come
/// to rest, instead of being given a fixed pause to do so.
inline bool comesToRest(const std::function<qreal()> &y)
{
    qreal last = y();
    for (int i = 0; i < 30; ++i) {
        QTest::qWait(100);
        const qreal now = y();
        if (now == last)
            return true;
        last = now;
    }
    return false;
}

/// One notch of a wheel, sent to the window. `QTest::wheelEvent` does not exist in the Qt of
/// Ubuntu 24.04, where the client is built in CI and where its absence broke this file; the
/// event is built here and handed to the window, which handles it before this returns.
inline void wheel(QWindow *window, const QPoint &at, const QPoint &angle, const QPoint &pixels = {},
           Qt::KeyboardModifiers modifiers = Qt::NoModifier,
           Qt::ScrollPhase phase = Qt::NoScrollPhase)
{
    QWheelEvent event(QPointF(at), QPointF(window->mapToGlobal(at)), pixels, angle,
                      Qt::NoButton, modifiers, phase, false);
    QGuiApplication::sendEvent(window, &event);
}

/// Two fingers on a touchpad as the desktop sends them: the updates are « synthesized by the
/// system », a hundred or so a swipe of two or three pixels, between a begin and an end that
/// are not. A `WheelHandler` never heard these; the strip's own list scrolled by itself.
inline void swipe(QWindow *window, const QPoint &at, int updates, int pixels)
{
    static const QPointingDevice pad(u"touchpad"_s, 4243, QInputDevice::DeviceType::TouchPad,
                                     QPointingDevice::PointerType::Finger,
                                     QInputDevice::Capability::Position
                                         | QInputDevice::Capability::PixelScroll
                                         | QInputDevice::Capability::Scroll,
                                     1, 0);
    const auto send = [&](Qt::ScrollPhase phase, const QPoint &px, const QPoint &angle,
                          Qt::MouseEventSource source) {
        QWheelEvent event(QPointF(at), QPointF(window->mapToGlobal(at)), px, angle, Qt::NoButton,
                          Qt::NoModifier, phase, false, source, &pad);
        QGuiApplication::sendEvent(window, &event);
    };
    send(Qt::ScrollBegin, {}, {}, Qt::MouseEventNotSynthesized);
    for (int i = 0; i < updates; ++i) {
        send(Qt::ScrollUpdate, QPoint(0, pixels), QPoint(0, pixels * 12),
             Qt::MouseEventSynthesizedBySystem);
        QTest::qWait(4);
    }
    send(Qt::ScrollEnd, {}, {}, Qt::MouseEventNotSynthesized);
}

/// Two fingers of a touchpad pinching by `value` at `at`, from begin to end, as the desktop
/// sends them: the gesture is the window's, which handles it before this returns. A touchpad
/// of the test's own, since a pinch from a mouse is no pinch to a `PinchHandler`.
inline void pinch(QWindow *window, const QPointF &at, qreal value)
{
    static const QPointingDevice pad(u"touchpad"_s, 4242, QInputDevice::DeviceType::TouchPad,
                                     QPointingDevice::PointerType::Finger,
                                     QInputDevice::Capability::Position, 2, 0);
    const QPointF global = window->mapToGlobal(at);
    for (const auto &[type, step] : {std::pair{Qt::BeginNativeGesture, 0.0},
                                     std::pair{Qt::ZoomNativeGesture, value},
                                     std::pair{Qt::EndNativeGesture, 0.0}}) {
        QNativeGestureEvent event(type, &pad, 2, at, at, global, step, {});
        QGuiApplication::sendEvent(window, &event);
    }
}

/// Puts the process-wide palette back on scope exit, failed assertion included — see
/// `keeps_its_contrast.cpp`'s `RestoresThePalette`, which this copies rather than shares: two
/// four-line classes cost less than a header neither test otherwise needs.
class RestoresThePalette
{
public:
    RestoresThePalette() : m_was(QGuiApplication::palette()) {}
    ~RestoresThePalette() { QGuiApplication::setPalette(m_was); }

private:
    QPalette m_was;
};

/// A desktop whose text size the test sets, as someone moves the slider in its settings —
/// `knows_its_widths.cpp`'s, copied for the reason `RestoresThePalette` is.
class SomeText : public SystemText
{
public:
    explicit SomeText(qreal factor) : m_factor(factor) {}
    qreal factor() const override { return m_factor; }
    void becomes(qreal factor)
    {
        m_factor = factor;
        emit changed();
    }

private:
    qreal m_factor;
};

inline QJsonObject aSeries(const QString &id, const QString &name, int volumes, bool inProgress)
{
    return {
        {u"id"_s, id},
        {u"workId"_s, u"work-"_s + id},
        {u"name"_s, name},
        {u"work"_s, name},
        {u"entryCount"_s, volumes},
        {u"chapterCount"_s, 0},
        {u"arcCount"_s, 0},
        {u"medium"_s, u"MANGA"_s},
        {u"ownedVolumes"_s, volumes},
        {u"readStatus"_s, inProgress ? u"IN_PROGRESS"_s : u"READ"_s},
    };
}

inline QByteArray aPage(const QJsonArray &items, int total = -1, int page = 0)
{
    return QJsonDocument(QJsonObject{
                             {u"items"_s, items},
                             {u"total"_s, total < 0 ? items.size() : total},
                             {u"page"_s, page},
                             {u"size"_s, 100},
                         })
        .toJson(QJsonDocument::Compact);
}

/// The one `/next` row the design draws: volume 12, page 47 of 190, inside chapter 98.
inline QByteArray anOffer(const QString &reason = u"IN_PROGRESS"_s)
{
    const QJsonObject row{
        {u"seriesId"_s, u"ac"_s},
        {u"seriesName"_s, u"Assassination Classroom"_s},
        {u"reason"_s, reason},
        {u"entry"_s,
         QJsonObject{
             {u"id"_s, u"volume-12"_s},
             {u"type"_s, u"VOLUME"_s},
             {u"number"_s, 12.0},
             {u"pageCount"_s, 190},
         }},
        {u"progress"_s,
         QJsonObject{
             {u"page"_s, 47},
             {u"pageCount"_s, 190},
             // Label and title, the two halves the band joins as the reader does. The title
             // is markup on purpose: it is the files' words, and must be shown as written.
             {u"chapter"_s,
              QJsonObject{{u"label"_s, u"Chap.\u00A098"_s}, {u"title"_s, u"<b>x</b> & y"_s}}},
         }},
    };
    return QJsonDocument(QJsonArray{row}).toJson(QJsonDocument::Compact);
}

/// `/filters`, with two values on each axis so that both are worth offering. The read counts
/// can be moved, for a test that marks something read and watches the row follow.
inline QByteArray someFilters(int unread = 12, int read = 4)
{
    const auto counted = [](const QString &value, int count) {
        return QJsonObject{{u"value"_s, value}, {u"count"_s, count}};
    };
    // Two axes the row can draw, and four it cannot — one of them long enough that the panel
    // folds it and gives it a field of its own.
    QJsonArray manyAuthors;
    for (int i = 1; i <= 14; ++i)
        manyAuthors << counted(u"Auteur %1"_s.arg(i, 2, 10, QChar(u'0')), 15 - i);
    return QJsonDocument(
               QJsonObject{
                   {u"readStatuses"_s,
                    QJsonArray{counted(u"UNREAD"_s, unread), counted(u"READ"_s, read)}},
                   {u"media"_s, QJsonArray{counted(u"manga"_s, 8), counted(u"bd"_s, 3)}},
                   {u"genres"_s,
                    QJsonArray{counted(u"Horreur"_s, 5), counted(u"Aventure"_s, 3)}},
                   {u"universes"_s,
                    QJsonArray{counted(u"Parasite"_s, 3), counted(u"Terres d’Arran"_s, 2)}},
                   {u"languages"_s, QJsonArray{counted(u"fr"_s, 9), counted(u"ja"_s, 2)}},
                   {u"authors"_s, manyAuthors},
               })
        .toJson(QJsonDocument::Compact);
}

/// The same axes, with an author list the size a real library reaches. Kept apart from
/// `someFilters` so that every other test keeps the small one and stays quick.
inline QByteArray manyFilters(int authors)
{
    const auto counted = [](const QString &value, int count) {
        return QJsonObject{{u"value"_s, value}, {u"count"_s, count}};
    };
    QJsonArray names;
    for (int i = 1; i <= authors; ++i)
        names << counted(u"Auteur %1"_s.arg(i, 4, 10, QChar(u'0')), 1);
    return QJsonDocument(
               QJsonObject{
                   {u"readStatuses"_s,
                    QJsonArray{counted(u"UNREAD"_s, 12), counted(u"READ"_s, 4)}},
                   {u"authors"_s, names},
               })
        .toJson(QJsonDocument::Compact);
}

inline QByteArray aReply(int status, const QByteArray &contentType, const QByteArray &body)
{
    return "HTTP/1.1 " + QByteArray::number(status) + " .\r\n"
           "Content-Type: " + contentType + "\r\n"
           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

inline QByteArray aCover()
{
    QImage image(2, 3, QImage::Format_RGB32);
    image.fill(QColor(u"#2B3550"_s));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

/// Every item under `root` carrying that name. `findChildren` misses them: a Repeater's
/// delegates are not QObject children of the item they are drawn in, which is the same
/// reason `itemNamed` walks the item tree rather than the object tree.
inline void itemsNamed(QQuickItem *root, const QString &name, QList<QQuickItem *> &into)
{
    if (root->objectName() == name)
        into.append(root);
    for (QQuickItem *child : root->childItems())
        itemsNamed(child, name, into);
}

inline QList<QQuickItem *> itemsNamed(QQuickItem *root, const QString &name)
{
    QList<QQuickItem *> all;
    itemsNamed(root, name, all);
    return all;
}

/// Every visible label of a sheet's field under `root`, walked as `itemsNamed` walks.
inline void labelsUnder(QQuickItem *root, QList<QQuickItem *> &into)
{
    if (root->objectName().startsWith(u"review-label-"_s) && root->isVisible())
        into.append(root);
    for (QQuickItem *child : root->childItems())
        labelsUnder(child, into);
}

inline QList<QQuickItem *> labelsUnder(QQuickItem *root)
{
    QList<QQuickItem *> all;
    labelsUnder(root, all);
    return all;
}

/// Every binding loop Qt reported while a test ran.
///
/// A loop is not an error to Qt: it warns, four times per layout, and carries on. Two of
/// them shipped in one day for exactly that reason — nothing read the warnings, and the
/// second was written by whoever had just fixed the first. `opens.sh` greps the launch for
/// them, but the launch only ever draws the shelf; a screen reached by a click is only
/// drawn here.
///
/// It is checked after **every** test and not in one of them, because the loop needs the
/// text to arrive *after* the first layout: a detail read from the environment is there
/// when the item is built and never loops, the same detail waited on from the server does.
/// Running one test alone left this guard silent and looking sound.
///
/// Behind a mutex, because `qInstallMessageHandler` documents that the handler must be
/// thread-safe and Qt takes it at its word: a socket warning arrives on whichever thread
/// the socket lives on. Appending to a plain `QStringList` from there while the test
/// thread cleared it corrupted the heap, and the run died with SIGSEGV at whatever it
/// touched next — four different tests over four runs on the integration machine, none of
/// them the one at fault, and never once on this one.
inline QMutex loopLock;
inline QStringList loops;
inline QtMessageHandler passItOn = nullptr;

/// Whether Qt is complaining about the QML itself rather than about the world.
///
/// A binding loop is one of those. So is a `TypeError` — and that one is worse, because it
/// happens *when a gesture is made* and never at load: choosing an edition tore down the row
/// that was handling the tap, everything it looked up afterwards came back undefined, and
/// « Cannot call method 'close' of undefined » went into the terminal four times a click
/// while every one of these tests stayed green.
///
/// A missing cover or a refused connection are not that: this harness points the client at a
/// port that refuses on purpose, and the covers it asks for are never there.
inline bool complainsAboutTheQml(const QString &said)
{
    return said.contains(u"Binding loop"_s) || said.contains(u"TypeError"_s)
        || said.contains(u"ReferenceError"_s) || said.contains(u"is not a function"_s)
        || said.contains(u"Unable to assign"_s) || said.contains(u"Cannot assign"_s);
}

inline void watchForLoops(QtMsgType type, const QMessageLogContext &where, const QString &said)
{
    if (complainsAboutTheQml(said)) {
        const QMutexLocker held(&loopLock);
        loops.append(said);
    }
    if (passItOn)
        passItOn(type, where, said);
}

inline QStringList loopsSoFar()
{
    const QMutexLocker held(&loopLock);
    return loops;
}

inline void forgetLoops()
{
    const QMutexLocker held(&loopLock);
    loops.clear();
}

/// The text of a named item, or a sentence saying there was no such item.
///
/// `itemNamed(...)->property("text")` reads well and dereferences a null the moment the
/// item is not there. On a slower machine the filter panel's delegates were rebuilt
/// between two lines of one test — an axis found, its own tally gone — and the run ended
/// in SIGSEGV where a failed comparison would have named what was missing.
inline QString textNamed(QQuickItem *root, const QString &name);
/// The first `text` found in an item or below it: a chip or a row is a shape around its word.
inline QString textIn(QQuickItem *item)
{
    if (!item)
        return {};
    const QVariant own = item->property("text");
    if (own.isValid() && !own.toString().isEmpty())
        return own.toString();
    for (QQuickItem *child : item->childItems()) {
        if (const QString found = textIn(child); !found.isEmpty())
            return found;
    }
    return {};
}

/// A bus that goes nowhere, and why every boot here is handed one.
///
/// `Boot::run` wires the real notifier, so a test that boots the window and raises anything
/// worth announcing lands it on the desktop of whoever ran `ctest`. A connection under a name
/// nobody registered is never connected, so the notifier is built, asked, and silent — which
/// is also what it does on a machine with no daemon, the case it exists to survive.
inline QDBusConnection nowhere()
{
    return QDBusConnection(u"leaf-tests-speak-to-nobody"_s);
}

/// How many characters each line of a wrapped text holds, laid out as the item lays it: its
/// text, its font, its width. A width compared with a number of pixels says nothing about a
/// measure; a count of characters is what the eye carries from one line to the next.
inline QList<int> charactersPerLine(const QQuickItem *text)
{
    QTextLayout layout(text->property("text").toString(),
                       text->property("font").value<QFont>());
    QTextOption option;
    option.setWrapMode(QTextOption::WordWrap);
    layout.setTextOption(option);
    QList<int> lines;
    layout.beginLayout();
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(text->width());
        lines << line.textLength();
    }
    layout.endLayout();
    return lines;
}

/// A series page with everything its description tab draws — a long summary, both columns
/// of facts, the card of what the library holds — a genre it leaves to the header, and a
/// second edition with a long name, so the last tab has a tile whose name wraps. The two
/// tests of those tabs read it.
inline QByteArray aDescribedSeries(const QByteArray &request)
{
    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    const auto anEdition = [](const QString &id, const QString &edition) {
        return QJsonObject{
            {u"id"_s, id},
            {u"workId"_s, u"w-elfes"_s},
            {u"name"_s, u"Terres d'Arran · Elfes"_s},
            {u"work"_s, u"Elfes"_s},
            {u"edition"_s, edition},
            {u"medium"_s, u"bd"_s},
            {u"ownedVolumes"_s, 2},
            {u"entryCount"_s, 2},
            {u"chapterCount"_s, 0},
            {u"arcCount"_s, 0},
        };
    };
    if (request.startsWith("GET /next") || request.contains("/cover"))
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    if (request.contains("/entries ") || request.contains("/progress ")
        || request.contains("/arcs "))
        return reply("[]");
    if (request.startsWith("GET /series/")) {
        QJsonObject one = anEdition(u"albums"_s, u"Albums"_s);
        one[u"summary"_s] =
            u"Les elfes des Terres d'Arran sont cinq peuples que tout sépare : les Elfes "
            "bleus des côtes, les Elfes sylvains des forêts profondes, les Elfes blancs des "
            "montagnes, les Elfes des sables et les Elfes noirs des cités souterraines. "
            "Chaque album raconte une histoire complète, écrite et dessinée par une équipe "
            "différente, et chacune éclaire un pan de l'histoire de ce monde où les hommes, "
            "les orcs, les nains et les elfes se disputent des terres qu'aucun d'eux n'a "
            "jamais su partager. Lus dans l'ordre, ils dessinent la guerre qui vient."_s;
        one[u"authors"_s] = QJsonArray{u"Jean-Luc Istin"_s, u"Olivier Peru"_s};
        one[u"artists"_s] = QJsonArray{u"Kyko Duarte"_s, u"Stéphane Bileau"_s};
        one[u"genres"_s] = QJsonArray{u"Fantasy"_s};
        one[u"publisher"_s] = u"Soleil"_s;
        one[u"collection"_s] = u"Fantastique"_s;
        one[u"language"_s] = u"fr"_s;
        one[u"readingDirection"_s] = u"LEFT_TO_RIGHT"_s;
        one[u"status"_s] = u"ongoing"_s;
        one[u"declaredVolumes"_s] = 40;
        one[u"missingVolumes"_s] = QJsonArray{3, 7};
        one[u"addedAt"_s] = 1767225600000.0;
        one[u"lastAddedAt"_s] = 1782864000000.0;
        return reply(QJsonDocument(one).toJson(QJsonDocument::Compact));
    }
    const QJsonArray editions{
        anEdition(u"albums"_s, u"Albums"_s),
        anEdition(u"integrale"_s, u"Intégrale en couleurs, revue et augmentée"_s)};
    return reply(QJsonDocument(QJsonObject{{u"items"_s, editions},
                                           {u"total"_s, editions.size()},
                                           {u"page"_s, 0},
                                           {u"size"_s, editions.size()}})
                     .toJson(QJsonDocument::Compact));
}

inline QQuickItem *itemNamed(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = itemNamed(child, name))
            return found;
    }
    return nullptr;
}

inline QString textNamed(QQuickItem *root, const QString &name)
{
    QQuickItem *one = itemNamed(root, name);
    return one ? one->property("text").toString()
               : u"<aucun élément nommé "_s + name + u">"_s;
}

/// One profile as `GET /profiles` lists it.
inline QJsonObject aProfile(const QString &id, const QString &name, const QString &color,
                     const QString &kind, bool import = false, int maxAge = 0,
                     bool edit = false, bool erase = false)
{
    QJsonObject one{
        {u"id"_s, id},
        {u"name"_s, name},
        {u"color"_s, color},
        {u"kind"_s, kind},
        {u"rights"_s,
         QJsonObject{{u"import"_s, import}, {u"edit"_s, edit}, {u"delete"_s, erase}}},
    };
    if (maxAge > 0)
        one.insert(u"maxAge"_s, maxAge);
    return one;
}

/// Who is seated on this device, and among whom.
inline QByteArray aSeating(const QJsonArray &profiles, const QString &active, bool kept,
                    const QString &code = u"none"_s)
{
    return aReply(200, QByteArrayLiteral("application/json"),
                  QJsonDocument(QJsonObject{
                                    {u"profiles"_s, profiles},
                                    {u"active"_s, active},
                                    {u"kept"_s, kept},
                                    {u"choosing"_s, false},
                                    {u"held"_s, false},
                                    {u"code"_s, code},
                                })
                      .toJson(QJsonDocument::Compact));
}

/// The principal alone, free to import: what every test that reaches the import button now
/// has to be told, since the button waits for the server to say the profile may.
inline std::function<QByteArray(const QByteArray &)>
seatedAsPrincipal(std::function<QByteArray(const QByteArray &)> rest)
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    return [seating, rest](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seating;
        return rest(request);
    };
}

/// The principal and a restricted profile, the restricted one reading and the code guarding
/// the way out: the seat every test of the code window starts from.
inline QByteArray aRestrictedSeat(const QString &active = u"l"_s)
{
    return aSeating({aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
                     aProfile(u"l"_s, u"Enfant"_s, u"azur"_s, u"restricted"_s, false, 10)},
                    active, false, u"restricted"_s);
}

/// Typed as a keyboard would, one character at a time: `QTest::keyClicks` takes a widget,
/// and `keyClick` on a window takes a Latin-1 `char`, which an « é » is not.
inline void typeInto(QQuickWindow *window, const QString &text)
{
    for (const QChar one : text)
        QTest::sendKeyEvent(QTest::Click, window, Qt::Key_unknown, QString(one), Qt::NoModifier);
}

/// Rows and columns place their children at the next frame, not when one appears: a click
/// aimed before it lands where the button is about to stop being. Two frames, because the
/// threaded render loop may swap one it had already taken before the change.
///
/// Counted, and not `drawn.wait()` twice: two frames swapped during the first wait left the
/// second one returning at once with nothing, and a frame opened by a second import in the
/// same run failed on a test that had nothing wrong with it.
inline bool laidOut(QQuickWindow *window)
{
    QSignalSpy drawn(window, &QQuickWindow::frameSwapped);
    window->update();
    return QTest::qWaitFor([window, &drawn] {
        if (drawn.count() < 2)
            window->update();
        return drawn.count() >= 2;
    });
}

/// A reader, kept on this device, and a principal whose code also guards the way back to it
/// and the adding of a profile.
inline QByteArray aReaderSeatBehindTheCode()
{
    return aSeating({aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
                     aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
                    u"r"_s, true, u"everything"_s);
}

/// From the bar to the code window: the square, « Qui lit ? », then a tile — the
/// principal's unless told otherwise.
/// Returns the window's body, shown — or null, for the caller to refuse.
inline void clickOn(QQuickWindow *window, QQuickItem *item);
inline QQuickItem *askedForTheCode(QQuickWindow *window, const QString &tile = u"who-reads-square-p"_s)
{
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"code-dialog-body"_s);
    if (!square || !whoReads || !dialog)
        return nullptr;
    if (!QTest::qWaitFor([&] {
            return square->isVisible()
                   && square->mapToScene(QPointF(0, 0)).x() > window->width() / 2;
        }))
        return nullptr;
    clickOn(window, square);
    if (!QTest::qWaitFor([&] { return whoReads->isVisible(); }))
        return nullptr;
    QQuickItem *chosen = itemNamed(whoReads, tile);
    if (!chosen)
        return nullptr;
    clickOn(window, chosen);
    if (!QTest::qWaitFor([&] { return dialog->isVisible(); }) || !laidOut(window))
        return nullptr;
    return dialog;
}

/// The JSON body of the first request that starts with `line` — `POST /profiles ` — as the
/// server would read it: by its Content-Length, since `heard` holds every request after it too.
inline QJsonObject bodySent(const QByteArray &heard, const QByteArray &line)
{
    const qsizetype start = heard.indexOf(line);
    const qsizetype end = start < 0 ? -1 : heard.indexOf("\r\n\r\n", start);
    if (end < 0)
        return {};
    const QByteArray head = heard.mid(start, end - start).toLower();
    const qsizetype length = head.indexOf("content-length: ");
    if (length < 0)
        return {};
    const int size = head.mid(length + 16).split('\r').constFirst().toInt();
    return QJsonDocument::fromJson(heard.mid(end + 4, size)).object();
}

/// The profile window, opened from « Qui lit ? »'s Add tile — or null, for the caller to
/// refuse. The principal reaches it directly; a reader behind the code goes through
/// `askedForTheCode` first.
inline QQuickItem *profileDialogFromAdd(QQuickWindow *window)
{
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"profile-dialog-body"_s);
    if (!square || !whoReads || !dialog)
        return nullptr;
    if (!QTest::qWaitFor([&] {
            return square->isVisible()
                   && square->mapToScene(QPointF(0, 0)).x() > window->width() / 2;
        }))
        return nullptr;
    clickOn(window, square);
    if (!QTest::qWaitFor([&] { return whoReads->isVisible(); }))
        return nullptr;
    QQuickItem *add = itemNamed(whoReads, u"who-reads-add"_s);
    if (!add)
        return nullptr;
    clickOn(window, add);
    if (!QTest::qWaitFor([&] { return dialog->isVisible(); }) || !laidOut(window))
        return nullptr;
    return dialog;
}

/// A profile as `Profiles.list` hands it to a screen, for the window hooks the settings call.
inline QVariantMap aListedProfile(const QString &id, const QString &name, const QString &color,
                           const QString &kind, bool import = false, int maxAge = 0)
{
    return {{u"id"_s, id}, {u"name"_s, name}, {u"color"_s, color}, {u"kind"_s, kind},
            {u"initial"_s, name.left(1)}, {u"maxAge"_s, maxAge},
            {u"rights"_s, QVariantMap{{u"import"_s, import}, {u"edit"_s, false},
                                      {u"erase"_s, false}}}};
}

/// The profile window, opened the way Réglages › Profils opens it — or null, for the caller
/// to refuse. Waits for the seat first: the window reads who the principal is.
inline QQuickItem *profileDialogFor(QQuickWindow *window, const QString &mode, const QVariantMap &profile)
{
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"profile-dialog-body"_s);
    if (!square || !dialog || !QTest::qWaitFor([&] { return square->isVisible(); }))
        return nullptr;
    if (!QMetaObject::invokeMethod(window, "openProfileDialog", Q_ARG(QVariant, mode),
                                   Q_ARG(QVariant, profile), Q_ARG(QVariant, QString())))
        return nullptr;
    if (!QTest::qWaitFor([&] { return dialog->isVisible(); }) || !laidOut(window))
        return nullptr;
    return dialog;
}

/// The window `Boot::run` loaded, shown and active — or null, for the caller to refuse.
inline QQuickWindow *shown(QQmlApplicationEngine &engine)
{
    Boot::run(engine, *qGuiApp, nowhere());
    if (engine.rootObjects().size() != 1)
        return nullptr;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return nullptr;
    window->requestActivate();
    return QTest::qWaitForWindowActive(window) ? window : nullptr;
}

/// The settings screen, opened on the tab `section` — or null, for the caller to refuse. Waits
/// for the seat first: which tabs there are depends on who reads.
inline QQuickItem *settingsOn(QQmlApplicationEngine &engine, QQuickWindow *window,
                       const QString &section)
{
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    if (!square || !QTest::qWaitFor([&] { return square->isVisible(); }))
        return nullptr;
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    if (!navigation
        || !navigation->open(Navigation::Destination::Settings, {{u"section"_s, section}}))
        return nullptr;
    QQuickItem *view = nullptr;
    if (!QTest::qWaitFor([&] {
            return (view = window->findChild<QQuickItem *>(u"settings-view"_s)) != nullptr;
        }))
        return nullptr;
    return laidOut(window) ? view : nullptr;
}

/// A click in the middle of an item, the way a hand makes one.
inline void clickOn(QQuickWindow *window, QQuickItem *item)
{
    const QPointF middle = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle.toPoint());
}

/// The field of a `LeafSelect`, what is clicked and what holds the keys while it is shut: the
/// one child drawn with an edge.
inline QQuickItem *fieldOf(QQuickItem *select)
{
    const QList<QQuickItem *> children = select ? select->childItems() : QList<QQuickItem *>();
    const auto found = std::ranges::find_if(
        children, [](QQuickItem *child) { return child->property("border").isValid(); });
    return found == children.end() ? nullptr : *found;
}

/// Whether the item of that name is there and shown — false, rather than a crash, when it
/// is not there at all.
inline bool shownNamed(QQuickItem *root, const QString &name)
{
    QQuickItem *one = itemNamed(root, name);
    return one && one->isVisible();
}

/// Whether the item of that name is there and hidden: an item that is missing is not hidden,
/// it is a test looking at the wrong name.
inline bool hiddenNamed(QQuickItem *root, const QString &name)
{
    QQuickItem *one = itemNamed(root, name);
    return one && !one->isVisible();
}

/// The name of what has the keys — empty when nothing named does.
inline QString focusedName(QQuickWindow *window)
{
    QQuickItem *one = window->activeFocusItem();
    return one ? one->objectName() : QString();
}

/// Puts the keys in charge, as a key a reader pressed would: a focus given by a program lights
/// no ring any more, since one given after a click lit a ring the pointer had not asked for.
inline void keysInCharge(QQuickWindow *window)
{
    auto *cursor = window->property("navigationCursor").value<QObject *>();
    QVERIFY(cursor);
    cursor->setProperty("pointerTookOver", false);
}

/// Whether the keys are somewhere inside `root`.
inline bool keysWithin(QQuickWindow *window, QQuickItem *root)
{
    for (QQuickItem *at = window->activeFocusItem(); at; at = at->parentItem()) {
        if (at == root)
            return true;
    }
    return false;
}

/// Presses `key` until the item named `name` has the keys — false if it never does within
/// `presses`, which is the test's way of saying the keys cannot reach it.
inline bool pressUntil(QQuickWindow *window, Qt::Key key, const QString &name, int presses = 40)
{
    for (int i = 0; i < presses; ++i) {
        if (focusedName(window) == name)
            return true;
        QTest::keyClick(window, key);
    }
    return focusedName(window) == name;
}

/// The filter button a hand can reach, and the panel hanging from it.
///
/// There are two rows of pills on the shelf — its own, and the one the search workspace
/// draws over its results — so there are two of each, and only one is ever on screen.
/// `findChild` hands back whichever comes first in the object tree, which was the button
/// inside the hidden row: a popup opened from an item in an invisible subtree.
inline QQuickItem *reachableFilterButton(QQuickWindow *window)
{
    QQuickItem *found = nullptr;
    for (QQuickItem *one : itemsNamed(window->contentItem(), u"filter-button"_s)) {
        if (one->isVisible())
            found = one;
    }
    return found;
}

/// The animation that glides the shelf to where a key sent it, or null.
///
/// A key lands on a cover by animating `contentY` over 180 ms (`glide` in ShelfView.qml),
/// and the pills row follows `contentY`, so for those 180 ms every chip is moving.
/// `currentIndex` already holds its new value when the glide begins, so waiting on it waits
/// for nothing: on an idle machine 180 ms pass before the test aims, and under load (40 busy
/// loops on 32 cores) they do not — the click was computed from a chip's position mid-glide
/// and released where the chip no longer was, and `shelf->media()` stayed empty. It is found
/// by its name, not by its class: a first version took any NumberAnimation under the grid,
/// so a renamed glide, or a delegate's own animation, would have made the wait pass or stall
/// for the wrong reason. The caller fails when it is missing rather than call it stopped.
inline QObject *shelfGlide(QQuickItem *grid)
{
    return grid->findChild<QObject *>(u"shelf-glide"_s);
}

/// One series of one volume, as the reader asks for it: the volume, its 190 pages, no
/// chapter, a position at page 46, and every page a small image. `direction` is what the
/// series declares. The shelf, the band and the series' own list get what they need to
/// draw and nothing more. With `recorded`, a write moves the position the server answers
/// with afterwards — when it is answered, not when it arrives, so a test holding the write
/// back sees exactly what a slow server would serve meanwhile. With `chosen`, the reader's
/// own direction is kept there (empty is « Par défaut ») and served back on the series;
/// `refuseChoice` makes the server answer that write with a failure instead.
///
/// `extras` is what the volume carries beyond its number and its pages — fields, chapters —
/// and whether it was ever opened; the panel beside the pages draws all of it.
struct BookExtras {
    QJsonObject volume;
    QJsonArray chapters;
    bool unopened = false;
    /// The series holds a volume 13 after this one, which is what the end card offers.
    bool followed = false;
    /// What follows is a chapter, number 108, and not a volume.
    bool followedByChapter = false;
    /// The list of the series' entries is refused.
    bool entriesFail = false;
    /// The series holds a volume 11 of thirty pages before this one, never opened.
    bool preceded = false;
    /// The series' name, when not « Assassination Classroom »: a long one, to see it elided.
    QString seriesName;
};

inline QByteArray aBookAnswers(const QByteArray &request, const QString &direction,
                        int *recorded = nullptr, const QString &medium = u"manga"_s,
                        QString *chosen = nullptr, const bool *refuseChoice = nullptr,
                        const BookExtras *extras = nullptr)
{
    int fallback = 46;
    int &at = recorded ? *recorded : fallback;
    const QByteArray line = request.left(request.indexOf("\r\n"));
    const QString path = QString::fromUtf8(line.split(' ').value(1).split('?').first());
    const auto json = [](const QJsonValue &value) {
        return aReply(200, QByteArrayLiteral("application/json"),
                      value.isArray()
                          ? QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)
                          : QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    };
    QJsonObject volume{{u"id"_s, u"e12"_s}, {u"type"_s, u"VOLUME"_s},
                       {u"number"_s, 12}, {u"title"_s, u"Le temps des examens"_s},
                       {u"pageCount"_s, 190}, {u"chapterCount"_s, 0},
                       {u"file"_s, u"T12.cbz"_s}, {u"size"_s, 1}};
    if (extras) {
        for (auto it = extras->volume.begin(); it != extras->volume.end(); ++it)
            volume[it.key()] = it.value();
    }

    const QJsonObject before{{u"id"_s, u"e11"_s}, {u"type"_s, u"VOLUME"_s},
                             {u"number"_s, 11}, {u"title"_s, u"Le temps des adieux"_s},
                             {u"pageCount"_s, 30}, {u"chapterCount"_s, 0},
                             {u"file"_s, u"T11.cbz"_s}, {u"size"_s, 1}};
    if (extras && extras->preceded && path.startsWith(u"/entries/e11"_s)) {
        if (path == u"/entries/e11"_s)
            return json(before);
        if (path == u"/entries/e11/pages"_s) {
            QJsonArray pages;
            for (int i = 0; i < 30; ++i)
                pages.append(QJsonObject{{u"number"_s, i},
                                         {u"name"_s, u"%1.png"_s.arg(i, 3, 10, QChar(u'0'))},
                                         {u"mediaType"_s, u"image/png"_s},
                                         {u"width"_s, 1000}, {u"height"_s, 1500}});
            return json(pages);
        }
        if (path == u"/entries/e11/chapters"_s)
            return json(QJsonArray{});
        if (path == u"/entries/e11/progress"_s && !line.startsWith("PATCH "))
            return "HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n";
        if (path.startsWith(u"/entries/e11/pages/"_s))
            return aReply(200, QByteArrayLiteral("image/png"), aCover());
    }

    if (line.startsWith("PATCH ")) {
        at = QJsonDocument::fromJson(request.mid(request.indexOf("\r\n\r\n") + 4))
                 .object()
                 .value(u"page"_s)
                 .toInt(at);
        return json(QJsonObject{{u"entryId"_s, u"e12"_s}, {u"page"_s, at},
                                {u"pageCount"_s, 190}});
    }
    const QString seriesName = extras && !extras->seriesName.isEmpty()
                                   ? extras->seriesName
                                   : u"Assassination Classroom"_s;
    const auto theSeries = [&]() {
        QJsonObject one{{u"id"_s, u"s1"_s}, {u"workId"_s, u"w1"_s},
                        {u"name"_s, seriesName},
                        {u"work"_s, u"Assassination Classroom"_s},
                        {u"medium"_s, medium}, {u"readingDirection"_s, direction},
                        {u"ownedVolumes"_s, 1}, {u"entryCount"_s, 1},
                        {u"chapterCount"_s, 0}, {u"arcCount"_s, 0}};
        if (chosen && !chosen->isEmpty())
            one[u"readingDirectionChosen"_s] = *chosen;
        return one;
    };
    if (line.startsWith("PUT ") && path == u"/series/s1/reading-direction"_s) {
        if (refuseChoice && *refuseChoice)
            return "HTTP/1.1 500 .\r\nContent-Length: 0\r\n\r\n";
        if (chosen)
            *chosen = QJsonDocument::fromJson(request.mid(request.indexOf("\r\n\r\n") + 4))
                          .object()
                          .value(u"readingDirection"_s)
                          .toString();
        return json(theSeries());
    }
    if (path == u"/series/s1"_s)
        return json(theSeries());
    if (path == u"/series/s1/entries"_s && extras && extras->entriesFail)
        return "HTTP/1.1 500 .\r\nContent-Length: 0\r\n\r\n";
    if (path == u"/series/s1/entries"_s) {
        QJsonArray all{volume};
        if (extras && extras->preceded)
            all.prepend(before);
        if (extras && extras->followedByChapter)
            all.append(QJsonObject{{u"id"_s, u"e13"_s}, {u"type"_s, u"CHAPTER"_s},
                                   {u"number"_s, 108}, {u"title"_s, u"Suite"_s},
                                   {u"pageCount"_s, 20}, {u"chapterCount"_s, 0},
                                   {u"file"_s, u"C108.cbz"_s}, {u"size"_s, 1}});
        if (extras && extras->followed)
            all.append(QJsonObject{{u"id"_s, u"e13"_s}, {u"type"_s, u"VOLUME"_s},
                                   {u"number"_s, 13}, {u"title"_s, u"Le temps des retrouvailles"_s},
                                   {u"pageCount"_s, 192}, {u"chapterCount"_s, 0},
                                   {u"file"_s, u"T13.cbz"_s}, {u"size"_s, 1}});
        return json(all);
    }
    if (path == u"/series/s1/progress"_s)
        return json(QJsonArray{QJsonObject{{u"entryId"_s, u"e12"_s}, {u"page"_s, at},
                                           {u"pageCount"_s, 190}, {u"finished"_s, false}}});
    if (path == u"/entries/e12"_s)
        return json(volume);
    if (path == u"/entries/e12/pages"_s) {
        QJsonArray pages;
        for (int i = 0; i < 190; ++i)
            pages.append(QJsonObject{{u"number"_s, i},
                                     {u"name"_s, u"%1.png"_s.arg(i, 3, 10, QChar(u'0'))},
                                     {u"mediaType"_s, u"image/png"_s},
                                     {u"width"_s, 1000},
                                     // A webtoon ends on a sliver: too short to ever cross
                                     // the middle of the view, which is the case where only
                                     // the bottom of the strip can say it was read.
                                     {u"height"_s, medium == u"webtoon"_s && i == 189 ? 100
                                                                                      : 1500}});
        return json(pages);
    }
    if (path == u"/entries/e12/chapters"_s)
        return json(extras ? extras->chapters : QJsonArray{});
    if (path == u"/entries/e12/progress"_s && extras && extras->unopened)
        return "HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n";
    if (path == u"/entries/e12/progress"_s)
        return json(QJsonObject{{u"entryId"_s, u"e12"_s}, {u"page"_s, 46},
                                {u"pageCount"_s, 190}, {u"finished"_s, false}});
    if (path.startsWith(u"/entries/e12/pages/"_s))
        return aReply(200, QByteArrayLiteral("image/png"), aCover());
    if (path == u"/entries/e13/cover"_s && extras && extras->followed)
        return aReply(200, QByteArrayLiteral("image/png"), aCover());
    if (path.startsWith(u"/next"_s) || path.endsWith(u"/cover"_s))
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    return json(QJsonObject{{u"items"_s, QJsonArray{}}, {u"total"_s, 0}, {u"page"_s, 0},
                            {u"size"_s, 0}});
}

/// One page at a time until the guard goes, then the layout there was. For the tests that go to
/// a page and read it back as the first on screen: in a pair, page 120 is the second of 119's.
/// They used to pass only when another test executable had left « Simple » in a preferences
/// file both read; each has its own file now (`CMakeLists.txt`), so each says what it needs.
[[nodiscard]] inline auto onePageAtATime(QQmlApplicationEngine &engine)
{
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    const Preferences::PageLayout was = preferences->pageLayout();
    preferences->choosePageLayout(Preferences::PageLayout::Single);
    return qScopeGuard([preferences, was] { preferences->choosePageLayout(was); });
}

/// The reader, open on that book and done loading, from the series page so that leaving it
/// goes back there.
inline Reader *readerOpenOnTheBook(QQmlApplicationEngine &engine)
{
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *reader = engine.singletonInstance<Reader *>(qmlTypeId("Leaf", 1, 0, "Reader"));
    if (!navigation || !reader)
        return nullptr;
    navigation->open(Navigation::Destination::Series, {{u"series"_s, u"s1"_s}});
    navigation->open(Navigation::Destination::Reader,
                     {{u"series"_s, u"s1"_s}, {u"entry"_s, u"e12"_s}});
    return reader;
}

/// One frame drawn from now. Layouts — a row, a column — place what they hold when the
/// window is next polished, a frame after what changed them; a position read before that is
/// where things were, and a click aimed there misses.
inline bool aFrameDrawn(QQuickWindow *window)
{
    QSignalSpy swapped(window, &QQuickWindow::frameSwapped);
    window->update();
    return QTest::qWaitFor([&] { return swapped.count() > 0; });
}

/// The reader open on its last screen with the window active, and the card that the next
/// turn forward raises — null when none came.
inline QQuickItem *raiseTheEndCard(QQuickWindow *window, QQuickItem *view, Reader *reader)
{
    window->requestActivate();
    if (!QTest::qWaitForWindowActive(window))
        return nullptr;
    reader->goToPage(189);
    // The page drawn and the keys still the reader's, not only `Reader` moved: under load the
    // space bar was once sent while the window had handed its activation elsewhere, went to
    // nothing, and no card came.
    if (!QTest::qWaitFor([&] {
            QQuickItem *last = itemNamed(view, u"reader-page-189"_s);
            return reader->firstPage() == 189 && last && last->isVisible() && window->isActive()
                   && view->hasActiveFocus();
        }))
        return nullptr;
    QTest::keyClick(window, Qt::Key_Space);
    QQuickItem *card = nullptr;
    (void)QTest::qWaitFor([&] {
        card = itemNamed(view, u"reader-end"_s);
        return reader->atTheEnd() && card && card->isVisible();
    });
    // Its buttons placed: a click aimed at « Lire le tome 13 » the moment the card showed
    // once landed where the button had not yet been put, and nothing opened.
    if (!card || !card->isVisible() || !aFrameDrawn(window))
        return nullptr;
    return card;
}

/// The animation that carries the strip a screen down, or null — found by name, for the
/// reason `shelfGlide` is: a key lands by animating `contentY`, and a test that aims or reads
/// a position before it ends reads a strip in motion. The incident is that one's.
inline QObject *stripGlide(QQuickItem *strip)
{
    return strip->findChild<QObject *>(u"strip-glide"_s);
}

/// The page whose top is at or above `y` in the strip's content, or −1.
inline int stripPageAt(QQuickItem *strip, qreal y)
{
    int index = -1;
    QMetaObject::invokeMethod(strip, "indexAt", Q_RETURN_ARG(int, index),
                              Q_ARG(double, strip->width() / 2), Q_ARG(double, y));
    return index;
}

/// The centre of an item, in the window's coordinates: where a hand aims at it.
inline QPoint centreOf(QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0)).toPoint();
}

/// The bars called — unless they are up already, as a volume opens with them — then the
/// reader's settings opened under `tune`; the card, once it is there. Null when either did
/// not happen.
inline QQuickItem *openTheSettings(QQuickWindow *window, QQuickItem *view)
{
    if (!view->property("barsShown").toBool())
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          view->mapToScene(QPointF(view->width() / 2.0, view->height() / 2.0))
                              .toPoint());
    QQuickItem *tune = itemNamed(view, u"reader-settings-button"_s);
    QQuickItem *card = itemNamed(view, u"reader-settings"_s);
    if (!tune || !card || !QTest::qWaitFor([&] { return tune->isVisible() && tune->opacity() > 0
                                                         && view->property("barsShown").toBool(); }))
        return nullptr;
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(tune));
    return QTest::qWaitFor([&] { return card->isVisible(); }) ? card : nullptr;
}

/// Where a click lands at that fraction of the reader's width, halfway down it.
inline QPoint across(QQuickItem *view, qreal fraction)
{
    return view->mapToScene(QPointF(view->width() * fraction, view->height() / 2.0)).toPoint();
}

/// The bars called, then the volume's panel opened from the book button; the panel, once it
/// is there. Null when either did not happen.
inline QQuickItem *openTheVolumePanel(QQuickWindow *window, QQuickItem *view)
{
    if (!view->property("barsShown").toBool())
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QQuickItem *book = itemNamed(view, u"reader-volume-button"_s);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    if (!book || !panel || !QTest::qWaitFor([&] { return book->isVisible() && book->opacity() > 0
                                                          && view->property("barsShown").toBool(); }))
        return nullptr;
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(book));
    return QTest::qWaitFor([&] { return panel->isVisible(); }) ? panel : nullptr;
}

/// The bars up — called by a click in the middle unless they are already there — and the
/// named button in them once it can be clicked, or null.
inline QQuickItem *barsCalled(QQuickWindow *window, QQuickItem *view, const QString &name)
{
    if (!view->property("barsShown").toBool())
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QQuickItem *button = itemNamed(view, name);
    if (!button || !QTest::qWaitFor([&] {
            return view->property("barsShown").toBool() && button->isVisible()
                   && button->opacity() > 0;
        }))
        return nullptr;
    // Faded in all the way and placed: a click on a dock still rising lands on nothing.
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    if (dock && !QTest::qWaitFor([&] { return dock->opacity() >= 1; }))
        return nullptr;
    return aFrameDrawn(window) ? button : nullptr;
}

/// The bars a volume opens with sent away, as a turn sends them, and gone from the screen:
/// where a test that starts from a bare page starts. False when they did not go.
inline bool atRest(QQuickItem *view)
{
    QMetaObject::invokeMethod(view, "sendTheBarsAway");
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    return bar && dock
           && QTest::qWaitFor([&] { return !bar->isVisible() && !dock->isVisible(); });
}

/// A line of the panel is there when an item of that name is drawn. A line that is not
/// drawn may be absent or merely hidden: both are « no line ».
inline bool drawn(QQuickItem *root, const QString &name)
{
    QQuickItem *one = itemNamed(root, name);
    return one && one->isVisible();
}
/// The view's zoom: 1 for the whole page, 2 for 200 %.
inline qreal zoomOf(QQuickItem *view)
{
    return view->property("zoom").toReal();
}

/// The book open in the reader with the window active and the keys the reader's: what every
/// test of the zoom starts from. Null when it did not get there.
inline QQuickItem *aReaderAtHand(QQmlApplicationEngine &engine, Reader *&reader)
{
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return nullptr;
    reader = readerOpenOnTheBook(engine);
    QQuickItem *view = nullptr;
    if (!reader || !QTest::qWaitFor([&] {
            view = itemNamed(window->contentItem(), u"reader-view"_s);
            return view && !reader->loading() && reader->pageCount() == 190;
        }))
        return nullptr;
    // The pages laid out in their row, which is done a frame after they are made: a zoom
    // asked before that measured a row 0 pixels wide, and centred nothing.
    if (!reader->webtoon() && !QTest::qWaitFor([&] {
            QQuickItem *first = itemNamed(view, u"reader-page-%1"_s.arg(reader->firstPage()));
            return first && first->width() > 0 && first->parentItem()
                   && first->parentItem()->width() >= first->width();
        }))
        return nullptr;
    window->requestActivate();
    if (!QTest::qWaitFor([&] { return window->isActive() && view->hasActiveFocus(); }))
        return nullptr;
    if (!atRest(view))
        return nullptr;
    return aFrameDrawn(window) ? view : nullptr;
}

/// The windows the reader is tried in: the 1920 × 1200 and its neighbours, the usual
/// laptops, a short window, and the smallest there is, 800 × 560.
struct AWindow {
    int width;
    int height;
};
const AWindow theWindows[] = {{900, 600},   {1280, 720},  {1366, 768}, {1920, 1080},
                              {1920, 1200}, {2560, 1440}, {800, 560}};

/// Laid out for this window: resized, and the view at its width and height.
inline bool laidOutFor(QQuickItem *view, const AWindow &at)
{
    view->window()->resize(at.width, at.height);
    return QTest::qWaitFor(
        [&] { return view->width() == at.width && view->height() == at.height; });
}

/// Where an item is in the window, without what it is scaled or slid by while it fades.
inline QRectF placed(QQuickItem *item)
{
    return item->parentItem()->mapRectToScene(QRectF(item->position(), item->size()));
}

/// The size of a text's words.
inline int lettersOf(QQuickItem *text)
{
    return text->property("font").value<QFont>().pixelSize();
}

/// Every text drawn under `root`, shown or not.
inline void textsUnder(QQuickItem *root, QList<QQuickItem *> &all)
{
    if (root->inherits("QQuickText"))
        all << root;
    for (QQuickItem *child : root->childItems())
        textsUnder(child, all);
}

/// What is wrong with one of the reader's cards in each of `theWindows`, or nothing: `face`
/// as wide as drawn (`width`) scaled as a card of words is (`Scale::columnFor`, half the
/// window's growth since 23/10/2026, when a card grown at the full rate round words that no
/// longer grew was a band of empty paper), but never wider than `share` of
/// the window nor than the window less `margin`, and inside the window; its words `words` at
/// what `role` makes of their drawn `size`. In the test of 22/10/2026 on a full-screen
/// window of 1920, the dock had grown and the cards beside it had kept their drawn size.
/// Measured as laid out, open or not: their geometry is bound to the window, not to being shown.
inline QString aCardThatDoesNotFollow(QQuickItem *view, const QString &face, const QString &words,
                               qreal width, int size, int (*role)(int, qreal), qreal share,
                               int margin)
{
    QQuickItem *card = itemNamed(view, face);
    QQuickItem *text = itemNamed(view, words);
    if (!card || !text)
        return u"no %1 or no %2"_s.arg(face, words);
    for (const AWindow &at : theWindows) {
        if (!laidOutFor(view, at))
            return u"the view never reached %1 × %2"_s.arg(at.width).arg(at.height);
        const qreal factor = Widths::controlsFor(at.width);
        const qreal wide = std::min({qreal(Scale::columnFor(width, factor)), at.width * share,
                                     qreal(at.width - margin)});
        const int letters = role(size, factor);
        if (!QTest::qWaitFor([&] {
                return qAbs(card->width() - wide) < 0.01 && lettersOf(text) == letters;
            }))
            return u"at %1: %2 is %3 wide for %4, %5 at %6 px for %7"_s.arg(at.width)
                .arg(face)
                .arg(card->width())
                .arg(wide)
                .arg(words)
                .arg(lettersOf(text))
                .arg(letters);
        const QRectF window(0, 0, at.width, at.height);
        if (!window.contains(placed(card)))
            return u"at %1 × %2: %3 is outside the window"_s.arg(at.width).arg(at.height).arg(face);
    }
    return {};
}

/// The key pressed again each time the page has stopped gliding, until the sheet is at that
/// edge — `atXEnd`, `atYEnd` — and never once it is: one press more would be the turn the
/// caller is about to test. A press while the page still glides would aim from where it is
/// passing, not from where it is going.
inline bool pressedToTheEdge(QQuickWindow *window, QQuickItem *view, Qt::Key key, const char *edge)
{
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QObject *glide = sheet ? sheet->findChild<QObject *>(u"reader-sheet-glide"_s) : nullptr;
    if (!glide)
        return false;
    return QTest::qWaitFor([&] {
        if (sheet->property(edge).toBool() && !glide->property("running").toBool())
            return true;
        if (!glide->property("running").toBool())
            QTest::keyClick(window, key);
        return false;
    }, 10000);
}

/// The page drawn under a point of the window, and where in that page the point falls, in
/// the page's own unzoomed pixels. Null when no page is there.
inline QQuickItem *pageUnder(QQuickItem *view, Reader *reader, QPointF scene, QPointF &inside)
{
    for (const int page : {reader->firstPage(), reader->secondPage()}) {
        QQuickItem *one = page >= 0 ? itemNamed(view, u"reader-page-%1"_s.arg(page)) : nullptr;
        if (!one)
            continue;
        const QPointF at = one->mapFromScene(scene);
        if (at.x() >= 0 && at.y() >= 0 && at.x() < one->width() && at.y() < one->height()) {
            inside = at;
            return one;
        }
    }
    return nullptr;
}

/// The answers behind one series page: « Elfes », in its « Albums » edition, two volumes of
/// which the first is read, two genres and a universe named — and, with `editions`, a second
/// edition of the same work, which is what draws the switch in the header. Everything the
/// page does not ask for by name is the list of those editions, the shelf included.
inline std::function<QByteArray(const QByteArray &)> anElfesPage(bool editions)
{
    const auto aWork = [](const QString &id, const QString &edition) {
        return QJsonObject{{u"id"_s, id},
                           {u"workId"_s, u"elfes"_s},
                           {u"name"_s, u"Terres d'Arran · Elfes"_s},
                           {u"universe"_s, u"Terres d'Arran"_s},
                           {u"work"_s, u"Elfes"_s},
                           {u"edition"_s, edition},
                           {u"medium"_s, u"bd"_s},
                           {u"ownedVolumes"_s, 2},
                           {u"entryCount"_s, 2},
                           {u"chapterCount"_s, 0},
                           {u"arcCount"_s, 0},
                           {u"genres"_s, QJsonArray{u"Fantasy"_s, u"Heroic Fantasy"_s}}};
    };
    const QByteArray one =
        QJsonDocument(aWork(u"albums"_s, u"Albums"_s)).toJson(QJsonDocument::Compact);
    QJsonArray rows;
    if (editions)
        rows = {aWork(u"albums"_s, u"Albums"_s), aWork(u"integrale"_s, u"Intégrale"_s)};
    const QByteArray list = aPage(rows);
    const QByteArray files = QJsonDocument(QJsonArray{
        QJsonObject{{u"id"_s, u"v1"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 1},
                    {u"title"_s, u"Le Crystal"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T1.cbz"_s}, {u"size"_s, 1}},
        QJsonObject{{u"id"_s, u"v2"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 2},
                    {u"title"_s, u"L'Honneur"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T2.cbz"_s}, {u"downloadName"_s, u"elfes_tome_002.cbz"_s}, {u"size"_s, 1}},
    }).toJson(QJsonDocument::Compact);
    const QByteArray states = QJsonDocument(QJsonArray{
        QJsonObject{{u"entryId"_s, u"v1"_s}, {u"page"_s, 53}, {u"pageCount"_s, 54},
                    {u"finished"_s, true}},
    }).toJson(QJsonDocument::Compact);
    const QByteArray json = "application/json";
    return [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /next") || request.contains("/cover")
            || request.startsWith("GET /filters"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.contains("/entries "))
            return aReply(200, json, files);
        if (request.contains("/progress "))
            return aReply(200, json, states);
        if (request.startsWith("GET /series/"))
            return aReply(200, json, one);
        return aReply(200, json, list);
    };
}

/// The name of what holds the keyboard: the focused item's, or that of the nearest named
/// item around it — a field inside a control is the control.
inline QString holderName(QQuickWindow *window)
{
    for (QQuickItem *item = window->activeFocusItem(); item; item = item->parentItem()) {
        if (!item->objectName().isEmpty())
            return item->objectName();
    }
    return u"<nothing>"_s;
}

/// `key` pressed until the item called `name` holds the keyboard, at most `most` times.
inline bool pressedUntil(QQuickWindow *window, const QString &name, Qt::Key key = Qt::Key_Tab,
                  Qt::KeyboardModifiers modifiers = Qt::NoModifier, int most = 30)
{
    for (int i = 0; i < most; ++i) {
        if (holderName(window) == name)
            return true;
        QTest::keyClick(window, key, modifiers);
    }
    return holderName(window) == name;
}

/// The volume window of « L'Honneur » (`v2`) opened from its menu, as a profile that may edit
/// opens it — or null, for the caller to refuse.
inline QQuickItem *entryEditOpened(QQuickWindow *window, QQmlApplicationEngine &engine)
{
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    if (!navigation
        || !navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}))
        return nullptr;
    QQuickItem *page = nullptr;
    QQuickItem *dots = nullptr;
    QQuickItem *edit = nullptr;
    QQuickItem *dialog = nullptr;
    if (!QTest::qWaitFor([&] { return (page = itemNamed(window->contentItem(), u"series-view"_s)); })
        || !QTest::qWaitFor([&] { return shownNamed(page, u"volume-v2"_s) && laidOut(window); })
        || !QTest::qWaitFor([&] { return (dots = itemNamed(page, u"commands-v2"_s)); })
        || !QMetaObject::invokeMethod(dots, "show"))
        return nullptr;
    if (!QTest::qWaitFor([&] {
            return (edit = itemNamed(window->contentItem(), u"command-edit-v2"_s))
                   && edit->isVisible();
        }) || !QMetaObject::invokeMethod(edit, "triggered"))
        return nullptr;
    // The body is what shows last: the surface is drawn before the lines are, and a line
    // focused before the window has settled its focus is taken back from it (`DialogBody`).
    if (!QTest::qWaitFor([&] {
            return (dialog = itemNamed(window->contentItem(), u"entry-edit-body"_s))
                   && dialog->isVisible();
        }) || !laidOut(window))
        return nullptr;
    QTest::qWait(1);
    return dialog;
}

/// The way of changing a cover, opened: the item called `<prefix>-<way>` of the menu that
/// « Changer… » shows, or null when it was not shown. The items live in a popup, so they are
/// not there to be found until it is open.
inline QQuickItem *coverWay(QQuickWindow *window, const QString &prefix, const QString &way)
{
    QQuickItem *change = itemNamed(window->contentItem(), prefix + u"-change"_s);
    if (!change || !QMetaObject::invokeMethod(change, "pressed"))
        return nullptr;
    QQuickItem *found = nullptr;
    return QTest::qWaitFor([&] {
        return (found = itemNamed(window->contentItem(), prefix + u"-"_s + way)) && found->isVisible();
    }) ? found : nullptr;
}

/// The window of a series, opened as a profile that may edit, with a server that takes the edit
/// and keeps what it heard. `chosen` is the volume the series already names as its cover, when
/// it names one.
struct SeriesEdit
{
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QQuickItem *chooser = nullptr;

    bool open(std::optional<double> chosen = std::nullopt)
    {
        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        const QByteArray seat = aSeating(
            {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true, true)},
            u"p"_s, false);
        const auto rest = anElfesPage(false);
        pretend.answerFor = [seat, rest, chosen](const QByteArray &request) {
            if (request.startsWith("PATCH /series/albums ")
                || request.startsWith("PUT /series/albums/cover ")
                || request.startsWith("DELETE /series/albums/cover "))
                return QByteArray("HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n");
            if (request.startsWith("GET /profiles "))
                return seat;
            if (chosen && request.startsWith("GET /series/albums ")) {
                const QByteArray answer = rest(request);
                QJsonObject series =
                    QJsonDocument::fromJson(answer.mid(answer.indexOf("\r\n\r\n") + 4)).object();
                series.insert(u"coverVolume"_s, *chosen);
                return aReply(200, "application/json",
                              QJsonDocument(series).toJson(QJsonDocument::Compact));
            }
            return rest(request);
        };
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
        window = shown(engine);
        auto *navigation =
            engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
        if (!window || !navigation
            || !navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}))
            return false;
        QQuickItem *page = nullptr;
        QQuickItem *dots = nullptr;
        QQuickItem *edit = nullptr;
        if (!QTest::qWaitFor([&] { return (page = named(u"series-view"_s)); })
            || !QTest::qWaitFor([&] { return (dots = itemNamed(page, u"commands-albums"_s)); })
            || !QMetaObject::invokeMethod(dots, "show")
            || !QTest::qWaitFor([&] {
                   return (edit = named(u"command-edit-albums"_s)) && edit->isVisible();
               })
            || !QMetaObject::invokeMethod(edit, "triggered"))
            return false;
        // Loaded: the series and its volumes both answered.
        return QTest::qWaitFor([&] {
            return (chooser = named(u"series-edit-cover"_s))
                   && chooser->property("volumes").toList().size() == 2
                   && (!chosen || chooser->property("kept").toBool());
        });
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }
    QString said(const QString &name) const
    {
        QQuickItem *item = named(name);
        return item ? item->property("text").toString() : QString();
    }
};

/// The window of a volume, opened as a profile that may edit, with a server that takes the
/// edit and keeps what it heard.
struct EntryEdit
{
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QQuickItem *dialog = nullptr;

    /// With `credited`, the series declares René Goscinny and Morris, and « L'Honneur » names
    /// its own writer, Morris, and draws on the series for its drawing.
    bool open(bool credited = false)
    {
        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        const QByteArray seat = aSeating(
            {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true, true)},
            u"p"_s, false);
        const auto rest = anElfesPage(false);
        pretend.answerFor = [seat, rest, credited](const QByteArray &request) {
            if (request.startsWith("PATCH /entries/v2 ") || request.startsWith("PUT /entries/v2/cover ")
                || request.startsWith("DELETE /entries/v2/cover "))
                return QByteArray("HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n");
            if (request.startsWith("GET /profiles "))
                return seat;
            const QByteArray answer = rest(request);
            if (!credited || !answer.startsWith("HTTP/1.1 200"))
                return answer;
            const QJsonDocument read =
                QJsonDocument::fromJson(answer.mid(answer.indexOf("\r\n\r\n") + 4));
            if (request.contains("/entries ")) {
                QJsonArray files = read.array();
                QJsonObject honour = files.at(1).toObject();
                honour.insert(u"authors"_s, QJsonArray{u"Morris"_s});
                honour.insert(u"artists"_s, QJsonArray{u"Morris"_s});
                honour.insert(u"artistsInherited"_s, true);
                files.replace(1, honour);
                return aReply(200, "application/json",
                              QJsonDocument(files).toJson(QJsonDocument::Compact));
            }
            if (request.startsWith("GET /series/albums ")) {
                QJsonObject series = read.object();
                series.insert(u"authors"_s, QJsonArray{u"René Goscinny"_s, u"Morris"_s});
                series.insert(u"artists"_s, QJsonArray{u"Morris"_s});
                series.insert(u"declaredAuthors"_s, QJsonArray{u"René Goscinny"_s});
                series.insert(u"declaredArtists"_s, QJsonArray{u"Morris"_s});
                return aReply(200, "application/json",
                              QJsonDocument(series).toJson(QJsonDocument::Compact));
            }
            return answer;
        };
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
        window = shown(engine);
        return window && (dialog = entryEditOpened(window, engine));
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }

    /// What a line holds after the keys: its text selected, then replaced by what is typed.
    void type(const QString &name, const QString &text)
    {
        QQuickItem *field = named(name);
        QVERIFY(field);
        field->forceActiveFocus();
        QVERIFY(QMetaObject::invokeMethod(field, "selectAll"));
        if (text.isEmpty())
            QTest::keyClick(window, Qt::Key_Delete);
        else
            typeInto(window, text);
    }

    /// The calendar opened from its button, the way the keys do: the button has the focus and
    /// Space presses it. The grid takes the focus once the calendar is shown.
    void openCalendar()
    {
        QQuickItem *button = named(u"entry-edit-published-calendar-button"_s);
        QVERIFY(button);
        button->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(holderName(window), u"entry-edit-published-calendar-grid"_s);
    }

    /// Whether a day of the calendar is on the screen.
    bool shows(const QString &iso) const
    {
        QQuickItem *day = named(u"entry-edit-published-calendar-"_s + iso);
        return day && day->isVisible();
    }

    /// What the date line holds, as typed.
    QString written() const
    {
        return named(u"entry-edit-published-field"_s)->property("text").toString();
    }

    QString chosen() const
    {
        return named(u"entry-edit-published"_s)->property("value").toString();
    }

    /// What a line says is wrong with it, or nothing when it says nothing.
    QString said(const QString &name) const
    {
        QQuickItem *problem = named(name);
        return problem && problem->isVisible() ? problem->property("text").toString() : QString();
    }
};


/// Where a popup's own item stands in the window, and every word in it whole: empty when it
/// fits with `gutter` all round, and what is cut otherwise.
inline QString whatACutDialog(QQuickWindow *window, QObject *dialog, qreal gutter)
{
    auto *content = dialog->property("contentItem").value<QQuickItem *>();
    if (content == nullptr || content->parentItem() == nullptr)
        return u"%1 has no item"_s.arg(dialog->objectName());
    QQuickItem *box = content->parentItem();
    const QRectF at = box->mapRectToItem(window->contentItem(),
                                         QRectF(0, 0, box->width(), box->height()));
    if (at.left() < gutter - 0.5 || at.top() < gutter - 0.5
        || at.right() > window->width() - gutter + 0.5
        || at.bottom() > window->height() - gutter + 0.5)
        return u"%1 stands at %2,%3 %4×%5 in %6×%7, gutter %8"_s
            .arg(dialog->objectName())
            .arg(at.x()).arg(at.y()).arg(at.width()).arg(at.height())
            .arg(window->width()).arg(window->height()).arg(gutter);
    QList<QQuickItem *> walk{box};
    while (!walk.isEmpty()) {
        QQuickItem *one = walk.takeLast();
        if (!one->isVisible())
            continue;
        walk.append(one->childItems());
        if (!one->inherits("QQuickText"))
            continue;
        if (one->property("text").toString().isEmpty())
            continue;
        const bool wraps = one->property("wrapMode").toInt() != 0;
        const bool elides = one->property("elide").toInt() != 0;
        const qreal wide = one->property("implicitWidth").toReal();
        const qreal tall = one->property("implicitHeight").toReal();
        const QRectF words = one->mapRectToItem(box, QRectF(0, 0, one->width(),
                                                            one->height()));
        if (tall > one->height() + 1
            || (!wraps && !elides && wide > one->width() + 1)
            || words.left() < -0.5 || words.right() > box->width() + 0.5)
            return u"« %1 » in %2 is cut: %3×%4 for %5×%6 at %7"_s
                .arg(one->property("text").toString(), dialog->objectName())
                .arg(wide).arg(tall).arg(one->width()).arg(one->height())
                .arg(words.x());
    }
    return {};
}

/// Whether `item` wears a `FocusRing` that is shown — by the ring's type and not its name,
/// which each control spells its own way.
inline bool ringed(QQuickItem *item)
{
    for (QQuickItem *child : item->childItems()) {
        if (QByteArray(child->metaObject()->className()).startsWith("FocusRing"))
            return child->isVisible();
    }
    return false;
}

/// A folder dropped on the import window, as a reader drops one: written on disk, walked,
/// announced to a server that holds none of it, and the window left on the step that follows.
///
/// Two folders, the two the checking frame was drawn for. **Complete** says everything in Leaf's
/// own files — a `work.json` with its title and its reading direction, an `entry.json` with its
/// number in each archive — and stops nowhere. **ComicInfo** says everything in a `ComicInfo.xml` and
/// its reading direction nowhere, which is what a ComicInfo library leaves and what stops the step.
///
/// And two that say nothing of their roles, read from the shape of their folders. **Shelf** is a
/// folder of three: a universe of two series, a series in two editions, and a folder of scans
/// with no title. **Universe** declares itself and holds a series, a whole book that declares
/// itself one, and at its root an archive that says nothing — the one kind the scan leaves
/// unread there.
/// The words the sheet shown holds in its list field `key`.
inline QStringList wordsOn(Review *review, const QString &key)
{
    for (const QVariant &one : review->sheet().value(u"fields"_s).toList()) {
        if (one.toMap().value(u"key"_s).toString() == key)
            return one.toMap().value(u"words"_s).toStringList();
    }
    return {u"<aucun champ "_s + key + u'>'};
}

/// What the sheet holds for `key`, as the model hands it: a value typed is on the card once
/// this says it, which the box showing it does not prove.
inline QString textOn(Review *review, const QString &key)
{
    for (const QVariant &one : review->sheet().value(u"fields"_s).toList()) {
        if (one.toMap().value(u"key"_s).toString() == key)
            return one.toMap().value(u"text"_s).toString();
    }
    return u"<aucun champ "_s + key + u'>';
}

inline QString spokenName(QQuickItem *item)
{
    QAccessibleInterface *accessible = item ? QAccessible::queryAccessibleInterface(item) : nullptr;
    return accessible ? accessible->text(QAccessible::Name) : QString();
}

/// A field of words alone in the window, over whatever it shows: what the keys do to it is
/// the component's, whichever screen holds it — the sheet of an import or a series' window.
struct ATokenField {
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    std::unique_ptr<QQuickItem> holder;
    QQuickItem *field = nullptr;

    bool open(const QStringList &vocabulary, const QStringList &words = {}, bool readOnly = false)
    {
        window = shown(engine);
        if (!window)
            return false;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport Leaf\n"
                          "Item { width: 400; height: 400; z: 1000\n"
                          "    TokenField { objectName: \"tokens\"; name: \"Genres\" } }\n",
                          QUrl());
        holder.reset(qobject_cast<QQuickItem *>(component.create()));
        if (!holder)
            return false;
        holder->setParentItem(window->contentItem());
        field = holder->findChild<QQuickItem *>(u"tokens"_s);
        if (!field)
            return false;
        field->setProperty("vocabulary", vocabulary);
        field->setProperty("words", words);
        field->setProperty("readOnly", readOnly);
        field->setProperty("createLabel", u"Créer « %1 »"_s);
        QQuickItem *box = named(u"tokens-field"_s);
        if (readOnly)
            return true;
        box->forceActiveFocus(Qt::TabFocusReason);
        return QTest::qWaitFor([box] { return box->hasActiveFocus(); });
    }

    QQuickItem *named(const QString &name) const { return itemNamed(holder.get(), name); }
    QStringList words() const
    {
        QVariant held = field->property("words");
        if (held.canConvert<QJSValue>())
            held = held.value<QJSValue>().toVariant();
        return held.toStringList();
    }
    void enter(const QString &text) const
    {
        typeInto(window, text);
        QTest::keyClick(window, Qt::Key_Return);
    }
};

struct ADroppedFolder {
    /// `Arrivage`: a series in two editions and one of its own under a name of no shelf, read
    /// one universe to confirm, whose other reading — a shelf — makes two cards of one.
    /// `Tagged`: a universe of five series, three tagged « Terres d’Arran », with two reading
    /// orders. `Credited`: a series of nine volumes each credited in its own `entry.json`,
    /// twelve people in all, volume 3 drawn by nobody.
    /// `Fifty`: a shelf of fifty series — three universes of eight, eight and seven series that
    /// say everything, and twenty-seven series without universe, twenty of them as a ComicInfo
    /// library leaves them (« Monster », « Demon Slayer » and « Mon voisin » among them) and
    /// seven that say everything. Thirty cards.
    /// `Edited`: a series that says its reading direction, holding one edition that says its
    /// status and nothing more.
    enum class Kind { Complete, ComicInfo, Shelf, Universe, Arrivage, Tagged, Credited, Fifty, Edited };

    QTemporaryDir library;
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    Imports *imports = nullptr;
    ImportOffers *offers = nullptr;
    ImportTally *tally = nullptr;
    QObject *dialog = nullptr;
    /// Whether a ComicInfo library's ComicInfo says the direction but not the name: the card still
    /// stops to be looked at, for a first volume whose `entry.json` is no object, which holds
    /// nothing back, so that « Importer » goes on without a word typed on the sheet. Its title
    /// read off its folder stopped it once; a value read off a name is no longer a question.
    bool directed = false;
    /// More of the server's answer to the announcement — a series it would move.
    QByteArray extra;
    /// Every file already in the library, and nothing created: a drop with nothing to do.
    bool held = false;
    /// A second folder dropped beside the first, whose two volumes claim one number — held
    /// back by what it says, whatever « Importer » does with the first.
    bool alsoDoubled = false;
    /// A second folder dropped beside the first, a universe declared inside a declared
    /// universe: refused before anything is read, and left in the frame with its reason.
    bool alsoMisnested = false;
    /// Series dropped after the first, each one heavy volume whose checksum takes the walk a
    /// while: the first card stops while they are still read, and `drop` waits on it alone.
    int slow = 0;
    /// A fourth volume that is no zip at all, whose members cannot be hashed.
    bool alsoUnhashable = false;

    /// Writes the folder, boots, opens the window, drops the folder and waits until the card has
    /// stopped where it stops — false, for the caller to refuse, at the first step that fails.
    bool drop(Kind kind)
    {
        if (kind == Kind::Shelf || kind == Kind::Universe || kind == Kind::Arrivage
            || kind == Kind::Tagged || kind == Kind::Credited || kind == Kind::Fifty
            || kind == Kind::Edited)
            return dropShaped(kind);
        const bool comicInfo = kind == Kind::ComicInfo;
        const QString name = comicInfo ? u"Blue Period"_s : u"Koro"_s;
        const QString at = library.filePath(name);
        if (!library.isValid() || !QDir().mkpath(at))
            return false;
        if (!comicInfo) {
            QFile declaration(at + u"/work.json"_s);
            if (!declaration.open(QIODevice::WriteOnly))
                return false;
            declaration.write(R"({"leaf":1,"title":"Koro Quest","readingDirection":"RIGHT_TO_LEFT",)"
                R"("authors":["Toriyama"],"artists":["Toriyama"]})");
        }
        QStringList files;
        for (int number = 1; number <= 3; ++number) {
            const QString file = comicInfo ? u"blue_period_%1.cbz"_s.arg(number)
                                       : u"Tome %1.cbz"_s.arg(number);
            files << file;
            QFile volume(at + u'/' + file);
            if (!volume.open(QIODevice::WriteOnly))
                return false;
            const QByteArray number_ = QByteArray::number(number);
            volume.write(comicInfo ? Zip::volume(directed && number == 1 ? QByteArray("[]")
                                                                      : QByteArray(),
                                             "<ComicInfo>" + QByteArray(directed ? "" : "<Series>Blue Period</Series>") + "<Number>"
                                                     + number_
                                                     + "</Number><Writer>Tsubasa Yamaguchi</Writer>"
                                                       "<Penciller>Tsubasa Yamaguchi</Penciller>"
                                                       + QByteArray(directed ? "<Manga>YesAndRightToLeft</Manga>" : "")
                                                       + "<Publisher>Pika</Publisher></ComicInfo>")
                               : Zip::volume(R"({"leaf":1,"number":)" + number_ + '}'));
        }

        if (alsoUnhashable) {
            QFile volume(at + u"/Tome 4.cbz"_s);
            if (!volume.open(QIODevice::WriteOnly))
                return false;
            volume.write("Ceci n’est pas un zip");
        }

        const QString doubled = library.filePath(u"Doublons"_s);
        if (alsoDoubled) {
            if (!QDir().mkpath(doubled))
                return false;
            QFile declaration(doubled + u"/work.json"_s);
            if (!declaration.open(QIODevice::WriteOnly))
                return false;
            declaration.write(R"({"leaf":1,"title":"Doublons","readingDirection":"RIGHT_TO_LEFT",)"
                R"("authors":["Toriyama"],"artists":["Toriyama"]})");
            for (const QString &file : {u"Tome 1.cbz"_s, u"Tome 1 bis.cbz"_s}) {
                QFile volume(doubled + u'/' + file);
                if (!volume.open(QIODevice::WriteOnly))
                    return false;
                volume.write(Zip::volume(R"({"leaf":1,"number":1})"));
            }
        }

        const QString misnested = library.filePath(u"Monde"_s);
        if (alsoMisnested) {
            for (const QString &folder : {misnested, misnested + u"/Arran"_s}) {
                if (!written(folder + u"/universe.json"_s,
                             R"({"leaf":1,"name":")" + QFileInfo(folder).fileName().toUtf8()
                                 + R"("})"))
                    return false;
            }
            if (!aSaidSeries(misnested + u"/Arran/Elfes"_s, u"Elfes"_s, 1))
                return false;
        }

        QStringList slowFolders;
        for (int one = 0; one < slow; ++one) {
            const QString folder = library.filePath(u"Lent %1"_s.arg(one));
            const QByteArray heavy = Zip::anArchive(
                {Zip::Member{"001.jpg", QByteArray(10 * 1024 * 1024, 'x'), false, {}},
                 Zip::Member{"entry.json", R"({"leaf":1,"number":1})", true, {}}});
            if (!written(folder + u"/work.json"_s,
                         R"({"leaf":1,"title":"Lent","readingDirection":"RIGHT_TO_LEFT",)"
                         R"("authors":["Toriyama"],"artists":["Toriyama"]})")
                || !written(folder + u"/Tome 1.cbz"_s, heavy))
                return false;
            slowFolders << folder;
        }

        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        QByteArray listed = "[";
        for (const QString &file : files)
            listed += (listed.size() > 1 ? ",\"" : "\"") + file.toUtf8() + '"';
        listed += ']';
        const QByteArray opening = aReply(
            200, QByteArrayLiteral("application/json"),
            "{\"id\":\"imp_d\",\"root\":\"" + name.toUtf8() + "\",\"creates\":"
                + (comicInfo || held ? QByteArray("[]")
                                 : QByteArray(R"([{"kind":"WORK","name":"Koro Quest","at":""}])"))
                + ",\"toSend\":" + (held ? QByteArray("[]") : listed) + ",\"alreadyThere\":"
                + (held ? listed : QByteArray("[]")) + ",\"bytesToSend\":9" + extra + '}');
        const QByteArray doubledOpening = aReply(
            200, QByteArrayLiteral("application/json"),
            R"({"id":"imp_e","root":"Doublons","creates":[],"toSend":["Tome 1.cbz",)"
            R"("Tome 1 bis.cbz"],"alreadyThere":[],"bytesToSend":9})");
        pretend.answerFor = seatedAsPrincipal([this, opening, doubledOpening](const QByteArray &request) {
            if (answersTheSend && request.startsWith("PUT /import/"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(R"({"path":"x","received":9})"));
            if (answersTheSend && request.startsWith("POST /import/") && request.contains("/commit"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(
                                  R"({"root":"x","installed":3,"orphans":[],"open":false})"));
            if (request.startsWith("POST /import ") && request.contains("\"root\":\"Doublons\""))
                return doubledOpening;
            if (request.startsWith("POST /import "))
                return opening;
            if (request.startsWith("DELETE "))
                return aReply(204, QByteArrayLiteral("application/json"), {});
            // The transfer itself is never answered: the card stays where « Importer » put it.
            if (request.startsWith("PUT ") || request.startsWith("POST /intake"))
                return QByteArray();
            return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
        });
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

        window = shown(engine);
        if (!window)
            return false;
        imports = engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
        offers = engine.singletonInstance<ImportOffers *>(qmlTypeId("Leaf", 1, 0, "ImportOffers"));
        tally = engine.singletonInstance<ImportTally *>(qmlTypeId("Leaf", 1, 0, "ImportTally"));
        dialog = window->findChild<QObject *>(u"import-dialog"_s);
        if (!imports || !offers || !tally || !dialog || !QMetaObject::invokeMethod(dialog, "show"))
            return false;
        if (!QTest::qWaitFor([this] { return dialog->property("opened").toBool(); }))
            return false;
        QVariantList dropped{QUrl::fromLocalFile(at)};
        if (alsoDoubled)
            dropped << QUrl::fromLocalFile(doubled);
        if (alsoMisnested)
            dropped << QUrl::fromLocalFile(misnested);
        for (const QString &folder : std::as_const(slowFolders))
            dropped << QUrl::fromLocalFile(folder);
        if (!QMetaObject::invokeMethod(dialog, "take", Q_ARG(QVariant, QVariant(dropped))))
            return false;
        // A volume that is no archive leaves the proposal weaker, and the card asks to be looked at.
        const int stopsAt = int((comicInfo && !held) || alsoUnhashable ? Imports::Stage::Reviewing
                                                                   : Imports::Stage::Ready);
        const auto stageOf = [this](int row) {
            return imports->data(imports->index(row), int(Imports::Role::Stage_)).toInt();
        };
        return QTest::qWaitFor([this, stopsAt, stageOf] {
            return imports->rowCount({}) == (alsoDoubled || alsoMisnested ? 2 : 1) + slow
                   && stageOf(0) == stopsAt
                   && (!alsoDoubled || stageOf(1) == int(Imports::Stage::Reviewing))
                   && (!alsoMisnested || stageOf(1) == int(Imports::Stage::Failed));
        }) && laidOut(window);
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }

    int phase() const { return dialog->property("phase").toInt(); }
    int phaseNamed(const char *name) const { return dialog->property(name).toInt(); }

    /// The reading direction a ComicInfo library never says, given on the series' own sheet: a
    /// series without one is held back, and the tests that go on to the send need it said.
    bool saysTheDirection()
    {
        auto *review = engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
        return review && !imports->cards().isEmpty()
               && review->edits()->edit(QString::number(imports->cards().at(0).token) + u'/',
                               u"readingDirection"_s, u"RIGHT_TO_LEFT"_s);
    }

    /// The frame opened as a hand opens it — « Suivant » on the cards, the only way off
    /// them — and laid out.
    bool framed()
    {
        QQuickItem *way = named(u"import-start"_s);
        if (!way || !QTest::qWaitFor([way] { return way->isVisible(); }) || !laidOut(window))
            return false;
        clickOn(window, way);
        return QTest::qWaitFor([this] {
            return phase() == phaseNamed("verifying") && shownNamed(window->contentItem(),
                                                                    u"import-review"_s);
        }) && laidOut(window);
    }

    /// « Importer » on the third step — the press that starts the transfer, one step after
    /// « Suivant » on the frame, which sends nothing.
    bool importNow()
    {
        QQuickItem *go = nullptr;
        if (!QTest::qWaitFor([&] {
                return (go = named(u"import-send"_s)) && go->isVisible()
                       && go->property("ready").toBool() && laidOut(window);
            }))
            return false;
        clickOn(window, go);
        return true;
    }

    bool clicked(const QString &name)
    {
        QQuickItem *one = nullptr;
        if (!QTest::qWaitFor([&] { return (one = named(name)) && one->isVisible() && laidOut(window); }))
            return false;
        clickOn(window, one);
        return laidOut(window);
    }

    /// Where one zone of the frame stands in the window.
    QRectF zone(const QString &name) const
    {
        QQuickItem *one = named(name);
        return one ? one->mapRectToScene(QRectF(0, 0, one->width(), one->height())) : QRectF();
    }

    /// The volumes of each edition of the series in two, and the scans of the folder with no
    /// title, in a **Shelf**.
    int perEdition = 3;
    int loose = 2;
    /// Whether the server takes the files it asked for and files each card, rather than
    /// leaving the first file hanging: the transfer of every card is then heard.
    bool transfers = false;
    /// Whether the plain folder (`Kind::Complete`) has its files answered and its commit
    /// answered, where it leaves the first file hanging. `transfers` only says it of a shaped
    /// drop, and the tests that count on a card left in flight use it on this one.
    bool answersTheSend = false;
    /// A third order in the **Tagged** universe, « Hors-série », whose one step includes an
    /// order nobody wrote: the announcement refuses the card for it.
    bool refusing = false;
    /// « Gnomes de Troy » too in the **Tagged** universe, in two editions, « Intégrale » and
    /// « Originale »: a range of its volumes has to say which.
    bool editions = false;

    /// Archives that say nothing of their series' name, `Tome 1.cbz` to `Tome <to>.cbz`: only
    /// who wrote and drew them and the way they read, because a series without those waits on
    /// a name and none of these drops is about that.
    static bool bareVolumes(const QString &folder, int to)
    {
        if (!QDir().mkpath(folder))
            return false;
        for (int number = 1; number <= to; ++number) {
            QFile file(folder + u"/Tome %1.cbz"_s.arg(number));
            if (!file.open(QIODevice::WriteOnly))
                return false;
            file.write(Zip::volume({}, "<ComicInfo><Writer>Toriyama</Writer>"
                                       "<Penciller>Toriyama</Penciller>"
                                       "<Manga>YesAndRightToLeft</Manga></ComicInfo>"));
        }
        return true;
    }

    static bool written(const QString &path, const QByteArray &bytes)
    {
        QFile file(path);
        return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)
               && file.write(bytes) == bytes.size();
    }

    static QByteArray compact(const QJsonObject &object)
    {
        return QJsonDocument(object).toJson(QJsonDocument::Compact);
    }

    /// A series saying its title and direction, and `extra` besides, of `volumes` volumes
    /// whose `entry.json` says their number.
    static bool aSaidSeries(const QString &folder, const QString &title, int volumes,
                            const QJsonObject &extra = {})
    {
        QJsonObject work{{u"leaf"_s, 1}, {u"title"_s, title},
                         {u"readingDirection"_s, u"LEFT_TO_RIGHT"_s},
                         {u"authors"_s, QJsonArray{u"Toriyama"_s}},
                         {u"artists"_s, QJsonArray{u"Toriyama"_s}}};
        for (auto it = extra.begin(); it != extra.end(); ++it)
            work.insert(it.key(), it.value());
        if (!written(folder + u"/work.json"_s, compact(work)))
            return false;
        for (int number = 1; number <= volumes; ++number) {
            if (!written(folder + u"/Tome %1.cbz"_s.arg(number),
                         Zip::volume(compact({{u"leaf"_s, 1}, {u"number"_s, number}}))))
                return false;
        }
        return true;
    }

    /// A series as a ComicInfo library leaves it: a ComicInfo saying its name and each number,
    /// nothing of the direction it reads in.
    static bool aComicInfoSeries(const QString &folder, const QString &name, int volumes)
    {
        for (int number = 1; number <= volumes; ++number) {
            if (!written(folder + u"/scan_%1.cbz"_s.arg(number),
                         Zip::volume({}, "<ComicInfo><Series>" + name.toUtf8() + "</Series><Number>"
                                             + QByteArray::number(number)
                                             + "</Number><Writer>Yuki</Writer><Penciller>Yuki"
                                               "</Penciller></ComicInfo>")))
                return false;
        }
        return true;
    }

    static bool aShelfOfFifty(const QString &at)
    {
        const QList<std::pair<QString, int>> universes{
            {u"Terres A"_s, 8}, {u"Terres B"_s, 8}, {u"Terres C"_s, 7}};
        for (const auto &[universe, series] : universes) {
            const QString folder = at + u'/' + universe;
            if (!written(folder + u"/universe.json"_s,
                         R"({"leaf":1,"name":")" + universe.toUtf8() + R"("})"))
                return false;
            for (int one = 1; one <= series; ++one) {
                const QString title = universe.right(1) + QString::number(one);
                if (!aSaidSeries(folder + u'/' + title, title, 1))
                    return false;
            }
        }
        QStringList comicInfo{u"Monster"_s, u"Demon Slayer"_s, u"Mon voisin"_s};
        for (int one = 4; one <= 20; ++one)
            comicInfo << u"ComicInfo %1"_s.arg(one, 2, 10, QChar(u'0'));
        for (const QString &name : std::as_const(comicInfo)) {
            if (!aComicInfoSeries(at + u'/' + name, name, 2))
                return false;
        }
        for (int one = 1; one <= 7; ++one) {
            const QString name = u"Prête %1"_s.arg(one);
            if (!aSaidSeries(at + u'/' + name, name, 1))
                return false;
        }
        return true;
    }

    static bool aTaggedUniverse(const QString &at, bool refusing = false, bool editions = false)
    {
        const QString arran = u"Terres d’Arran"_s;
        const auto step = [](const QString &work) { return QJsonObject{{u"work"_s, work}}; };
        const QJsonArray all{step(u"Lanfeust de Troy"_s), step(u"Elfes"_s), step(u"Nains"_s),
                             step(u"Mages"_s), step(u"Trolls de Troy"_s)};
        const QJsonArray three{step(u"Elfes"_s), step(u"Nains"_s), step(u"Mages"_s)};
        QJsonObject universe{
            {u"leaf"_s, 1},
            {u"name"_s, u"Monde d’Aquilon"_s},
            {u"defaultOrder"_s, u"tout-aquilon"_s},
            {u"orders"_s,
             QJsonArray{QJsonObject{{u"id"_s, u"tout-aquilon"_s},
                                    {u"name"_s, u"Tout Aquilon"_s},
                                    {u"steps"_s, all}},
                        QJsonObject{{u"id"_s, u"terres-d-arran"_s},
                                    {u"name"_s, arran},
                                    {u"steps"_s, three}}}}};
        if (refusing) {
            QJsonArray orders = universe.value(u"orders"_s).toArray();
            orders.append(QJsonObject{
                {u"id"_s, u"hors-serie"_s},
                {u"name"_s, u"Hors-série"_s},
                {u"steps"_s, QJsonArray{QJsonObject{{u"include"_s, u"nulle-part"_s}}}}});
            universe.insert(u"orders"_s, orders);
        }
        const QJsonObject tagged{{u"tags"_s, QJsonArray{arran}}};
        return written(at + u"/universe.json"_s, compact(universe))
               && aSaidSeries(at + u"/Elfes"_s, u"Elfes"_s, 2, tagged)
               && aSaidSeries(at + u"/Nains"_s, u"Nains"_s, 1, tagged)
               && aSaidSeries(at + u"/Mages"_s, u"Mages"_s, 1, tagged)
               && aSaidSeries(at + u"/Lanfeust de Troy"_s, u"Lanfeust de Troy"_s, 1)
               && aSaidSeries(at + u"/Trolls de Troy"_s, u"Trolls de Troy"_s, 1)
               && (!editions
                   || (aSaidSeries(at + u"/Gnomes de Troy"_s, u"Gnomes de Troy"_s, 0)
                       && std::ranges::all_of(
                           QStringList{u"Intégrale"_s, u"Originale"_s},
                           [&at](const QString &edition) {
                               const QString folder = at + u"/Gnomes de Troy/"_s + edition;
                               return written(folder + u"/edition.json"_s,
                                              compact({{u"leaf"_s, 1}, {u"name"_s, edition}}))
                                      && written(folder + u"/Tome 1.cbz"_s,
                                                 Zip::volume(compact({{u"leaf"_s, 1},
                                                                      {u"number"_s, 1}})));
                           })));
    }

    static bool aCreditedSeries(const QString &at)
    {
        // The series names nobody itself: its credits are the union of its volumes'.
        if (!aSaidSeries(at, u"Elfes"_s, 0,
                         {{u"authors"_s, QJsonArray()}, {u"artists"_s, QJsonArray()}}))
            return false;
        const QList<std::pair<QString, QString>> credits{
            {u"A"_s, u"B"_s}, {u"C"_s, u"D"_s}, {u"E"_s, QString()}, {u"A"_s, u"F"_s},
            {u"G"_s, u"H"_s}, {u"I"_s, u"J"_s}, {u"K"_s, u"L"_s},    {u"C"_s, u"B"_s},
            {u"A"_s, u"B"_s}};
        for (int number = 1; number <= int(credits.size()); ++number) {
            const auto &[writer, drawer] = credits.at(number - 1);
            QJsonObject entry{{u"leaf"_s, 1},
                              {u"number"_s, number},
                              {u"authors"_s, QJsonArray{u"Auteur "_s + writer}}};
            if (!drawer.isEmpty())
                entry.insert(u"artists"_s, QJsonArray{u"Auteur "_s + drawer});
            if (!written(at + u"/Tome %1.cbz"_s.arg(number), Zip::volume(compact(entry))))
                return false;
        }
        return true;
    }

    /// The two drops read from their shape, announced to a server that opens a session for
    /// each and asks for every file it was told of — so a file that travels is heard.
    bool dropShaped(Kind kind)
    {
        if (!library.isValid())
            return false;
        QString at;
        int cards = 1;
        if (kind == Kind::Shelf) {
            at = library.filePath(u"BD"_s);
            cards = 3;
            if (!bareVolumes(at + u"/Terres d'Arran/Elfes"_s, 4)
                || !bareVolumes(at + u"/Terres d'Arran/Mages"_s, 3)
                || !bareVolumes(at + u"/Dragon Ball/Perfect"_s, perEdition)
                || !bareVolumes(at + u"/Dragon Ball/Original"_s, perEdition)
                || !bareVolumes(at + u"/Vrac"_s, loose))
                return false;
        } else if (kind == Kind::Tagged) {
            at = library.filePath(u"Aquilon"_s);
            if (!aTaggedUniverse(at, refusing, editions))
                return false;
        } else if (kind == Kind::Credited) {
            at = library.filePath(u"Elfes"_s);
            if (!aCreditedSeries(at))
                return false;
        } else if (kind == Kind::Fifty) {
            at = library.filePath(u"Rayon"_s);
            cards = 30;
            if (!aShelfOfFifty(at))
                return false;
        } else if (kind == Kind::Edited) {
            // Under a universe, as a library holds it: the series is not the card's root.
            at = library.filePath(u"Univers"_s);
            const QString series = at + u"/Serie"_s;
            if (!bareVolumes(series + u"/Ed"_s, 2)
                || !written(at + u"/universe.json"_s, R"({"leaf":1,"name":"Univers"})")
                || !written(series + u"/work.json"_s,
                            R"({"leaf":1,"title":"Serie","readingDirection":"RIGHT_TO_LEFT",)"
                            R"("authors":["Toriyama"],"artists":["Toriyama"],)"
                            R"("status":"completed"})")
                || !written(series + u"/Ed/edition.json"_s,
                            R"({"leaf":1,"name":"Ed","status":"completed","volumeCount":2,)"
                            R"("publisher":"Glénat","language":"fr","format":"Digital",)"
                            R"("collection":"Shonen","chapterLabel":"Chap.{n:00}","colour":true})"))
                return false;
        } else if (kind == Kind::Arrivage) {
            at = library.filePath(u"Arrivage"_s);
            if (!bareVolumes(at + u"/Dragon Ball/Perfect"_s, 3)
                || !bareVolumes(at + u"/Dragon Ball/Original"_s, 3)
                || !bareVolumes(at + u"/Bleach"_s, 2))
                return false;
        } else {
            at = library.filePath(u"Monde d'Aquilon"_s);
            if (!bareVolumes(at + u"/Elfes"_s, 2))
                return false;
            const QList<std::pair<QString, QByteArray>> written{
                {u"universe.json"_s, R"({"leaf":1,"name":"Monde d’Aquilon"})"},
                {u"Elfes/work.json"_s,
                 R"({"leaf":1,"title":"Elfes","readingDirection":"LEFT_TO_RIGHT"})"},
                {u"le_combat.cbz"_s,
                 Zip::volume({}, {},
                             R"({"leaf":1,"title":"Le Combat","readingDirection":)"
                             R"("LEFT_TO_RIGHT","authors":["Toriyama"],)"
                             R"("artists":["Toriyama"]})")},
                {u"scan_final.cbz"_s, Zip::volume({})}};
            for (const auto &[path, bytes] : written) {
                QFile file(at + u'/' + path);
                if (!file.open(QIODevice::WriteOnly))
                    return false;
                file.write(bytes);
            }
        }

        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        auto opened = std::make_shared<int>(0);
        pretend.answerFor = seatedAsPrincipal([opened, this](const QByteArray &request) {
            if (request.startsWith("POST /import ")) {
                const QJsonObject body =
                    QJsonDocument::fromJson(request.mid(request.indexOf("\r\n\r\n") + 4))
                        .object();
                QJsonArray toSend;
                for (const QJsonValue &one : body.value(u"files"_s).toArray())
                    toSend.append(one.toObject().value(u"path"_s));
                const QJsonObject answer{
                    {u"id"_s, u"imp_%1"_s.arg(++*opened)}, {u"root"_s, body.value(u"root"_s)},
                    {u"creates"_s, QJsonArray{}},          {u"toSend"_s, toSend},
                    {u"alreadyThere"_s, QJsonArray{}},     {u"bytesToSend"_s, 9}};
                return aReply(200, QByteArrayLiteral("application/json"),
                              QJsonDocument(answer).toJson(QJsonDocument::Compact));
            }
            if (request.startsWith("DELETE "))
                return aReply(204, QByteArrayLiteral("application/json"), {});
            if (transfers && request.startsWith("PUT /import/"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(R"({"path":"x","received":9})"));
            if (transfers && request.startsWith("POST /import/") && request.contains("/commit"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(
                                  R"({"root":"x","installed":1,"orphans":[],"open":false})"));
            if (request.startsWith("PUT ") || request.startsWith("POST /intake"))
                return QByteArray();
            return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
        });
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

        window = shown(engine);
        if (!window)
            return false;
        imports = engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
        offers = engine.singletonInstance<ImportOffers *>(qmlTypeId("Leaf", 1, 0, "ImportOffers"));
        tally = engine.singletonInstance<ImportTally *>(qmlTypeId("Leaf", 1, 0, "ImportTally"));
        dialog = window->findChild<QObject *>(u"import-dialog"_s);
        if (!imports || !offers || !tally || !dialog || !QMetaObject::invokeMethod(dialog, "show"))
            return false;
        if (!QTest::qWaitFor([this] { return dialog->property("opened").toBool(); }))
            return false;
        const QVariantList dropped{QUrl::fromLocalFile(at)};
        if (!QMetaObject::invokeMethod(dialog, "take", Q_ARG(QVariant, QVariant(dropped))))
            return false;
        // A drop that says everything about itself is ready rather than stopped — an edition
        // whose numbers are read off its file names included: they are shown, not asked about.
        const bool said = kind == Kind::Tagged || kind == Kind::Credited || kind == Kind::Fifty
                          || kind == Kind::Edited;
        return QTest::qWaitFor(
                   [this, cards, said] {
                       if (imports->rowCount({}) != cards)
                           return false;
                       for (int row = 0; row < cards; ++row) {
                           const int stage =
                               imports->data(imports->index(row), int(Imports::Role::Stage_))
                                   .toInt();
                           if (stage != int(Imports::Stage::Reviewing)
                               && !(said && stage == int(Imports::Stage::Ready)))
                               return false;
                       }
                       return true;
                   },
                   30000)
               && laidOut(window);
    }

    Review *review()
    {
        return engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    }

    /// The id of the node of the tree named `name`, as the frame draws it.
    QString nodeId(const QString &name)
    {
        for (const QVariant &one : review()->rail()) {
            if (one.toMap().value(u"name"_s).toString() == name)
                return one.toMap().value(u"id"_s).toString();
        }
        return {};
    }

    /// The role chip at the end of the node `name`, scrolled into sight by giving its line
    /// the keys — or null when the tree has no such node.
    QQuickItem *chipOf(const QString &name)
    {
        QQuickItem *chip = named(u"role-chip-"_s + nodeId(name));
        if (chip && chip->parentItem()) {
            chip->parentItem()->forceActiveFocus(Qt::OtherFocusReason);
            laidOut(window);
        }
        return chip;
    }

    /// What the chip of the node `name` says.
    QString roleSaid(const QString &name)
    {
        QQuickItem *chip = named(u"role-chip-"_s + nodeId(name));
        return chip ? textNamed(chip, chip->objectName() + u"-text"_s)
                    : u"<pas d’étiquette pour "_s + name + u'>';
    }

    QObject *roleMenu() const { return window->findChild<QObject *>(u"role-menu"_s); }

    OrderEditor *orderEditor()
    {
        return engine.singletonInstance<OrderEditor *>(qmlTypeId("Leaf", 1, 0, "OrderEditor"));
    }

    /// The editor opened on `order` as a hand opens it: the universe's sheet shown, its line
    /// clicked — false, for the caller to refuse, at the first step that fails.
    bool orderOpened(const QString &order)
    {
        review()->view()->select(nodeId(u"Monde d’Aquilon"_s));
        QQuickItem *line = nullptr;
        if (!QTest::qWaitFor([&] {
                return (line = named(u"review-order-"_s + order)) && line->isVisible()
                       && laidOut(window);
            }))
            return false;
        clickOn(window, line);
        return QTest::qWaitFor([this] { return shownNamed(window->contentItem(),
                                                          u"order-editor"_s); })
               && laidOut(window);
    }

    /// The `orders` of the `universe.json` the last announcement carried.
    QJsonArray announcedOrders() const
    {
        const QByteArray line = "POST /import ";
        const qsizetype last = pretend.heard.lastIndexOf(line);
        if (last < 0)
            return {};
        for (const QJsonValue &one :
             bodySent(pretend.heard.mid(last), line).value(u"sidecars"_s).toArray()) {
            if (one.toObject().value(u"path"_s).toString() == u"universe.json"_s)
                return QJsonDocument::fromJson(
                           one.toObject().value(u"json"_s).toString().toUtf8())
                    .object()
                    .value(u"orders"_s)
                    .toArray();
        }
        return {};
    }

    /// The sessions the server received a file into, by the id it gave them.
    QSet<QByteArray> sessionsSentTo() const
    {
        QSet<QByteArray> out;
        const QByteArray line = "PUT /import/";
        for (qsizetype at = pretend.heard.indexOf(line); at >= 0;
             at = pretend.heard.indexOf(line, at + 1)) {
            const qsizetype from = at + line.size();
            out.insert(pretend.heard.mid(from, pretend.heard.indexOf('/', from) - from));
        }
        return out;
    }

    /// How many requests that begin with `line` the server heard.
    int heardTimes(const QByteArray &line) const
    {
        int times = 0;
        for (qsizetype at = pretend.heard.indexOf(line); at >= 0;
             at = pretend.heard.indexOf(line, at + 1))
            ++times;
        return times;
    }
};

/// A drop laid on a volume or on a series already in the library, announced to a server
/// that answers with what it compared: `volumes` and `absent` are the JSON the test types.
struct AReimport {
    QTemporaryDir library;
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    Imports *imports = nullptr;
    QObject *dialog = nullptr;

    static QByteArray held(const QByteArray &id, int number, int pages, int page = -1)
    {
        return "{\"entryId\":\"" + id + "\",\"number\":" + QByteArray::number(number)
               + ",\"file\":\"T" + QByteArray::number(number) + ".cbz\",\"size\":10,\"pages\":"
               + QByteArray::number(pages)
               + (page >= 0 ? ",\"page\":" + QByteArray::number(page) : QByteArray())
               + ",\"finished\":false,\"others\":0}";
    }

    static QByteArray match(const QString &path, const QByteArray &outcome,
                            const QByteArray &rest = {}, const QByteArray &arriving = "{}")
    {
        return "{\"path\":\"" + path.toUtf8() + "\",\"outcome\":\"" + outcome
               + "\",\"arriving\":" + arriving + (rest.isEmpty() ? QByteArray() : "," + rest)
               + "}";
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }

    Review *review()
    {
        return engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    }

    /// `files` laid in a folder, or alone when `kind` is a volume, then dropped on the
    /// target and read until the card stops. `comicInfo` gives the files a publisher to keep.
    bool drop(const QByteArray &kind, const QByteArray &id, const QString &name,
              const QStringList &files, const QByteArray &volumes, const QByteArray &absent,
              const QByteArray &extra = {}, bool comicInfo = false)
    {
        if (!library.isValid() || !QDir().mkpath(library.filePath(u"Rayon"_s)))
            return false;
        for (const QString &file : files) {
            QFile volume(library.filePath(u"Rayon/"_s + file));
            if (!QDir().mkpath(QFileInfo(volume).path()) || !volume.open(QIODevice::WriteOnly))
                return false;
            // Every file says its writer, its drawer and its direction: a series that says
            // none of them waits on a name, and a reimport is not what is under test here.
            volume.write(Zip::volume({}, comicInfo ? "<ComicInfo><Series>Blue Period</Series>"
                                                 "<Writer>Q</Writer><Penciller>Q</Penciller>"
                                                 "<Manga>YesAndRightToLeft</Manga>"
                                                 "<Publisher>Pika</Publisher></ComicInfo>"
                                               : "<ComicInfo><Writer>Q</Writer><Penciller>Q</Penciller>"
                                                 "<Manga>YesAndRightToLeft</Manga></ComicInfo>"));
        }
        if (comicInfo) {
            QFile declaration(library.filePath(u"Rayon/work.json"_s));
            if (!declaration.open(QIODevice::WriteOnly))
                return false;
            declaration.write(R"({"leaf":1,"title":"Blue Period","readingDirection":)"
                              R"("LEFT_TO_RIGHT","authors":["Q"],"artists":["Q"],"publisher":"Pika"})");
        }
        QJsonArray toSend;
        for (const QString &file : files)
            toSend.append(file);
        const QByteArray body =
            "{\"id\":\"imp_r\",\"root\":\"Rayon\",\"creates\":[],\"toSend\":"
            + QJsonDocument(toSend).toJson(QJsonDocument::Compact)
            + ",\"alreadyThere\":[],\"bytesToSend\":9,\"target\":{\"kind\":\"" + kind
            + "\",\"id\":\"" + id + "\",\"name\":\"" + name.toUtf8()
            + "\",\"trail\":["
            + (kind == "UNIVERSE"
                   ? QByteArray("{\"kind\":\"UNIVERSE\",\"id\":\"u1\",\"name\":\"Dragon Ball\","
                                "\"count\":3}")
                   : QByteArray("{\"kind\":\"WORK\",\"id\":\"wk-1\",\"name\":\"Blue Period\","
                                "\"count\":1},{\"kind\":\"SERIES\",\"id\":\"ed-1\",\"name\":"
                                "\"Édition française\",\"count\":12}"))
            + (kind == "ENTRY" || kind == "CHAPTER"
                   ? ",{\"kind\":\"ENTRY\",\"id\":\"e2\",\"name\":\"2\",\"count\":188}"
                   : QByteArray())
            + (kind == "CHAPTER" ? ",{\"kind\":\"CHAPTER\",\"id\":\"c6\",\"name\":"
                                   "\"Couleurs froides\",\"count\":79}"
                                 : QByteArray())
            + "]},\"volumes\":[" + volumes + "],\"absent\":[" + absent + "]"
            + (extra.isEmpty() ? QByteArray() : "," + extra) + "}";
        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        pretend.answerFor = seatedAsPrincipal([body](const QByteArray &request) {
            if (request.startsWith("POST /import ") && !request.contains("/commit"))
                return aReply(200, QByteArrayLiteral("application/json"), body);
            if (request.startsWith("DELETE "))
                return aReply(204, QByteArrayLiteral("application/json"), {});
            if (request.startsWith("PUT /import/"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(R"({"path":"x","received":9})"));
            if (request.startsWith("POST /import/") && request.contains("/commit"))
                return aReply(200, QByteArrayLiteral("application/json"),
                              QByteArrayLiteral(
                                  R"({"root":"x","installed":1,"orphans":[],"open":false})"));
            if (request.startsWith("PUT ") || request.startsWith("POST /intake"))
                return QByteArray();
            return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
        });
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
        window = shown(engine);
        if (!window)
            return false;
        imports = engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
        dialog = window->findChild<QObject *>(u"import-dialog"_s);
        if (!imports || !dialog
            || !QMetaObject::invokeMethod(dialog, "showFor", Q_ARG(QVariant, QString::fromUtf8(kind)),
                                          Q_ARG(QVariant, QString::fromUtf8(id)),
                                          Q_ARG(QVariant, name), Q_ARG(QVariant, 0)))
            return false;
        if (!QTest::qWaitFor([this] { return dialog->property("opened").toBool(); }))
            return false;
        const QVariantList dropped{QUrl::fromLocalFile(
            kind == "ENTRY" || kind == "CHAPTER"
                ? library.filePath(u"Rayon/"_s + files.constFirst())
                            : library.filePath(u"Rayon"_s))};
        if (!QMetaObject::invokeMethod(dialog, "take", Q_ARG(QVariant, QVariant(dropped))))
            return false;
        return QTest::qWaitFor(
                   [this] {
                       return imports->rowCount({}) == 1
                              && imports->data(imports->index(0), int(Imports::Role::Stage_))
                                         .toInt()
                                     == int(Imports::Stage::Reviewing);
                   },
                   30000)
               && laidOut(window);
    }

    /// The frame opened by « Suivant », on the file `path`.
    bool framed(const QString &path)
    {
        QQuickItem *way = named(u"import-start"_s);
        if (!way || !QTest::qWaitFor([way] { return way->isVisible(); }) || !laidOut(window))
            return false;
        clickOn(window, way);
        if (!QTest::qWaitFor([this] { return shownNamed(window->contentItem(), u"import-review"_s); })
            || !laidOut(window))
            return false;
        if (!path.isEmpty())
            review()->view()->select(path);
        return laidOut(window);
    }

    /// « Importer » on the third step — the press that starts the transfer, one step after
    /// « Suivant » on the frame, which sends nothing.
    bool importNow()
    {
        QQuickItem *go = nullptr;
        if (!QTest::qWaitFor([&] {
                return (go = named(u"import-send"_s)) && go->isVisible()
                       && go->property("ready").toBool() && laidOut(window);
            }))
            return false;
        clickOn(window, go);
        return true;
    }

    bool clicked(const QString &name)
    {
        QQuickItem *one = nullptr;
        if (!QTest::qWaitFor([&] { return (one = named(name)) && one->isVisible() && laidOut(window); }))
            return false;
        clickOn(window, one);
        return laidOut(window);
    }

    int heardTimes(const QByteArray &line) const
    {
        int times = 0;
        for (qsizetype at = pretend.heard.indexOf(line); at >= 0;
             at = pretend.heard.indexOf(line, at + 1))
            ++times;
        return times;
    }

    /// The body of the last announcement, the one the commit that followed is about.
    QJsonObject lastAnnounced() const
    {
        const QByteArray line = "POST /import ";
        return bodySent(pretend.heard.mid(pretend.heard.lastIndexOf(line)), line);
    }
};

/// A server whose common library is sealed: it answers the seat and the list of libraries, says
/// 423 to everything else the way the gate does, and takes the recovery key according to
/// `unlock`. The window starts on whichever profile `kind` names.
inline QByteArray aReply503()
{
    const QByteArray body = "{\"error\":\"opening\"}";
    return "HTTP/1.1 503 .\r\nContent-Type: application/json\r\nRetry-After: 1\r\n"
           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

struct SealedCommon
{
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QString state = u"locked"_s;
    int unlockStatus = 401;
    QByteArray unlockExtra;

    bool open(bool principal)
    {
        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        const QByteArray seat =
            principal
                ? aSeating({aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)},
                           u"p"_s, false)
                : aRestrictedSeat();
        pretend.answerFor = [this, seat](const QByteArray &request) {
            if (request.startsWith("GET /profiles "))
                return seat;
            if (request.startsWith("GET /libraries ")) {
                const QJsonObject common{{u"id"_s, u"common"_s}, {u"kind"_s, u"common"_s},
                                         {u"state"_s, state}};
                return aReply(200, "application/json",
                              QJsonDocument(QJsonObject{{u"libraries"_s, QJsonArray{common}}})
                                  .toJson(QJsonDocument::Compact));
            }
            if (request.startsWith("POST /libraries/common/unlock ")) {
                const QByteArray body = unlockStatus == 401 ? "{\"error\":\"no\"}" : "{}";
                return "HTTP/1.1 " + QByteArray::number(unlockStatus) + " .\r\n"
                       "Content-Type: application/json\r\n" + unlockExtra
                       + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
            }
            // What the gate says: shut while sealed, busy while it is being opened.
            if (state == u"opening"_s)
                return aReply503();
            return aReply(423, "application/json", "{\"error\":\"closed\"}");
        };
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
        window = shown(engine);
        return window != nullptr;
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }
    bool showsSealed() const
    {
        QQuickItem *page = named(u"sealed-page"_s);
        return page && page->isVisible();
    }
};

/// A server with a personal library for the principal, in the state `personalState` says, that
/// takes its password, its creation and its locking, and answers the shelf the way the other
/// fixtures do.
struct PersonalLibrary
{
    Pretend pretend;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QString personalState = u"locked"_s;
    bool listed = true;
    /// The unlock answers 202 and the library stays `opening` until the test sets it `open`.
    bool slowOpening = false;

    bool open()
    {
        if (!pretend.listen(QHostAddress::LocalHost))
            return false;
        const QByteArray seat = aSeating(
            {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true, true)},
            u"p"_s, false);
        const auto rest = anElfesPage(false);
        pretend.answerFor = [this, seat, rest](const QByteArray &request) {
            const QByteArray none = "HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n";
            if (request.startsWith("GET /profiles "))
                return seat;
            if (request.startsWith("GET /libraries ")) {
                QJsonArray all{QJsonObject{{u"id"_s, u"common"_s}, {u"kind"_s, u"common"_s},
                                           {u"state"_s, u"open"_s}}};
                if (listed)
                    all.append(QJsonObject{{u"id"_s, u"personal:p"_s}, {u"kind"_s, u"personal"_s},
                                           {u"state"_s, personalState}, {u"color"_s, u"prune"_s}});
                return aReply(200, "application/json",
                              QJsonDocument(QJsonObject{{u"libraries"_s, all}})
                                  .toJson(QJsonDocument::Compact));
            }
            if (request.startsWith("POST /libraries/personal/unlock ")) {
                if (slowOpening) {
                    personalState = u"opening"_s;
                    return QByteArray("HTTP/1.1 202 .\r\nContent-Length: 0\r\n\r\n");
                }
                personalState = u"open"_s;
                return none;
            }
            if (request.startsWith("POST /libraries/personal/lock ")) {
                personalState = u"locked"_s;
                return none;
            }
            if (request.startsWith("POST /libraries/personal ")) {
                personalState = u"open"_s;
                listed = true;
                return aReply(201, "application/json",
                              "{\"recoveryKey\":\"7KM2Q9X4TW6Z3DNC7KM2Q9X4TW6Z3DNC7KM2Q9X4TW6Z3DNC7KM0\"}");
            }
            return rest(request);
        };
        qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
        window = shown(engine);
        return window != nullptr;
    }

    QQuickItem *named(const QString &name) const { return itemNamed(window->contentItem(), name); }
    QObject *singleton(const char *name)
    {
        return engine.singletonInstance<QObject *>(qmlTypeId("Leaf", 1, 0, name));
    }
    bool padlockShown()
    {
        return QTest::qWaitFor([&] {
            QQuickItem *button = named(u"personal-button"_s);
            return button && button->isVisible();
        }, 5000);
    }
    /// The padlock pressed, and the window it opens — or null.
    QQuickItem *pressPadlock()
    {
        if (!padlockShown())
            return nullptr;
        clickOn(window, named(u"personal-button"_s));
        QQuickItem *dialog = nullptr;
        return QTest::qWaitFor([&] {
            return (dialog = named(u"personal-dialog-body"_s)) && dialog->isVisible();
        }, 5000) ? dialog : nullptr;
    }
    /// The password typed into the first field, and the confirm button pressed.
    void typePassword(const QString &password)
    {
        named(u"personal-field-1"_s)->forceActiveFocus();
        typeInto(window, password);
        QMetaObject::invokeMethod(named(u"personal-confirm"_s), "triggered");
    }
};
} // namespace seam

using namespace seam;

class CrossesTheSeam : public QObject
{
    Q_OBJECT

    QTemporaryDir m_settingsHome;

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();
    void booting_loads_exactly_one_window();
    void the_loader_opens_on_the_shelf_grid();
    void what_the_server_says_moved_is_asked_for_again_where_it_is_drawn();
    void every_page_starts_at_the_same_place();
    void the_way_back_leads_the_page_and_not_the_bar();
    void the_grid_follows_all_three_width_rules();
    void the_window_never_goes_under_800_by_560();
    void the_desktops_text_size_is_read_where_the_desktop_keeps_it();
    void the_grid_keeps_one_extra_row_and_takes_keyboard_focus();
    void an_erased_tile_stays_to_leave_and_goes_at_once_when_motion_is_instant();
    void a_page_becomes_worded_tiles_with_the_mark_and_focus_the_artifact_draws();
    void a_series_opens_on_a_page_that_words_its_header_and_its_volumes();
    void a_series_cuts_its_list_at_an_arc_and_says_where_to_go_from_there();
    void a_menu_offers_only_what_the_profile_may_do_data();
    void a_menu_offers_only_what_the_profile_may_do();
    void a_borrowed_cover_carries_its_number_and_the_check_leaves_the_cover();
    void the_number_on_a_borrowed_cover_reads_the_foot_of_the_picture();
    void the_grid_draws_covers_and_the_dots_reach_the_confirmation();
    void the_language_is_chosen_from_the_list_with_the_keyboard();
    void the_switches_turn_warnings_off_and_a_bubble_is_drawn_over_the_shelf();
    void the_resume_band_draws_the_one_offer_above_the_grid();
    void a_tile_keeps_its_whole_name_at_a_larger_text_size();
    void the_resume_band_spans_the_page_and_leaves_room_for_covers();
    void an_empty_shelf_says_why_it_is_empty();
    void the_description_reads_at_a_measure_and_stacks_its_facts_when_narrow();
    void the_last_tab_keeps_its_count_near_its_heading_and_its_names_whole();
    void a_menu_is_padded_compact_at_every_window();
    void every_dialog_fits_the_smallest_window_with_its_words_whole();
    void the_profiles_windows_fit_the_smallest_window_with_their_words_whole();
    void the_bubbles_stand_at_the_gutter_and_as_wide_as_their_words();
    void the_band_comes_before_the_grid_in_the_reading_order();
    void the_button_grows_under_the_pointer_and_shrinks_back();
    void the_bar_overlays_and_brand_belong_to_leaf();
    void the_row_says_what_you_are_looking_at_and_stays_while_the_band_goes();
    void hovering_a_cover_neither_scrolls_the_shelf_nor_leaves_a_second_thing_lit();
    void a_click_in_the_filter_panel_does_not_open_the_series_behind_it();
    void marking_a_series_read_asks_for_that_series_and_nothing_else();
    void typing_in_the_bar_searches_the_shelf_and_lists_what_it_found();
    void a_search_that_found_only_files_opens_their_scope();
    void clicking_the_order_in_force_a_second_time_reverses_it();
    void reversing_the_order_reorders_the_tiles_on_screen();
    void the_filter_button_opens_every_axis_and_a_choice_shows_in_the_row();
    void an_axis_of_three_hundred_values_stays_the_height_of_five();
    void a_button_that_opened_a_popup_closes_it();
    void the_settings_button_opens_a_screen_and_escape_comes_back();
    void a_setup_that_is_not_finished_says_what_is_missing();
    void nothing_started_leaves_no_band_and_no_gap();
    void half_a_screen_shortens_the_line_and_keeps_only_the_arrow();
    void reaching_the_last_row_asks_for_the_next_page();
    void the_first_load_shows_the_shape_of_what_is_coming();
    void a_placeholder_waits_before_it_shows_and_goes_with_the_answer();
    void a_first_page_that_fails_is_said_in_the_empty_grid();
    void a_missing_address_is_said_once_and_not_twice();
    void the_window_hands_its_own_width_to_widths();
    void navigation_starts_on_the_shelf_and_says_so_in_french();
    void changing_appearance_updates_the_running_window();
    void what_is_verified_is_answered_before_anything_is_chosen();
    void a_dropped_folder_is_counted_on_its_line_and_said_ready_under_the_zone();
    void a_line_whose_members_could_not_be_hashed_does_not_say_verified();
    void the_start_button_says_why_it_waits_for_the_count_and_the_answer();
    void the_box_asking_for_fingerprints_stays_but_cannot_change_once_a_folder_is_taken();
    void a_short_window_loses_the_sentence_under_the_zone_and_the_words_under_the_box();
    void a_narrow_column_shortens_the_count_and_turns_remove_into_a_cross();
    void the_note_of_what_is_held_stays_at_the_foot_while_the_list_scrolls();
    void a_folder_shows_its_tree_before_it_creates_anything();
    void a_card_that_would_move_a_series_shows_accept_and_the_others_do_not();
    void a_complete_folder_is_verified_before_it_is_imported();
    void a_volume_dragged_by_its_grip_changes_places_and_numbers();
    void reimport_of_a_volume_opens_on_that_volume_and_files_a_stray_by_its_own_number();
    void replacing_the_aimed_volume_anyway_is_one_click_and_says_the_pages();
    void a_series_reimport_applies_the_switched_lines_only();
    void keeping_a_value_is_chosen_on_the_sheet();
    void the_progress_question_is_asked_only_when_the_pages_change_much();
    void the_reimport_frame_is_walked_with_the_keys_alone();
    void a_chapter_is_replaced_from_a_volume_menu();
    void a_universe_is_reimported_from_a_series_header();
    void a_comicInfo_folder_opens_on_what_it_lacks_and_says_it_in_red();
    void a_failed_card_is_removed_from_its_sheet_with_the_keys();
    void a_value_typed_in_the_sheet_is_what_the_library_receives();
    void each_step_wears_its_two_buttons_and_the_detail_link_is_gone();
    void the_third_step_waits_for_a_button_before_anything_is_sent();
    void going_back_from_the_transfers_keeps_the_line_and_next_comes_back_to_the_send();
    void the_third_step_says_what_is_about_to_travel_in_one_list_before_and_after_it_goes();
    void the_banner_says_finalising_while_the_server_files_what_was_sent();
    void the_round_button_does_not_move_when_the_cross_appears_and_the_cross_puts_the_line_back();
    void the_third_step_recalls_the_check_and_drops_its_sentence_first();
    void previous_walks_back_one_step_at_a_time_and_loses_nothing();
    void a_reading_that_ends_while_the_window_is_shut_reopens_on_the_same_step();
    void the_window_reopens_on_the_step_it_was_left_on();
    void importing_a_series_that_would_move_goes_back_to_its_question();
    void going_on_beside_a_series_held_back_shows_that_series_and_stays_on_the_step();
    void the_frame_opens_while_the_drop_is_still_read();
    void fifty_series_are_crossed_with_the_keys_in_a_bounded_number_of_presses();
    void the_list_keeps_its_place_when_a_series_is_read_meanwhile();
    void ticking_all_then_applying_a_direction_reaches_each_announcement();
    void the_chapters_of_a_volume_are_a_button_beside_their_name();
    void the_chapters_window_numbers_its_lines_and_keeps_them();
    void a_chapter_takes_the_place_its_first_page_says();
    void the_chapter_label_says_how_a_form_is_written();
    void the_arcs_button_has_a_height_and_opens_their_window();
    void the_box_of_a_series_is_centred_on_its_line();
    void a_click_on_a_ticked_line_brings_its_sheet_back();
    void space_and_maj_with_an_arrow_tick_from_the_keys();
    void the_next_one_to_review_is_one_press_away();
    void typing_in_the_search_narrows_the_list();
    void a_failed_series_can_be_removed_from_the_frame();
    void the_frame_builds_its_list_once_per_change_and_not_while_shut();
    void what_is_being_typed_survives_a_change_of_the_frame();
    void a_drop_the_library_holds_goes_on_to_the_frame_to_close_there();
    void going_back_from_the_frame_gives_nothing_up();
    void the_four_zones_stay_in_the_smallest_window();
    void a_tag_is_added_and_removed_as_a_chip();
    void the_series_credits_are_shown_computed_and_follow_a_volume_s_correction();
    void the_series_writer_sits_above_its_drawer();
    void a_name_and_the_box_after_it_share_a_line_while_they_fit();
    void a_select_s_list_holds_its_longest_word_whole();
    void the_universe_sheet_lists_its_orders();
    void an_order_is_opened_from_the_universe_sheet_and_shows_its_proposal();
    void saving_an_order_returns_to_the_frame_and_sends_the_include();
    void a_step_is_moved_with_the_mouse_and_with_the_keys();
    void the_order_that_would_loop_is_greyed_and_cannot_be_picked();
    void back_leaves_the_editor_and_writes_nothing();
    void an_edition_once_chosen_can_be_let_go_and_chapters_name_none();
    void a_refused_inclusion_is_said_on_its_step_and_holds_the_save();
    void the_editor_is_walked_with_the_keys_alone();
    void the_word_typed_is_the_word_kept_unless_a_suggestion_is_chosen();
    void a_suggestion_is_chosen_with_the_arrows_and_taken_with_enter();
    void a_word_already_held_is_not_held_twice();
    void a_read_only_list_still_says_its_words();
    void a_chip_is_reached_and_removed_with_the_keys_alone();
    void the_frame_is_walked_with_the_keys_alone();
    void folders_without_information_are_read_by_their_shape_and_confirmed_once_titled();
    void the_role_menu_is_drawn_whole_beyond_the_rail();
    void the_imported_tree_draws_no_level_icon();
    void the_imported_tree_steps_ten_a_level_in_a_column_of_250();
    void a_greyed_role_says_why_and_cannot_be_chosen();
    void switching_reading_redraws_the_tree();
    void an_edition_draws_the_direction_and_the_status_it_holds();
    void a_reading_chosen_from_the_keys_keeps_them();
    void an_archive_at_a_universe_root_is_said_unread_before_anything_is_sent();
    void the_role_menu_is_walked_with_the_keys_alone();
    void a_volume_clicked_on_the_series_page_opens_the_reader_at_its_page();
    void in_a_manga_the_left_third_turns_forward();
    void a_webtoon_scrolls_and_never_pairs_pages();
    void reaching_the_bottom_of_a_webtoon_says_it_is_finished();
    void long_names_are_elided_or_wrapped_never_cut();
    void a_chapter_of_the_panel_is_reached_and_opened_from_the_keyboard();
    void the_end_card_follows_the_window_as_the_dock_does();
    void past_the_last_page_a_card_offers_the_next_volume();
    void turning_again_opens_it();
    void enter_on_the_end_card_opens_what_follows();
    void back_from_the_first_page_opens_the_volume_before_at_its_end();
    void escape_closes_the_card_and_stays_on_the_last_page();
    void the_last_volume_offers_only_the_way_back();
    void the_bottom_of_a_last_webtoon_chapter_raises_the_card_on_the_next_forward();
    void turning_back_closes_the_card_in_a_book();
    void turning_back_closes_the_card_in_a_webtoon();
    void the_card_does_not_claim_the_last_volume_while_the_way_on_is_out();
    void a_failed_way_on_is_asked_again_by_the_next_turn();
    void the_card_offers_a_chapter_as_a_chapter();
    void the_bars_a_volume_opens_with_leave_on_the_first_turn();
    void the_dock_follows_the_window_both_ways();
    void the_dock_is_a_quarter_larger_at_a_full_screen_of_1920_by_1200();
    void the_settings_card_follows_the_window_as_the_dock_does();
    void the_volume_panel_follows_the_window_as_the_dock_does();
    void a_click_in_the_middle_shows_the_bars_and_a_second_hides_them();
    void the_keys_still_turn_pages_after_the_bars_leave_with_the_focus_on_them();
    void leaving_right_after_a_turn_shows_the_page_reached_once_it_is_kept();
    void escape_leaves_full_screen_before_it_leaves_the_reader();
    void choosing_a_direction_in_the_reader_turns_the_next_page_the_new_way();
    void the_cross_on_the_settings_card_closes_it_and_leaves_the_page_alone();
    void escape_closes_the_settings_card_before_the_full_screen_and_the_reader();
    void a_direction_the_server_refused_leaves_the_previous_pill_lit();
    void the_book_button_lays_a_card_over_the_pages_and_leaves_their_width_alone();
    void a_webtoon_under_the_panel_keeps_its_width_and_the_page_being_read();
    void a_chapter_clicked_in_the_panel_jumps_to_its_page();
    void a_volume_without_an_isbn_has_no_isbn_line();
    void markup_in_a_summary_or_a_title_is_shown_as_text();
    void the_panel_opens_at_its_top_and_follows_the_reader_once_open();
    void an_isbn_that_does_not_add_up_stays_a_line();
    void a_volume_with_an_isbn_shows_it_as_a_key_that_copies_it();
    void the_isbn_key_follows_the_window();
    void a_volume_never_opened_has_no_read_line();
    void the_settings_card_and_the_volume_panel_never_stand_together();
    void a_webtoon_offers_no_fit_and_opens_at_its_files_width();
    void narrowing_the_window_keeps_the_page_being_read_at_the_top_of_a_strip();
    void ctrl_plus_zooms_and_the_arrow_then_moves_the_page();
    void at_the_edge_of_a_zoomed_page_the_arrow_turns_it();
    void a_turn_slides_in_from_the_side_reading_goes_towards();
    void three_quick_turns_end_on_the_third_screen();
    void a_jump_fades_and_slides_nothing();
    void the_desk_rows_are_named_beside_their_pills_and_above_them_when_narrow();
    void the_backdrop_and_the_motion_are_kept_when_the_book_is_opened_again();
    void with_no_motion_a_turn_changes_the_page_and_moves_nothing();
    void with_the_fade_chosen_a_turn_fades();
    void a_turned_page_starts_whole();
    void a_double_click_zooms_where_it_points();
    void the_zoom_level_is_said_in_the_bottom_bar_for_a_second();
    void a_zoom_key_under_a_card_leaves_the_page_alone();
    void a_page_zoomed_past_its_width_asks_for_its_file_whole();
    void ctrl_and_the_wheel_zoom_a_webtoon_and_not_a_book();
    void a_webtoons_card_names_the_chapter_among_the_others_and_steps_to_them();
    void a_webtoon_sends_its_bars_away_going_down_and_not_going_up();
    void the_a_reads_a_webtoon_by_itself_until_a_hand_moves_it();
    void the_mark_on_the_right_of_a_strip_says_how_far_and_jumps();
    void a_webtoons_desk_offers_its_scrolling_its_controls_and_the_paper();
    void a_webtoons_arrows_scroll_while_held_with_the_bars_up_or_not();
    void a_webtoons_arrows_and_bars_follow_a_reader_on_the_touchpad();
    void a_webtoons_arrows_work_after_the_settings_were_used();
    void the_A_key_reads_a_webtoon_by_itself_and_the_card_of_keys_says_so();
    void the_bars_come_back_at_rest_once_the_A_stops();
    void a_webtoons_bars_come_back_by_the_way_chosen();
    void a_webtoons_bars_come_back_at_rest_when_asked();
    void a_webtoon_scrolls_by_its_sensitivity_and_coasts_after_the_pad();
    void a_pad_swipe_goes_as_far_as_the_sensitivity_says();
    void a_dragged_strip_follows_the_sensitivity_too();
    void a_webtoons_bars_answer_a_click_anywhere_and_stay_away_once_clicked_away();
    void a_webtoons_bars_the_welcome_took_come_back_at_rest();
    void the_foot_of_a_webtoon_chapter_offers_the_next_for_fifteen_seconds();
    void the_cross_of_the_next_chapter_offer_puts_it_away_for_this_chapter();
    void escape_puts_the_next_chapter_offer_away_after_the_temporary_zoom();
    void the_cross_of_the_next_chapter_offer_is_reached_by_tab_and_named();
    void a_pinch_over_a_webtoon_is_a_glass_that_keeps_nothing();
    void a_held_arrow_scrolls_a_webtoon_without_a_jolt();
    void a_double_click_on_a_third_turns_two_pages_and_zooms_nothing();
    void in_a_manga_the_left_edge_of_a_zoomed_page_turns_it_forward();
    void ctrl_equals_zooms_and_ctrl_a_grave_gives_the_whole_page_back();
    void a_button_of_the_reader_bar_pressed_from_the_keys_acts_once();
    void f11_toggles_the_full_screen_as_f_does();
    void backspace_turns_back_and_from_the_first_page_opens_the_volume_before();
    void alt_left_leaves_the_reader_for_the_series();
    void ctrl_w_closes_the_reader_whatever_is_open_over_the_page();
    void plus_and_minus_alone_and_on_the_keypad_zoom_as_ctrl_does();
    void ctrl_arrows_go_to_the_ends_of_the_book_the_way_it_reads();
    void page_down_and_page_up_still_turn();
    void the_keyboard_button_question_mark_and_f1_open_the_shortcuts_card();
    void escape_and_the_cross_put_the_shortcuts_card_away_and_nothing_else();
    void a_click_beside_the_shortcuts_card_puts_it_away_and_turns_nothing();
    void the_shortcuts_card_is_never_up_with_the_panel_the_settings_or_the_end_card();
    void the_shortcuts_card_says_what_words_says_in_two_columns_or_one();
    void the_shortcuts_card_follows_the_window_as_the_dock_does();
    void the_reader_lays_itself_out_for_each_window();
    void the_shortcuts_card_words_the_arrows_the_way_the_book_reads();
    void at_the_width_fit_the_keys_read_down_a_tall_page_and_turn_at_its_foot();
    void at_the_width_fit_a_turn_back_lands_at_the_foot_of_the_page_before();
    void at_the_width_fit_the_wheel_turns_at_the_foot_but_not_with_the_scroll_that_reached_it();
    void at_the_width_fit_the_momentum_of_a_touchpad_never_turns_the_page();
    void a_chapter_title_with_markup_is_shown_as_written_in_the_bars();
    void the_line_under_the_progress_bar_names_the_chapter_and_the_end();
    void opening_the_panel_keeps_the_page_on_screen_and_asks_for_nothing();
    void a_page_asked_again_wider_stays_on_screen_until_the_new_copy_comes();
    void the_wheel_that_raised_the_card_does_not_also_open_what_follows();
    void at_the_foot_of_a_webtoon_the_wheel_offers_what_follows_and_never_opens_it();
    void a_turn_right_after_a_click_in_the_middle_keeps_the_bars_away();
    void nothing_opens_over_the_end_card();
    void the_wheel_over_the_settings_or_the_panel_turns_nothing_behind();
    void closing_the_window_right_after_a_turn_waits_for_the_page_to_be_written();
    void a_close_waiting_for_a_write_gives_up_after_a_moment();
    void a_book_on_its_own_opens_the_reader_from_its_tile();
    void theme_resolves_and_follows_the_desktop_palette();
    void the_square_opens_who_reads();
    void who_reads_keeps_the_keyboard_to_itself();
    void switching_profile_reloads_the_shelf_and_drops_the_covers();
    void keeping_your_own_profile_does_not_reload_the_shelf();
    void who_reads_opens_at_start_when_several_profiles_and_none_kept();
    void a_restricted_profile_sees_neither_add_nor_close();
    void a_reader_does_not_see_import();
    void a_command_hidden_from_a_profile_is_out_of_the_reach_of_the_keys();
    void the_code_dialog_shows_eight_rounds_whatever_the_length();
    void a_wrong_code_clears_the_rounds_and_says_so();
    void a_forgotten_code_takes_the_recovery_code_and_shows_the_server_command();
    void cancelling_the_code_from_a_restricted_profile_keeps_who_reads_open();
    void a_reader_going_to_the_protected_principal_is_asked_the_code();
    void a_device_that_must_choose_reaches_the_protected_principal_through_the_code();
    void a_principal_left_unkept_behind_the_code_is_asked_it_at_launch();
    void a_principal_kept_here_opens_on_it_and_leaves_who_reads_freely();
    void too_many_wrong_codes_say_how_long_to_wait();
    void adding_hands_the_code_on_without_asking_the_server();
    void adding_a_reader_from_the_principal_sends_the_checked_rights();
    void adding_a_restricted_profile_with_no_code_sends_code_and_code_again();
    void a_readers_new_profile_shows_neither_kind_nor_rights_and_sends_the_principal_code();
    void the_code_switch_is_locked_while_a_restricted_profile_exists();
    void deleting_a_profile_asks_for_confirmation_and_sends_delete();
    void the_device_block_moved_to_devices();
    void a_reader_sees_only_their_own_profile();
    void a_rights_checkbox_sends_the_right_at_once();
    void a_right_ticked_from_the_keys_keeps_them();
    void removing_a_device_asks_then_sends_delete();
    void a_name_that_looks_like_markup_is_shown_as_typed();
    void editing_a_profile_sends_its_kind_and_its_rights_or_its_age();
    void restricting_a_reader_with_no_code_makes_the_code_first();
    void saving_your_own_profile_sends_the_change_then_the_code();
    void turning_the_code_off_removes_it();
    void a_refused_deletion_is_said_in_its_window();
    void the_keys_reach_every_control_of_the_settings_and_go_round_through_the_bar();
    void a_pencil_pressed_from_the_keyboard_opens_the_window_and_escape_comes_back_to_it();
    void taking_the_code_off_waits_in_the_window_for_the_current_one();
    void a_forgotten_code_asked_from_the_keyboard_lands_on_the_recovery_code();
    void the_recovery_code_window_opens_on_the_button_that_closes_it();
    void the_confirmations_open_on_the_way_that_loses_nothing();
    void escape_in_a_field_of_the_settings_puts_the_field_away_and_stays();
    void the_corner_of_the_bubbles_is_chosen_from_the_keyboard();
    void who_reads_opens_on_the_profile_reading_and_the_arrows_walk_its_tiles();
    void the_import_window_opens_on_its_first_way_in_and_tab_walks_it();
    void erasing_from_the_keyboard_opens_on_the_name_or_on_the_way_back();
    void a_colour_is_chosen_from_the_keyboard();
    void a_right_click_on_a_cover_opens_its_menu_and_not_its_series();
    void the_reimport_of_a_shelf_tile_opens_the_import_on_that_series();
    void the_menu_of_a_series_offers_to_add_editions_to_who_may_import();
    void a_webtoon_menu_does_not_offer_a_reading_direction();
    void the_menu_of_a_series_offers_the_export_to_a_profile_that_may();
    void the_dots_open_the_menu_beside_themselves_after_a_right_click();
    void enter_on_a_cover_the_keys_reached_opens_its_series();
    void enter_after_a_click_acts_on_what_holds_the_focus();
    void the_keys_walk_a_series_page_in_the_order_it_is_drawn_and_round_to_the_bar();
    void a_series_opened_by_the_hand_is_walked_by_the_keys();
    void a_series_opened_after_the_keys_left_another_answers_the_keys();
    void a_series_comes_back_from_the_settings_as_it_was_left_and_asks_nothing();
    void the_shelf_is_entered_at_its_beginning_and_never_seen_anywhere_else();
    void a_band_that_arrives_or_leaves_never_moves_a_shelf_off_its_beginning();
    void a_cover_the_keys_reach_is_never_left_under_the_pills_or_cut_by_the_edge();
    void the_settings_scroll_to_the_control_the_keys_reach();
    void a_menu_shows_its_words_whole_and_does_not_cover_its_own_button();
    void the_general_settings_hold_the_readers_habits();
    void a_volume_tells_what_its_file_is_and_a_series_has_no_such_entry();
    void the_menus_offer_to_edit_a_series_and_a_volume_and_say_the_file_is_rewritten();
    void a_volume_left_alone_sends_no_credits();
    void emptying_a_volume_credit_sends_an_empty_list();
    void a_date_typed_as_day_month_and_year_is_sent_as_one_date();
    void a_date_may_stop_at_the_year_or_at_the_month();
    void a_date_with_a_day_that_does_not_exist_is_refused_before_it_is_sent();
    void a_day_without_a_year_or_a_month_and_a_short_year_are_said_under_the_date();
    void a_date_emptied_is_taken_away_and_one_spelled_differently_is_not_rewritten();
    void a_date_loaded_at_the_year_or_the_month_is_written_the_way_it_is_typed();
    void a_day_chosen_in_the_calendar_with_the_pointer_fills_the_line();
    void the_calendar_is_walked_with_the_keys_alone();
    void a_still_pointer_does_not_take_the_day_the_keys_chose();
    void the_year_of_the_calendar_is_typed_over_to_reach_an_old_album();
    void a_calendar_closed_without_a_choice_does_not_rewrite_the_date();
    void a_number_that_is_missing_or_not_a_number_is_said_under_its_field();
    void a_series_cover_is_an_image_from_the_disk_and_can_go_back_to_the_first_volume();
    void a_series_cover_is_picked_among_its_volumes_and_sent_as_a_number();
    void the_cover_of_a_series_stands_on_the_line_of_its_title();
    void going_back_to_the_first_volume_sends_a_delete_and_is_offered_for_a_volume_already_kept();
    void choosing_the_volume_already_kept_changes_nothing();
    void choosing_a_volume_and_going_back_each_renew_the_pictures_of_covers();
    void a_cover_changed_from_the_window_is_drawn_again_without_a_restart();
    void a_cover_page_is_picked_in_a_grid_and_sent_from_zero();
    void an_image_chosen_on_the_disk_is_sent_as_bytes_and_can_be_taken_back();
    void going_back_to_the_default_sends_a_delete();
    void the_cover_and_the_title_share_a_line_and_so_do_the_number_the_date_and_the_isbn();
    void tab_walks_the_date_line_then_the_calendar_button();
    void a_tag_one_letter_off_is_offered_as_the_word_that_exists_before_being_created();
    void the_dropdown_of_the_series_window_is_walked_with_the_keys_alone();
    void a_series_is_rescanned_by_itself_from_its_menu();
    void a_scan_finding_shows_three_lines_and_unfolds_on_request();
    void enter_and_the_menu_key_act_on_what_the_keys_reached_on_a_series_page();
    void enter_on_a_genre_the_keys_reached_narrows_the_shelf_to_it();
    void the_edition_switch_is_opened_walked_and_chosen_from_the_keys();
    void escape_on_a_series_opened_from_a_search_goes_back_to_the_search();
    void escape_empties_the_volume_search_before_it_leaves_the_series();
    void slash_away_from_the_shelf_brings_its_search_back();
    void the_filter_panel_is_walked_by_the_keys_and_escape_shuts_it_alone();
    void the_order_menu_is_opened_and_chosen_from_the_keys();
    void slash_in_the_reader_leaves_its_keys_to_it();
    void slash_under_a_confirmation_leaves_the_focus_in_it();
    void the_keys_reach_a_bubble_between_the_screen_and_the_bar();
    void enter_opens_a_series_or_a_file_a_search_found();
    void a_sealed_common_library_shows_its_page_with_the_field_to_the_principal();
    void a_reader_profile_is_told_who_opens_the_library_and_has_no_field();
    void a_refused_key_marks_the_field_and_typing_clears_it();
    void an_opening_library_shows_the_bar_then_the_shelf();
    void the_brake_shuts_the_button_and_says_how_long();
    void the_padlock_is_shown_only_when_the_server_lists_a_personal_library();
    void the_padlock_asks_for_a_creation_or_for_the_password();
    void a_personal_library_still_opening_shows_its_page_and_then_the_shelf();
    void entering_the_personal_library_dresses_the_application_in_its_palette();
    void a_created_library_shows_its_key_once_and_closes_only_on_the_noted_box();
    void asking_who_reads_inside_the_personal_library_asks_before_locking_it();
    void the_stacked_settings_page_is_as_tall_as_both_columns_together();
    void left_and_right_stay_with_any_field_that_is_typed_in();
};
