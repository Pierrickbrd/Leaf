#include "Boot.h"

#include "Covers.h"
#include "Doorbell.h"
#include "Fonts.h"
#include "Linking.h"
#ifdef Q_OS_WIN
#include "WindowsNotifier.h"
#else
#include "DesktopText.h"
#include "Notifier.h"
#endif
#include "Preferences.h"
#include "Profiles.h"
#include "Theme.h"
#include "Toasts.h"
#include "Warnings.h"
#include "Widths.h"

#include <memory>

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QImageReader>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QUrl>
#include <utility>

using Qt::Literals::StringLiterals::operator""_s;

namespace {

/// Every press in the window, told to the navigation cursor before anything under it hears
/// it: the focus ring is the keyboard's, and a click is the hand saying it is not using the
/// keyboard. Watched here and not in QML because QML only hears a press on an item that lets
/// it through — a switch clicked after Tab took the press, kept its focus, changed nothing
/// QML could see, and stayed ringed.
class Presses : public QObject
{
public:
    Presses(QObject *cursor, QObject *parent) : QObject(parent), m_cursor(cursor) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::TouchBegin:
            m_cursor->setProperty("pointerDown", true);
            m_cursor->setProperty("pointerTookOver", true);
            break;
        case QEvent::KeyPress: {
            const auto *key = static_cast<QKeyEvent *>(event);
            // Enter goes to what has the focus, after a click as after a key. It used to be
            // taken from it once the pointer had been used — a click anywhere, a cover hovered
            // — to bring the hidden ring back and do nothing else, so the first Enter after a
            // click did nothing at all, which a reader reads as Enter not working. The ring
            // comes back here, on the way, and the key goes on to the focused item.
            if (activates(key, watched) && m_cursor->property("pointerTookOver").toBool())
                QMetaObject::invokeMethod(m_cursor, "resumeKeyboard");
            // Tab is the keys asking where the focus is, wherever it lands. The other walking
            // keys light the ring only if they move the focus: in the reader an arrow turns
            // the page, and the button clicked a moment before is not where anybody looks.
            if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)
                m_cursor->setProperty("pointerTookOver", false);
            if (walks(key)) {
                m_cursor->setProperty("keyDown", true);
                QMetaObject::invokeMethod(
                    m_cursor, [cursor = m_cursor] { cursor->setProperty("keyDown", false); },
                    Qt::QueuedConnection);
            }
            break;
        }
        case QEvent::MouseButtonRelease:
        case QEvent::TouchEnd:
            // After the release has been delivered and not before: a control that takes the
            // focus on release does it while the hand is still the reason.
            QMetaObject::invokeMethod(
                m_cursor, [cursor = m_cursor] { cursor->setProperty("pointerDown", false); },
                Qt::QueuedConnection);
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    /// A key that moves through the page rather than acting on what is focused.
    static bool walks(const QKeyEvent *key)
    {
        switch (key->key()) {
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_Home:
        case Qt::Key_End:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
            return true;
        default:
            return false;
        }
    }

    /// Enter, or Space outside a field, where Space is typing.
    static bool activates(const QKeyEvent *key, QObject *watched)
    {
        if (key->isAutoRepeat())
            return false;
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
            return true;
        if (key->key() != Qt::Key_Space)
            return false;
        const auto *window = qobject_cast<QQuickWindow *>(watched);
        const QQuickItem *focused = window ? window->activeFocusItem() : nullptr;
        return !focused || !focused->property("cursorPosition").isValid();
    }

    QObject *m_cursor;
};

/// The window's first root, when the load produced one that is a window.
QQuickWindow *firstWindow(const QQmlApplicationEngine &engine)
{
    if (engine.rootObjects().isEmpty())
        return nullptr;
    return qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
}

void followKeyboardCursor(const QQmlApplicationEngine &engine)
{
    auto *window = firstWindow(engine);
    if (!window)
        return;
    if (QObject *cursor = window->findChild<QObject *>(u"navigation-cursor"_s))
        window->installEventFilter(new Presses(cursor, window));
}

void followPalette(QQmlApplicationEngine &engine)
{
    // The palette is read once here rather than watched: Qt 6.4 has no colorScheme signal to
    // watch, and a desktop that changes theme mid-session is a restart away from being right.
    //
    // `singletonInstance(uri, typeName)` would say this in one line and arrived in Qt 6.5 —
    // the same 6.5 that has `loadFromModule`, above, for the same reason. The type id is what
    // 6.4 offers, and by this point the module is registered and the id resolves. Nothing has
    // painted yet — the event loop has not started — so `followSystem()` still lands before
    // anything is shown, even though it now runs after `load(…)` rather than before it.
    // Worded to say "error", for the same reason as the font warning above: nothing else
    // covers this one. embeds-its-fonts would catch a font that stopped registering; nothing
    // catches a Theme that stopped resolving except this line landing in the log `opens.sh`
    // greps — a URI rename, a version bump or a registration-ordering change would otherwise
    // ship the light palette on a dark desktop with every test still green.
    if (Theme *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"))) {
        // What the reader asked for wins over what the desktop says, and `System` is one of
        // the things they can ask for — so the preference is consulted first and decides
        // whether the palette is read at all.
        const auto *wanted = engine.singletonInstance<Preferences *>(
            qmlTypeId("Leaf", 1, 0, "Preferences"));
        theme->follow(wanted ? std::to_underlying(wanted->appearance()) : 0);
        if (wanted) {
            QObject::connect(wanted, &Preferences::appearanceChosen, theme,
                             [theme](Preferences::Appearance chosen) {
                                 theme->follow(std::to_underlying(chosen));
                             });
        }
    } else
        qWarning().noquote()
            << u"error resolving the Theme singleton — the interface will stay in its light "
               u"palette"_s;
}

void followRights(QQmlApplicationEngine &engine)
{
    // The notification families follow the rights of whoever reads: the principal alone
    // is told about scans, and a switch for what a profile cannot do is a switch for
    // nothing. Joined here, where both are known, because `Preferences` is built by tests
    // that have no profiles.
    auto *reading = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    auto *kept = engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    if (reading && kept) {
        const auto follow = [reading, kept] {
            // Every family until the server has said who reads, so that nothing is hidden
            // from a profile that is only not known yet.
            if (reading->active().isEmpty())
                kept->concern(true, true, true);
            else
                kept->concern(reading->canImport(), reading->isPrincipal(),
                              reading->canExport());
        };
        QObject::connect(reading, &Profiles::changed, kept, follow);
        follow();

        // How the reader lays pages out follows the profile, not the machine. Asked when a
        // profile starts reading, applied when the server answers, and written back when the
        // reader chooses. Nothing is written before the answer: the object is replaced whole,
        // and a write that beat the read would erase what the server held. Offline, nothing
        // is heard, and the machine's own values stand.
        auto asked = std::make_shared<QString>();
        auto heard = std::make_shared<bool>(false);
        QObject::connect(reading, &Profiles::changed, kept, [reading, asked, heard] {
            const QString now = reading->active().value(u"id"_s).toString();
            if (now.isEmpty() || now == *asked)
                return;
            *asked = now;
            *heard = false;
            reading->reading();
        });
        QObject::connect(reading, &Profiles::readingHeard, kept, [reading, kept, heard] {
            *heard = true;
            kept->adopt(reading->readingPreferences());
        });
        QObject::connect(kept, &Preferences::syncedChanged, reading,
                         [reading, heard](const QVariantMap &chosen) {
                             if (!*heard)
                                 return;
                             // Over what the server holds, so that a key another version
                             // wrote is not lost with the replacement.
                             QVariantMap whole = reading->readingPreferences();
                             whole.insert(chosen);
                             reading->keepReading(whole);
                         });
    }
}

void openLinks(QQmlApplicationEngine &engine, Doorbell *doorbell, const QString &link)
{
    // A clicked link, from the command line or from a launch that found this one already
    // there. Resolved after the load for the reason the `Theme` is: the module does not exist
    // before it. Whatever it carries is untrusted and goes through `Linking`, which reads it
    // like a pasted one and never sends anything by itself.
    if (!doorbell && link.isEmpty())
        return;
    auto *linking = engine.singletonInstance<Linking *>(qmlTypeId("Leaf", 1, 0, "Linking"));
    if (!linking)
        return;
    if (!link.isEmpty())
        linking->arrive(link);
    if (!doorbell)
        return;
    QObject::connect(doorbell, &Doorbell::rang, linking,
                     [&engine, linking](const QString &heard) {
                         linking->arrive(heard);
                         if (auto *window = firstWindow(engine)) {
                             window->show();
                             window->raise();
                             window->requestActivate();
                         }
                     });
}

void escalateToasts(QQmlApplicationEngine &engine, [[maybe_unused]] Boot::Bus notifications)
{
    // What escalates to the desktop, put on the bus it was handed. The notifier is owned by
    // the engine so it lives exactly as long as what raises the events, and it is connected
    // here rather than held by `Toasts`: what a bubble is has nothing to do with what D-Bus
    // is, and a model that opened a session bus could not be built in a test.
    if (auto *toasts =
            engine.singletonInstance<Toasts *>(qmlTypeId("Leaf", 1, 0, "Toasts"))) {
#ifdef Q_OS_WIN
        // The icon in the notification area, owned by the engine like the notifier it replaces.
        // « Ouvrir » brings the window forward, which is what a click on a bubble would have.
        auto *notifier = new WindowsNotifier(&engine);
        QObject::connect(toasts, &Toasts::escalated, notifier, &WindowsNotifier::show);
        QObject::connect(notifier, &WindowsNotifier::openRequested, &engine, [&engine] {
            if (auto *window = firstWindow(engine)) {
                window->show();
                window->raise();
                window->requestActivate();
            }
        });
#else
        QObject::connect(toasts, &Toasts::escalated,
                         new Notifier(std::move(notifications), &engine), &Notifier::show);
#endif
        // Whenever the profile read as differs from the last one seen, announced or not: a
        // reseat that does not announce still seats someone else.
        if (auto *reading =
                engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"))) {
            auto last = std::make_shared<QString>(reading->active().value(u"id"_s).toString());
            QObject::connect(reading, &Profiles::changed, toasts, [reading, toasts, last] {
                const QString now = reading->active().value(u"id"_s).toString();
                if (now != *last) {
                    *last = now;
                    toasts->forget();
                }
            });
        }
    }
}

} // namespace

namespace Boot {

void run(QQmlApplicationEngine &engine, const QGuiApplication &application,
         [[maybe_unused]] Bus notifications, Doorbell *doorbell, const QString &link)
{
    // Before any QML: a family the database does not know resolves to a fallback, and the
    // window would come up in Noto Sans with nothing said about it.
    //
    // The stream form, not qWarning("…"): the printf form takes a narrow literal, which
    // would be the one string in this client not written u"…"_s, and its em dash would then
    // ride on whatever charset the compiler narrows to. bytes_stay_utf8.py would not have
    // caught it — it greps for one encoding's name, never for a missing _s.
    //
    // Worded to say "failed to load": `tests/opens.sh` greps its captured log for exactly that
    // phrase, so a face that stops registering fails the smoke test instead of only degrading
    // silently to a fallback nobody is watching for.
    if (!Fonts::load())
        qWarning().noquote()
            << u"a font failed to load — the interface will draw in a fallback"_s;

    // Before the load, and not after. Every cover on the shelf is an `Image` fetched by the
    // engine's own network manager, which would send no key and be refused; this puts one on.
    //
    // It takes the engine rather than the settings for the reason this whole file exists: at
    // this point "Leaf" is not a resolvable module yet, so there is no `Settings` singleton to
    // hand over. The factory resolves it the first time the engine asks for a manager, which is
    // after the load. Installing it after the load instead would work today, but only because
    // nothing on screen fetches anything before the event loop runs — a fact about today's QML,
    // not a rule the next screen would know it was breaking.
    //
    // Owned by the application: the engine takes no ownership of a factory and wants one that
    // outlives it, and `application` arrives here as a const reference — deliberately, it is
    // only a connection context — so the pointer `qApp` is what can be a parent.
    engine.setNetworkAccessManagerFactory(new Covers(&engine, qApp));

    // A window that fails to load must not leave a process running with nothing on screen.
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &application,
        []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    // `loadFromModule("Leaf", "Main")` says this better, and arrived in Qt 6.5. Ubuntu 24.04
    // ships 6.4, so the module's own resource path is spelled out instead — it is the same
    // path that call would have resolved to.
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Leaf/Main.qml")));

    followKeyboardCursor(engine);

    followPalette(engine);

    followRights(engine);

    // The desktop's text size, read on the bus the desktop half speaks on and followed from
    // then on. Resolved after the load for the reason the `Theme` is, and before the event
    // loop paints anything, so the first frame is already laid out at the size asked for.
    // Owned by the engine: it is read for as long as anything that draws words exists.
#ifndef Q_OS_WIN
    // Windows has no such setting to read: its text size is the display scale, which Qt
    // already applies to everything drawn.
    if (auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths")))
        widths->follow(new DesktopText(notifications, qgetenv("XDG_CURRENT_DESKTOP"), &engine));
    else
        qWarning().noquote()
            << u"error resolving the Widths singleton — words will not follow the desktop's "
               u"text size"_s;
#endif

    openLinks(engine, doorbell, link);

    escalateToasts(engine, std::move(notifications));
    // Covers and pages arrive as WebP, read through a plugin Ubuntu packages apart from Qt:
    // without it, 22/10/2026, every image on the shelf failed on its own and nothing named
    // the one package missing. Said here, once, before anything is drawn.
    if (auto *warnings =
            engine.singletonInstance<Warnings *>(qmlTypeId("Leaf", 1, 0, "Warnings")))
        warnings->readsImages(QImageReader::supportedImageFormats());
}

} // namespace Boot
