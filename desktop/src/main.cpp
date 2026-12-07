// The Ubuntu client's entry point.
//
// What is left here is what cannot be anything but wiring: build the application, pick the
// style, build the engine, hand both to `Boot::run`, and hand control to the event loop.
// `Boot.h` carries the two decisions that used to live in this function — loading the fonts
// before any QML runs, and resolving the `Theme` singleton only after it does — because
// neither is reachable by a test once it is buried in `main`; see that file for why the order
// is not a preference.

#include "Boot.h"
#include "Doorbell.h"
#include "Preferences.h"
#include "Words.h"

#include <QIcon>
#include <QLocale>
#include <iostream>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#endif
#include <QGuiApplication>
#ifdef Q_OS_WIN
// The icon in the notification area and its menu are widgets, and a widget cannot be made
// without a `QApplication`; the rest of the client draws in QML and cannot tell the two apart.
#include <QApplication>
#endif
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>

int main(int argc, char *argv[])
{
    if (argc == 2 && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--version")) {
#ifdef Q_OS_WIN
        // The client is built for the windows subsystem, which has no console of its own: the
        // line below went nowhere, and `leaf-desktop --version` in a terminal printed nothing,
        // so a person asking which release they run got no answer. The parent's console is
        // borrowed for this one line — and only when the output was not handed somewhere already:
        // `leaf-desktop --version | grep …` has a pipe for standard output, and reopening the
        // console over it sent the line to the terminal and left the pipe empty (the release
        // check of the Windows job found no version).
        const HANDLE handed = GetStdHandle(STD_OUTPUT_HANDLE);
        if ((handed == nullptr || handed == INVALID_HANDLE_VALUE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE *console = nullptr;
            freopen_s(&console, "CONOUT$", "w", stdout);
        }
#endif
        std::cout << "leaf-desktop " LEAF_VERSION << '\n';
        return 0;
    }

    const bool checkStartup = argc == 2
        && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--check-startup");

    // Qt draws at the exact fractional scale the compositor announces (1.3333 on a laptop
    // screen) and GNOME stretches that buffer onto the monitor. On a 2560×1507 window the
    // sampling phase then differs from one line of text to the next, and the whole line loses
    // the top row of its ink — the bar of a T, the dot of an i, on the tabs and on every volume
    // title. The same window drawn at scale 2 and reduced by the compositor shows nothing of
    // it, under XWayland and under Wayland alike. So Qt is not told about fractional scales:
    // it draws at the next whole one and the compositor reduces, at the price of a slightly
    // softer text and 2.25 times the pixels. Left alone when the caller has set it.
#ifdef Q_OS_LINUX
    if (!qEnvironmentVariableIsSet("QT_WAYLAND_DISABLED_INTERFACES"))
        qputenv("QT_WAYLAND_DISABLED_INTERFACES", "wp_fractional_scale_manager_v1");
#endif

#ifdef Q_OS_WIN
    QApplication application(argc, argv);
#else
    QGuiApplication application(argc, argv);
#endif
    QGuiApplication::setOrganizationName(QStringLiteral("Leaf"));
    QGuiApplication::setApplicationName(QStringLiteral("Leaf"));
    QGuiApplication::setApplicationVersion(QStringLiteral(LEAF_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("leaf"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/Leaf/assets/logos/leaf-dark.svg")));

    // Before anything is built: a sentence is said when it is drawn and is not said again. The
    // environment wins over the file so that a language can be looked at without being chosen;
    // with neither, the system's — and English when Leaf has no catalogue for it (French only for
    // a French system, French being the language the sentences are written in).
    const QString imposed = Preferences::imposedLanguage();
    const QString asked = imposed.isEmpty() ? Preferences::chosenLanguage() : imposed;
    if (!asked.isEmpty())
        Words::chooseLanguage(asked);
    else
        Words::chooseLanguage(Words::systemLanguage(QLocale::system().name()));

    // Basic, not Fusion and not the native style: the client draws its own palette — a
    // light one and a dark one, both decided — and a style that paints its own controls
    // would fight it every time. Basic gets out of the way.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // Text drawn by the platform's own rasteriser and not from Qt's glyph atlas. At the
    // fractional scale of a laptop screen (1.3333) the atlas draws two identical lines of 46
    // logical pixels with a last row of anti-aliasing that is nearly invisible on one and dark
    // on the next — 23 or 24 physical pixels of ink for the same phrase, measured over fourteen
    // lines on a Wayland session; at 1.0 and 2.0 every line is identical, and so are they
    // here. A trial: it costs the text that is scaled while it animates some sharpness.
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);

    // A click on a `leaf://` link starts this program with the link as its argument. If a
    // Leaf is already open it is handed the link and this one leaves; otherwise this is the
    // first, and it opens on the link — and listens for the next.
    QString link;
    for (int i = 1; i < argc; ++i) {
        const QString argument = QString::fromLocal8Bit(argv[i]);
        if (argument.startsWith(QStringLiteral("leaf:"), Qt::CaseInsensitive)) {
            link = argument;
            break;
        }
    }
    if (!link.isEmpty() && Doorbell::ring(link)) {
        return 0;
    }
    Doorbell doorbell;
    // Not listened to under `--check-startup`: a smoke test must not take over the door of
    // the Leaf its runner has open.
    const bool listening = !checkStartup && doorbell.listen();

    QQmlApplicationEngine engine;
    Boot::run(engine, application, Boot::sessionBus(),
              listening ? &doorbell : nullptr, link);

    if (checkStartup) {
        return 0;
    }

    return QGuiApplication::exec();
}
