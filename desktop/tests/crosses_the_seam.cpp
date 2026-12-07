#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;

/// `main` sets the style before it ever calls `Boot::run` — deliberately kept out of
/// `Boot.h`, see its header comment — and the default style's `ApplicationWindow.qml`
/// pulls in a `QtQuick.Window` plugin this machine does not package. Set once, here, the
/// same way `main` sets it once, before the first `engine.load(...)` in the slots below.
void CrossesTheSeam::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    // Réglages › À propos asks GitHub for the latest release: never from a test.
    qputenv("LEAF_UPDATE_CHECK", "off");
    // The import queue keeps the sessions it could not let go of in `preferences`
    // (`imports/left`), keyed by server address. Every test here starts a `Pretend` on a
    // port the kernel hands out, and the kernel hands the same one out again soon after:
    // a session left by the import window test was dropped by the erasing test, whose
    // server heard a `DELETE` it never asked for — one run in ten, and never when the
    // test ran alone. Run without ctest's per-target HOME, the same file was the
    // developer's own. A directory of its own, emptied before each test, ends both.
    QVERIFY(m_settingsHome.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsHome.path());
    QQuickStyle::setStyle(u"Basic"_s);
    passItOn = qInstallMessageHandler(watchForLoops);
}


void CrossesTheSeam::cleanupTestCase() { qInstallMessageHandler(passItOn); }


void CrossesTheSeam::init()
{
    forgetLoops();
    QSettings(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s, u"preferences"_s).clear();
    // Never read the developer's real config or keyring when the shelf starts asking as
    // soon as its component completes. Port 1 refuses locally and deterministically.
    qputenv("LEAF_ADDRESS", QByteArrayLiteral("http://127.0.0.1:1"));
    qputenv("LEAF_KEY", QByteArrayLiteral("8f3a92c1d4e5b6a7"));
}


void CrossesTheSeam::cleanup()
{
    qunsetenv("LEAF_ADDRESS");
    qunsetenv("LEAF_KEY");
    // Every test, not one: whichever screen a test drew, it drew it properly — and
    // whatever gesture it made, the QML answered it without an error nobody would have
    // read.
    const QStringList seen = loopsSoFar();
    QVERIFY2(seen.isEmpty(), qPrintable(seen.join(u"\n"_s)));
}


void CrossesTheSeam::booting_loads_exactly_one_window()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QCOMPARE(window->title(), u"Leaf"_s);
}


void CrossesTheSeam::the_loader_opens_on_the_shelf_grid()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QCOMPARE(grid->property("columns").toInt(), 7);
}


/// What the server says has moved is asked for again where it is drawn, and nothing else is.
/// The loop itself is tested apart (`holds-the-changes`); this is the window's half of it —
/// which question each of the six words sends, so that a word wired to nothing, or to the
/// wrong thing, is a failure here and not a screen that stays old until somebody notices.
void CrossesTheSeam::what_the_server_says_moved_is_asked_for_again_where_it_is_drawn()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray json = QByteArrayLiteral("application/json");
    const QByteArray pageReply =
        aReply(200, json, aPage({aSeries(u"s1"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray nextReply = aReply(200, json, anOffer());
    const QByteArray filtersReply = aReply(200, json, someFilters());
    const QByteArray missing = aReply(404, json, "{\"error\":\"no such thing\"}");
    const QByteArray nothing = aReply(200, json, "[]");
    const QByteArray coverReply = aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [&](const QByteArray &request) {
        if (request.contains("/cover"))
            return coverReply;
        // An older server: the loop is not live and says nothing by itself, so that what is
        // asked below is asked by the words this test sends and by nothing else.
        if (request.startsWith("GET /changes"))
            return missing;
        if (request.startsWith("GET /next"))
            return nextReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return nothing;
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *changes = engine.singletonInstance<QObject *>(qmlTypeId("Leaf", 1, 0, "Changes"));
    QVERIFY(changes);
    const auto asked = [&](const char *line) { return int(pretend.heard.count(line)); };
    QTRY_VERIFY(asked("GET /series?") > 0);
    QTRY_VERIFY(asked("GET /next") > 0);
    QTRY_VERIFY(asked("GET /changes") > 0);
    QTest::qWait(600);

    // The catalogue: the wall and the band, which is what a scan's end asks for.
    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "catalogueMoved");
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /series?") > 0, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /next") > 0, 3000);

    // This profile's reading: the band, and how it reads.
    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "progressMoved");
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /next") > 0, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /profile/reading") > 0, 3000);

    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "profilesMoved");
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /profiles ") > 0, 3000);
    // And how this profile reads: another device may have chosen the backdrop.
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /profile/reading") > 0, 3000);

    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "librariesMoved");
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /libraries ") > 0, 3000);

    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "scanMoved");
    QTRY_VERIFY_WITH_TIMEOUT(asked("GET /scan ") > 0, 3000);

    // The devices are listed only where they are shown: nothing is asked for a list nobody
    // is looking at.
    pretend.heard.clear();
    QMetaObject::invokeMethod(changes, "devicesMoved");
    QTest::qWait(300);
    QCOMPARE(asked("GET /devices"), 0);
}


/// The first thing on every page stands `top` under the bar and `gutter` from the left,
/// at the smallest window and the one the screens were drawn for. On 23/10/2026 the shelf
/// was set beside the search and found the « Reprendre » card and the « Aperçu –
/// Séries – Fichiers » pills at different heights: measured, 16, 14, 9, 12 and 11 pixels
/// under the bar on five screens, three of them literals that did not follow the window.
void CrossesTheSeam::every_page_starts_at_the_same_place()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    bool offering = true;
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s1"_s, u"Assassination Classroom"_s, 21, true),
               aSeries(u"pd"_s, u"Parasite · Édition Deluxe"_s, 8, false)}));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray noOffer = aReply(200, QByteArrayLiteral("application/json"), "[]");
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    QJsonArray found;
    for (int number = 1; number <= 3; ++number)
        found << QJsonObject{{u"kind"_s, u"ENTRY"_s},
                             {u"id"_s, u"pd-v%1"_s.arg(number)},
                             {u"label"_s, u"Tome %1"_s.arg(number)},
                             {u"seriesId"_s, u"pd"_s},
                             {u"seriesName"_s, u"Parasite · Édition Deluxe"_s},
                             {u"entryId"_s, u"pd-v%1"_s.arg(number)},
                             {u"entryKind"_s, u"VOLUME"_s},
                             {u"entryNumber"_s, double(number)},
                             {u"entryPageCount"_s, 190}};
    const QByteArray hitsReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{{u"items"_s, found}, {u"total"_s, 3},
                                  {u"fileTotal"_s, 3}, {u"page"_s, 0}, {u"size"_s, 50}})
            .toJson(QJsonDocument::Compact));
    const QByteArray seriesReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(aSeries(u"s1"_s, u"Assassination Classroom"_s, 21, true))
            .toJson(QJsonDocument::Compact));
    const QByteArray nothing = aReply(200, QByteArrayLiteral("application/json"), "[]");
    const QByteArray coverReply = aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [&](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return offering ? nextReply : noOffer;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /search"))
            return hitsReply;
        if (request.startsWith("GET /series?"))
            return pageReply;
        if (request.startsWith("GET /series/s1 "))
            return seriesReply;
        if (request.startsWith("GET /series/s1/"))
            return request.contains("/cover") ? coverReply : nothing;
        return coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    auto *resume = engine.singletonInstance<QObject *>(qmlTypeId("Leaf", 1, 0, "Resume"));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(widths);
    QVERIFY(shelf);
    QVERIFY(resume);
    QVERIFY(navigation);
    auto *bar = window->findChild<QQuickItem *>(u"app-bar"_s);
    QVERIFY(bar);

    const QList<QSize> windows{{Widths::MinimumWindowWidth, Widths::MinimumWindowHeight},
                               {1280, 800}};
    const auto sizedTo = [&](QSize size) {
        window->resize(size);
        return QTest::qWaitFor([&] {
            return window->width() == size.width() && widths->window() == size.width();
        }) && aFrameDrawn(window);
    };
    // The one visible item of that name: the shelf and the search each draw a row of
    // filters, and only one of the two is on screen.
    const auto shown = [&](const QString &name) -> QQuickItem * {
        for (QQuickItem *one : itemsNamed(window->contentItem(), name)) {
            if (one->isVisible() && one->width() > 0)
                return one;
        }
        return nullptr;
    };
    const auto corner = [](QQuickItem *item) { return item->mapToScene(QPointF(0, 0)); };
    const auto under = [&] { return bar->mapToScene(QPointF(0, bar->height())).y(); };
    // Where the first block of every page stands, said once so every page is held to it.
    const auto startsRight = [&](const QString &page, QQuickItem *first) {
        QVERIFY2(first, qPrintable(page + u": nothing to measure"_s));
        const QPointF at = corner(first);
        QVERIFY2(qFuzzyCompare(at.y(), under() + widths->space()->top()),
                 qPrintable(u"%1 at %2: first block at bar + %3, not bar + %4"_s.arg(page)
                                .arg(window->width())
                                .arg(at.y() - under())
                                .arg(widths->space()->top())));
        QVERIFY2(qFuzzyCompare(at.x() + 1, widths->space()->gutter() + 1.0),
                 qPrintable(u"%1 at %2: left edge at %3, not %4"_s.arg(page)
                                .arg(window->width())
                                .arg(at.x())
                                .arg(widths->space()->gutter())));
    };

    // The shelf, with the band and then without it.
    QTRY_VERIFY(shown(u"resume-card"_s));
    QTRY_VERIFY(shown(u"filter-button"_s));
    for (const QSize size : windows) {
        QVERIFY(sizedTo(size));
        startsRight(u"shelf with the band"_s, shown(u"resume-card"_s));
        if (QTest::currentTestFailed())
            return;
    }
    offering = false;
    QVERIFY(QMetaObject::invokeMethod(resume, "reload"));
    QTRY_VERIFY(!shown(u"resume-card"_s));
    for (const QSize size : windows) {
        QVERIFY(sizedTo(size));
        startsRight(u"shelf"_s, shown(u"filter-button"_s));
        if (QTest::currentTestFailed())
            return;
    }

    // The search, on each of its three tabs: the tabs are its first block, and the
    // overview's heading stands at the same left edge as the covers under it.
    shelf->searchFor(u"p"_s);
    auto *workspace = window->findChild<QQuickItem *>(u"search-workspace"_s);
    QVERIFY(workspace);
    QTRY_VERIFY(workspace->isVisible());
    QTRY_VERIFY(shown(u"overview-series-heading"_s));
    for (int mode = 0; mode < 3; ++mode) {
        workspace->setProperty("mode", mode);
        for (const QSize size : windows) {
            QVERIFY(sizedTo(size));
            startsRight(u"search, tab %1"_s.arg(mode), shown(u"search-tab-overview"_s));
            if (QTest::currentTestFailed())
                return;
            if (mode == 0)
                QCOMPARE(corner(shown(u"overview-series-heading"_s)).x(),
                         qreal(widths->space()->gutter()));
        }
    }
    shelf->searchFor(QString());
    QTRY_VERIFY(!workspace->isVisible());

    // The series page: the way back is its first block, and the header comes right under
    // its strip. In the bar beside the name from 24/10/2026, it read as the application's
    // and not the page's (25/10/2026).
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"s1"_s}}));
    QTRY_VERIFY(shown(u"series-header"_s));
    for (const QSize size : windows) {
        QVERIFY(sizedTo(size));
        startsRight(u"series"_s, shown(u"back-button"_s));
        if (QTest::currentTestFailed())
            return;
        QQuickItem *strip = shown(u"series-strip"_s);
        QVERIFY(strip);
        QCOMPARE(corner(shown(u"series-header"_s)).y(),
                 strip->mapToScene(QPointF(0, strip->height())).y());
    }

    // The settings: the tabs on their strip, as the search's, with no rule under them
    // either — the one strip with a rule made the two pages two grammars. The first card
    // stands where the search's first heading does, right under the strip's own `block`,
    // at the same gutter — it stood at 28, twelve pixels in from every other page — and
    // the next card a `section` away, under it or beside it.
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));
    QTRY_VERIFY(shown(u"settings-tabs"_s));
    QTRY_VERIFY(shown(u"settings-appearance"_s) && shown(u"settings-connection"_s));
    for (const QSize size : windows) {
        QVERIFY(sizedTo(size));
        QQuickItem *tabs = shown(u"settings-tabs"_s);
        QVERIFY(tabs);
        startsRight(u"settings"_s, shown(u"back-button"_s));
        if (QTest::currentTestFailed())
            return;
        QQuickItem *first = shown(u"settings-appearance"_s);
        QQuickItem *next = shown(u"settings-connection"_s);
        QVERIFY(first);
        QVERIFY(next);
        const qreal strip = tabs->mapToScene(QPointF(0, tabs->height())).y();
        QCOMPARE(corner(first).x(), qreal(widths->space()->gutter()));
        QCOMPARE(corner(first).y(), strip);
        const int section = widths->space()->section();
        // The language stands under the appearance, and the reader's habits under the
        // language, in the same column.
        QQuickItem *language = shown(u"settings-language"_s);
        QQuickItem *habits = shown(u"settings-reader-defaults"_s);
        QVERIFY(language);
        QVERIFY(habits);
        QCOMPARE(corner(language).y(), corner(first).y() + first->height() + section);
        QCOMPARE(corner(habits).y(), corner(language).y() + language->height() + section);
        if (corner(next).x() > corner(first).x())
            QCOMPARE(corner(next).x(), corner(first).x() + first->width() + section);
        else
            QCOMPARE(corner(next).y(), corner(habits).y() + habits->height() + section);
    }
}


/// The way back is the page's, and at the same place on the two pages that have one: the
/// head of the page's strip, at the gutter, `top` under the bar — before the settings'
/// tabs, alone above the series header — and nowhere on the shelf. It stood at two heights
/// in two pages (spacing audit, 23/10/2026), then in the bar beside the name, where it read
/// as the application's and not the page's (25/10/2026).
void CrossesTheSeam::the_way_back_leads_the_page_and_not_the_bar()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"s1"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray seriesReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(aSeries(u"s1"_s, u"Assassination Classroom"_s, 21, true))
            .toJson(QJsonDocument::Compact));
    const QByteArray nothing = aReply(200, QByteArrayLiteral("application/json"), "[]");
    const QByteArray coverReply = aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [&](const QByteArray &request) {
        if (request.startsWith("GET /series?"))
            return pageReply;
        if (request.startsWith("GET /series/s1 "))
            return seriesReply;
        if (request.startsWith("GET /series/s1/"))
            return request.contains("/cover") ? coverReply : nothing;
        if (request.startsWith("GET /next") || request.startsWith("GET /filters"))
            return nothing;
        return coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(widths);
    QVERIFY(navigation);
    auto *bar = window->findChild<QQuickItem *>(u"app-bar"_s);
    auto *brand = window->findChild<QQuickItem *>(u"leaf-brand"_s);
    QVERIFY(bar);
    QVERIFY(brand);

    // The one shown button of that name, and never one of the bar's.
    const auto theBack = [&]() -> QQuickItem * {
        QQuickItem *found = nullptr;
        for (QQuickItem *one : itemsNamed(window->contentItem(), u"back-button"_s)) {
            if (bar->isAncestorOf(one))
                return nullptr;
            if (one->isVisible()) {
                if (found)
                    return nullptr;
                found = one;
            }
        }
        return found;
    };
    const auto leadsThePage = [&](const QString &page) {
        QQuickItem *back = nullptr;
        QTRY_VERIFY2((back = theBack()),
                     qPrintable(page + u": not one way back shown, outside the bar"_s));
        const qreal under = bar->mapToScene(QPointF(0, bar->height())).y();
        QTRY_COMPARE(back->mapToScene(QPointF(0, 0)).x(), qreal(widths->space()->gutter()));
        QTRY_COMPARE(back->mapToScene(QPointF(0, 0)).y(), under + widths->space()->top());
        QVERIFY(back->mapToScene(QPointF(0, 0)).x()
                > brand->mapToScene(QPointF(0, 0)).x() - 1);
        QCOMPARE(back->property("label").toString(), navigation->backLabel());
    };

    QVERIFY2(!theBack(), "the shelf has a way back to nowhere");

    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"s1"_s}}));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-header"_s));
    leadsThePage(u"series"_s);
    if (QTest::currentTestFailed())
        return;
    QVERIFY(QMetaObject::invokeMethod(theBack(), "triggered"));
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QTRY_VERIFY(!theBack());

    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"settings-tabs"_s));
    leadsThePage(u"settings"_s);
    if (QTest::currentTestFailed())
        return;
    // Before the tabs, on their line.
    QQuickItem *general = itemNamed(window->contentItem(), u"settings-tab-general"_s);
    QVERIFY(general);
    QVERIFY(general->mapToScene(QPointF(0, 0)).x()
            >= theBack()->mapToScene(QPointF(theBack()->width(), 0)).x());
    QVERIFY(QMetaObject::invokeMethod(theBack(), "triggered"));
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QTRY_VERIFY(!theBack());
}


/// The medium band changes from four columns to five without crossing one of its own
/// edges. This reaches through the window, Widths and the QML binding in one assertion.
void CrossesTheSeam::the_grid_follows_all_three_width_rules()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);

    // The window's own minimum lifted, on purpose: since 23/10/2026 nothing goes under
    // 800, and this is about the binding carrying all three rules, the narrow one with
    // them, from the window to the grid.
    window->setMinimumSize(QSize(0, 0));
    window->setWidth(800);
    QTRY_COMPARE(grid->property("columns").toInt(), 5);
    window->setWidth(700);
    QTRY_COMPARE(grid->property("columns").toInt(), 4);
    window->setWidth(500);
    QTRY_COMPARE(grid->property("columns").toInt(), 2);
}


/// The smallest window there is, decided on 23/10/2026: under 800 × 560 the
/// series page showed no volume at all. Declared by the window from the numbers the tests
/// read, and its height fed to Widths as its width is. The window manager is what holds a
/// window to its minimum, and Xvfb runs none — a resize under it here would go through —
/// so what is asserted is what the window tells it.
void CrossesTheSeam::the_window_never_goes_under_800_by_560()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });
    QCOMPARE(window->minimumSize(),
             QSize(Widths::MinimumWindowWidth, Widths::MinimumWindowHeight));
    QCOMPARE(window->minimumSize(), QSize(800, 560));

    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    QTRY_COMPARE(widths->height(), window->height());
    QCOMPARE(widths->systemText(), 1.0);

    window->resize(1000, 600);
    QTRY_COMPARE(widths->height(), 600);
    QVERIFY(widths->property("short").toBool());
    window->resize(1000, 800);
    QTRY_COMPARE(widths->height(), 800);
    QVERIFY(!widths->property("short").toBool());
}


/// Without a portal to ask, the text size is 1 on any desktop but Plasma, which says it
/// through its font; with one, a change in the desktop's settings lands live. Read on the
/// bus it is handed, so a test never reads the text size of whoever ran it.
void CrossesTheSeam::the_desktops_text_size_is_read_where_the_desktop_keeps_it()
{
    DesktopText gnome(nowhere(), "ubuntu:GNOME");
    QCOMPARE(gnome.factor(), 1.0);

    const QFont was = QGuiApplication::font();
    const auto putBack = qScopeGuard([&] { QGuiApplication::setFont(was); });
    QFont larger = was;
    larger.setPointSizeF(12.5);
    QGuiApplication::setFont(larger);
    DesktopText plasma(nowhere(), "KDE");
    QCOMPARE(plasma.factor(), 1.25);
    QSignalSpy said(&plasma, &SystemText::changed);
    larger.setPointSizeF(15);
    QGuiApplication::setFont(larger);
    QTRY_COMPARE(said.count(), 1);
    QCOMPARE(plasma.factor(), 1.5);
    // Elsewhere, the font is not a text size: GNOME's is 11 pt whatever its setting.
    DesktopText elsewhere(nowhere(), "sway");
    QCOMPARE(elsewhere.factor(), 1.0);

    // The portal's signal: only its own setting moves the size, unwrapped however deep.
    QSignalSpy moved(&gnome, &SystemText::changed);
    const auto setting = [&](const QString &space, const QString &key, const QVariant &v) {
        QVERIFY(QMetaObject::invokeMethod(&gnome, "settingChanged", Q_ARG(QString, space),
                                          Q_ARG(QString, key),
                                          Q_ARG(QDBusVariant, QDBusVariant(v))));
    };
    setting(u"org.gnome.desktop.interface"_s, u"cursor-size"_s, 32.0);
    setting(u"org.gnome.desktop.a11y"_s, u"text-scaling-factor"_s, 2.0);
    QCOMPARE(moved.count(), 0);
    setting(u"org.gnome.desktop.interface"_s, u"text-scaling-factor"_s, 1.25);
    QCOMPARE(moved.count(), 1);
    QCOMPARE(gnome.factor(), 1.25);
    setting(u"org.gnome.desktop.interface"_s, u"text-scaling-factor"_s,
            QVariant::fromValue(QDBusVariant(1.5)));
    QCOMPARE(gnome.factor(), 1.5);
    setting(u"org.gnome.desktop.interface"_s, u"text-scaling-factor"_s, u"large"_s);
    QCOMPARE(gnome.factor(), 1.5);
    QCOMPARE(DesktopText::numberIn(QVariant()), 0.0);
}


/// The view, not hand-written visibility code, decides which covers live. One cell of
/// cache is one extra row; beyond it the delegate — and its Image request — is gone.
void CrossesTheSeam::the_grid_keeps_one_extra_row_and_takes_keyboard_focus()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);

    const qreal cellHeight = grid->property("cellHeight").toReal();
    QVERIFY(cellHeight > 0);
    QCOMPARE(grid->property("cacheBuffer").toReal(), cellHeight);
    QVERIFY(!grid->property("reuseItems").toBool());

    grid->forceActiveFocus();
    QTRY_VERIFY(grid->hasActiveFocus());
}


/// A series taken off the disk does not vanish: its tile stays on the shelf under a garnet
/// veil while it tilts and falls, and goes at 800 ms. « Instantané » is the one setting
/// that takes it away at once.
void CrossesTheSeam::an_erased_tile_stays_to_leave_and_goes_at_once_when_motion_is_instant()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"dn"_s, u"Death Note"_s, 7, false),
               aSeries(u"kq"_s, u"Koro Quest"_s, 5, false)}));
    const QByteArray coverReply = aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, coverReply](const QByteArray &request) {
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    pretend.answerFor = seatedAsPrincipal(pretend.answerFor);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(shelf);
    QVERIFY(preferences);
    QTRY_COMPARE(shelf->count(), 2);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);

    // The preference outlives the test (it is kept on disk, in the test's own home): left on
    // « Instant », every test after this one ran without motion, and the reader's slide and
    // fade were asked of a screen that had been told to cut — they failed in the whole
    // suite and passed alone.
    const auto restoreMotion =
        qScopeGuard([=] { preferences->chooseMotion(Preferences::Motion::Slide); });
    preferences->chooseMotion(Preferences::Motion::Slide);
    QTRY_VERIFY(itemNamed(grid, u"tile-dn"_s));
    shelf->forget(u"dn"_s);
    // Still in the model, drawn and veiled, a moment after it is told to leave: its row
    // goes when its tile has tilted and fallen, not before.
    QTest::qWait(100);
    QCOMPARE(shelf->count(), 2);
    QQuickItem *leaving = itemNamed(grid, u"tile-dn"_s);
    QVERIFY(leaving);
    auto *veil = itemNamed(leaving, u"erasing-veil-dn"_s);
    QVERIFY(veil);
    QVERIFY(veil->isVisible());
    // Its row goes at 570 ms, and the tile with it once it has faded, at 800.
    QTRY_COMPARE_WITH_TIMEOUT(shelf->count(), 1, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!itemNamed(grid, u"tile-dn"_s), 3000);

    // Instant: nothing waits.
    preferences->chooseMotion(Preferences::Motion::Instant);
    shelf->forget(u"kq"_s);
    QTest::qWait(50);
    QVERIFY(!itemNamed(grid, u"tile-kq"_s));
}


void CrossesTheSeam::a_page_becomes_worded_tiles_with_the_mark_and_focus_the_artifact_draws()
{
    const RestoresThePalette restoreOnExit;
    QPalette day = QGuiApplication::palette();
    day.setColor(QPalette::Window, Qt::white);
    QGuiApplication::setPalette(day);

    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({
            aSeries(u"dn"_s, u"Death Note · Black Edition"_s, 7, true),
            aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false),
            aSeries(u"kq"_s, u"Koro Quest"_s, 5, false),
        }));
    const QByteArray coverBody = aCover();
    QVERIFY(!coverBody.isEmpty());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), coverBody);
    pretend.answerFor = [pageReply, coverReply](const QByteArray &request) {
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    pretend.answerFor = seatedAsPrincipal(pretend.answerFor);
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    QTRY_COMPARE(shelf->count(), 3);

    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 3);
    QTRY_VERIFY(grid->property("activeFocusOnTab").toBool());

    QQuickItem *reading = nullptr;
    QTRY_VERIFY((reading = itemNamed(grid, u"tile-dn"_s)));
    auto *cover = itemNamed(reading, u"cover-frame-dn"_s);
    auto *title = itemNamed(reading, u"title-dn"_s);
    auto *volumes = itemNamed(reading, u"volumes-dn"_s);
    auto *mark = itemNamed(reading, u"in-progress-dn"_s);
    auto *ring = itemNamed(reading, u"focus-dn"_s);
    auto *shadow = itemNamed(reading, u"cover-shadow-dn"_s);
    auto *clipped = itemNamed(reading, u"clipped-cover-dn"_s);
    auto *coverImage = itemNamed(reading, u"cover-dn"_s);
    QVERIFY(cover);
    QVERIFY(title);
    QVERIFY(volumes);
    QVERIFY(mark);
    QVERIFY(ring);
    QVERIFY(shadow);
    QVERIFY(clipped);
    QVERIFY(coverImage);

    QVERIFY(cover->width() >= Widths::MinimumCoverWidth);
    QCOMPARE(cover->height(), cover->width() * 1.5);
    QCOMPARE(clipped->property("radius").toInt(), Theme().coverRadius());
    QCOMPARE(shadow->width(), cover->width() + 32);
    QCOMPARE(shadow->height(), cover->height() + 32);
    QVERIFY(shadow->property("source").toString().endsWith(
        u"assets/cover-shadow-light.png"_s));
    QCOMPARE(title->property("text").toString(), u"Death Note · Black Edition"_s);
    const QFont titleFont = title->property("font").value<QFont>();
    QCOMPARE(titleFont.family(), Theme().displayFamily());
    // A title drawn at 16 for a window of 1280, shrunk for this one of 1100 and never
    // grown past 16: the window's rule for words since 23/10/2026.
    QCOMPARE(titleFont.pixelSize(), Scale::titleFor(16, Widths::controlsFor(1100)));
    QCOMPARE(titleFont.weight(), QFont::DemiBold);
    QCOMPARE(title->property("maximumLineCount").toInt(), 2);
    QCOMPARE(volumes->property("text").toString(), u"7 tomes"_s);
    const QFont volumesFont = volumes->property("font").value<QFont>();
    QCOMPARE(volumesFont.family(), Theme().textFamily());
    QCOMPARE(volumesFont.pixelSize(), Scale::captionFor(14, Widths::controlsFor(1100)));
    QVERIFY(mark->isVisible());
    QVERIFY(!itemNamed(reading, u"finished-dn"_s)->isVisible());

    auto *finished = itemNamed(grid, u"tile-ac"_s);
    QVERIFY(finished);
    auto *finishedMark = itemNamed(finished, u"in-progress-ac"_s);
    auto *finishedCover = itemNamed(finished, u"cover-frame-ac"_s);
    auto *finishedRing = itemNamed(finished, u"focus-ac"_s);
    QVERIFY(finishedMark);
    QVERIFY(finishedCover);
    QVERIFY(finishedRing);
    // Full, and checked: a finished series used to carry nothing at all, and read exactly
    // like the one beside it that nobody has opened.
    QVERIFY(finishedMark->isVisible());
    QCOMPARE(itemNamed(finished, u"read-so-far-ac"_s)->width(), finishedMark->width());
    QVERIFY(itemNamed(finished, u"finished-ac"_s)->isVisible());

    auto *queued = itemNamed(grid, u"tile-kq"_s);
    QVERIFY(queued);
    auto *queuedCover = itemNamed(queued, u"cover-frame-kq"_s);
    auto *queuedRing = itemNamed(queued, u"focus-kq"_s);
    QVERIFY(queuedCover);
    QVERIFY(queuedRing);

    QTRY_COMPARE(coverImage->property("status").toInt(), 1);
    const auto sampled = [window](const QPointF &point) {
        const QImage rendered = window->grabWindow();
        if (rendered.isNull())
            return QColor();
        const qreal xScale = rendered.width() / qreal(window->width());
        const qreal yScale = rendered.height() / qreal(window->height());
        return rendered.pixelColor(qRound(point.x() * xScale),
                                   qRound(point.y() * yScale));
    };
    const QPointF coverMiddlePoint =
        cover->mapToScene(QPointF(cover->width() / 2, cover->height() / 2));
    QTRY_COMPARE(sampled(coverMiddlePoint), QColor(u"#2B3550"_s));
    const QColor coverMiddle = sampled(coverMiddlePoint);
    QVERIFY(sampled(cover->mapToScene(QPointF(1, 1))) != coverMiddle);

    QTest::mouseMove(window, QPoint(window->width() - 2, window->height() - 2), 20);
    QTRY_VERIFY(!ring->isVisible());
    QTRY_VERIFY(!finishedRing->isVisible());
    const auto centreOf = [](QQuickItem *item) {
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    };
    const auto visibleRingCount = [ring, finishedRing, queuedRing] {
        return int(ring->isVisible()) + int(finishedRing->isVisible())
               + int(queuedRing->isVisible());
    };

    QTest::mouseMove(window, centreOf(cover), 20);
    QTRY_VERIFY(ring->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    // The pointer paints; it does not anchor, and it does not take the focus either —
    // hovering used to do both, so crossing the shelf with the mouse emptied the search
    // field of its focus in the middle of a word. The keyboard takes the shelf when it is
    // given it, and enters at the first cover even though the pointer is over that same
    // one. Then Right continues from where the keyboard stands.
    grid->forceActiveFocus(Qt::TabFocusReason);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);
    QTRY_VERIFY(ring->isVisible());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 1);
    QTRY_VERIFY(finishedRing->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    // Moving the pointer takes the same cursor over; the next key starts there.
    QTest::mouseMove(window, centreOf(queuedCover), 20);
    QTRY_VERIFY(!finishedRing->isVisible());
    QTRY_VERIFY(queuedRing->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    // Leaving a temporary hover returns to the keyboard anchor. The pointer cannot
    // leave an invisible index behind from which a later key would unexpectedly start.
    QTest::mouseMove(window, QPoint(window->width() - 2, window->height() - 2), 20);
    QTRY_COMPARE(visibleRingCount(), 0);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 1);

    // And a key continues from where the keyboard stands, not from under the pointer: the
    // third cover is hovered, Left goes to the first — the one beside the second.
    QTest::mouseMove(window, centreOf(queuedCover), 20);
    QTRY_VERIFY(queuedRing->isVisible());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);
    QTRY_VERIFY(ring->isVisible());
    QTRY_VERIFY(!queuedRing->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    // A click away clears both the visible emphasis and its stale position. The first
    // arrow and Tab then enter the application's focus order at its first participant.
    QTest::mouseMove(window, QPoint(window->width() - 2, window->height() - 2), 20);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      QPoint(window->width() - 2, window->height() - 2));
    QTRY_COMPARE(visibleRingCount(), 0);
    QCOMPARE(grid->property("currentIndex").toInt(), -1);

    auto *searchField = window->findChild<QQuickItem *>(u"search-field"_s);
    auto *filterButton = window->findChild<QQuickItem *>(u"filter-button"_s);
    auto *importButton = window->findChild<QQuickItem *>(u"import-button"_s);
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    auto *settingsButton = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(searchField);
    QVERIFY(filterButton);
    QVERIFY(sortButton);
    QVERIFY(settingsButton);

    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QCOMPARE(grid->property("currentIndex").toInt(), -1);
    // The import took the slot the filter left when it went down to the pills.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(importButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(sortButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(settingsButton->hasActiveFocus());
    // Who reads, last in the bar, after the gear.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"profile-square"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);
    QTRY_VERIFY(ring->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      QPoint(window->width() - 2, window->height() - 2));
    QTRY_COMPARE(visibleRingCount(), 0);
    QCOMPARE(grid->property("currentIndex").toInt(), -1);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);
    QTRY_VERIFY(ring->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 1);
    QTRY_VERIFY(!ring->isVisible());
    QTRY_VERIFY(finishedRing->isVisible());
    QTRY_COMPARE(visibleRingCount(), 1);

    QAccessibleInterface *accessible = QAccessible::queryAccessibleInterface(reading);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), u"Death Note · Black Edition"_s);
    QCOMPARE(accessible->text(QAccessible::Description), u"7 tomes"_s);
    auto *finishedAccessible = QAccessible::queryAccessibleInterface(finished);
    QVERIFY(finishedAccessible);
    QTRY_VERIFY(finishedAccessible->state().focusable);
    QTRY_VERIFY(finishedAccessible->state().focused);
    QVERIFY(!accessible->state().focused);

    // The bar is now the next page region. Crossing the grid boundary reaches its first
    // participant, and coming back enters the shelf through its last cover.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 2);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QCOMPARE(grid->property("currentIndex").toInt(), -1);
    QTest::keyClick(window, Qt::Key_Backtab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 2);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 2);

    // An item added to the tree is no longer part of the page's order: that order is
    // stated by the page — bar, band, row, covers, and round — rather than read from the
    // item tree, which cannot express it. What still holds is that a focus change caused
    // from outside the shelf clears the position the shelf was keeping.
    auto *page = window->findChild<QQuickItem *>(u"page-navigation-root"_s);
    auto *navigationStart = window->findChild<QQuickItem *>(u"navigation-start"_s);
    QVERIFY(page);
    QVERIFY(navigationStart);
    auto *elsewhere = new QQuickItem(page);
    elsewhere->setParentItem(page);
    elsewhere->setActiveFocusOnTab(true);
    elsewhere->setSize(QSizeF(1, 1));

    elsewhere->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_COMPARE(visibleRingCount(), 0);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), -1);

    // Once the page itself has been reset, direction no longer changes the entry point:
    // Left, Up and Backtab all restart at the first participant, just like Right and Tab.
    const QPoint blank(window->width() - 2, window->height() - 2);
    const auto resetAndPress =
        [window, grid, navigationStart, searchField, blank](int key) {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, blank);
        QTRY_COMPARE(grid->property("currentIndex").toInt(), -1);
        QTRY_VERIFY(navigationStart->hasActiveFocus());
        QTest::keyClick(window, static_cast<Qt::Key>(key));
        QTRY_VERIFY(searchField->hasActiveFocus());
        QTRY_COMPARE(grid->property("currentIndex").toInt(), -1);
    };
    resetAndPress(Qt::Key_Left);
    resetAndPress(Qt::Key_Up);
    resetAndPress(Qt::Key_Backtab);

    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    theme->setDark(true);
    QTRY_VERIFY(shadow->property("source").toString().endsWith(
        u"assets/cover-shadow-dark.png"_s));
}


/// The band the design puts above the grid, with the wording and the elevation it draws.
/// Every string here was settled in C++ — this asserts the QML shows those and not others.
/// The series page, against the real engine: a header that words itself, and a list whose
/// lines come from two answers married in C++.
///
/// Headless tests settle what each model holds; this settles that the screen the reader
/// opens is made of it. A `.qml` file that stopped binding a role would pass every one of
/// them and draw nothing here.
void CrossesTheSeam::a_series_opens_on_a_page_that_words_its_header_and_its_volumes()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));

    const QByteArray one = QJsonDocument(QJsonObject{
        {u"id"_s, u"albums"_s},
        {u"workId"_s, u"elfes"_s},
        {u"name"_s, u"Terres d'Arran · Elfes"_s},
        {u"universe"_s, u"Terres d'Arran"_s},
        {u"work"_s, u"Elfes"_s},
        {u"edition"_s, u"Albums"_s},
        {u"publisher"_s, u"Soleil"_s},
        {u"medium"_s, u"bd"_s},
        {u"ownedVolumes"_s, 2},
        {u"entryCount"_s, 2},
        {u"chapterCount"_s, 0},
        {u"arcCount"_s, 0},
        {u"summary"_s, u"Cinq peuples elfiques."_s},
        {u"genres"_s, QJsonArray{u"Fantasy"_s, u"Heroic Fantasy"_s}},
    }).toJson(QJsonDocument::Compact);

    const QByteArray files = QJsonDocument(QJsonArray{
        QJsonObject{{u"id"_s, u"v1"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 1},
                    {u"title"_s, u"Le Crystal"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T1.cbz"_s}, {u"size"_s, 1}},
        QJsonObject{{u"id"_s, u"v2"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 2},
                    {u"title"_s, u"L'Honneur"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T2.cbz"_s}, {u"size"_s, 1}},
    }).toJson(QJsonDocument::Compact);

    const QByteArray states = QJsonDocument(QJsonArray{
        QJsonObject{{u"entryId"_s, u"v1"_s}, {u"page"_s, 53}, {u"pageCount"_s, 54},
                    {u"finished"_s, true}},
    }).toJson(QJsonDocument::Compact);

    const QByteArray shelf = QJsonDocument(QJsonObject{
        {u"items"_s, QJsonArray{}}, {u"total"_s, 0}, {u"page"_s, 0}, {u"size"_s, 0},
    }).toJson(QJsonDocument::Compact);

    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    // Counted, for the assertion at the end of this test: the band that offers to resume
    // is drawn on the shelf *and* on this page, and only one of the two is built once.
    auto resumeAsked = std::make_shared<int>(0);
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /next")) {
            ++*resumeAsked;
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        }
        if (request.contains("/entries "))
            return reply(files);
        if (request.contains("/progress "))
            return reply(states);
        if (request.contains("/cover"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.startsWith("GET /series/"))
            return reply(one);
        return reply(shelf);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));

    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QVERIFY(itemNamed(page, u"series-header"_s));
    QVERIFY(itemNamed(page, u"series-tabs"_s));
    // The edition has a name, so the level below the work is drawn — and the universe
    // above it is a link and not a title.
    QVERIFY(itemNamed(page, u"series-universe"_s));

    // The shell points the page, and the list follows once the page knows its gaps.
    auto *page_ = engine.singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    QVERIFY(page_);
    QTRY_VERIFY(page_->available());
    auto *volumes =
        engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QVERIFY(volumes);
    QTRY_COMPARE(volumes->count(), 2);
    // The count is not the end of the loading. The files and what has been read of them
    // are two requests, and the rows are drawn the moment the first lands — carrying « non
    // lu », which is true until the second one does. Read at `count`, the mark was right
    // for as long as this page made three requests and wrong the day it made four.
    QTRY_VERIFY(!volumes->loading());

    // The shelf's band asked once, at startup. This page's band must not ask again: the
    // Loader rebuilds this screen every time a series is opened, so a band fetching on
    // creation fetches once per series opened — which is the trap `Main.qml` names for
    // the page itself, walked into by a band nobody counted as a page.
    QVERIFY2(*resumeAsked <= 1,
             qPrintable(u"the resume state was asked for %1 times"_s.arg(*resumeAsked)));

    // Two answers, married: the first volume is finished and the second was never opened.
    QQuickItem *first = nullptr;
    QTRY_VERIFY((first = itemNamed(page, u"volume-v1"_s)));
    QVERIFY(itemNamed(page, u"volume-v2"_s));
    QCOMPARE(first->property("state").toInt(), 2);
    QCOMPARE(first->property("number").toString(), u"1"_s);
    QCOMPARE(first->property("title").toString(), u"Le Crystal"_s);
    QCOMPARE(first->property("pages").toString(), u"54 p."_s);

    // The page has a way out, and it is a button before it is a shortcut: Escape works
    // and always did, but a page whose only exit is a key nobody is told about is a page
    // with no exit. It names where it goes, not where you are. It is the bar's, right of
    // the name, since the series page gave up its row of 46 pixels.
    QQuickItem *back = nullptr;
    QTRY_VERIFY((back = itemNamed(window->contentItem(), u"back-button"_s)));
    QVERIFY(back->isVisible());
    QCOMPARE(back->property("label").toString(), navigation->backLabel());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      back->mapToItem(window->contentItem(),
                                      QPointF(back->width() / 2.0, back->height() / 2.0))
                          .toPoint());
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);

    // And Escape leaves it too, whatever happened before it. The window has to hold the
    // keyboard for that: a shortcut nobody is focused on is a shortcut nobody fires.
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);

    // A genre goes where the universe goes: to the shelf, narrowed to it. Pressed in the
    // header, the one place a series draws its genres.
    auto *shelfModel = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelfModel);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    QQuickItem *header = nullptr;
    QQuickItem *genre = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s))
                && (header = itemNamed(page, u"series-header"_s))
                && (genre = itemNamed(header, u"genre-Heroic Fantasy"_s))
                && genre->isVisible() && genre->width() > 0);
    pretend.heard.clear();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      genre->mapToItem(window->contentItem(),
                                       QPointF(genre->width() / 2.0, genre->height() / 2.0))
                          .toPoint());
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QCOMPARE(shelfModel->narrowing().value(u"genre"_s).toStringList(),
             QStringList{u"Heroic Fantasy"_s});
    QTRY_VERIFY(pretend.heard.contains("genre=Heroic%20Fantasy"));

    // The gear is the application's, not the shelf's: it stays on a series page and
    // takes you to the settings, and back from there is back to the series.
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    auto *settings = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(settings);
    QTRY_VERIFY(settings->isVisible());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      settings->mapToItem(window->contentItem(),
                                          QPointF(settings->width() / 2.0,
                                                  settings->height() / 2.0))
                          .toPoint());
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Settings);
    QTRY_VERIFY(!settings->isVisible());
    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// The two things this page does that no other screen does: it cuts its list where an arc
/// begins, and its last tab is a way out of the series — the editions of the work, and the
/// universe walked in the order a file declares.
void CrossesTheSeam::a_series_cuts_its_list_at_an_arc_and_says_where_to_go_from_there()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));

    const auto aWork = [](const QString &id, const QString &edition, const QString &work,
                          int volumes) {
        return QJsonObject{{u"id"_s, id},
                           {u"workId"_s, u"w-"_s + work.toLower()},
                           {u"name"_s, u"Terres d'Arran · "_s + work},
                           {u"universe"_s, u"Terres d'Arran"_s},
                           {u"universeId"_s, u"u-arran"_s},
                           {u"work"_s, work},
                           {u"edition"_s, edition},
                           {u"medium"_s, u"bd"_s},
                           {u"ownedVolumes"_s, volumes},
                           {u"entryCount"_s, volumes},
                           {u"chapterCount"_s, 0},
                           {u"arcCount"_s, 1}};
    };
    const auto shelfOf = [](const QJsonArray &rows) {
        return QJsonDocument(QJsonObject{{u"items"_s, rows},
                                         {u"total"_s, rows.size()},
                                         {u"page"_s, 0},
                                         {u"size"_s, rows.size()}})
            .toJson(QJsonDocument::Compact);
    };

    const QByteArray one = QJsonDocument(aWork(u"albums"_s, u"Albums"_s, u"Elfes"_s, 2))
                               .toJson(QJsonDocument::Compact);
    const QByteArray editions =
        shelfOf({aWork(u"albums"_s, u"Albums"_s, u"Elfes"_s, 2),
                 aWork(u"integrale"_s, u"Intégrale"_s, u"Elfes"_s, 1)});
    const QByteArray universe = shelfOf({aWork(u"albums"_s, u"Albums"_s, u"Elfes"_s, 2),
                                         aWork(u"nains"_s, QString(), u"Nains"_s, 26)});
    const QByteArray universes =
        QJsonDocument(QJsonArray{QJsonObject{{u"id"_s, u"u-arran"_s},
                                             {u"name"_s, u"Terres d'Arran"_s},
                                             {u"orderCount"_s, 1}}})
            .toJson(QJsonDocument::Compact);
    const auto aStep = [](const QString &work, const QString &seriesId, double from,
                          double to) {
        QJsonObject step{{u"workId"_s, u"w-"_s + work.toLower()}, {u"work"_s, work}};
        if (!seriesId.isEmpty()) {
            step[u"unit"_s] = u"VOLUME"_s;
            step[u"seriesId"_s] = seriesId;
            step[u"series"_s] = seriesId;
            step[u"from"_s] = from;
            step[u"to"_s] = to;
        }
        return step;
    };
    // The same work twice, which is the whole reason an order is not a sorted list.
    const QByteArray ways =
        QJsonDocument(QJsonArray{
                          QJsonObject{{u"id"_s, u"chrono"_s},
                                      {u"name"_s, u"Chronologique"_s},
                                      {u"default"_s, true},
                                      {u"steps"_s,
                                       QJsonArray{aStep(u"Elfes"_s, u"albums"_s, 1, 1),
                                                  aStep(u"Nains"_s, QString(), 0, 0),
                                                  aStep(u"Elfes"_s, u"albums"_s, 2, 2)}}}})
            .toJson(QJsonDocument::Compact);

    const QByteArray files = QJsonDocument(QJsonArray{
        QJsonObject{{u"id"_s, u"v1"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 1},
                    {u"title"_s, u"Le Crystal"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T1.cbz"_s}, {u"size"_s, 1}},
        QJsonObject{{u"id"_s, u"v2"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 2},
                    {u"title"_s, u"L'Honneur"_s}, {u"pageCount"_s, 54},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"T2.cbz"_s}, {u"size"_s, 1}},
    }).toJson(QJsonDocument::Compact);
    // The second volume is open, which is what puts « ici » on the second step and not on
    // the first: two stretches of one work, one reader.
    const QByteArray states = QJsonDocument(QJsonArray{
        QJsonObject{{u"entryId"_s, u"v1"_s}, {u"page"_s, 54}, {u"pageCount"_s, 54},
                    {u"finished"_s, true}},
        QJsonObject{{u"entryId"_s, u"v2"_s}, {u"page"_s, 12}, {u"pageCount"_s, 54},
                    {u"finished"_s, false}},
    }).toJson(QJsonDocument::Compact);
    const QByteArray arcs = QJsonDocument(QJsonArray{
        QJsonObject{{u"id"_s, u"a2"_s}, {u"name"_s, u"La Guerre"_s},
                    {u"unit"_s, u"VOLUME"_s}, {u"from"_s, 2}, {u"to"_s, 2},
                    {u"position"_s, 1}},
    }).toJson(QJsonDocument::Compact);

    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.contains("/entries "))
            return reply(files);
        if (request.contains("/progress "))
            return reply(states);
        if (request.contains("/arcs "))
            return reply(arcs);
        if (request.contains("/orders "))
            return reply(ways);
        if (request.contains("GET /universes"))
            return reply(universes);
        if (request.contains("/cover"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.contains("universe="))
            return reply(universe);
        if (request.startsWith("GET /series/"))
            return reply(one);
        return reply(editions);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));

    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));

    // The list is cut where the arc begins: a separator between the two volumes, named
    // and carrying its range — and the volume it begins on is still drawn. Looked up
    // again at each try rather than held: every answer rebuilds the list, and a delegate
    // kept across one is a pointer to an item that has been destroyed.
    const auto separatorRange = [&] {
        const QQuickItem *row = itemNamed(page, u"arc-La Guerre"_s);
        return row == nullptr ? QString() : row->property("range").toString();
    };
    QTRY_COMPARE(separatorRange(), u"tome 2"_s);
    QVERIFY(itemNamed(page, u"volume-v1"_s));
    QVERIFY(itemNamed(page, u"volume-v2"_s));

    auto *page_ =
        engine.singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    auto *volumes =
        engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QVERIFY(page_);
    QVERIFY(volumes);

    // Changing edition, made as a reader makes it: the pill, then the other edition.
    // It is the one gesture that tears down the list it was made in — the row handling
    // the tap is rebuilt by what the tap does — and the menu stayed open over the
    // edition it had just switched to, with a `TypeError` per click in the terminal.
    //
    // Pressed once the line it sits on is laid out. The pill is drawn as soon as the
    // editions are known and the edition's own name, to its left, comes with the page a
    // moment later: on a loaded machine the name landed between measuring the pill and
    // pressing it, pushed it sixty pixels right, and the press fell beside it.
    QQuickItem *pill = nullptr;
    const auto laidOut = [&] {
        pill = itemNamed(page, u"edition-switch"_s);
        if (pill == nullptr || page_->loading() || page_->edition().isEmpty())
            return false;
        const QQuickItem *line = pill->parentItem();
        const QQuickItem *name = line->childItems().constFirst();
        return name->width() > 0
               && qFuzzyCompare(pill->x(), name->width() + line->property("spacing").toReal());
    };
    QTRY_VERIFY(laidOut());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      pill->mapToItem(window->contentItem(),
                                      QPointF(pill->width() / 2.0, pill->height() / 2.0))
                          .toPoint());

    QQuickItem *other = nullptr;
    QTRY_VERIFY((other = itemNamed(window->contentItem(), u"edition-integrale"_s)));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      other->mapToItem(window->contentItem(),
                                       QPointF(other->width() / 2.0,
                                               other->height() / 2.0))
                          .toPoint());

    QTRY_COMPARE(page_->identifier(), u"integrale"_s);
    // And the menu is gone with it: if I want to change again, I will open it again.
    QTRY_VERIFY(!itemNamed(window->contentItem(), u"edition-integrale"_s));

    // Back to the edition this test is about, so what follows reads the list it served.
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    QTRY_COMPARE(page_->identifier(), u"albums"_s);
    QTRY_VERIFY(!volumes->loading());

    // The last tab is reached by a click on it, like a reader reaches it.
    QQuickItem *tab = nullptr;
    QTRY_VERIFY((tab = itemNamed(page, u"series-tab-2"_s)));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      tab->mapToItem(window->contentItem(),
                                     QPointF(tab->width() / 2.0, tab->height() / 2.0))
                          .toPoint());
    QQuickItem *elsewhere = nullptr;
    QTRY_VERIFY((elsewhere = itemNamed(page, u"elsewhere-tab"_s)));
    QTRY_VERIFY(elsewhere->isVisible());

    // Both blocks are drawn, and neither is in the other's list.
    QQuickItem *editionsBlock = itemNamed(elsewhere, u"editions-block"_s);
    QQuickItem *universeBlock = itemNamed(elsewhere, u"universe-block"_s);
    QVERIFY(editionsBlock);
    QVERIFY(universeBlock);
    QTRY_VERIFY(itemNamed(editionsBlock, u"tile-integrale"_s));
    QTRY_VERIFY(itemNamed(universeBlock, u"tile-nains"_s));
    QVERIFY(!itemNamed(universeBlock, u"tile-integrale"_s));

    // A tile per step: the work being read is there twice, and « ici » is on the stretch
    // holding the volume that is open — the second, because the first is finished.
    //
    // Which step carries the mark, and -1 for none, -2 for two: the answer that draws the
    // steps and the answer that says which volume is open are not the same one, so the
    // tiles are there before the mark is, and a run that read them once would be right
    // only when the two landed in the order it happened to expect.
    const auto marked = [&] {
        const QList<QQuickItem *> steps = itemsNamed(universeBlock, u"tile-albums"_s);
        if (steps.size() != 2)
            return -3;
        int which = -1;
        for (int at = 0; at < steps.size(); ++at) {
            if (steps.at(at)->property("detail").toString().endsWith(u"· ici"_s))
                which = which < 0 ? at : -2;
        }
        return which;
    };
    QTRY_COMPARE(marked(), 1);
}


void CrossesTheSeam::a_menu_offers_only_what_the_profile_may_do_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<bool>("import");
    QTest::addColumn<bool>("edit");
    QTest::addColumn<bool>("erase");
    QTest::addColumn<QStringList>("offered");

    const QStringList all{u"read"_s, u"unread"_s, u"reimport"_s, u"copy"_s, u"erase"_s};
    QTest::newRow("the principal gets everything")
        << u"principal"_s << true << true << true << all;
    // A copy is not a right of its own: whoever is not restricted may take a file out.
    QTest::newRow("a reader without rights gets what reads and what copies")
        << u"reader"_s << false << false << false
        << QStringList{u"read"_s, u"unread"_s, u"copy"_s};
    QTest::newRow("a reader who may import and edit is still not offered erasing")
        << u"reader"_s << true << true << false
        << QStringList{u"read"_s, u"unread"_s, u"reimport"_s, u"copy"_s};
    QTest::newRow("a restricted profile gets only what reads")
        << u"restricted"_s << true << true << true
        << QStringList{u"read"_s, u"unread"_s};
}


/// The entries of a volume's menu are built in one place, and each answers to one right.
/// There is no entry yet for « Modifier » or « Réorganiser », so `edit` is in the table
/// to show that it adds nothing here, not because anything hangs on it.
void CrossesTheSeam::a_menu_offers_only_what_the_profile_may_do()
{
    QFETCH(QString, kind);
    QFETCH(bool, import);
    QFETCH(bool, edit);
    QFETCH(bool, erase);
    QFETCH(QStringList, offered);

    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    const QByteArray one = QJsonDocument(QJsonObject{
        {u"id"_s, u"albums"_s}, {u"workId"_s, u"elfes"_s}, {u"name"_s, u"Elfes"_s},
        {u"work"_s, u"Elfes"_s}, {u"edition"_s, u"Albums"_s}, {u"medium"_s, u"bd"_s},
        {u"ownedVolumes"_s, 1}, {u"entryCount"_s, 1}, {u"chapterCount"_s, 0},
        {u"arcCount"_s, 0},
    }).toJson(QJsonDocument::Compact);
    const QByteArray files = QJsonDocument(QJsonArray{QJsonObject{
        {u"id"_s, u"v23"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 23},
        {u"title"_s, u"La Nuit des Sylvains"_s}, {u"pageCount"_s, 54},
        {u"chapterCount"_s, 0}, {u"file"_s, u"Tome 23.cbz"_s}, {u"size"_s, 48000000},
    }}).toJson(QJsonDocument::Compact);
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Profil"_s, u"emeraude"_s, kind, import, 0, edit, erase)},
        u"p"_s, false);
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.contains("/entries "))
            return reply(files);
        if (request.contains("/progress "))
            return reply(QByteArrayLiteral("[]"));
        if (request.contains("/cover"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.startsWith("GET /series/"))
            return reply(one);
        return reply(QByteArrayLiteral(R"({"items":[],"total":0,"page":0,"size":0})"));
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *profiles = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(profiles);
    QTRY_VERIFY(profiles->isPrincipal() || profiles->isRestricted() || profiles->canExport());

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QQuickItem *dots = nullptr;
    QTRY_VERIFY((dots = itemNamed(page, u"commands-v23"_s)));
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));

    for (const QString &entry :
         {u"read"_s, u"unread"_s, u"reimport"_s, u"copy"_s, u"erase"_s}) {
        const QString name = u"command-"_s + entry + u"-v23"_s;
        QTRY_VERIFY2(itemNamed(window->contentItem(), name), qPrintable(name));
        QCOMPARE_EQ(shownNamed(window->contentItem(), name), offered.contains(entry));
    }
}


/// A volume with no cover of its own carries its number on the series' picture, with the
/// word for its kind in an edition holding both, and every tile has its veil; the check
/// of a finished one sits beside the words and no longer on the cover, where it shared a
/// corner with the number and the bar (decision of 24/11/2026).
void CrossesTheSeam::a_borrowed_cover_carries_its_number_and_the_check_leaves_the_cover()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));

    const QByteArray one = QJsonDocument(QJsonObject{
        {u"id"_s, u"colorist"_s},
        {u"workId"_s, u"colorist"_s},
        {u"name"_s, u"Colorist"_s},
        {u"work"_s, u"Colorist"_s},
        {u"medium"_s, u"webtoon"_s},
        {u"ownedVolumes"_s, 2},
        {u"entryCount"_s, 2},
        {u"chapterCount"_s, 1},
        {u"arcCount"_s, 0},
    }).toJson(QJsonDocument::Compact);
    const QByteArray files = QJsonDocument(QJsonArray{
        QJsonObject{{u"id"_s, u"c1"_s}, {u"type"_s, u"CHAPTER"_s}, {u"sortKey"_s, 1},
                    {u"pageCount"_s, 40}, {u"chapterCount"_s, 1},
                    {u"file"_s, u"Chapitre 001.cbz"_s}, {u"size"_s, 1000},
                    {u"borrowedCover"_s, true}},
        QJsonObject{{u"id"_s, u"v2"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 2},
                    {u"title"_s, u"Le Pinceau"_s}, {u"pageCount"_s, 40},
                    {u"chapterCount"_s, 0}, {u"file"_s, u"Tome 2.cbz"_s},
                    {u"size"_s, 1000}}}).toJson(QJsonDocument::Compact);
    const QByteArray states = QJsonDocument(QJsonArray{QJsonObject{
        {u"entryId"_s, u"c1"_s}, {u"page"_s, 39}, {u"pageCount"_s, 40},
        {u"finished"_s, true}}}).toJson(QJsonDocument::Compact);
    const QByteArray shelf = QJsonDocument(QJsonObject{
        {u"items"_s, QJsonArray{}}, {u"total"_s, 0}, {u"page"_s, 0}, {u"size"_s, 0},
    }).toJson(QJsonDocument::Compact);
    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.contains("/entries "))
            return reply(files);
        if (request.contains("/progress "))
            return reply(states);
        if (request.contains("/cover"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.startsWith("GET /series/"))
            return reply(one);
        return reply(shelf);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->showVolumesAsGrid(true);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"colorist"_s}}));

    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QQuickItem *borrowed = nullptr;
    QTRY_VERIFY((borrowed = itemNamed(page, u"tile-volume-c1"_s)));
    QQuickItem *own = nullptr;
    QTRY_VERIFY((own = itemNamed(page, u"tile-volume-v2"_s)));

    QQuickItem *number = itemNamed(borrowed, u"cover-number"_s);
    QVERIFY(number);
    QTRY_VERIFY(number->isVisible());
    QCOMPARE(number->property("text").toString(), u"1"_s);
    QQuickItem *word = itemNamed(borrowed, u"cover-word"_s);
    QVERIFY(word && word->isVisible());
    QCOMPARE(word->property("text").toString(), u"CHAPITRE"_s);
    QVERIFY(!itemNamed(own, u"cover-number"_s)->isVisible());

    // A webtoon says nothing of the pages of a finished chapter, and the check is out of
    // the cover, below it, at its right.
    QTRY_VERIFY(itemNamed(borrowed, u"finished-c1"_s)->isVisible());
    QQuickItem *check = itemNamed(borrowed, u"finished-c1"_s);
    QVERIFY(check->mapToItem(borrowed, QPointF(0, 0)).y() >= borrowed->width() * 1.5);
    QCOMPARE(itemNamed(borrowed, u"count-c1"_s)->property("text").toString(), QString());
}


/// The colour of a borrowed cover's number is chosen from the foot of the picture, as it
/// is drawn under its veil: white over a dark foot, dark over a pale one — whatever the
/// top of the cover is, which the number never stands on.
void CrossesTheSeam::the_number_on_a_borrowed_cover_reads_the_foot_of_the_picture()
{
    QImage dark(150, 224, QImage::Format_RGB32);
    dark.fill(Qt::black);
    QVERIFY(!CoverTone::lightUnderVeil(dark));
    QImage pale(150, 224, QImage::Format_RGB32);
    pale.fill(Qt::white);
    QVERIFY(CoverTone::lightUnderVeil(pale));

    QImage paleFoot = dark.copy();
    for (int y = 112; y < 224; ++y)
        for (int x = 0; x < 150; ++x)
            paleFoot.setPixel(x, y, qRgb(255, 255, 255));
    QVERIFY(CoverTone::lightUnderVeil(paleFoot));
    QImage darkFoot = pale.copy();
    for (int y = 112; y < 224; ++y)
        for (int x = 0; x < 150; ++x)
            darkFoot.setPixel(x, y, qRgb(20, 20, 20));
    QVERIFY(!CoverTone::lightUnderVeil(darkFoot));
    QVERIFY(!CoverTone::lightUnderVeil(QImage()));
}


/// The list becomes a wall of covers, and the three dots reach the one confirmation in
/// this client that unmakes a file. Both are gestures, so both are made here: a menu that
/// opens and commands nothing, and a toggle that changes an icon and nothing else, are
/// exactly what every headless test passes over.
void CrossesTheSeam::the_grid_draws_covers_and_the_dots_reach_the_confirmation()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));

    const QByteArray one = QJsonDocument(QJsonObject{
        {u"id"_s, u"albums"_s},
        {u"workId"_s, u"elfes"_s},
        {u"name"_s, u"Terres d'Arran · Elfes"_s},
        {u"work"_s, u"Elfes"_s},
        {u"edition"_s, u"Albums"_s},
        {u"medium"_s, u"bd"_s},
        {u"ownedVolumes"_s, 3},
        {u"entryCount"_s, 3},
        {u"chapterCount"_s, 0},
        {u"arcCount"_s, 0},
    }).toJson(QJsonDocument::Compact);

    const auto aVolume = [](int number, const QString &title) {
        return QJsonObject{{u"id"_s, u"v%1"_s.arg(number)}, {u"type"_s, u"VOLUME"_s},
                           {u"number"_s, number},          {u"title"_s, title},
                           {u"pageCount"_s, 54},           {u"chapterCount"_s, 0},
                           {u"file"_s, u"Tome %1.cbz"_s.arg(number)},
                           {u"size"_s, 48000000}};
    };
    const QByteArray files = QJsonDocument(QJsonArray{
        aVolume(22, u"Les Portes de Nyn"_s), aVolume(23, u"La Nuit des Sylvains"_s),
        aVolume(24, u"Le Serment de Lanawyn"_s)}).toJson(QJsonDocument::Compact);
    const QByteArray shelf = QJsonDocument(QJsonObject{
        {u"items"_s, QJsonArray{}}, {u"total"_s, 0}, {u"page"_s, 0}, {u"size"_s, 0},
    }).toJson(QJsonDocument::Compact);

    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    // Seated as a principal who may erase: the menu no longer offers « Supprimer » to
    // a profile the server has not said may.
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.contains("/entries "))
            return reply(files);
        if (request.contains("/progress "))
            return reply(QByteArrayLiteral("[]"));
        if (request.contains("/cover"))
            return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
        if (request.startsWith("GET /series/"))
            return reply(one);
        return reply(shelf);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));

    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    auto *volumes = engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QVERIFY(volumes);
    QTRY_COMPARE(volumes->count(), 3);
    QTRY_VERIFY(!volumes->loading());
    QTRY_VERIFY(itemNamed(page, u"volume-v23"_s));

    // The toggle at the end of the tab bar draws covers where there were lines. It was
    // wired to the icon of its own button and to nothing else for one whole branch.
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->showVolumesAsGrid(true);
    QTRY_VERIFY(itemNamed(page, u"tile-volume-v23"_s));
    // And the line is gone with it: two repeaters over one model, one of them emptied,
    // rather than thirty delegates built for nobody.
    QVERIFY(!itemNamed(page, u"volume-v23"_s));

    preferences->showVolumesAsGrid(false);
    QTRY_VERIFY(itemNamed(page, u"volume-v23"_s));

    // The three dots of that line, pressed as a reader presses them — which begins by
    // moving onto the line, because nothing is drawn there until the pointer is over it.
    QQuickItem *dots = nullptr;
    QTRY_VERIFY((dots = itemNamed(page, u"commands-v23"_s)));
    // Opened the way a keyboard opens it. A synthetic pointer move does not make a row
    // believe it is hovered, and what is worth settling here is that the menu is built
    // and that what it commands reaches the model — not how a real mouse behaves.
    // The menu is built before the server has said who is seated, and offers nothing
    // that needs a right until it has.
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canErase());
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));

    QQuickItem *erase = nullptr;
    QTRY_VERIFY((erase = itemNamed(window->contentItem(), u"command-erase-v23"_s)));
    QVERIFY(laidOut(window));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      erase->mapToItem(window->contentItem(),
                                       QPointF(erase->width() / 2.0,
                                               erase->height() / 2.0))
                          .toPoint());

    // And the confirmation says which volume, what it leaves behind, and that there is
    // no trash — the three things it exists to say.
    const auto questionOf = [&] {
        const QQuickItem *said = itemNamed(window->contentItem(), u"erase-question"_s);
        return said == nullptr ? QString() : said->property("text").toString();
    };
    QTRY_COMPARE(questionOf(), u"Supprimer l’album 23 ?"_s);
    QVERIFY(itemNamed(window->contentItem(), u"erase-leaves"_s)
                ->property("text").toString().contains(u"rejoindra les manquants"_s));
    QVERIFY(itemNamed(window->contentItem(), u"erase-warning"_s)
                ->property("text").toString().contains(u"corbeille"_s));
}


/// The language list of the general settings, opened and moved with the keys alone, in the
/// real window: the system first, nine languages under their own names, Enter taking the
/// one pointed at, and the line about the next start appearing only once something was
/// chosen. The choice reaches the file; the sentences on screen do not move.
void CrossesTheSeam::the_language_is_chosen_from_the_list_with_the_keyboard()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(preferences && navigation);
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));

    QQuickItem *screen = nullptr;
    QTRY_VERIFY((screen = itemNamed(window->contentItem(), u"settings-view"_s)));
    QQuickItem *select = nullptr;
    QTRY_VERIFY((select = itemNamed(screen, u"language"_s)) && select->isVisible());
    QTRY_VERIFY(itemNamed(screen, u"settings-language"_s)->isVisible());
    // Nothing chosen yet: no line, and the heading and the name for a screen reader agree.
    QVERIFY(!itemNamed(screen, u"language-note"_s)->isVisible());
    QCOMPARE(select->property("name").toString(), Words::languageTitle());
    QCOMPARE(select->property("options").toList().size(), 10);

    // The list is reached the way Tab reaches it, and opened by Down.
    select->metaObject()->invokeMethod(select, "takeKeys");
    keysInCharge(window);
    QTRY_VERIFY(select->window()->activeFocusItem() != nullptr);
    QTest::keyClick(window, Qt::Key_Down);
    auto *list = window->findChild<QObject *>(u"language-list"_s);
    QVERIFY(list);
    QTRY_VERIFY(list->property("opened").toBool());
    // The system is the row the keys start on; Down twice is English (system, Français, English).
    QTRY_VERIFY(itemNamed(window->contentItem(), u"language-0"_s) != nullptr);
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(itemNamed(window->contentItem(), u"language-2"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);

    QTRY_COMPARE(preferences->language(), u"en"_s);
    QTRY_VERIFY(!list->property("opened").toBool());
    QCOMPARE(select->property("chosen").toInt(), 2);
    QTRY_VERIFY(itemNamed(screen, u"language-note"_s)->isVisible());
    QCOMPARE(textNamed(screen, u"language-note"_s), Words::languageTakesEffectAtNextStart());
    // Said in French still: the list changes what is spoken at the next start.
    QCOMPARE(Words::spokenLanguage(), u"fr"_s);
    const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                         u"preferences"_s);
    QCOMPARE(file.value(u"language"_s).toString(), u"en"_s);

    // Escape shuts the list and keeps the value; the system, the first row, takes it back.
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(list->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!list->property("opened").toBool());
    QCOMPARE(preferences->language(), u"en"_s);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(list->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_VERIFY(itemNamed(window->contentItem(), u"language-0"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(preferences->language(), QString());
    const QSettings emptied(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                            u"preferences"_s);
    QVERIFY(!emptied.contains(u"language"_s));
    QTRY_VERIFY(!itemNamed(screen, u"language-note"_s)->isVisible());
}


/// The third section of the settings, and a bubble drawn over whatever is on screen.
/// Both are made of a model nobody can see from here — a switch bound to nothing looks
/// exactly like a switch that is off, and a bubble that fails to build leaves the screen
/// it was raised over looking perfectly well.
void CrossesTheSeam::the_switches_turn_warnings_off_and_a_bubble_is_drawn_over_the_shelf()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    // Seated as the principal, who is told about every family: a profile that cannot
    // import is not offered a switch for it.
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        const QByteArray body = R"({"items":[],"total":0,"page":0,"size":0})";
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    using enum Preferences::Warns;
    for (const Preferences::Warns which : {Imports, Scans, Downloads, Failures})
        preferences->showBubble(which, true);

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));

    QQuickItem *screen = nullptr;
    QTRY_VERIFY((screen = itemNamed(window->contentItem(), u"settings-view"_s)));
    // Its two cards are drawn only in their own section.
    screen->setProperty("section", u"notifications"_s);
    QQuickItem *lever = nullptr;
    QTRY_VERIFY((lever = itemNamed(screen, u"warns-scans-bubble"_s)));
    QTRY_VERIFY(itemNamed(screen, u"settings-corner"_s)->isVisible());

    // Pressed the way a keyboard presses it, because a switch is a control and not a
    // picture: the same press a reader makes with the space bar.
    lever->forceActiveFocus(Qt::TabFocusReason);
    keysInCharge(window);
    const QQuickItem *ring = itemNamed(lever, u"warns-scans-bubble-focus"_s);
    QVERIFY(ring);
    QTRY_VERIFY(ring->isVisible());
    const QPointer<QQuickItem> pressed(lever);
    const QQuickItem *knob = itemNamed(lever, u"warns-scans-bubble-knob"_s);
    QVERIFY(knob);
    const qreal from = knob->x();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!preferences->bubbles(Scans));
    // The switch pressed is the one that travels. The lines were once rebuilt on every
    // change, and the knob arrived in a new switch already at its other end: the
    // animation, whatever its length, had nothing left to play on.
    QVERIFY(pressed);
    QCOMPARE(itemNamed(screen, u"warns-scans-bubble"_s), pressed.data());
    QTRY_VERIFY(knob->x() < from);

    // And pressed the way a hand presses it, which is the gesture that stretches the knob.
    // The knob coming back from its stretch is a width that changes while it travels;
    // when the travel was computed from that width it sat still until the width had
    // settled, and stood out past the end of the track meanwhile. So: it is under way
    // while still longer than it rests, and it never leaves the track.
    QTRY_COMPARE(knob->x(), lever->property("inset").toReal());
    const qreal rests = knob->width();
    const QPoint centre = lever->mapToScene(QPointF(lever->width() / 2.0,
                                                    lever->height() / 2.0)).toPoint();
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, centre);
    QTRY_VERIFY(knob->width() > rests + 2);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, centre);
    // The ring is the keyboard's, and the first click puts it away — even on a switch
    // that keeps the focus it had, which is the one click nothing in QML could hear.
    QVERIFY(lever->hasActiveFocus());
    QVERIFY(!ring->isVisible());
    bool leftWhileLong = false;
    for (int frame = 0; frame < 40; ++frame) {
        QVERIFY(knob->x() >= 1);
        QVERIFY(knob->x() + knob->width() <= lever->width() - 1);
        if (knob->width() > rests + 0.5 && knob->x() > from / 3)
            leftWhileLong = true;
        QTest::qWait(16);
    }
    QVERIFY(preferences->bubbles(Scans));
    QVERIFY(leftWhileLong);
    preferences->showBubble(Scans, false);

    // With nothing left to make a bubble, the card that says where they go is not drawn
    // at all: an empty heading is worse than an absent one.
    for (const Preferences::Warns which : {Imports, Downloads, Failures})
        preferences->showBubble(which, false);
    QTRY_VERIFY(!itemNamed(screen, u"settings-corner"_s)->isVisible());

    // And a bubble, raised over the shelf. It says its two lines and stays its ten seconds,
    // or until its cross.
    preferences->showBubble(Failures, true);
    QVERIFY(navigation->open(Navigation::Destination::Shelf, {}));
    auto *bubbles = engine.singletonInstance<Toasts *>(qmlTypeId("Leaf", 1, 0, "Toasts"));
    QVERIFY(bubbles);
    auto *warnings = engine.singletonInstance<Warnings *>(qmlTypeId("Leaf", 1, 0, "Warnings"));
    QVERIFY(warnings);
    warnings->scanFailed(u"le disque ne répond pas"_s);

    const auto headlineOf = [&] {
        const QQuickItem *said = itemNamed(window->contentItem(), u"toast-0-headline"_s);
        return said == nullptr ? QString() : said->property("text").toString();
    };
    QTRY_COMPARE(headlineOf(), Words::scanStopped());
    QTest::qWait(250);
    QCOMPARE(bubbles->count(), 1);

    // The cross is the way out before the time is up.
    QQuickItem *cross = nullptr;
    QTRY_VERIFY((cross = itemNamed(window->contentItem(), u"toast-0-close"_s)));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      cross->mapToItem(window->contentItem(),
                                       QPointF(cross->width() / 2.0,
                                               cross->height() / 2.0))
                          .toPoint());
    QTRY_COMPARE(bubbles->count(), 0);
}


void CrossesTheSeam::the_resume_band_draws_the_one_offer_above_the_grid()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(band);
    QTRY_VERIFY(band->isVisible());

    auto *card = itemNamed(band, u"resume-card"_s);
    auto *name = itemNamed(band, u"resume-name"_s);
    auto *where = itemNamed(band, u"resume-where"_s);
    auto *action = itemNamed(band, u"resume-action"_s);
    auto *label = itemNamed(band, u"resume-action-text"_s);
    auto *track = itemNamed(band, u"resume-progress"_s);
    auto *fill = itemNamed(band, u"resume-progress-fill"_s);
    auto *cover = itemNamed(band, u"resume-cover"_s);
    auto *shadow = itemNamed(band, u"cover-shadow-resume"_s);
    QVERIFY(card);
    QVERIFY(name);
    QVERIFY(where);
    QVERIFY(action);
    QVERIFY(label);
    QVERIFY(track);
    QVERIFY(fill);
    QVERIFY(cover);
    QVERIFY(shadow);

    QTRY_COMPARE(name->property("text").toString(), u"Assassination Classroom"_s);
    // Written by the files, so never read as markup: « <b>x</b> » stays seven characters.
    QCOMPARE(name->property("textFormat").toInt(), int(Qt::PlainText));
    QCOMPARE(where->property("textFormat").toInt(), int(Qt::PlainText));
    QCOMPARE(where->property("text").toString(),
             u"Tome 12 · Page 48/190 · Chap.\u00A098\u00A0: <b>x</b> & y"_s);
    QCOMPARE(label->property("text").toString(), u"Reprendre"_s);
    QVERIFY(label->isVisible());
    QCOMPARE(cover->property("source").toString(),
             u"http://127.0.0.1:%1/entries/volume-12/cover"_s.arg(pretend.serverPort()));

    // The display family, and larger than what is said under it: the name of the series
    // is the one thing read from across the room. The size itself is pinned so that a
    // page-wide change of scale is a decision and not a drift.
    const QFont nameFont = name->property("font").value<QFont>();
    QCOMPARE(nameFont.family(), Theme().displayFamily());
    QCOMPARE(nameFont.pixelSize(), Scale::titleFor(22, Widths::controlsFor(1100)));
    QCOMPARE(card->property("radius").toInt(), Theme().cardRadius());
    // A pill, and not the 12 px button radius the other two radii cover.
    QCOMPARE(action->property("radius").toDouble(), action->height() / 2);
    // The pill measures itself from the glyph and the word it was given. A width read
    // from a `childrenRect` that has collapsed to zero is a circle with a word spilling
    // out of it, and nothing else in this suite would notice.
    QVERIFY(action->width() > action->height());
    QVERIFY(label->x() + label->width() <= action->width());

    QVERIFY(track->isVisible());
    QCOMPARE(fill->width(), qRound(track->width() * 47.0 / 190.0));

    // Above the first row, and *in* the scroll rather than anchored over it: the band is
    // the view's header, so it is content, and a hundred pixels of scroll take it a
    // hundred pixels up. That is the design's rule — the band goes, the row stays.
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *appBar = window->findChild<QQuickItem *>(u"app-bar"_s);
    QVERIFY(grid);
    QVERIFY(appBar);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-ac"_s)));
    QVERIFY(band->height() > 0);
    QVERIFY(grid->property("headerItem").value<QQuickItem *>());
    QTRY_COMPARE(band->mapToItem(nullptr, QPointF(0, 0)).y(),
                 qreal(appBar->height()));
    QVERIFY(tile->mapToItem(nullptr, QPointF(0, 0)).y()
            >= appBar->height() + band->height());

    const qreal wasAt = grid->property("contentY").toReal();
    grid->setProperty("contentY", wasAt + 100);
    QCOMPARE(band->mapToItem(nullptr, QPointF(0, 0)).y(),
             appBar->height() - 100.0);
}


/// A name on two lines and the count under it, whole, once the desktop asks for text half
/// as large again. The cell's height was a sum of the sizes words had at 1100 —
/// `6 + 40 + 2 + 18` — and the title was held to 40: in the audit of 23/10/2026 the count
/// under a two-line name was already cut at 800, and a text size of 1.5 would have cut
/// the name's second line as well.
void CrossesTheSeam::a_tile_keeps_its_whole_name_at_a_larger_text_size()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"dn"_s, u"Death Note · Black Edition"_s, 7, false),
               aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    // Declared before the engine, so it outlives the Widths that follows it.
    SomeText desktop(1.0);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    window->resize(800, 560);
    QTRY_COMPARE(widths->window(), 800);

    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-dn"_s)));
    auto *title = itemNamed(tile, u"title-dn"_s);
    auto *volumes = itemNamed(tile, u"volumes-dn"_s);
    QVERIFY(title);
    QVERIFY(volumes);
    const qreal wasCell = grid->property("cellHeight").toReal();

    desktop.becomes(1.5);
    QTRY_COMPARE(widths->systemText(), 1.5);
    const QFont titleFont = title->property("font").value<QFont>();
    QCOMPARE(titleFont.pixelSize(), Scale::titleFor(16, Widths::controlsFor(800), 1.5));
    QVERIFY(titleFont.pixelSize() > Scale::titleFor(16, Widths::controlsFor(800)));
    QTRY_VERIFY(grid->property("cellHeight").toReal() > wasCell);

    // The name wraps to its two lines and keeps both; the count stands whole under it,
    // inside its own cell — the next row's cover starts its clearance below that.
    QCOMPARE(title->property("lineCount").toInt(), 2);
    QVERIFY2(title->property("implicitHeight").toReal() <= title->height(),
             "the name is cut by a height of its own");
    QVERIFY2(volumes->property("implicitHeight").toReal() <= volumes->height(),
             "the count is cut by a height of its own");
    const qreal countBottom = volumes->mapToItem(tile, QPointF(0, volumes->height())).y();
    QVERIFY2(countBottom <= tile->height(),
             qPrintable(u"the count ends at %1 in a cell of %2"_s.arg(countBottom)
                            .arg(tile->height())));
}


/// At 800 × 560 the band took 145 of the 502 pixels the shelf had, and the covers under it
/// were cut in half (audit, 23/10/2026). Bounded to column(760) on a wide window as well,
/// it covered less than half of a 1920 window and stopped short of the edge the covers
/// keep (25/10/2026). The page's width between its gutters, one line on a short
/// window, and a whole row of covers under it either way.
void CrossesTheSeam::the_resume_band_spans_the_page_and_leaves_room_for_covers()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true),
               aSeries(u"dn"_s, u"Death Note · Black Edition"_s, 7, false)}));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(band);
    QTRY_VERIFY(band->isVisible());
    auto *card = itemNamed(band, u"resume-card"_s);
    auto *name = itemNamed(band, u"resume-name"_s);
    auto *action = itemNamed(band, u"resume-action"_s);
    auto *beside = itemNamed(band, u"resume-where-beside"_s);
    auto *track = itemNamed(band, u"resume-progress"_s);
    QVERIFY(card);
    QVERIFY(name);
    QVERIFY(action);
    QVERIFY(beside);
    QVERIFY(track);

    window->resize(1920, 1200);
    QTRY_COMPARE(widths->window(), 1920);
    // From one gutter to the other, as the covers below it.
    QTRY_COMPARE(card->width(), qreal(1920 - 2 * widths->shelfMargin()));
    QCOMPARE(card->mapToItem(nullptr, QPointF(0, 0)).x(), qreal(widths->shelfMargin()));
    QVERIFY(action->x() + action->width() <= card->width());
    QVERIFY(!beside->isVisible());
    QVERIFY(track->isVisible());

    window->resize(800, 560);
    QTRY_COMPARE(widths->height(), 560);
    QVERIFY(widths->property("short").toBool());
    // One line: the name and where one was side by side, no track, a round button.
    QTRY_VERIFY(beside->isVisible());
    QVERIFY(!track->isVisible());
    QCOMPARE(action->width(), action->height());
    auto *where = itemNamed(band, u"resume-where"_s);
    QVERIFY(where);
    QVERIFY(!where->isVisible());
    QCOMPARE(beside->property("text").toString(), where->property("text").toString());
    QVERIFY(!beside->property("text").toString().isEmpty());
    QVERIFY(card->height() <= widths->scale()->size(56) + 1);
    QVERIFY(name->property("implicitHeight").toReal() <= card->height());

    // And a whole tile — cover, name and count — under it, without a scroll.
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-ac"_s)));
    QVERIFY(grid->property("atYBeginning").toBool());
    auto *volumes = itemNamed(tile, u"volumes-ac"_s);
    QVERIFY(volumes);
    const qreal bottom = volumes->mapToItem(nullptr, QPointF(0, volumes->height())).y();
    QVERIFY2(bottom <= window->height(),
             qPrintable(u"the first tile ends at %1 in a window of %2"_s.arg(bottom)
                            .arg(window->height())));
}


/// An empty library drew a bar, a row of pills and four hundred and fifty pixels of bare
/// paper (audit, 23/10/2026): not a word to tell it from a screen that failed. It says so
/// now, in the middle of the shelf, and says something else when it is the filters that
/// emptied it.
void CrossesTheSeam::an_empty_shelf_says_why_it_is_empty()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    pretend.answerFor = [pageReply, emptyNext](const QByteArray &request) {
        return request.startsWith("GET /next") ? emptyNext : pageReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);

    auto *empty = window->findChild<QQuickItem *>(u"shelf-empty"_s);
    auto *trouble = window->findChild<QQuickItem *>(u"shelf-trouble"_s);
    QVERIFY(empty);
    QVERIFY(trouble);
    auto *headline = itemNamed(empty, u"shelf-empty-headline"_s);
    auto *said = itemNamed(empty, u"shelf-empty-text"_s);
    QVERIFY(headline);
    QVERIFY(said);
    QTRY_VERIFY(empty->isVisible());
    QVERIFY(!trouble->isVisible());
    QCOMPARE(headline->property("text").toString(), Words::emptyShelfHeadline());
    QCOMPARE(said->property("text").toString(), Words::emptyShelf());
    QVERIFY(headline->isVisible());
    QVERIFY(said->isVisible());

    // The headline is the subject of the screen, and the one word here that grows.
    const QFont headlineFont = headline->property("font").value<QFont>();
    QCOMPARE(headlineFont.pixelSize(), Scale::displayFor(28, Widths::controlsFor(1100)));

    // Whole, inside the window, and holding its words: no height of its own to cut them.
    for (QQuickItem *words : {headline, said}) {
        const QRectF on = words->mapRectToScene(
            QRectF(0, 0, words->width(), words->height()));
        QVERIFY(QRectF(0, 0, window->width(), window->height()).contains(on));
        QVERIFY(words->property("implicitHeight").toReal() <= words->height());
    }
    QVERIFY(empty->height() >= headline->height() + said->height());

    // Narrowed to nothing: the filters, not the library.
    shelf->filterBy({{u"read"_s, QStringList{u"UNREAD"_s}}});
    QTRY_COMPARE(headline->property("text").toString(), Words::nothingLeftHeadline());
    QTRY_VERIFY(empty->isVisible());
    QCOMPARE(said->property("text").toString(), Words::nothingLeft());
}


/// The summary was held to 900 pixels, a hundred and thirty characters a line at 1920; the
/// facts under it ran the window's width, their second column starting past the summary's
/// right edge; and two columns of them held on at 800, 366 pixels each, because the rule
/// was a band and not the width they had (audit, 23/10/2026). A measure of characters
/// whatever the window, and one column of facts once two no longer fit.
void CrossesTheSeam::the_description_reads_at_a_measure_and_stacks_its_facts_when_narrow()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = aDescribedSeries;
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    // Declared before the engine, so it outlives the Widths that follows it.
    SomeText desktop(1.0);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    window->resize(1920, 1200);
    QTRY_COMPARE(widths->window(), 1920);

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *series = engine.singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    QVERIFY(navigation);
    QVERIFY(series);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(series->available());

    QQuickItem *tab = nullptr;
    QTRY_VERIFY((tab = itemNamed(page, u"series-tab-1"_s)) && tab->width() > 0);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      tab->mapToItem(window->contentItem(),
                                     QPointF(tab->width() / 2.0, tab->height() / 2.0))
                          .toPoint());
    QQuickItem *description = nullptr;
    QTRY_VERIFY((description = itemNamed(page, u"series-description"_s))
                && description->isVisible());
    auto *summary = itemNamed(description, u"series-summary"_s);
    auto *facts = itemNamed(description, u"series-facts"_s);
    auto *credits = itemNamed(description, u"facts-credits"_s);
    auto *nature = itemNamed(description, u"facts-nature"_s);
    auto *holding = itemNamed(description, u"series-holding"_s);
    auto *held = itemNamed(description, u"holding-facts"_s);
    QVERIFY(summary);
    QVERIFY(facts);
    QVERIFY(credits);
    QVERIFY(nature);
    QVERIFY(holding);
    QVERIFY(held);
    QTRY_VERIFY(summary->isVisible() && holding->isVisible());

    // At 1920 a line holds what a line of prose holds, not what the window does: every
    // line but the last between sixty and seventy-eight characters.
    const auto aMeasure = [&] {
        const QList<int> lines = charactersPerLine(summary);
        if (lines.size() < 3)
            return u"%1 lines"_s.arg(lines.size());
        for (int at = 0; at + 1 < lines.size(); ++at) {
            if (lines.at(at) < 60 || lines.at(at) > 78)
                return u"line %1 holds %2 characters"_s.arg(at).arg(lines.at(at));
        }
        return QString();
    };
    QTRY_COMPARE(aMeasure(), QString());
    QVERIFY(summary->width() < description->width() / 2);

    // The facts side by side, bounded, the second column starting inside the summary's
    // measure; the card no wider than the facts it sits under.
    QTRY_COMPARE(facts->property("columns").toInt(), 2);
    QCOMPARE(facts->width(), qreal(widths->scale()->column(800)));
    QCOMPARE(nature->y(), credits->y());
    QVERIFY(nature->x() > credits->x() + credits->width());
    QVERIFY2(nature->x() < summary->width(),
             qPrintable(u"the second column starts at %1, the summary ends at %2"_s
                            .arg(nature->x()).arg(summary->width())));
    QCOMPARE(holding->width(), facts->width());
    QCOMPARE(held->property("columns").toInt(), 2);

    // Three sections — the story, what the work is, what you hold of it — a `section`
    // apart, as the settings' cards and the last tab's blocks are, and not the room(16)
    // of a block (spacing audit, 23/10/2026). The genres are the header's alone.
    const int section = widths->space()->section();
    QCOMPARE(facts->y(), summary->y() + summary->height() + section);
    QCOMPARE(holding->y(), facts->y() + facts->height() + section);
    QVERIFY(itemNamed(itemNamed(page, u"series-header"_s), u"genre-Fantasy"_s));
    QVERIFY(!itemNamed(description, u"genre-Fantasy"_s));

    // At 800 with text half as large again, two columns no longer hold a label and a
    // value: one column, the second under the first, and the card's the same.
    window->resize(800, 560);
    desktop.becomes(1.5);
    QTRY_COMPARE(widths->window(), 800);
    QTRY_COMPARE(widths->systemText(), 1.5);
    QTRY_COMPARE(facts->property("columns").toInt(), 1);
    QTRY_VERIFY(nature->y() >= credits->y() + credits->height());
    QCOMPARE(nature->x(), credits->x());
    QCOMPARE(held->property("columns").toInt(), 1);
    QVERIFY(holding->height() >= held->height());
    // And the measure is still one of characters: larger letters, the same line.
    QTRY_COMPARE(aMeasure(), QString());
    QVERIFY(summary->width() <= description->width());
}


/// The count of a block of the last tab stood a thousand pixels from its heading over
/// three tiles at 1100, and the names under those tiles were 12 pixels whatever the
/// window or the desktop (audit, 23/10/2026). The heading holds to the tiles; a name on
/// two lines at a larger text size keeps both, and the tile keeps them.
void CrossesTheSeam::the_last_tab_keeps_its_count_near_its_heading_and_its_names_whole()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = aDescribedSeries;
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    SomeText desktop(1.0);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    window->resize(1100, 760);
    QTRY_COMPARE(widths->window(), 1100);

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QQuickItem *tab = nullptr;
    QTRY_VERIFY((tab = itemNamed(page, u"series-tab-2"_s)) && tab->width() > 0);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      tab->mapToItem(window->contentItem(),
                                     QPointF(tab->width() / 2.0, tab->height() / 2.0))
                          .toPoint());
    QQuickItem *block = nullptr;
    QTRY_VERIFY((block = itemNamed(page, u"editions-block"_s)) && block->isVisible());
    auto *heading = itemNamed(block, u"editions-block-heading"_s);
    auto *count = itemNamed(block, u"block-count"_s);
    QVERIFY(heading);
    QVERIFY(count);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(block, u"tile-integrale"_s)) && tile->width() > 0);
    QTRY_VERIFY(!count->property("text").toString().isEmpty());

    // The count ends over the last tile, or where the heading's own words end when they
    // are wider than two tiles — never at the block's far edge.
    const qreal countEnd = count->mapToItem(block, QPointF(count->width(), 0)).x();
    const qreal tilesEnd = tile->mapToItem(block, QPointF(tile->width(), 0)).x();
    const qreal words = heading->property("implicitWidth").toReal();
    QVERIFY2(countEnd <= std::max(tilesEnd, words) + 1,
             qPrintable(u"the count ends at %1, the tiles at %2, the words at %3"_s
                            .arg(countEnd).arg(tilesEnd).arg(words)));
    QVERIFY(countEnd < block->width() / 2);
    QVERIFY(count->property("implicitWidth").toReal() <= count->width() + 1);

    // At 800 with text half as large again, the long name wraps to its two lines and
    // keeps them, and the line under it stands whole inside the tile.
    window->resize(800, 560);
    desktop.becomes(1.5);
    QTRY_COMPARE(widths->window(), 800);
    QTRY_COMPARE(widths->systemText(), 1.5);
    QTRY_VERIFY((tile = itemNamed(block, u"tile-integrale"_s)) && tile->width() > 0);
    auto *name = itemNamed(tile, u"mini-name-integrale"_s);
    auto *detail = itemNamed(tile, u"mini-detail-integrale"_s);
    QVERIFY(name);
    QVERIFY(detail);
    QTRY_COMPARE(name->property("font").value<QFont>().pixelSize(),
                 Scale::captionFor(12, Widths::controlsFor(800), 1.5));
    QVERIFY(tile->width() >= widths->scale()->column(108) - 1);
    QCOMPARE(name->property("lineCount").toInt(), 2);
    QVERIFY2(name->property("implicitHeight").toReal() <= name->height(),
             "the name is cut by a height of its own");
    const qreal detailEnd = detail->mapToItem(tile, QPointF(0, detail->height())).y();
    QVERIFY2(detailEnd <= tile->height(),
             qPrintable(u"the line under the name ends at %1 in a tile of %2"_s
                            .arg(detailEnd).arg(tile->height())));
}


/// Every menu and panel had its own inside: the sort menu 8, the filters 8, the editions
/// 4, the tooltip 8 by 12 (spacing audit, 23/10/2026). One role now, `compact`, read at
/// every window — and the filters hang `compact` under the button that opens them.
void CrossesTheSeam::a_menu_is_padded_compact_at_every_window()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    pretend.answerFor = [filtersReply](const QByteArray &request) {
        return request.startsWith("GET /filters") ? filtersReply
                                                   : aDescribedSeries(request);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);

    // The shelf's three first, while the shelf is the screen that draws them.
    QObject *sort = nullptr;
    QTRY_VERIFY((sort = window->findChild<QObject *>(u"sort-menu"_s)));
    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *filters = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(filters);
    auto *tip = button->findChild<QObject *>(u"filter-button-tooltip"_s);
    QVERIFY(tip);

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series,
                             {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QObject *editions = nullptr;
    QTRY_VERIFY((editions = page->findChild<QObject *>(u"editions-menu"_s)));

    for (const int wide : {800, 1280, 1920}) {
        window->resize(wide, wide == 800 ? 560 : 900);
        QTRY_COMPARE(widths->window(), wide);
        const qreal compact = widths->space()->compact();
        for (QObject *menu : {editions, sort, filters}) {
            QVERIFY2(qFuzzyCompare(menu->property("padding").toReal(), compact),
                     qPrintable(u"%1 is padded %2 at %3, compact is %4"_s
                                    .arg(menu->objectName())
                                    .arg(menu->property("padding").toReal())
                                    .arg(wide)
                                    .arg(compact)));
        }
        QCOMPARE(tip->property("topPadding").toReal(), compact);
        QCOMPARE(tip->property("bottomPadding").toReal(), compact);
        QCOMPARE(filters->property("gap").toReal(), compact);
    }
}


/// At 800 × 560 the relaying dialog stood 550 pixels tall, flush with the window at the
/// top and the bottom, with nothing to scroll it (audit, 23/10/2026): a text a quarter
/// larger and its last lines were gone. Every dialog now stands inside the window less
/// the page's gutter on all four sides, at the smallest window and with the desktop's
/// text half as large again, and none of its words is cut by a box of its own.
void CrossesTheSeam::every_dialog_fits_the_smallest_window_with_its_words_whole()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    // A code to relay, so the relaying dialog draws its square, its link and its time:
    // the tallest it gets, and the one that ran into the window's edges.
    const QByteArray codeReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{{u"id"_s, u"c1"_s},
                                  {u"code"_s, u"7Q4K-92MX"_s},
                                  {u"link"_s,
                                   u"leaf://leaf.exemple.fr/lier/7Q4K-92MX?empreinte="_s
                                       + QString(64, u'a')},
                                  {u"localNetwork"_s, false},
                                  {u"expiresAt"_s,
                                   QDateTime::currentMSecsSinceEpoch() + 9 * 60 * 1000}})
            .toJson(QJsonDocument::Compact));
    const QByteArray waitingReply =
        aReply(200, QByteArrayLiteral("application/json"),
               QByteArrayLiteral("{\"state\":\"waiting\"}"));
    pretend.answerFor = [codeReply, waitingReply](const QByteArray &request) {
        if (request.startsWith("POST /link/codes "))
            return codeReply;
        if (request.contains("/link/codes/"))
            return waitingReply;
        return aDescribedSeries(request);
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    SomeText desktop(1.0);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    window->resize(800, 560);
    QTRY_COMPARE(widths->window(), 800);
    desktop.becomes(1.5);
    QTRY_COMPARE(widths->systemText(), 1.5);
    const qreal gutter = widths->space()->gutter();

    const auto fits = [&](QObject *dialog) { return whatACutDialog(window, dialog, gutter); };

    // Deleting: what the question weighs, whole.
    auto *erasure = engine.singletonInstance<Erasure *>(qmlTypeId("Leaf", 1, 0, "Erasure"));
    QVERIFY(erasure);
    erasure->aboutSeries(u"albums"_s);
    QObject *erase = nullptr;
    QTRY_VERIFY((erase = window->findChild<QObject *>(u"erase-dialog"_s))
                && erase->property("opened").toBool());
    QTRY_VERIFY(!textNamed(window->contentItem(), u"erase-question"_s).isEmpty());
    // The dialog is still opening: what is cut is asked until nothing is, and the last
    // answer is the failure's message.
    QTRY_VERIFY2(fits(erase).isEmpty(), qPrintable(fits(erase)));
    erasure->dismiss();
    QTRY_VERIFY(!erase->property("visible").toBool());

    // Importing: the drop zone, its two doors and the box under it.
    auto *import = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(import);
    QVERIFY(QMetaObject::invokeMethod(import, "show"));
    QTRY_VERIFY(import->property("opened").toBool());
    QTRY_VERIFY2(fits(import).isEmpty(), qPrintable(fits(import)));
    QVERIFY(QMetaObject::invokeMethod(import, "close"));
    QTRY_VERIFY(!import->property("visible").toBool());

    // Relaying and unlinking, from the settings.
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));
    QQuickItem *screen = nullptr;
    QTRY_VERIFY((screen = itemNamed(window->contentItem(), u"settings-view"_s)));
    for (const QString &name : {u"relay-dialog"_s, u"unlink-dialog"_s, u"device-removal"_s}) {
        QObject *dialog = nullptr;
        QTRY_VERIFY((dialog = screen->findChild<QObject *>(name)));
        QVERIFY(QMetaObject::invokeMethod(dialog, "open"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        if (name == u"relay-dialog"_s) {
            QQuickItem *square = nullptr;
            QTRY_VERIFY((square = itemNamed(window->contentItem(), u"relay-qr"_s)) && square->isVisible());
        }
        QTRY_VERIFY2(fits(dialog).isEmpty(), qPrintable(fits(dialog)));
        QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
}


/// The profiles' four windows — the code, the profile, the removal, the recovery code —
/// stood 400 to 470 wide at any window and as tall as their words, with no way to scroll:
/// at 800 × 560 and a text a half larger the profile's ran out of the window at both ends.
/// They are the shared dialog now, and are held to what the others are held to.
void CrossesTheSeam::the_profiles_windows_fit_the_smallest_window_with_their_words_whole()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"sauge"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seat : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    SomeText desktop(1.0);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    window->resize(800, 560);
    QTRY_COMPARE(widths->window(), 800);
    desktop.becomes(1.5);
    QTRY_COMPARE(widths->systemText(), 1.5);
    auto *profiles = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(profiles);
    QTRY_VERIFY(profiles->list().size() == 2);
    const qreal gutter = widths->space()->gutter();
    const QVariant reader = profiles->list().at(1);

    const auto fitsOpened = [&](const QString &name, const QString &how,
                                const QVariantList &with) {
        QObject *dialog = window->findChild<QObject *>(name);
        QVERIFY2(dialog, qPrintable(name));
        const QByteArray method = how.toUtf8();
        bool called = false;
        if (with.size() == 1)
            called = QMetaObject::invokeMethod(dialog, method.constData(),
                                               Q_ARG(QVariant, with.at(0)));
        else
            called = QMetaObject::invokeMethod(dialog, method.constData(),
                                               Q_ARG(QVariant, with.at(0)),
                                               Q_ARG(QVariant, with.at(1)),
                                               Q_ARG(QVariant, with.at(2)));
        QVERIFY2(called, qPrintable(name));
        QTRY_VERIFY2(dialog->property("opened").toBool(), qPrintable(name));
        QTRY_VERIFY2(whatACutDialog(window, dialog, gutter).isEmpty(),
                     qPrintable(whatACutDialog(window, dialog, gutter)));
        QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    };
    fitsOpened(u"code-dialog"_s, u"ask"_s, {reader, u"switch"_s, false});
    fitsOpened(u"profile-dialog"_s, u"show"_s, {u"new"_s, QVariant(), QString()});
    fitsOpened(u"profile-removal"_s, u"ask"_s, {reader});
    fitsOpened(u"recovery-dialog"_s, u"show"_s, {u"7Q4K-92MX"_s});
}


/// The bubbles stood 20 from the window's edge where every page stands at its gutter, and
/// 420 wide at any window — half the shelf at 800 × 560 (audit, 23/10/2026). They stand at
/// the gutter, as wide as their words, never wider than the window less two gutters.
void CrossesTheSeam::the_bubbles_stand_at_the_gutter_and_as_wide_as_their_words()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    auto *bubbles = engine.singletonInstance<Toasts *>(qmlTypeId("Leaf", 1, 0, "Toasts"));
    QVERIFY(bubbles);
    auto *warnings = engine.singletonInstance<Warnings *>(qmlTypeId("Leaf", 1, 0, "Warnings"));
    QVERIFY(warnings);
    warnings->scanFinished(u"24 séries, 288 tomes"_s);
    warnings->isbnCopied(u"9782505061922"_s);

    QQuickItem *stack = nullptr;
    QTRY_VERIFY((stack = itemNamed(window->contentItem(), u"toast-column"_s))
                && stack->isVisible());
    for (const int wide : {800, 1280, 1920}) {
        window->resize(wide, wide == 800 ? 560 : 900);
        QTRY_COMPARE(widths->window(), wide);
        const qreal gutter = widths->space()->gutter();
        QTRY_COMPARE(stack->width(),
                     qMin(qreal(widths->scale()->column(420)), wide - 2 * gutter));
        QTRY_VERIFY(itemNamed(stack, u"toast-0"_s));
        const QRectF at = stack->mapRectToItem(
            window->contentItem(), QRectF(0, 0, stack->width(), stack->height()));
        const qreal side = qMin(at.left(), window->width() - at.right());
        const qreal end = qMin(at.top(), window->height() - at.bottom());
        QVERIFY2(qAbs(side - gutter) < 0.5 || qAbs(at.center().x() - wide / 2.0) < 1,
                 qPrintable(u"the bubbles stand %1 from the side at %2, the gutter is %3"_s
                                .arg(side).arg(wide).arg(gutter)));
        QVERIFY2(qAbs(end - gutter) < 0.5,
                 qPrintable(u"the bubbles stand %1 from the end at %2, the gutter is %3"_s
                                .arg(end).arg(wide).arg(gutter)));
        QCOMPARE(itemNamed(stack, u"toast-0"_s)->width(), stack->width());
    }
}


/// Where the band stands in the reading order: before the grid, because it is above it,
/// and the grid entered by its **first** cover. The walk inside the grid is the sibling
/// test's sentence; this one is about the seam between the two, which is where the defect
/// was. The button is in that chain deliberately before the reader it will open exists —
/// a control put into the keyboard workflow "later" is a control nobody puts in.
void CrossesTheSeam::the_band_comes_before_the_grid_in_the_reading_order()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({
            aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true),
            aSeries(u"dn"_s, u"Death Note · Black Edition"_s, 7, false),
            aSeries(u"kq"_s, u"Koro Quest"_s, 5, false),
        }));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    pretend.answerFor = seatedAsPrincipal(pretend.answerFor);
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *navigationStart = window->findChild<QQuickItem *>(u"navigation-start"_s);
    auto *searchField = window->findChild<QQuickItem *>(u"search-field"_s);
    auto *filterButton = window->findChild<QQuickItem *>(u"filter-button"_s);
    auto *importButton = window->findChild<QQuickItem *>(u"import-button"_s);
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    auto *settingsButton = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(band);
    QVERIFY(grid);
    QVERIFY(navigationStart);
    QVERIFY(searchField);
    QVERIFY(filterButton);
    QVERIFY(sortButton);
    QVERIFY(settingsButton);
    QTRY_VERIFY(band->isVisible());
    QTRY_COMPARE(grid->property("count").toInt(), 3);
    // Asked of the view each time rather than kept: a GridView may build its header
    // again, and a pointer taken once then names an item nobody is looking at.
    const auto bandButton = [grid]() -> QQuickItem * {
        auto *header = grid->property("headerItem").value<QQuickItem *>();
        return header ? header->property("button").value<QQuickItem *>() : nullptr;
    };
    const auto bandRing = [&bandButton]() -> QQuickItem * {
        auto *one = bandButton();
        return one ? itemNamed(one, u"resume-action-focus"_s) : nullptr;
    };
    auto *action = bandButton();
    auto *ring = itemNamed(band, u"resume-action-focus"_s);
    QVERIFY(action);
    QVERIFY(ring);
    // Out of Qt's own traversal on purpose: that traversal follows the item tree, and the
    // order this screen reads in — band, row, covers — cannot be written as a tree, the
    // band being inside the view and the row outside it. The screen drives it instead,
    // which is what the walk below asserts.
    QVERIFY(!action->property("activeFocusOnTab").toBool());
    QVERIFY(!ring->isVisible());

    // The pointer is parked above the band, to the right of its card, where no tile can
    // ever be: the cursor belongs to the X server and stays where the previous slot left
    // it, a window opening under it hovers whatever lands beneath, and a tile that hovers
    // takes the focus. Then the starting focus is set rather than clicked for — that a
    // click on bare paper resets the page is the sibling test's sentence, and borrowing
    // it here would only borrow its dependence on where the pointer happens to be.
    QTest::mouseMove(window, QPoint(window->width() - 2, 2));
    navigationStart->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(navigationStart->hasActiveFocus());

    // The application bar is the page's first region. The band comes next, before the
    // grid, and its ring says where that shared navigation now stands.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(importButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(sortButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(settingsButton->hasActiveFocus());
    // Who reads, last in the bar, after the gear.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"profile-square"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(bandButton() && bandButton()->hasActiveFocus());
    QVERIFY(bandRing() && bandRing()->isVisible());

    // Down enters the grid by its first cover, not its last. The chain wraps — the button
    // is both the item after the grid and the item before it — and reading the direction
    // out of it landed on the last cover until the band was named outright.
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);
    QVERIFY(!bandRing() || !bandRing()->isVisible());

    // And the top row gives the focus back to the band rather than stopping dead.
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(bandButton() && bandButton()->hasActiveFocus());
}


/// Hover and focus say different things, so they cannot look the same. The pill is filled
/// with accent already and cannot take a background the way an icon button will: it grows.
void CrossesTheSeam::the_button_grows_under_the_pointer_and_shrinks_back()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(band);
    QTRY_VERIFY(band->isVisible());
    auto *action = itemNamed(band, u"resume-action"_s);
    auto *ring = itemNamed(band, u"resume-action-focus"_s);
    QVERIFY(action);
    QVERIFY(ring);

    QCOMPARE(action->scale(), 1.0);
    QVERIFY(!action->property("hovered").toBool());

    const QPointF middle =
        action->mapToItem(nullptr, QPointF(action->width() / 2, action->height() / 2));
    // Twice, and the first one elsewhere in the window: a synthetic move that is the
    // pointer's *first* position in a window delivers no hover at all, and the test then
    // waits five seconds for a state nothing will ever set.
    QTest::mouseMove(window, QPoint(window->width() / 2, window->height() - 4));
    QTest::mouseMove(window, middle.toPoint());
    QTRY_VERIFY(action->property("hovered").toBool());
    QTRY_VERIFY(action->scale() > 1.0);
    // The pointer is not the keyboard: hovering lights no ring.
    QVERIFY(!ring->isVisible());

    QTest::mouseMove(window, QPoint(window->width() - 2, window->height() - 2));
    QTRY_VERIFY(!action->property("hovered").toBool());
    QTRY_COMPARE(action->scale(), 1.0);
}


/// The bar must not fall back to Basic's white overlays: its hover help and sort choices
/// are Leaf surfaces, and the selected sort is the application's accent radio mark.
/// The mark itself is deliberately large enough to remain a brand, not a toolbar glyph.
void CrossesTheSeam::the_bar_overlays_and_brand_belong_to_leaf()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *theme = engine.singletonInstance<Theme *>(
        qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);

    auto *mark = window->findChild<QQuickItem *>(u"leaf-mark"_s);
    auto *filterButton = window->findChild<QQuickItem *>(u"filter-button"_s);
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    QVERIFY(mark);
    QVERIFY(filterButton);
    QVERIFY(sortButton);
    // The mark is drawn small and the word carries the name: 36 against a 25-pixel word,
    // which is the balance asked for once both were on screen — a leaf that competes with
    // its own name reads as two logos.
    // Both follow the window as the bar does — the mark as an icon, the word as a title.
    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    QCOMPARE(mark->width(), qreal(widths->scale()->icon(36)));
    QCOMPARE(mark->height(), qreal(widths->scale()->icon(36)));
    auto *word = window->findChild<QQuickItem *>(u"brand-word"_s);
    QVERIFY(word);
    QCOMPARE(word->property("font").value<QFont>().pixelSize(), widths->scale()->title(25));
    QCOMPARE(word->x() - (mark->x() + mark->width()), qreal(widths->space()->label()));
    QVERIFY(mark->property("source").toUrl().toString().contains(u"leaf-mark-"_s));

    // And the name is not crowded against the field either. The field is a pill whose
    // focus ring is drawn outside its edge, so at the row's spacing alone that ring came
    // to rest on the "f" of Leaf and the two read as one object.
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);
    auto *brand = window->findChild<QQuickItem *>(u"leaf-brand"_s);
    QVERIFY(brand);
    const qreal nameRight =
        brand->mapToItem(window->contentItem(), QPointF(brand->width(), 0)).x();
    const qreal fieldLeft = field->mapToItem(window->contentItem(), QPointF(0, 0)).x();
    QCOMPARE(fieldLeft - nameRight, qreal(widths->space()->section()));
    QVERIFY(word->mapToItem(window->contentItem(), QPointF(word->width(), 0)).x()
            <= nameRight);

    auto *tip = filterButton->findChild<QObject *>(u"filter-button-tooltip"_s);
    QVERIFY(tip);
    QCOMPARE(tip->property("delay").toInt(), 450);
    // Open the popup itself here. Hover delivery is a window-system concern and is
    // already exercised by the button test above; this slot owns the overlay's drawing.
    QVERIFY(QMetaObject::invokeMethod(tip, "open"));
    QTRY_VERIFY(tip->property("visible").toBool());

    auto *tipPanel = tip->findChild<QQuickItem *>(u"filter-button-tooltip-panel"_s);
    QVERIFY(tipPanel);
    QCOMPARE(tipPanel->property("color").value<QColor>(), theme->surface());
    QCOMPARE(tipPanel->property("radius").toReal(), 9.0);

    QVERIFY(QMetaObject::invokeMethod(tip, "close"));
    QTRY_VERIFY(!tip->property("visible").toBool());

    auto *menu = sortButton->findChild<QObject *>(u"sort-menu"_s);
    QVERIFY(menu);
    QVERIFY(QMetaObject::invokeMethod(menu, "open"));
    QTRY_VERIFY(menu->property("opened").toBool());

    auto *menuPanel = menu->findChild<QQuickItem *>(u"sort-menu-panel"_s);
    auto *selected = menu->findChild<QQuickItem *>(u"sort-option-name"_s);
    QVERIFY(menuPanel);
    QVERIFY(selected);
    QCOMPARE(menuPanel->property("color").value<QColor>(), theme->surface());
    QCOMPARE(menuPanel->property("radius").toReal(), qreal(theme->buttonRadius()));
    QVERIFY(selected->property("checked").toBool());

    auto *dot = itemNamed(selected, u"sort-option-name-dot"_s);
    QVERIFY(dot);
    QVERIFY(dot->isVisible());
    QCOMPARE(dot->property("color").value<QColor>(), theme->accent());

    QVERIFY(QMetaObject::invokeMethod(menu, "close"));
    QTRY_VERIFY(!menu->property("opened").toBool());
}


/// The row that says what you are looking at: worded and counted in C++, in the order the
/// client decided, and staying at the top while the band leaves underneath it. Lighting a
/// pill sends the contract's own spelling back, which is the whole of what a chip does.
void CrossesTheSeam::the_row_says_what_you_are_looking_at_and_stays_while_the_band_goes()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 12; ++i) {
        many << aSeries(u"s%1"_s.arg(i), u"Série %1"_s.arg(i), 3, false);
    }
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"), aPage(many));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, &filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    pretend.answerFor = seatedAsPrincipal(pretend.answerFor);
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *pills = window->findChild<QQuickItem *>(u"filter-pills"_s);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(pills);
    QVERIFY(band);
    QVERIFY(grid);
    QTRY_VERIFY(pills->isVisible());
    QTRY_COMPARE(grid->property("count").toInt(), 12);

    auto *unread = itemNamed(pills, u"chip-UNREAD"_s);
    auto *read = itemNamed(pills, u"chip-READ"_s);
    auto *manga = itemNamed(pills, u"chip-manga"_s);
    auto *bd = itemNamed(pills, u"chip-bd"_s);
    auto *rule = itemNamed(pills, u"filter-separator"_s);
    QVERIFY(unread);
    QVERIFY(read);
    QVERIFY(manga);
    QVERIFY(bd);
    QVERIFY(rule);
    QVERIFY(rule->isVisible());

    // Worded, counted, and in the order `Words.h` writes down — read status first, then
    // the kind of book, each left to right.
    auto *said = itemNamed(pills, u"chip-UNREAD-text"_s);
    QVERIFY(said);
    // The word, and the count in a badge of its own, centred on the height of the pill.
    QCOMPARE(said->property("text").toString(), u"Non lues"_s);
    auto *unreadPill = itemNamed(pills, u"chip-UNREAD"_s);
    auto *tally = itemNamed(pills, u"chip-UNREAD-tally"_s);
    QVERIFY(unreadPill);
    QVERIFY(tally);
    QVERIFY(tally->isVisible());
    QCOMPARE(tally->childItems().value(0)->property("text").toString(), u"12"_s);
    QVERIFY(qAbs(tally->mapToItem(unreadPill, QPointF(0, tally->height() / 2.0)).y() * 2
                 - unreadPill->height()) <= 1.01);

    // A series marked read moves two numbers, and the chips carrying them change their
    // words where they stand. Each was rebuilt from nothing whenever any number moved —
    // the chip under the pointer replaced by another — and before that, nothing asked
    // for the numbers again at all.
    {
        const QPointer<QQuickItem> sameUnread(unread);
        const QPointer<QQuickItem> sameManga(manga);
        filtersReply = aReply(200, QByteArrayLiteral("application/json"), someFilters(11, 5));
        auto *filters =
            engine.singletonInstance<Filters *>(qmlTypeId("Leaf", 1, 0, "Filters"));
        QVERIFY(filters);
        filters->refresh();
        QTRY_COMPARE(tally->childItems().value(0)->property("text").toString(), u"11"_s);
        QCOMPARE(said->property("text").toString(), u"Non lues"_s);
        QCOMPARE(itemNamed(pills, u"chip-READ-tally"_s)->childItems().value(0)
                     ->property("text").toString(), u"5"_s);
        QVERIFY(sameUnread);
        QVERIFY(sameManga);
        QCOMPARE(itemNamed(pills, u"chip-UNREAD"_s), sameUnread.data());
    }
    QTRY_VERIFY(unread->x() < read->x());
    QTRY_VERIFY(read->x() < rule->x());
    QTRY_VERIFY(rule->x() < manga->x());
    QTRY_VERIFY(manga->x() < bd->x());

    // Below the band at rest, and above the first cover.
    QTRY_VERIFY(band->isVisible());
    const qreal bandBottom =
        band->mapToItem(nullptr, QPointF(0, band->height())).y();
    QTRY_COMPARE(pills->mapToItem(nullptr, QPointF(0, 0)).y(), bandBottom);

    // The order the eye reads, which no focus chain can produce on its own: the band is
    // inside the view and the row is outside it, so the chain puts the row after the
    // covers whichever way the two are declared. The screen says the order instead.
    auto *button = itemNamed(band, u"resume-action"_s);
    auto *navigationStart = window->findChild<QQuickItem *>(u"navigation-start"_s);
    auto *searchField = window->findChild<QQuickItem *>(u"search-field"_s);
    auto *filterButton = window->findChild<QQuickItem *>(u"filter-button"_s);
    auto *importButton = window->findChild<QQuickItem *>(u"import-button"_s);
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    auto *settingsButton = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(button);
    QVERIFY(navigationStart);
    QVERIFY(searchField);
    QVERIFY(filterButton);
    QVERIFY(sortButton);
    QVERIFY(settingsButton);
    QTest::mouseMove(window, QPoint(window->width() - 2, 2));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());
    navigationStart->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(navigationStart->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(importButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(sortButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(settingsButton->hasActiveFocus());
    // Who reads, last in the bar, after the gear.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"profile-square"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(button->hasActiveFocus());
    // The filter button is the head of this row now, before the pills it produces —
    // it used to be the bar's second stop, an inch from the field and a screen away
    // from what it narrows.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(filterButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(unread->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(read->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 0);

    // And back up through the same three, by the row's far end.
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(bd->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(manga->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(button->hasActiveFocus());

    // And the order is a loop, closed at both ends. Above the band is the bar again, by
    // its far end; and backwards from the bar's first stop is the shelf's last cover.
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"profile-square"_s)->hasActiveFocus());

    searchField->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(searchField->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Backtab);
    QTRY_COMPARE(grid->property("currentIndex").toInt(), 11);

    // Lighting one sends the contract's spelling to the shelf, and the shelf asks again.
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    // Backtab sent the shelf gliding to the last cover; the chip is aimed at only once
    // the row that carries it has stopped.
    QObject *glide = shelfGlide(grid);
    QVERIFY2(glide, "no object named shelf-glide under the grid: the wait would be empty");
    QTRY_VERIFY(!glide->property("running").toBool());
    const QPointF middle = bd->mapToItem(nullptr, QPointF(bd->width() / 2,
                                                         bd->height() / 2));
    QTest::mouseMove(window, QPoint(window->width() / 2, window->height() - 4));
    QTest::mouseMove(window, middle.toPoint());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle.toPoint());
    QTRY_COMPARE(shelf->media(), QStringList({u"bd"_s}));
    QTRY_VERIFY(bd->property("lit").toBool());
    QVERIFY(!manga->property("lit").toBool());
    // Asked for, not just remembered: the property is set before the request goes out.
    QTRY_VERIFY(pretend.heard.contains("medium=bd"));

    // And the rule the design gives them: the band leaves with the scroll, the row does
    // not. Scrolled past the band's own height, the row is at the top and the band is gone.
    //
    // After the new list has settled, not during: a filter starts the shelf again, and a
    // new list is shown from its beginning — scrolling into one that is still arriving is
    // scrolling something that is about to be put back.
    QTest::qWait(400);
    QTest::mouseMove(window, QPoint(window->width() - 2, 2));
    grid->setProperty("contentY",
                      grid->property("contentY").toReal() + band->height() + 40);
    auto *appBar = window->findChild<QQuickItem *>(u"app-bar"_s);
    QVERIFY(appBar);
    QTRY_COMPARE(pills->mapToItem(nullptr, QPointF(0, 0)).y(), appBar->height());
    QVERIFY(band->mapToItem(nullptr, QPointF(0, band->height())).y()
            < appBar->height());
}


/// The pointer emphasises; it does not scroll, and it does not share. A cover cut by the
/// bottom edge pulled the shelf up under a pointer that was only passing, because hovering
/// wrote the view's current item. And a chip the keyboard had been left on stayed ringed
/// beside the hovered cover, so Enter opened the one nobody was looking at.
void CrossesTheSeam::hovering_a_cover_neither_scrolls_the_shelf_nor_leaves_a_second_thing_lit()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 40; ++i) {
        many << aSeries(u"s%1"_s.arg(i), u"Série %1"_s.arg(i), 3, false);
    }
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"), aPage(many));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *pills = window->findChild<QQuickItem *>(u"filter-pills"_s);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(pills);
    QVERIFY(grid);
    QTRY_VERIFY(pills->isVisible());
    QTRY_COMPARE(grid->property("count").toInt(), 40);
    // After the list has settled: the shelf puts itself back at its beginning while a page
    // is landing, and that is not the pointer moving it.
    QTest::qWait(400);

    // A cover the bottom edge cuts through, hovered on the part of it that shows.
    const qreal gridBottom = grid->mapToItem(nullptr, QPointF(0, grid->height())).y();
    QQuickItem *cut = nullptr;
    for (int i = 0; i < 40 && !cut; ++i) {
        auto *frame = itemNamed(grid, u"cover-frame-s%1"_s.arg(i));
        if (!frame || !frame->isVisible())
            continue;
        const qreal top = frame->mapToItem(nullptr, QPointF(0, 0)).y();
        const qreal bottom = frame->mapToItem(nullptr, QPointF(0, frame->height())).y();
        if (top < gridBottom - 20 && bottom > gridBottom)
            cut = frame;
    }
    QVERIFY2(cut, "no cover is cut by the bottom edge: the window is too tall to test this");
    const qreal before = grid->property("contentY").toReal();
    const QPointF cutTop = cut->mapToItem(nullptr, QPointF(cut->width() / 2, 0));
    QTest::mouseMove(window, QPoint(int(cutTop.x()), int(cutTop.y()) + 10), 20);
    QTest::qWait(400);
    QCOMPARE(grid->property("contentY").toReal(), before);

    // The keyboard left on a chip, then a cover hovered: one thing lit, and it is the cover.
    auto *unread = itemNamed(pills, u"chip-UNREAD"_s);
    auto *unreadRing = itemNamed(pills, u"chip-UNREAD-focus"_s);
    auto *first = itemNamed(grid, u"cover-frame-s0"_s);
    auto *firstRing = itemNamed(grid, u"focus-s0"_s);
    QVERIFY(unread);
    QVERIFY(unreadRing);
    QVERIFY(first);
    QVERIFY(firstRing);
    QTest::mouseMove(window, QPoint(window->width() - 2, 2), 20);
    unread->forceActiveFocus(Qt::TabFocusReason);
    keysInCharge(window);
    QTRY_VERIFY(unreadRing->isVisible());

    const auto centreOf = [](QQuickItem *item) {
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    };
    QTest::mouseMove(window, centreOf(first), 20);
    QTRY_VERIFY(firstRing->isVisible());
    QTRY_VERIFY(!unreadRing->isVisible());
    QVERIFY(unread->hasActiveFocus());

    // Leaving the cover does not bring the ring back on its own: nobody went back to the
    // chip by moving the mouse away from a cover.
    QTest::mouseMove(window, QPoint(window->width() - 2, 2), 20);
    QTRY_VERIFY(!firstRing->isVisible());
    QTest::qWait(200);
    QVERIFY(!unreadRing->isVisible());
    QVERIFY(unread->hasActiveFocus());

    // Enter acts on what holds the focus — the chip, not the cover under the pointer —
    // and hands the emphasis back to the keyboard as it does, so the ring shows where it
    // acted. It used to act on nothing the first time, which read as Enter not working.
    QTest::mouseMove(window, centreOf(first), 20);
    QTRY_VERIFY(firstRing->isVisible());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(unreadRing->isVisible());
    QTRY_VERIFY(!firstRing->isVisible());
    QVERIFY(unread->hasActiveFocus());
    QTRY_VERIFY(pretend.heard.contains("read=UNREAD"));

    // And a key that moves brings the ring back by moving it: hovered, left, then Right —
    // the next chip is lit, from where the keyboard had been left.
    auto *read = itemNamed(pills, u"chip-READ"_s);
    auto *readRing = itemNamed(pills, u"chip-READ-focus"_s);
    QVERIFY(read);
    QVERIFY(readRing);
    QTRY_VERIFY(unread->hasActiveFocus());
    // Found again: lighting the chip asked for the shelf anew, and its tiles were rebuilt.
    QTest::qWait(400);
    QTRY_VERIFY((first = itemNamed(grid, u"cover-frame-s0"_s)));
    QTRY_VERIFY((firstRing = itemNamed(grid, u"focus-s0"_s)));
    QTest::mouseMove(window, QPoint(window->width() - 2, 2), 20);
    QTest::mouseMove(window, centreOf(first), 20);
    QTRY_VERIFY(firstRing->isVisible());
    QTest::mouseMove(window, QPoint(window->width() - 2, 2), 20);
    QTRY_VERIFY(!firstRing->isVisible());
    QVERIFY(!unreadRing->isVisible());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(read->hasActiveFocus());
    QTRY_VERIFY(readRing->isVisible());
}


/// A click inside the open filter panel belongs to the panel. It went through to the
/// cover drawn underneath, and the series opened over the panel somebody was using.
void CrossesTheSeam::a_click_in_the_filter_panel_does_not_open_the_series_behind_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 40; ++i) {
        many << aSeries(u"s%1"_s.arg(i), u"Série %1"_s.arg(i), 3, false);
    }
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"), aPage(many));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 40);

    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *panel = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(panel);
    // Green while its panel is open, and only then.
    QVERIFY(!button->property("held").toBool());
    QVERIFY(QMetaObject::invokeMethod(panel, "open"));
    QTRY_VERIFY(panel->property("opened").toBool());
    QVERIFY(button->property("held").toBool());

    // A point of the panel's own surface with a cover underneath it: its padding, near
    // the bottom edge, where no control of the panel takes the press for itself.
    auto *content = panel->property("contentItem").value<QQuickItem *>();
    QVERIFY(content);
    QQuickItem *surface = content->parentItem();
    QVERIFY(surface);
    const QPointF inside =
        surface->mapToScene(QPointF(24, surface->height() - 4));
    bool coverUnder = false;
    for (int i = 0; i < 40 && !coverUnder; ++i) {
        auto *frame = itemNamed(grid, u"cover-frame-s%1"_s.arg(i));
        if (frame && frame->isVisible()
            && frame->contains(frame->mapFromScene(inside)))
            coverUnder = true;
    }
    QVERIFY2(coverUnder, "no cover under the panel: this would test nothing");

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, inside.toPoint());
    QTest::qWait(300);
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QVERIFY(panel->property("opened").toBool());

    // And on what the panel draws, which is where a hand actually clicks: a heading that
    // folds its axis, and a value that narrows the shelf.
    QQuickItem *page = window->contentItem();
    QQuickItem *head = itemNamed(page, u"filter-axis-head-genre"_s);
    QVERIFY(head);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      head->mapToScene(QPointF(head->width() / 2, head->height() / 2))
                          .toPoint());
    QTest::qWait(300);
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);

    QQuickItem *rows = itemNamed(page, u"filter-axis-rows-universe"_s);
    QVERIFY(rows);
    QQuickItem *value = nullptr;
    QTRY_VERIFY((value = [rows]() -> QQuickItem * {
        for (QQuickItem *one : rows->property("contentItem").value<QQuickItem *>()
                                   ->childItems()) {
            if (one->objectName().startsWith(u"filter-value-"_s) && one->isVisible())
                return one;
        }
        return nullptr;
    }()));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      value->mapToScene(QPointF(value->width() / 2, value->height() / 2))
                          .toPoint());
    QTest::qWait(300);
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);

    // In a short window the panel is shorter, and still hangs under its button. Bounded
    // by the window alone, it was pushed up until it fitted, over the button that shuts it.
    QVERIFY(QMetaObject::invokeMethod(panel, "close"));
    QTRY_VERIFY(!panel->property("visible").toBool());
    window->setWindowState(Qt::WindowNoState);
    // 360 high, under the smallest window there is since 23/10/2026, with the minimum
    // lifted on purpose: at 560 this test's few filters fit whole, and the rule is about a
    // panel taller than its room, which a real library's filters still are at 560. It was
    // 400 until the bar and its buttons followed the window down, and gave the panel back
    // the dozen pixels that made it fit there.
    window->setMinimumSize(QSize(0, 0));
    window->resize(900, 360);
    QTRY_COMPARE(window->height(), 360);
    QTRY_VERIFY((button = reachableFilterButton(window)));
    QVERIFY(QMetaObject::invokeMethod(panel, "open"));
    QTRY_VERIFY(panel->property("opened").toBool());
    const qreal sheet = content->implicitHeight()
                        + 2 * panel->property("padding").toReal();
    QVERIFY2(panel->property("height").toReal() < sheet,
             "the panel fits whole: this would test nothing");
    const qreal buttonFoot = button->mapToScene(QPointF(0, button->height())).y();
    const qreal panelTop = surface->mapToScene(QPointF(0, 0)).y();
    const qreal panelFoot = surface->mapToScene(QPointF(0, surface->height())).y();
    QVERIFY2(panelTop >= buttonFoot,
             qPrintable(u"the panel starts at %1, over a button ending at %2"_s
                            .arg(panelTop).arg(buttonFoot)));
    QVERIFY2(panelFoot <= window->height(),
             qPrintable(u"the panel ends at %1, past a window %2 tall"_s
                            .arg(panelFoot).arg(window->height())));
}


/// A series marked read from the shelf asks for that series and nothing else. Its tile
/// fills and checks, and the two counts it moves move by one where they stand. The shelf
/// used to ask for its first hundred series again, and the counts for nothing at all.
void CrossesTheSeam::marking_a_series_read_asks_for_that_series_and_nothing_else()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    auto readNow = std::make_shared<bool>(false);
    QJsonObject koro = aSeries(u"kq"_s, u"Koro Quest"_s, 6, true);
    koro[u"readStatus"_s] = u"UNREAD"_s;
    QJsonObject parasite = aSeries(u"pa"_s, u"Parasite"_s, 8, true);
    parasite[u"readStatus"_s] = u"UNREAD"_s;
    const QJsonObject death = aSeries(u"dn"_s, u"Death Note"_s, 12, false);
    const auto reply = [](const QByteArray &body) {
        return "HTTP/1.1 200 .\r\nContent-Type: application/json\r\nContent-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    };
    const auto json = [](const QJsonObject &one) {
        return QJsonDocument(one).toJson(QJsonDocument::Compact);
    };
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("PATCH /series/kq/progress")) {
            *readNow = true;
            return reply("{}");
        }
        if (request.startsWith("GET /series/kq ")) {
            QJsonObject now = koro;
            now[u"readStatus"_s] = *readNow ? u"READ"_s : u"UNREAD"_s;
            now[u"readEntries"_s] = *readNow ? 6 : 0;
            return reply(json(now));
        }
        if (request.startsWith("GET /filters"))
            return reply(someFilters(2, 1));
        if (request.startsWith("GET /series?"))
            return reply(aPage({death, koro, parasite}));
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *pills = window->findChild<QQuickItem *>(u"filter-pills"_s);
    QVERIFY(grid);
    QVERIFY(pills);
    QTRY_COMPARE(grid->property("count").toInt(), 3);
    const auto said = [&](const QString &name) {
        const QQuickItem *text = itemNamed(pills, name);
        return text == nullptr ? QString() : text->property("text").toString();
    };
    QTRY_COMPARE(said(u"chip-READ-text"_s), u"Terminées"_s);
    QTRY_COMPARE(itemNamed(pills, u"chip-READ-tally"_s)->childItems().value(0)
                     ->property("text").toString(), u"1"_s);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-kq"_s)));
    QVERIFY(!itemNamed(tile, u"finished-kq"_s)->isVisible());

    pretend.heard.clear();
    auto *commands =
        engine.singletonInstance<Commands *>(qmlTypeId("Leaf", 1, 0, "Commands"));
    QVERIFY(commands);
    commands->markSeries(u"kq"_s, true);

    QTRY_VERIFY(itemNamed(tile, u"finished-kq"_s)->isVisible());
    const auto counted = [&](const QString &name) {
        const QQuickItem *badge = itemNamed(pills, name);
        return badge == nullptr ? QString()
                                : badge->childItems().value(0)->property("text").toString();
    };
    QTRY_COMPARE(counted(u"chip-READ-tally"_s), u"2"_s);
    QCOMPARE(said(u"chip-READ-text"_s), u"Terminées"_s);
    QCOMPARE(counted(u"chip-UNREAD-tally"_s), u"1"_s);
    QCOMPARE(said(u"chip-UNREAD-text"_s), u"Non lues"_s);
    // Long enough for anything else to have gone out.
    QTest::qWait(300);
    const QByteArray &heard = pretend.heard;
    QVERIFY(heard.contains("PATCH /series/kq/progress"));
    QCOMPARE(heard.count("GET /series/kq "), 1);
    QVERIFY2(!heard.contains("GET /series?"), heard.constData());
    QVERIFY2(!heard.contains("GET /filters"), heard.constData());
}


/// The field, end to end: what is typed reaches the shelf as a query and `/search` as a
/// question, the files come back as lines above the grid, and the band goes — you are
/// looking for something precise, and being told where you were is noise at that moment.
/// Thirteen tests cover the model; this one covers that the screen is wired to it.
void CrossesTheSeam::typing_in_the_bar_searches_the_shelf_and_lists_what_it_found()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"pd"_s, u"Parasite · Édition Deluxe"_s, 8, false)}, 6));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    QJsonArray foundFiles;
    for (int number = 1; number <= 4; ++number) {
        QJsonObject hit{
            {u"kind"_s, u"ENTRY"_s},
            {u"id"_s, u"pd-v%1"_s.arg(number)},
            {u"label"_s, u"Tome %1"_s.arg(number)},
            {u"seriesId"_s, u"pd"_s},
            {u"seriesName"_s, u"Parasite · Édition Deluxe"_s},
            {u"entryId"_s, u"pd-v%1"_s.arg(number)},
            {u"entryKind"_s, u"VOLUME"_s},
            {u"entryNumber"_s, double(number)},
            {u"entryPageCount"_s, 190},
        };
        // The last is a chapter whose title is markup: the files' words, shown as written.
        if (number == 4) {
            hit[u"kind"_s] = u"CHAPTER"_s;
            hit[u"label"_s] = u"<b>x</b>"_s;
            hit[u"chapterLabel"_s] = u"Chap.\u00A031"_s;
            hit[u"chapterTitle"_s] = u"<b>x</b>"_s;
        }
        foundFiles << hit;
    }
    const QByteArray hitsReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{{u"items"_s, foundFiles},
                                  // Four are in hand; sixty is the exact tab and heading.
                                  {u"total"_s, 4},
                                  {u"fileTotal"_s, 60},
                                  {u"page"_s, 0},
                                  {u"size"_s, 50}})
            .toJson(QJsonDocument::Compact));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, filtersReply, hitsReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /search"))
            return hitsReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(field);
    QVERIFY(band);
    QTRY_VERIFY(band->isVisible());

    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);

    QTest::mouseMove(window, QPoint(window->width() - 2, 2));
    field->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(field->hasActiveFocus());
    pretend.heard.clear();
    // One letter, and the wiring is what this asserts — not how many keys make a word.
    // Eight of them would put eight searches and eight shelf reloads in flight at once,
    // and the forty-line server answers one request per connection: the last answer, the
    // one that matters, would be the one nobody ever sends. That the client asks again on
    // every keystroke is worth knowing, and is not this test's subject.
    QTest::keyClick(window, Qt::Key_P);

    QTRY_COMPARE(shelf->query(), u"p"_s);
    QTRY_VERIFY(pretend.heard.contains("q=p&"));
    QTRY_VERIFY(pretend.heard.contains("GET /search"));

    // Proposal one: series first in a bounded preview, then four detailed file lines.
    // Neither action expands those lines in place; each switches to a persistent scope.
    auto *workspace = window->findChild<QQuickItem *>(u"search-workspace"_s);
    auto *overview = window->findChild<QQuickItem *>(u"search-overview"_s);
    auto *results = window->findChild<QQuickItem *>(u"search-overview-files"_s);
    QVERIFY(workspace);
    QVERIFY(overview);
    QVERIFY(results);
    QTRY_VERIFY(workspace->isVisible());
    QTRY_VERIFY(overview->isVisible());

    auto *seriesHeading = itemNamed(workspace, u"overview-series-heading"_s);
    QVERIFY(seriesHeading);
    QTRY_COMPARE(seriesHeading->property("text").toString(), u"Séries · 6"_s);

    auto *scopeFilters = itemNamed(workspace, u"search-series-filters"_s);
    QVERIFY(scopeFilters);
    QVERIFY(!scopeFilters->isVisible());

    // A preview is exactly one row. At the smallest window there is, six matches therefore
    // leave one explicit route to the complete scope instead of growing a second row in
    // place.
    const QSize originalSize = window->size();
    window->resize(Widths::MinimumWindowWidth, originalSize.height());
    auto *seeAllSeries = itemNamed(workspace, u"see-all-series"_s);
    QVERIFY(seeAllSeries);
    QTRY_VERIFY(seeAllSeries->isVisible());
    QCOMPARE(seeAllSeries->property("label").toString(), u"Voir les 6 séries"_s);
    // The two ways to a whole scope are drawn alike: as wide as their words, chevron
    // included, from the same left edge. The series' ran the window's width and the
    // files' the column's, each chevron far from its words and at its own place.
    auto *seeAllFiles = itemNamed(workspace, u"see-all-files"_s);
    QVERIFY(seeAllFiles);
    QTRY_VERIFY(seeAllFiles->isVisible());
    for (QQuickItem *link : {seeAllSeries, seeAllFiles}) {
        QCOMPARE(link->width(), link->implicitWidth());
        QVERIFY2(link->width() < link->parentItem()->width() / 2,
                 qPrintable(link->objectName()));
    }
    QCOMPARE(seeAllSeries->mapToScene(QPointF(0, 0)).x(),
             seeAllFiles->mapToScene(QPointF(0, 0)).x());
    window->resize(originalSize);

    workspace->setProperty("mode", 1);
    QTRY_VERIFY(scopeFilters->isVisible());
    workspace->setProperty("mode", 0);
    QTRY_VERIFY(!scopeFilters->isVisible());

    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = itemNamed(results, u"search-result-pd-v1"_s)));
    QVERIFY(row->isVisible());
    auto *context = itemNamed(row, u"search-context-pd-v1"_s);
    QVERIFY(context);
    QCOMPARE(context->property("text").toString(),
             u"Parasite · Édition Deluxe · 190 pages"_s);

    // A chapter is named as the reader names it, and its title — markup here — is drawn
    // as the characters it is, on both lines of the row.
    QQuickItem *chapterRow = nullptr;
    QTRY_VERIFY((chapterRow = itemNamed(results, u"search-result-pd-v4"_s)));
    auto *chapterName = itemNamed(chapterRow, u"search-name-pd-v4"_s);
    auto *chapterContext = itemNamed(chapterRow, u"search-context-pd-v4"_s);
    QVERIFY(chapterName);
    QVERIFY(chapterContext);
    QCOMPARE(chapterName->property("text").toString(),
             u"Chap.\u00A031\u00A0: <b>x</b>"_s);
    QCOMPARE(chapterName->property("textFormat").toInt(), int(Qt::PlainText));
    QCOMPARE(chapterContext->property("textFormat").toInt(), int(Qt::PlainText));

    auto *heading = itemNamed(workspace, u"search-files-heading"_s);
    QVERIFY(heading);
    QCOMPARE(heading->property("text").toString(), u"Fichiers · 60"_s);

    auto *overviewTab = itemNamed(workspace, u"search-tab-overview"_s);
    auto *seriesTab = itemNamed(workspace, u"search-tab-series"_s);
    auto *filesTab = itemNamed(workspace, u"search-tab-files"_s);
    QVERIFY(overviewTab);
    QVERIFY(seriesTab);
    QVERIFY(filesTab);
    QCOMPARE(itemNamed(filesTab, u"search-tab-files-text"_s)
                 ->property("text").toString(),
             u"Fichiers · 60"_s);

    // Hover only paints. The field keeps receiving text until a click or a navigation key
    // deliberately moves the focus elsewhere.
    const QPoint filesTabCentre = filesTab
                                      ->mapToItem(window->contentItem(),
                                                  QPointF(filesTab->width() / 2.0,
                                                          filesTab->height() / 2.0))
                                      .toPoint();
    QTest::mouseMove(window, filesTabCentre, 20);
    QTRY_VERIFY(field->hasActiveFocus());

    // A keyboard arrival owns the accent ring. A mouse click may focus the command so
    // keys keep working from there, but it must not leave a second outline around an
    // already selected pill.
    auto *overviewFocus = itemNamed(overviewTab, u"search-tab-overview-focus"_s);
    QVERIFY(overviewFocus);
    overviewTab->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(overviewFocus->isVisible());
    field->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(field->hasActiveFocus());
    const QPoint overviewTabCentre = overviewTab
                                         ->mapToItem(window->contentItem(),
                                                     QPointF(overviewTab->width() / 2.0,
                                                             overviewTab->height() / 2.0))
                                         .toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, overviewTabCentre);
    QTRY_VERIFY(overviewTab->hasActiveFocus());
    QVERIFY(!overviewFocus->isVisible());
    QVERIFY(!field->hasActiveFocus());

    // Scrollable content recedes under a quiet paper veil at either edge instead of
    // ending on a hard cut. Each veil appears only when there is content beyond it.
    auto *topVeil = itemNamed(workspace, u"overview-scroll-veil-top"_s);
    auto *bottomVeil = itemNamed(workspace, u"overview-scroll-veil-bottom"_s);
    QVERIFY(topVeil);
    QVERIFY(bottomVeil);
    QTRY_VERIFY(bottomVeil->property("shown").toBool());
    overview->setProperty("contentY", 24.0);
    QTRY_VERIFY(topVeil->property("shown").toBool());
    overview->setProperty("contentY", 0.0);

    auto *seeAll = itemNamed(workspace, u"see-all-files"_s);
    QVERIFY(seeAll);
    QVERIFY(seeAll->isVisible());
    QVERIFY(QMetaObject::invokeMethod(seeAll, "triggered"));
    auto *allFiles = itemNamed(workspace, u"search-all-files"_s);
    QVERIFY(allFiles);
    QTRY_VERIFY(allFiles->isVisible());
    QVERIFY(!overview->isVisible());
    QTRY_VERIFY(scopeFilters->isVisible());

    // And the band goes: you are looking for something precise.
    QTRY_VERIFY(!band->isVisible());

    // Escape clears the field before it means anything else.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(shelf->query().isEmpty());
    QTRY_VERIFY(band->isVisible());
}


/// An overview of a single section is that section, with a heading above it and one more
/// step to reach it. When only files matched, their scope opens straight away — and the
/// moment the reader names a scope themselves, later answers leave them where they are.
void CrossesTheSeam::a_search_that_found_only_files_opens_their_scope()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    // No series bears the name, so the series scope has nothing and the overview would
    // be a heading, an emptiness, and a route to the one section that holds anything.
    const QByteArray emptyPage =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}, 0));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    QJsonArray foundFiles;
    for (int number = 1; number <= 3; ++number) {
        foundFiles << QJsonObject{
            {u"kind"_s, u"ENTRY"_s},
            {u"id"_s, u"pd-v%1"_s.arg(number)},
            {u"label"_s, u"Tome %1"_s.arg(number)},
            {u"seriesId"_s, u"pd"_s},
            {u"seriesName"_s, u"Parasite · Édition Deluxe"_s},
            {u"entryId"_s, u"pd-v%1"_s.arg(number)},
            {u"entryKind"_s, u"VOLUME"_s},
            {u"entryNumber"_s, double(number)},
            {u"entryPageCount"_s, 190},
        };
    }
    const QByteArray hitsReply =
        aReply(200, QByteArrayLiteral("application/json"),
               QJsonDocument(QJsonObject{{u"items"_s, foundFiles},
                                         {u"total"_s, 3},
                                         {u"fileTotal"_s, 3},
                                         {u"page"_s, 0},
                                         {u"size"_s, 50}})
                   .toJson(QJsonDocument::Compact));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [emptyPage, nextReply, filtersReply, hitsReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /search"))
            return hitsReply;
        return request.startsWith("GET /series?") ? emptyPage : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);
    QTest::mouseMove(window, QPoint(window->width() - 2, 2));
    field->forceActiveFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(field->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_P);

    auto *workspace = window->findChild<QQuickItem *>(u"search-workspace"_s);
    QVERIFY(workspace);
    QTRY_VERIFY(workspace->isVisible());

    auto *allFiles = itemNamed(workspace, u"search-all-files"_s);
    auto *overview = window->findChild<QQuickItem *>(u"search-overview"_s);
    QVERIFY(allFiles);
    QVERIFY(overview);
    QTRY_COMPARE(workspace->property("mode").toInt(), 2);
    QTRY_VERIFY(allFiles->isVisible());
    QVERIFY(!overview->isVisible());

    // The tabs are still the way back, and taking one settles the scope: it is the
    // reader's choice from then on, not a shape the counts keep deciding.
    auto *overviewTab = itemNamed(workspace, u"search-tab-overview"_s);
    QVERIFY(overviewTab);
    QVERIFY(QMetaObject::invokeMethod(workspace, "selectMode", Q_ARG(QVariant, 0)));
    QTRY_VERIFY(overview->isVisible());
    QVERIFY(workspace->property("scopeChosen").toBool());
    QCOMPARE(workspace->property("mode").toInt(), 0);
}


/// The second click on the criterion in force is the only way to reverse an order, so it
/// is clicked here rather than invoked: a signal emitted by hand would pass while the
/// real press was being eaten by the menu.
void CrossesTheSeam::clicking_the_order_in_force_a_second_time_reverses_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    QCOMPARE(shelf->sort(), u"name"_s);
    QCOMPARE(shelf->sortDirection(), u"asc"_s);

    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    QVERIFY(sortButton);
    auto *menu = sortButton->findChild<QObject *>(u"sort-menu"_s);
    QVERIFY(menu);

    const auto clickOption = [&](const QString &name) {
        QVERIFY(QMetaObject::invokeMethod(menu, "open"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QQuickItem *option = nullptr;
        QTRY_VERIFY((option = window->findChild<QQuickItem *>(name)));
        QTRY_VERIFY(option->width() > 0);
        const QPoint centre =
            option->mapToScene(QPointF(option->width() / 2.0, option->height() / 2.0))
                .toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centre);
        // Gone, and not only closing. `opened` turns false when the exit transition
        // *starts*, and since Qt 6.10 an `open()` during those 80 ms is ignored: the next
        // option was asked for on a menu that never came back.
        QTRY_VERIFY(!menu->property("visible").toBool());
    };

    // A different criterion first: it is selected, in its own familiar direction.
    clickOption(u"sort-option-volumes"_s);
    QTRY_COMPARE(shelf->sort(), u"volumes"_s);
    QCOMPARE(shelf->sortDirection(), u"desc"_s);

    // And the same one again, which is the reversal.
    clickOption(u"sort-option-volumes"_s);
    QTRY_COMPARE(shelf->sortDirection(), u"asc"_s);
    QVERIFY(shelf->sortReversed());

    // A third time comes back rather than staying reversed for good.
    clickOption(u"sort-option-volumes"_s);
    QTRY_COMPARE(shelf->sortDirection(), u"desc"_s);
}


/// Against a server that honours the direction, the tiles on screen come back in the
/// other order. Every other test of this stops at the model: a shelf whose rows were
/// reordered and whose grid was not looks, to the person holding the mouse, exactly like
/// a shelf that ignored the click.
void CrossesTheSeam::reversing_the_order_reorders_the_tiles_on_screen()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    const QByteArray forwards = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false),
               aSeries(u"dn"_s, u"Death Note"_s, 6, false),
               aSeries(u"kq"_s, u"Koro Quest"_s, 5, false)},
              3));
    const QByteArray backwards = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"kq"_s, u"Koro Quest"_s, 5, false),
               aSeries(u"dn"_s, u"Death Note"_s, 6, false),
               aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)},
              3));
    // The whole of what a server honouring `direction` does, and nothing else: the same
    // three series, the other way round.
    pretend.answerFor = [forwards, backwards, emptyNext,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (!request.startsWith("GET /series?"))
            return coverReply;
        return request.contains("direction=desc") ? backwards : forwards;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 3);

    // Where each tile actually sits, which is the only thing the reader can see. Read
    // from the scene rather than from the model: the question is whether the grid moved.
    const auto leftEdgeOf = [grid](const QString &id) {
        QQuickItem *tile = itemNamed(grid, u"tile-"_s + id);
        return tile ? tile->mapToScene(QPointF(0, 0)).x() : -1.0;
    };

    QTRY_VERIFY(leftEdgeOf(u"kq"_s) > 0);
    QVERIFY(leftEdgeOf(u"ac"_s) < leftEdgeOf(u"dn"_s));
    QVERIFY(leftEdgeOf(u"dn"_s) < leftEdgeOf(u"kq"_s));

    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    // Already on `name`, so this is the second click: the reversal.
    shelf->sortBy(u"name"_s);
    QCOMPARE(shelf->sortDirection(), u"desc"_s);

    QTRY_VERIFY(leftEdgeOf(u"kq"_s) < leftEdgeOf(u"ac"_s));
    QVERIFY(leftEdgeOf(u"kq"_s) < leftEdgeOf(u"dn"_s));
    QVERIFY(leftEdgeOf(u"dn"_s) < leftEdgeOf(u"ac"_s));
}


/// The filter button opens every axis the library can be narrowed by — the two the row
/// draws and the ones it cannot. Narrowing by one of those has to show somewhere: a
/// shelf cut to three series with nothing on screen saying why looks broken.
void CrossesTheSeam::the_filter_button_opens_every_axis_and_a_choice_shows_in_the_row()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}, 1));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *panel = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(panel);
    QVERIFY(!panel->property("opened").toBool());

    QVERIFY(QMetaObject::invokeMethod(panel, "open"));
    QTRY_VERIFY(panel->property("opened").toBool());

    // Four axes: genre, universe, language and author. The panel has the room the row
    // has not, so nothing is dropped for being long — and it leaves out the two the row
    // draws, which sit as pills an inch below the button and were offered twice.
    QTRY_COMPARE(panel->property("axes").toList().size(), 4);
    QQuickItem *page = window->contentItem();
    for (const QString &axis : {u"genre"_s, u"universe"_s, u"language"_s, u"author"_s}) {
        QVERIFY2(itemNamed(page, u"filter-axis-"_s + axis),
                 qPrintable(u"no axis "_s + axis));
    }
    for (const QString &axis : {u"read"_s, u"medium"_s}) {
        QVERIFY2(!itemNamed(page, u"filter-axis-"_s + axis),
                 qPrintable(u"the row already draws "_s + axis));
        QVERIFY2(itemNamed(page, u"filter-chips"_s), "no row of pills");
    }

    // A short axis is open; a long one is folded and carries a field of its own, so that
    // fourteen authors are something to search rather than something to hunt through.
    QQuickItem *genreBody = itemNamed(page, u"filter-axis-body-genre"_s);
    QQuickItem *authorBody = itemNamed(page, u"filter-axis-body-author"_s);
    QVERIFY(genreBody);
    QVERIFY(authorBody);
    QVERIFY(genreBody->isVisible());
    QVERIFY(!authorBody->isVisible());
    QVERIFY(itemNamed(page, u"filter-axis-search-author"_s));
    QQuickItem *genreField = itemNamed(page, u"filter-axis-search-genre"_s);
    QVERIFY(genreField);
    QVERIFY(!genreField->isVisible());

    // A language is a word, not a tag: the panel says « Français », not « fr ».
    auto *french = itemNamed(page, u"filter-value-text-fr"_s);
    QVERIFY(french);
    QCOMPARE(french->property("text").toString(), u"Français 9"_s);

    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    pretend.heard.clear();
    QVERIFY(QMetaObject::invokeMethod(panel, "toggle", Q_ARG(QVariant, u"genre"_s),
                                      Q_ARG(QVariant, u"Horreur"_s)));

    // It goes out under the contract's own name, once the hand has stopped.
    QTRY_VERIFY(pretend.heard.contains("genre=Horreur"));
    QCOMPARE(shelf->narrowing().value(u"genre"_s).toStringList(),
             QStringList({u"Horreur"_s}));

    // And it is on screen: the row says what you are looking at, whatever axis said it.
    auto *chip = itemNamed(page, u"chip-Horreur"_s);
    QVERIFY2(chip, "a filter in force with nothing on screen saying so");
    QTRY_VERIFY(chip->isVisible());
    QCOMPARE(chip->property("lit").toBool(), true);

    // The button counts every axis, not only the two the row draws — it sits at the
    // head of that row and has to say, while the panel is shut, that something is in
    // force on an axis no pill shows.
    auto *pills = itemNamed(page, u"filter-pills"_s);
    QVERIFY(pills);
    QCOMPARE(pills->property("litCount").toInt(), 1);

    // « Tout effacer » appears only once there is something to clear, and empties every
    // axis at once — the only way out of a selection spread across eight of them.
    auto *clear = itemNamed(page, u"clear-every-filter"_s);
    QVERIFY(clear);
    QVERIFY(clear->isVisible());
    shelf->filterBy({});
    QTRY_COMPARE(pills->property("litCount").toInt(), 0);
    QTRY_VERIFY(!clear->isVisible());
}


/// Three hundred authors is a list, not a wall three hundred items tall. The axis is as
/// tall as five of them and scrolls; without that, one axis of a library this size made
/// the panel nine thousand pixels long and built every row to draw the five on screen.
void CrossesTheSeam::an_axis_of_three_hundred_values_stays_the_height_of_five()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}, 1));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), manyFilters(300));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *panel = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(panel);
    QVERIFY(QMetaObject::invokeMethod(panel, "open"));
    QTRY_VERIFY(panel->property("opened").toBool());

    QQuickItem *page = window->contentItem();
    QQuickItem *axis = nullptr;
    QTRY_VERIFY((axis = itemNamed(page, u"filter-axis-author"_s)));
    // Folded, because it is long — and it says how many are behind it without opening.
    QCOMPARE(textNamed(page, u"filter-axis-tally-author"_s),
             u"300"_s);
    QQuickItem *authorBody = itemNamed(page, u"filter-axis-body-author"_s);
    QVERIFY(authorBody);
    QVERIFY(!authorBody->isVisible());

    axis->setProperty("open", true);
    QQuickItem *rows = itemNamed(page, u"filter-axis-rows-author"_s);
    QVERIFY(rows);
    QTRY_COMPARE(rows->property("count").toInt(), 300);

    // Five rows tall whatever the three hundred, and only a handful of them built. A
    // row's height is the axis's own, which follows the window and the text size.
    QCOMPARE(rows->height(), 5.0 * axis->property("rowHeight").toReal());
    QVERIFY2(itemsNamed(rows, u"filter-value-Auteur 0001"_s).size() == 1,
             "the first row was not built");
    QVERIFY2(itemsNamed(rows, u"filter-value-Auteur 0300"_s).isEmpty(),
             "a row three hundred places down was built to draw five");

    // And its own field narrows it, which is the way through a list this long.
    auto *field = itemNamed(page, u"filter-axis-search-author"_s);
    QVERIFY(field);
    QVERIFY(field->isVisible());
    axis->setProperty("looking", u"0042"_s);
    QTRY_COMPARE(rows->property("count").toInt(), 1);
    QCOMPARE(rows->height(), axis->property("rowHeight").toReal());
}


/// Clicking the button that opened a popup closes it. The press counted as outside, so
/// the popup shut and the release opened it again — a button that looked dead.
///
/// Both buttons, because the defect was found on one and fixed on one: the toggle lives
/// in `BarButton` now, so a third button opening a third popup gets it without knowing.
void CrossesTheSeam::a_button_that_opened_a_popup_closes_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}, 1));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, filtersReply,
                         coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    // Press and release apart, with the window drawing in between: a click delivered as
    // one event never let the popup see the press, which is exactly the half of the
    // sequence that used to close it behind the button's back.
    const auto click = [window](QQuickItem *what) {
        const QPoint centre =
            what->mapToItem(window->contentItem(),
                            QPointF(what->width() / 2.0, what->height() / 2.0))
                .toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, centre);
        QTest::qWait(60);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, centre);
        QTest::qWait(60);
    };

    // The sort menu answers to the same rule, through the same button.
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    auto *sortMenu = window->findChild<QObject *>(u"sort-menu"_s);
    QVERIFY(sortButton);
    QVERIFY(sortMenu);
    click(sortButton);
    QTRY_VERIFY(sortMenu->property("opened").toBool());
    click(sortButton);
    QTRY_VERIFY2(!sortMenu->property("opened").toBool(),
                 "the sort menu reopened behind its own button");
    click(sortButton);
    QTRY_VERIFY(sortMenu->property("opened").toBool());
    QVERIFY(QMetaObject::invokeMethod(sortMenu, "close"));
    QTRY_VERIFY(!sortMenu->property("opened").toBool());

    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *panel = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(panel);
    const auto clickTheButton = [click, button] { click(button); };

    clickTheButton();
    QTRY_VERIFY(panel->property("opened").toBool());

    clickTheButton();
    QTRY_VERIFY2(!panel->property("opened").toBool(),
                 "the press closed it and the release opened it again");

    // And it still opens on the next one, rather than having learned to refuse.
    clickTheButton();
    QTRY_VERIFY(panel->property("opened").toBool());

    // The half of the gesture a synthetic click cannot deliver: on a real desktop the
    // press outside shuts the popup, and the release that follows lands on a button
    // that now finds it closed. Played out directly, because no `mouseClick` reproduces
    // it — press and release reach Qt as one event.
    QTRY_VERIFY(panel->property("opened").toBool());
    button->setProperty("popupWasOpen", true);
    QVERIFY(QMetaObject::invokeMethod(panel, "close"));
    QTRY_VERIFY(!panel->property("opened").toBool());
    QVERIFY(QMetaObject::invokeMethod(button, "press",
                                      Q_ARG(QVariant, QVariant(true))));
    QTest::qWait(80);
    QVERIFY2(!panel->property("opened").toBool(),
             "the release reopened what the press had just closed");

    // And the next gesture, which starts with the panel closed, opens it.
    clickTheButton();
    QTRY_VERIFY(panel->property("opened").toBool());
}


/// The settings button finally goes somewhere. It was left unwired because the Loader
/// was pinned to the shelf: opening a destination nothing draws changed the stack,
/// showed the same page, and spent the next Escape popping what nobody had seen.
void CrossesTheSeam::the_settings_button_opens_a_screen_and_escape_comes_back()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}, 1));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray healthReply =
        aReply(200, QByteArrayLiteral("application/json"),
               QJsonDocument(QJsonObject{{u"status"_s, u"ok"_s},
                                         {u"api"_s, 1},
                                         {u"format"_s, 1},
                                         {u"library"_s, 6},
                                         {u"localDrop"_s, true}})
                   .toJson(QJsonDocument::Compact));
    const QByteArray scanReply =
        aReply(200, QByteArrayLiteral("application/json"),
               QJsonDocument(QJsonObject{
                   {u"state"_s, u"DONE"_s},
                   {u"finishedAt"_s, 1788463370000LL},
                   {u"report"_s,
                    QJsonObject{{u"counts"_s,
                                 QJsonObject{{u"universes"_s, 1},
                                             {u"works"_s, 5},
                                             {u"editions"_s, 6},
                                             {u"entries"_s, 59},
                                             {u"chapters"_s, 546},
                                             {u"pages"_s, 0},
                                             {u"reanalysed"_s, 0}}}}}})
                   .toJson(QJsonDocument::Compact));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    // Answered here so the row of pills is drawn: the filter button lives at its head,
    // and this slot has to leave the shelf with the panel open.
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    // Seated as the principal, the one profile with a library tab to open.
    pretend.answerFor = seatedAsPrincipal([pageReply, emptyNext, healthReply, scanReply,
                                           filtersReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        if (request.startsWith("GET /health"))
            return healthReply;
        if (request.startsWith("GET /scan"))
            return scanReply;
        if (request.startsWith("GET /filters"))
            return filtersReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());
    QQuickItem *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);

    // Opened here to be found shut on the other side of the navigation: a popup lives
    // in the overlay and outlives the button it hangs from, so hiding the bar's row
    // left the filters over the settings, narrowing a shelf nobody could see.
    // By its own button, and there are two of them on this page: the shelf's row of
    // pills and the one the search workspace draws. Only the shelf's is on screen.
    QQuickItem *filterButton = nullptr;
    QTRY_VERIFY((filterButton = reachableFilterButton(window)));
    auto *filters = filterButton->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(filters);
    QVERIFY(QMetaObject::invokeMethod(filters, "open"));
    QTRY_VERIFY(filters->property("opened").toBool());

    auto *button = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(button);
    QVERIFY(QMetaObject::invokeMethod(button, "triggered"));
    QTRY_VERIFY(!filters->property("opened").toBool());
    // And waited out, not merely flagged shut. Without this the Escape below reached
    // the window while the panel was still winding down and was swallowed on roughly
    // one run in three — the page stayed on the settings, with an empty search field
    // and no shortcut fired. What exactly ate the key was not established; that it
    // stops once the popup is finished is.
    QTRY_VERIFY(!filters->property("visible").toBool());

    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = window->findChild<QQuickItem *>(u"settings-view"_s)));
    // The shelf goes out of sight and not out of existence. Destroyed and rebuilt it
    // lost its scroll, decoded every cover again and flashed its skeleton on the way
    // back, over a page the reader had already read.
    QTRY_VERIFY(!grid->isVisible());
    QCOMPARE(window->findChild<QQuickItem *>(u"shelf-grid"_s), grid);

    // A state and not a table of facts: what a reader needs of a server is whether
    // their books are there. The address and the version are nowhere on this screen.
    QQuickItem *page = window->contentItem();
    QTRY_COMPARE(textNamed(page, u"connection-label"_s),
                 u"Bibliothèque connectée"_s);
    QCOMPARE(textNamed(page, u"connection-detail"_s),
             u"6 séries"_s);
    QVERIFY2(!itemNamed(page, u"settings-versions-label"_s),
             "the server's version is on a reader's settings screen");

    // The one preference Leaf has, and the three answers to it.
    QVERIFY(itemNamed(page, u"appearance-contrast"_s));
    QVERIFY(itemNamed(page, u"appearance-light_mode"_s));
    QVERIFY(itemNamed(page, u"appearance-dark_mode"_s));

    // And a way back that names where it goes.
    auto *back = window->findChild<QQuickItem *>(u"back-button"_s);
    QVERIFY(back);
    QTRY_VERIFY(back->isVisible());
    QVERIFY2(back->property("label").toString().contains(u"étagère"_s),
             qPrintable(back->property("label").toString()));

    // The scan lives behind the library's pill, and what it counted is said in French
    // here rather than arriving as a paragraph the vocabulary file could not reach.
    QTRY_VERIFY(itemNamed(page, u"settings-tab-library"_s));
    QVariant library;
    QVERIFY(QMetaObject::invokeMethod(view, "sectionIndex", Q_RETURN_ARG(QVariant, library),
                                      Q_ARG(QVariant, u"library"_s)));
    QVERIFY(QMetaObject::invokeMethod(itemNamed(page, u"settings-tabs"_s), "selected",
                                      Q_ARG(int, library.toInt())));
    QTRY_COMPARE(textNamed(page, u"settings-scan-counts-label"_s),
                 u"1 univers, 6 séries, 59 éléments, 546 chapitres"_s);

    // The button goes back to the page underneath — the same one, item for item, which
    // is the whole point of leaving it there.
    QVERIFY(QMetaObject::invokeMethod(back, "triggered"));
    QTRY_VERIFY(grid->isVisible());
    QCOMPARE(window->findChild<QQuickItem *>(u"shelf-grid"_s), grid);
    // And the way back went with the page it belonged to. The bar's own button, so it is
    // hidden and not deleted — but looked for again rather than kept: while it led the
    // settings' tabs the Loader deleted it on the way out, and `back->isVisible()` here
    // read freed memory for however long the allocator left the bytes recognisable.
    QTRY_VERIFY(!window->findChild<QQuickItem *>(u"back-button"_s)->isVisible());

    // And Escape does the same, rather than being spent on a page nobody saw.
    QVERIFY(QMetaObject::invokeMethod(button, "triggered"));
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"settings-view"_s));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(grid->isVisible());
    QTRY_VERIFY(!window->findChild<QQuickItem *>(u"settings-view"_s));
}


/// A setup that was never finished says what is missing and where it goes — the one
/// moment the technical detail helps rather than clutters.
///
/// It is also the only test that draws those sentences, and a paragraph is where a
/// binding loop hides: a wrapped text with nothing in it is never laid out, so a loop
/// in it costs nothing until somebody's key is missing.
void CrossesTheSeam::a_setup_that_is_not_finished_says_what_is_missing()
{
    qputenv("LEAF_ADDRESS", QByteArrayLiteral("http://127.0.0.1:1"));
    qunsetenv("LEAF_KEY");

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *button = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(button);
    QVERIFY(QMetaObject::invokeMethod(button, "triggered"));
    QTRY_VERIFY(window->findChild<QQuickItem *>(u"settings-view"_s));

    QQuickItem *page = window->contentItem();
    QTRY_COMPARE(textNamed(page, u"connection-label"_s),
                 u"Pas de connexion"_s);

    // The sentence names the file it wants and the variable that would do instead.
    // `Settings` writes it: it is the one that knows which of the two is absent.
    auto *detail = itemNamed(page, u"connection-detail"_s);
    QVERIFY(detail);
    QTRY_VERIFY(!detail->property("text").toString().isEmpty());
    QVERIFY2(detail->property("text").toString().contains(u"LEAF_KEY"_s),
             qPrintable(detail->property("text").toString()));
    QVERIFY(detail->isVisible());
    QVERIFY(detail->height() > 0);
}


/// Nothing started is not an empty card: the header has to give its height back, or the
/// grid keeps a hole where the band would have been.
void CrossesTheSeam::nothing_started_leaves_no_band_and_no_gap()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, false)}));
    const QByteArray emptyNext =
        aReply(200, QByteArrayLiteral("application/json"), QByteArrayLiteral("[]"));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, emptyNext, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return emptyNext;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(band);
    QTRY_COMPARE(band->height(), 0.0);
    QVERIFY(!band->isVisible());

    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *appBar = window->findChild<QQuickItem *>(u"app-bar"_s);
    QVERIFY(grid);
    QVERIFY(appBar);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-ac"_s)));
    QCOMPARE(tile->mapToItem(nullptr, QPointF(0, 0)).y(), qreal(appBar->height()));
}


/// Half a screen: the long line no longer fits beside the button, so the wording shortens
/// and the button keeps its arrow and drops its word. The break is Widths', not this file's.
void CrossesTheSeam::half_a_screen_shortens_the_line_and_keeps_only_the_arrow()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"ac"_s, u"Assassination Classroom"_s, 21, true)}));
    const QByteArray nextReply =
        aReply(200, QByteArrayLiteral("application/json"), anOffer());
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [pageReply, nextReply, coverReply](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return nextReply;
        return request.startsWith("GET /series?") ? pageReply : coverReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(band);
    QTRY_VERIFY(band->isVisible());
    auto *where = itemNamed(band, u"resume-where"_s);
    auto *label = itemNamed(band, u"resume-action-text"_s);
    auto *action = itemNamed(band, u"resume-action"_s);
    QVERIFY(where);
    QVERIFY(label);
    QVERIFY(action);
    QTRY_COMPARE(where->property("text").toString(),
                 u"Tome 12 · Page 48/190 · Chap.\u00A098\u00A0: <b>x</b> & y"_s);

    window->setWidth(800);
    QTRY_COMPARE(where->property("text").toString(), u"T12 · Page 48/190"_s);
    QVERIFY(!label->isVisible());
    QCOMPARE(action->width(), action->height());
}


void CrossesTheSeam::reaching_the_last_row_asks_for_the_next_page()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));

    QJsonArray firstItems;
    for (int i = 0; i < 100; ++i) {
        const QString number = QString::number(i);
        // Pagination is what this test isolates. A shared URL lets QQuickPixmap coalesce
        // the visible covers instead of making the jump cancel dozens of unrelated ones.
        firstItems.append(aSeries(u"shared"_s, u"Série "_s + number, 1, false));
    }
    const QByteArray firstReply = aReply(
        200, QByteArrayLiteral("application/json"), aPage(firstItems, 101));
    const QByteArray nextReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"last"_s, u"La dernière"_s, 1, false)}, 101, 1));
    const QByteArray coverReply =
        aReply(200, QByteArrayLiteral("image/png"), aCover());
    pretend.answerFor = [firstReply, nextReply,
                         coverReply](const QByteArray &request) {
        if (!request.startsWith("GET /series?"))
            return coverReply;
        return request.contains("page=0") ? firstReply : nextReply;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelf);
    QTRY_COMPARE(shelf->count(), 100);

    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_VERIFY(grid->property("contentHeight").toReal() > grid->height());
    grid->setProperty("contentY",
                      grid->property("contentHeight").toReal() - grid->height());

    QTRY_VERIFY(grid->property("contentY").toReal() > 0);
    QTRY_COMPARE(shelf->count(), 101);
    QVERIFY(pretend.heard.contains("page=1"));
}


/// The shape of the answer, in the grid's own cells, rather than a spinner in the middle
/// of an empty page: the first tile lands where its placeholder already was.
void CrossesTheSeam::the_first_load_shows_the_shape_of_what_is_coming()
{
    QTcpServer silent;
    QVERIFY(silent.listen(QHostAddress::LocalHost));
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(silent.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    // Exposed, unlike the spinner this replaced: a placeholder is a measurement, and an
    // unexposed window measures nothing, so the grid would report one cell of no size.
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *waiting = window->findChild<QQuickItem *>(u"shelf-skeleton"_s);
    QVERIFY(waiting);
    QTRY_VERIFY(waiting->isVisible());

    // Placeholders the size of the covers they stand in for, and more than one of them:
    // a single centred shape is a spinner wearing a rectangle.
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    // Re-read each time: the repeaters fill after the item is shown, so a list taken
    // once is a list taken too early.
    const auto placeholders = [waiting] {
        return itemsNamed(waiting, u"skeleton-cover"_s);
    };
    QTRY_VERIFY2(placeholders().size() > 1,
                 "one placeholder is not the shape of a shelf");
    QCOMPARE(placeholders().constFirst()->width(),
             grid->property("coverWidth").toReal());
    QCOMPARE(placeholders().constFirst()->height(),
             grid->property("coverHeight").toReal());
}


/// A placeholder is for an answer that is late: one that lands in a few milliseconds draws
/// none, one that is slow draws it and breathes, and it goes the moment the answer is there.
/// Written once, in the field every screen's placeholder is made of.
void CrossesTheSeam::a_placeholder_waits_before_it_shows_and_goes_with_the_answer()
{
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nimport Leaf\n"
                      "SkeletonField { objectName: \"field\"; width: 100; height: 100 }\n",
                      QUrl());
    std::unique_ptr<QQuickItem> field(qobject_cast<QQuickItem *>(component.create()));
    QVERIFY2(field, qPrintable(component.errorString()));
    field->setParentItem(window->contentItem());

    // Nothing on its way: nothing drawn.
    QVERIFY(!field->isVisible());

    // An answer that lands at once never shows it.
    field->setProperty("loading", true);
    QVERIFY(!field->isVisible());
    QTest::qWait(60);
    field->setProperty("loading", false);
    QTest::qWait(400);
    QVERIFY2(!field->isVisible(), "an answer that came at once was announced anyway");

    // One that is slow does, after the delay and not before, and it breathes.
    field->setProperty("loading", true);
    QTest::qWait(60);
    QVERIFY(!field->isVisible());
    QTRY_VERIFY(field->isVisible());
    QTRY_VERIFY2(field->property("pulse").toReal() < 0.99,
                 "the placeholder is on screen and does not breathe");

    // And goes with the answer, without waiting for anything.
    field->setProperty("loading", false);
    QVERIFY(!field->isVisible());
}


void CrossesTheSeam::a_first_page_that_fails_is_said_in_the_empty_grid()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    QCOMPARE(engine.rootObjects().size(), 1);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    auto *trouble = window->findChild<QQuickItem *>(u"shelf-trouble"_s);
    auto *said = window->findChild<QQuickItem *>(u"shelf-trouble-text"_s);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(trouble);
    QVERIFY(said);
    QVERIFY(grid);
    QTRY_VERIFY(trouble->isVisible());
    QVERIFY(!grid->property("activeFocusOnTab").toBool());
    QVERIFY(!said->property("text").toString().isEmpty());
    // The empty shelf's words, with a headline over the trouble, and the empty shelf's
    // own sentence nowhere: it is not an empty library.
    auto *headline = itemNamed(trouble, u"shelf-trouble-headline"_s);
    QVERIFY(headline);
    QVERIFY(headline->isVisible());
    QCOMPARE(headline->property("text").toString(), Words::shelfTroubleHeadline());
    QVERIFY(!window->findChild<QQuickItem *>(u"shelf-empty"_s)->isVisible());
}


/// No address: the shelf says so in its card, and the band above it said the same
/// sentence again — seen twice on one screen in the test of 22/10/2026. Said once.
void CrossesTheSeam::a_missing_address_is_said_once_and_not_twice()
{
    qunsetenv("LEAF_ADDRESS");
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *trouble = window->findChild<QQuickItem *>(u"shelf-trouble"_s);
    auto *said = window->findChild<QQuickItem *>(u"shelf-trouble-text"_s);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(trouble);
    QVERIFY(said);
    QVERIFY(band);
    QTRY_VERIFY(trouble->isVisible());
    QCOMPARE(said->property("text").toString(),
             Words::noAddress(Settings::configurationFile()));
    auto *echo = itemNamed(band, u"resume-trouble"_s);
    QVERIFY(echo);
    QVERIFY(!band->isVisible());
    QVERIFY(!echo->isVisible());
}


/// `Main.qml` has exactly one line that hands a value only QML knows to a C++ singleton:
/// `Component.onCompleted: Widths.window = window.width`. Nothing in the C++ tests on
/// `Widths` can see whether that binding still exists.
void CrossesTheSeam::the_window_hands_its_own_width_to_widths()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    auto *widths = engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    QCOMPARE(widths->window(), 1100);
    QCOMPARE(widths->band(), Widths::Band::Wide);
}


/// The shelf is still Navigation's initial destination, and its French name remains
/// computed by the singleton itself through `Words::destination`.
void CrossesTheSeam::navigation_starts_on_the_shelf_and_says_so_in_french()
{
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QCOMPARE(navigation->label(), u"Étagère"_s);
}


/// `Boot::run` resolves `Theme` only after `engine.load(...)` finishes — the ordering
/// `Boot.h` documents as the only one that can work, because the module's registration is
/// lazy. If that ordering ever regressed, `qmlTypeId` would find nothing here and this
/// singleton would come back null rather than merely light where it should be dark.
void CrossesTheSeam::changing_appearance_updates_the_running_window()
{
    const RestoresThePalette restoreOnExit;
    QPalette night;
    night.setColor(QPalette::Window, QColor(u"#101010"_s));
    QGuiApplication::setPalette(night);
    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences = engine.singletonInstance<Preferences *>(
        qmlTypeId("Leaf", 1, 0, "Preferences"));
    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(preferences);
    QVERIFY(theme);
    preferences->chooseAppearance(Preferences::Appearance::Dark);
    QVERIFY(theme->dark());
    preferences->chooseAppearance(Preferences::Appearance::Light);
    QVERIFY(!theme->dark());
    preferences->chooseAppearance(Preferences::Appearance::System);
    QVERIFY(theme->dark());
}


/// The import's first phase, which is the only one a reader reaches without a server
/// answering: the box, the two pickers, and the one answer that has to be given before
/// anything is chosen.
///
/// Checked here and not in `holds_the_imports` because the cost is the point: the
/// checksums are computed while the manifest is built, so a reader who says it after
/// dropping says it too late. That is a fact about where the checkbox sits on the
/// screen, and only a test that looks at the screen can hold it.
void CrossesTheSeam::what_is_verified_is_answered_before_anything_is_chosen()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answers(200, QByteArrayLiteral(R"({"items":[],"total":0})"));
    // Seated, so that the bar offers the import at all.
    pretend.answerFor = seatedAsPrincipal(
        [answer = pretend.answer](const QByteArray &) { return answer; });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QTRY_VERIFY(window->isActive());

    auto *imports =
        engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    auto *button = window->findChild<QQuickItem *>(u"import-button"_s);
    QVERIFY(imports);
    QVERIFY(dialog);
    QVERIFY(button);
    QVERIFY(!dialog->property("visible").toBool());
    // Offered once the server has said who is seated, and laid out in the row after that.
    QTRY_VERIFY(button->isVisible() && button->width() > 0);

    const QPointF at = button->mapToItem(nullptr, QPointF(button->width() / 2,
                                                          button->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at.toPoint());
    QTRY_VERIFY(dialog->property("visible").toBool());

    auto *check = window->findChild<QQuickItem *>(u"import-verify"_s);
    auto *chooseFiles = window->findChild<QQuickItem *>(u"import-choose-files"_s);
    auto *chooseFolder = window->findChild<QQuickItem *>(u"import-choose-folder"_s);
    QVERIFY(check);
    QVERIFY(chooseFiles);
    QVERIFY(chooseFolder);
    QVERIFY(check->isVisible());
    QVERIFY(chooseFiles->isVisible());
    QVERIFY(chooseFolder->isVisible());

    // On by default, and off by one click — a verified transfer is what a reader gets
    // without knowing the option is there, and the cost is theirs to refuse.
    QVERIFY(imports->verifying());
    QVERIFY(check->property("checked").toBool());
    const QPointF box = check->mapToItem(nullptr, QPointF(8, 8));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, box.toPoint());
    QTRY_VERIFY(!imports->verifying());
    QVERIFY(!check->property("checked").toBool());
    // The box answers on itself and its words, not on the paper after them: the item is
    // as wide as the window so that its words can wrap.
    qreal pastWords = 0;
    for (const QString &words : {u"import-verify-label"_s, u"import-verify-aside"_s}) {
        QQuickItem *text = itemNamed(check, words);
        QVERIFY(text);
        pastWords = qMax(pastWords, text->mapToItem(check, QPointF(
            text->property("contentWidth").toReal(), 0)).x());
    }
    QVERIFY(check->width() - pastWords > 12);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      check->mapToScene(QPointF((pastWords + check->width()) / 2, 8))
                          .toPoint());
    QTest::qWait(200);
    QVERIFY(!imports->verifying());
}


/// A folder read is counted on its own line — « Vérifié · 3 / 3 » — and the whole drop is
/// said once under the zone: the button that goes on is greyed for as long as it counts,
/// and a reader who saw the grey with nothing saying why took it for broken.
void CrossesTheSeam::a_dropped_folder_is_counted_on_its_line_and_said_ready_under_the_zone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));

    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-status-words"_s),
                 Words::readyAll(1));
    // Nothing left to count: the bar and the button's word went with the count.
    QVERIFY(hiddenNamed(drop.window->contentItem(), u"import-status-bar"_s));
    QVERIFY(hiddenNamed(drop.window->contentItem(), u"import-status-waits"_s));

    auto *rows = drop.window->findChild<QQuickItem *>(u"import-lines"_s);
    QVERIFY(rows);
    QTRY_VERIFY(shownNamed(rows, u"import-row-Koro Quest-count"_s));
    QQuickItem *line = itemNamed(rows, u"import-row-Koro Quest"_s);
    QVERIFY(line);
    QTRY_COMPARE(textNamed(rows, u"import-row-Koro Quest-count-words"_s),
                 Words::lineChecked(true, 3, line->property("brief").toBool()));
}


/// A volume whose members could not be hashed is announced as a file alone, and its line says
/// so — « Fichier vérifié, pages non vérifiées », with the reason under it — instead of the
/// « Vérifié · 4 / 4 » that would tell the reader the pages were covered.
void CrossesTheSeam::a_line_whose_members_could_not_be_hashed_does_not_say_verified()
{
    ADroppedFolder drop;
    drop.alsoUnhashable = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));

    auto *rows = drop.window->findChild<QQuickItem *>(u"import-lines"_s);
    QVERIFY(rows);
    QTRY_VERIFY(shownNamed(rows, u"import-row-Koro Quest-count"_s));
    QQuickItem *line = itemNamed(rows, u"import-row-Koro Quest"_s);
    QVERIFY(line);
    QTRY_COMPARE(textNamed(rows, u"import-row-Koro Quest-count-words"_s),
                 Words::lineCheckedFileOnly(line->property("brief").toBool()));
    QTRY_COMPARE(textNamed(rows, u"import-row-Koro Quest-reason"_s), Words::notAnArchive());
}


/// While the server has not answered the greyed button says why, in the one line under the
/// zone and in its own tooltip. The answer is never given here, so the wait does not end
/// before it has been looked at.
void CrossesTheSeam::the_start_button_says_why_it_waits_for_the_count_and_the_answer()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    QVERIFY(ADroppedFolder::aSaidSeries(library.filePath(u"Koro"_s), u"Koro"_s, 3));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &request) {
        // The announcement is never answered: the card stays asked.
        if (request.startsWith("POST /import "))
            return QByteArray();
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *imports = engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(imports);
    QVERIFY(dialog);
    QVERIFY(QMetaObject::invokeMethod(dialog, "show"));
    QTRY_VERIFY(dialog->property("opened").toBool());
    const QVariantList dropped{QUrl::fromLocalFile(library.filePath(u"Koro"_s))};
    QVERIFY(QMetaObject::invokeMethod(dialog, "take", Q_ARG(QVariant, QVariant(dropped))));
    QTRY_COMPARE(dialog->property("phase").toInt(), dialog->property("proposing").toInt());
    QTRY_COMPARE(imports->foldersToRead(), 0);
    auto *tally = engine.singletonInstance<ImportTally *>(qmlTypeId("Leaf", 1, 0, "ImportTally"));
    QVERIFY(tally);
    QVERIFY(tally->reading() > 0);
    QVERIFY(laidOut(window));

    QQuickItem *root = window->contentItem();
    QTRY_COMPARE(textNamed(root, u"import-status-words"_s), Words::announcing());
    QVERIFY(shownNamed(root, u"import-status-bar"_s));
    QQuickItem *start = itemNamed(root, u"import-start"_s);
    QVERIFY(start);
    QVERIFY(!start->property("ready").toBool());

    // Hovered, the greyed button says what it waits for.
    const QPointF over = start->mapToScene(QPointF(start->width() / 2, start->height() / 2));
    QTest::mouseMove(window, over.toPoint());
    auto *hint = window->findChild<QObject *>(u"import-start-hint"_s);
    QVERIFY(hint);
    QTRY_VERIFY(hint->property("visible").toBool());
    QCOMPARE(hint->property("text").toString(), Words::startWaitsHint());
}


/// The box that asks for the fingerprints stays once the cards are shown, and is then only
/// read: they were computed while the folder was walked, and ticking it after cannot
/// give a session announced without them what it never had.
void CrossesTheSeam::the_box_asking_for_fingerprints_stays_but_cannot_change_once_a_folder_is_taken()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QQuickItem *check = drop.named(u"import-verify"_s);
    QVERIFY(check);
    QVERIFY(check->isVisible());
    QVERIFY(!check->isEnabled());
    QVERIFY(drop.imports->verifying());
    clickOn(drop.window, check);
    QTest::qWait(150);
    QVERIFY(drop.imports->verifying());
    QVERIFY(check->property("checked").toBool());
}


/// A window as short as the app lets it be gives up, in this order, the sentence under the
/// zone (the footer says it in fewer words) and the paragraph under the box's title —
/// and a taller one has both.
void CrossesTheSeam::a_short_window_loses_the_sentence_under_the_zone_and_the_words_under_the_box()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));

    drop.window->resize(1100, 760);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"import-reassurance"_s));
    QTRY_VERIFY(!textNamed(drop.window->contentItem(), u"import-verify-aside"_s).isEmpty());

    drop.window->resize(800, 560);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(hiddenNamed(drop.window->contentItem(), u"import-reassurance"_s));
    // The title stays, the paragraph goes: the box is still there to be read.
    QTRY_VERIFY(textNamed(drop.window->contentItem(), u"import-verify-aside"_s).isEmpty());
    QVERIFY(!textNamed(drop.window->contentItem(), u"import-verify-label"_s).isEmpty());
    // And what stands at the foot of the left column stays inside the dialog.
    const QRectF foot = drop.zone(u"import-left-bottom"_s);
    const QRectF surface = drop.zone(u"import-dialog-surface"_s);
    QVERIFY(surface.contains(foot));
}


/// A column too narrow for a count with its word gives the word up, and a narrower one
/// gives « Retirer » up for a cross: the cross is still the command, still named.
void CrossesTheSeam::a_narrow_column_shortens_the_count_and_turns_remove_into_a_cross()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    auto *rows = drop.window->findChild<QQuickItem *>(u"import-lines"_s);
    QVERIFY(rows);

    drop.window->resize(1400, 900);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(shownNamed(rows, u"import-row-Koro Quest-abandon"_s));
    QVERIFY(hiddenNamed(rows, u"import-row-Koro Quest-abandon-cross"_s));
    QTRY_COMPARE(textNamed(rows, u"import-row-Koro Quest-count-words"_s),
                 Words::lineChecked(true, 3, false));

    drop.window->resize(800, 560);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(hiddenNamed(rows, u"import-row-Koro Quest-abandon"_s));
    QTRY_VERIFY(shownNamed(rows, u"import-row-Koro Quest-abandon-cross"_s));
    QTRY_COMPARE(textNamed(rows, u"import-row-Koro Quest-count-words"_s),
                 Words::lineChecked(true, 3, true));
    // Named for whoever has the window read aloud.
    QCOMPARE(itemNamed(rows, u"import-row-Koro Quest-abandon-cross"_s)
                 ->property("label").toString(),
             Words::removeIt());
}


/// The note of what the library already holds stands at the foot of its column and does
/// not scroll with the list: forty folders moved it down the page.
void CrossesTheSeam::the_note_of_what_is_held_stays_at_the_foot_while_the_list_scrolls()
{
    ADroppedFolder drop;
    drop.held = true;
    drop.slow = 6;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QTRY_COMPARE(drop.imports->rowCount({}), 7);
    drop.window->resize(800, 560);
    QVERIFY(laidOut(drop.window));

    QQuickItem *list = drop.named(u"import-lines"_s);
    QQuickItem *box = drop.named(u"import-lines-box"_s);
    QQuickItem *held = drop.named(u"import-held"_s);
    QVERIFY(list);
    QVERIFY(box);
    QVERIFY(held);
    QTRY_VERIFY(held->isVisible());
    // More lines than the column has room for: the list scrolls inside its box.
    QTRY_VERIFY(list->property("interactive").toBool());

    const QRectF shelf = drop.zone(u"import-shelf"_s);
    const QRectF note = drop.zone(u"import-held"_s);
    const QRectF listBox = drop.zone(u"import-lines-box"_s);
    QVERIFY(qAbs(note.bottom() - shelf.bottom()) < 1.5);
    QVERIFY(listBox.bottom() <= note.top());
    // Scrolled to the end, the note is where it was.
    const qreal before = note.top();
    list->setProperty("contentY", list->property("contentHeight").toReal());
    QVERIFY(laidOut(drop.window));
    QCOMPARE(drop.zone(u"import-held"_s).top(), before);
}


/// A folder's card shows the tree of what it holds — a root node named after the
/// folder itself — and says what it would create before anything goes. Undeclared, it
/// stops to be checked once announced, and « Importer » (`confirm`) is the yes.
void CrossesTheSeam::a_folder_shows_its_tree_before_it_creates_anything()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    QVERIFY(QDir().mkpath(library.filePath(u"Koro"_s)));
    QFile volume(library.filePath(u"Koro/Tome 1.cbz"_s));
    QVERIFY(volume.open(QIODevice::WriteOnly));
    volume.write(QByteArray(64, 'a'));
    volume.close();

    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) -> QByteArray {
        if (request.startsWith("POST /import")) {
            return aReply(200, QByteArrayLiteral("application/json"),
                          QByteArrayLiteral(
                              R"({"id":"imp_1","root":"Koro",)"
                              R"("creates":[{"kind":"WORK","name":"Koro Quest",)"
                              R"("at":""}],"toSend":["Tome 1.cbz"],)"
                              R"("alreadyThere":[],"bytesToSend":64})"));
        }
        // The file itself is never answered: the card is meant to stay in flight while
        // the assertions below look at it. It used to be given the shelf's empty list,
        // which is not what a transfer expects back — the card went to `Failed` on its own
        // and the test saw `Sending` only when it polled before that happened. Alone it
        // always did; on an instrumented build sharing four cores it missed it one run in
        // four. Nothing to say holds the connection open (see `Pretend::reply`).
        if (request.startsWith("PUT /import/"))
            return {};
        return aReply(200, QByteArrayLiteral("application/json"),
                      QByteArrayLiteral(R"({"items":[],"total":0})"));
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));

    auto *imports =
        engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
    auto *importCaptions = engine.singletonInstance<ImportCaptions *>(
        qmlTypeId("Leaf", 1, 0, "ImportCaptions"));
    // Two caption objects and not one since the dialog's own words were told apart from
    // what a card says about itself, and the tree reads every one of its lines off this
    // second one: a `CardCaptions` the engine failed to resolve would leave the nodes
    // blank on screen while every C++ test on `Words` still passed.
    auto *cardCaptions = engine.singletonInstance<CardCaptions *>(
        qmlTypeId("Leaf", 1, 0, "CardCaptions"));
    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(imports);
    QVERIFY(importCaptions);
    QVERIFY(cardCaptions);
    QVERIFY(dialog);
    dialog->setProperty("visible", true);
    QTRY_VERIFY(dialog->property("visible").toBool());

    // Through the dialog's own `take`, rather than by reaching past it: turning a URL
    // into a path is the step that decides whether the phase moves at all.
    const QVariantList dropped{QUrl::fromLocalFile(library.filePath(u"Koro"_s))};
    QVERIFY(QMetaObject::invokeMethod(dialog, "take",
                                      Q_ARG(QVariant, QVariant(dropped))));
    QTRY_COMPARE(dialog->property("phase").toInt(),
                 dialog->property("proposing").toInt());
    QTRY_COMPARE(imports->rowCount({}), 1);
    // The keys wait on the button that sends: the pickers that held them are gone, and
    // they were left on nothing.
    QTRY_COMPARE(focusedName(window), u"import-start"_s);

    // Asked for until it is there: the model has its row before the view has built the
    // delegate that draws it. And walked down the view rather than asked of the window: a delegate has no QObject
    // parent — the delegate model owns it — so `findChild` goes straight past every
    // row the list ever draws and finds the list itself, looking like an empty queue.
    // The choosing step draws one compact line per thing read, not the queue's own cards:
    // those come back for the transfers, below.
    auto *rows = window->findChild<QQuickItem *>(u"import-lines"_s);
    QVERIFY(rows);

    // Looked up again on every poll rather than captured once and read back later: the
    // tree rebuilds its delegates whenever the row's `nodes` role changes, and a
    // `QQuickItem *` held across a further `QTRY_*` is exactly the SIGSEGV `textNamed`'s
    // own note below already names — this block used to hold `root`, `rootName` and
    // `accept` that way, and once the card's header stopped repeating the tree's own
    // name (fewer, differently-timed re-layouts of the same row) it started losing that
    // race on nearly every run instead of rarely.
    //
    // The card stopping to be checked is waited for **before** either text is read, not
    // after: it is what guarantees the server's answer — `creates`, and so the state a
    // node's own line names — has actually landed, and reading a node's `state` any
    // earlier is reading it while it is still empty, which is a real failure and not a
    // flake. Read off the model, since nothing draws that stage's command yet.
    QTRY_VERIFY(itemNamed(rows, u"import-row-Koro-name"_s)
                && itemNamed(rows, u"import-row-Koro-name"_s)->isVisible());
    QTRY_COMPARE(imports->data(imports->index(0), int(Imports::Role::Stage_)).toInt(),
                 int(Imports::Stage::Reviewing));
    // Built and kept hidden: stopped to be checked is not the question `accept`
    // answers. The next test proves the same button showing on a card that does ask it.
    QTRY_VERIFY(itemNamed(rows, u"import-row-Koro-accept"_s));
    QVERIFY(!itemNamed(rows, u"import-row-Koro-accept"_s)->isVisible());
    QCOMPARE(textNamed(rows, u"import-row-Koro-name"_s), u"Koro"_s);
    // No tree to unfold on this step: the line says what it is and nothing opens.
    QVERIFY(!itemNamed(rows, u"import-row-Koro-node-root"_s));

    // The tree says what a node becomes, and not only what it is: the level, the
    // server's own answer and what it weighs, joined on one line under one separator.
    // `CardCaptions::nodeLine` is what does the joining — proved alone in
    // `writes_french.cpp` — and this is where it is proved to actually reach the screen,
    // which a model-only test cannot show.
    QCOMPARE(textNamed(rows, u"import-row-Koro-kind"_s),
             u"Série · sera créée · 1 tome\u00A0· 64 o"_s);

    // Closing the window decides nothing, and this is asserted **while the card is
    // still being prepared** — which is the only moment it proves anything, since
    // `giveUpPreparing` never touches a transfer that has started. The cross used to
    // call it, so closing during a verification threw away the reading of a whole
    // library with nothing saying that was what it meant. Giving up is what
    // « Revenir en arrière » and « Abandonner » are for, and both say so.
    QQuickItem *cross = itemNamed(window->contentItem(), u"import-close"_s);
    QVERIFY(cross);
    QMetaObject::invokeMethod(cross, "triggered");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(imports->rowCount({}), 1);
    dialog->setProperty("visible", true);
    QTRY_VERIFY(dialog->property("visible").toBool());

    // And the card carries the one command that can stop what is moving. Asked on the
    // screen and not of the model: `Pause` is a `visible` binding, and a binding that
    // silently evaluates to false is exactly what no model test can see.
    // What the folder never says is given on its sheet first: a series with no writer, no
    // drawer and no direction is held back, and « Importer » then sends nothing.
    auto *review = engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);
    const QString root = QString::number(imports->cards().at(0).token) + u'/';
    QVERIFY(review->edits()->editWords(root, u"authors"_s, {u"Toriyama"_s}));
    QVERIFY(review->edits()->editWords(root, u"artists"_s, {u"Toriyama"_s}));
    QVERIFY(review->edits()->edit(root, u"readingDirection"_s, u"RIGHT_TO_LEFT"_s));
    auto *queue = engine.singletonInstance<ImportQueue *>(qmlTypeId("Leaf", 1, 0, "ImportQueue"));
    QVERIFY(queue);
    queue->confirm();
    QTRY_COMPARE(imports->data(imports->index(0), int(Imports::Role::Stage_)).toInt(),
                 int(Imports::Stage::Sending));
    // The transfers are watched on the third step's list, on the step that follows: each
    // line carries the one round button that stops what moves.
    QMetaObject::invokeMethod(dialog, "goTo", Q_ARG(QVariant, dialog->property("watching")));
    QTRY_COMPARE(dialog->property("phase").toInt(), dialog->property("watching").toInt());
    auto *cards = window->findChild<QQuickItem *>(u"import-recap-lines"_s);
    QVERIFY(cards);
    QTRY_VERIFY2(itemNamed(cards, u"import-recap-line-Koro-go"_s)
                     && itemNamed(cards, u"import-recap-line-Koro-go"_s)->isVisible()
                     && itemNamed(cards, u"import-recap-line-Koro-go"_s)
                                ->property("kind").toString() == u"pause"_s,
                 "nothing on the line could stop a transfer that had started");

    // The path the server sent, cut down to the folder a reader recognises. It is the
    // one caption that does work of its own rather than handing `Words` its arguments,
    // and the cutting is the point: a card already crowded with words gains nothing
    // from « /srv/leaf/library/Mangas » where « Mangas » says it.
    QCOMPARE(cardCaptions->alreadyElsewhereLabel(u"Elfes"_s,
                                                 u"/srv/leaf/library/Mangas/Elfes"_s),
             Words::alreadyElsewhere(u"Elfes"_s, u"Mangas"_s));
    // And the two a row asks about its own numbers, proved to reach `Words` at all:
    // they are what the stage badge and the concern list under a card are made of.
    QCOMPARE(cardCaptions->tryingAgainIn(8), Words::tryingAgainIn(8));
    QCOMPARE(cardCaptions->concern(u"page manquante"_s),
             Words::concern(u"page manquante"_s));
}


/// The one card that still asks to be told yes shows the button that says it, and a
/// card beside it that asks nothing does not.
///
/// A series the library holds elsewhere would move, and a reader would have to find it
/// again: that card stops in `Deciding`. `accept` is a `visible` binding on the stage,
/// and a binding that silently stopped matching is exactly what no model test sees —
/// so it is clicked through the window, and goes once it has been answered.
void CrossesTheSeam::a_card_that_would_move_a_series_shows_accept_and_the_others_do_not()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    for (const QString &series : {u"Koro"_s, u"Mira"_s}) {
        QVERIFY(QDir().mkpath(library.filePath(series)));
        QFile said(library.filePath(series + u"/work.json"_s));
        QVERIFY(said.open(QIODevice::WriteOnly));
        said.write(R"({"leaf":1,"title":")" + series.toUtf8()
                   + R"(","readingDirection":"RIGHT_TO_LEFT",)"
                   R"("authors":["Toriyama"],"artists":["Toriyama"]})");
        said.close();
        // A real archive saying its own number: nothing guessed, nothing to check.
        QFile volume(library.filePath(series + u"/Tome 1.cbz"_s));
        QVERIFY(volume.open(QIODevice::WriteOnly));
        volume.write(Zip::volume(R"({"leaf":1,"number":1})"));
    }

    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) -> QByteArray {
        if (request.startsWith("POST /import ") && request.contains("\"root\":\"Koro\"")) {
            return aReply(200, QByteArrayLiteral("application/json"),
                          QByteArrayLiteral(
                              R"({"id":"imp_k","root":"Koro","creates":[],)"
                              R"("moves":[{"workId":"w-1","matched":"IDENTITY","name":"Koro",)"
                              R"("from":"/srv/leaf/library/Mangas/Koro","at":""}],)"
                              R"("toSend":["Tome 1.cbz"],"alreadyThere":[],)"
                              R"("bytesToSend":64})"));
        }
        if (request.startsWith("POST /import ")) {
            return aReply(200, QByteArrayLiteral("application/json"),
                          QByteArrayLiteral(
                              R"({"id":"imp_m","root":"Mira","creates":[],)"
                              R"("toSend":["Tome 1.cbz"],"alreadyThere":[],)"
                              R"("bytesToSend":64})"));
        }
        return aReply(200, QByteArrayLiteral("application/json"),
                      QByteArrayLiteral(R"({"items":[],"total":0})"));
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *imports =
        engine.singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(imports);
    QVERIFY(dialog);
    dialog->setProperty("visible", true);
    QTRY_VERIFY(dialog->property("visible").toBool());

    const QVariantList dropped{QUrl::fromLocalFile(library.filePath(u"Koro"_s)),
                               QUrl::fromLocalFile(library.filePath(u"Mira"_s))};
    QVERIFY(QMetaObject::invokeMethod(dialog, "take",
                                      Q_ARG(QVariant, QVariant(dropped))));
    QTRY_COMPARE(imports->rowCount({}), 2);
    const auto stageNamed = [imports](const QString &name) {
        for (int row = 0; row < imports->rowCount({}); ++row) {
            if (imports->data(imports->index(row), int(Imports::Role::Name)).toString()
                == name)
                return imports->data(imports->index(row), int(Imports::Role::Stage_))
                    .toInt();
        }
        return -1;
    };
    QTRY_COMPARE(stageNamed(u"Koro"_s), int(Imports::Stage::Deciding));
    QTRY_COMPARE(stageNamed(u"Mira"_s), int(Imports::Stage::Ready));

    auto *rows = window->findChild<QQuickItem *>(u"import-lines"_s);
    QVERIFY(rows);
    // Looked up afresh on every poll: a delegate rebuilt under a held pointer is the
    // SIGSEGV the test above already names.
    QTRY_VERIFY(itemNamed(rows, u"import-row-Koro-accept"_s)
                && itemNamed(rows, u"import-row-Koro-accept"_s)->isVisible());
    // Mira's row is drawn — its button exists — and hides it: nothing to say yes to.
    QTRY_VERIFY(itemNamed(rows, u"import-row-Mira-accept"_s));
    QVERIFY(!itemNamed(rows, u"import-row-Mira-accept"_s)->isVisible());

    QQuickItem *accept = itemNamed(rows, u"import-row-Koro-accept"_s);
    const QPointF on = accept->mapToItem(nullptr, QPointF(accept->width() / 2,
                                                          accept->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, on.toPoint());
    // Answered: the card is ready, and the question goes with the button that asked it.
    QTRY_COMPARE(stageNamed(u"Koro"_s), int(Imports::Stage::Ready));
    QTRY_VERIFY(!itemNamed(rows, u"import-row-Koro-accept"_s)->isVisible());
}


/// A folder that says everything is not stopped, and is checked all the same: the cards
/// have no button that sends, only « Suivant », and the import starts two steps on — the
/// way around the frame that « Importer » was let a reader send what they had not looked
/// at. The frame is the same one a ComicInfo folder stops on, its four zones drawn and
/// nothing in « À revoir ».
void CrossesTheSeam::a_complete_folder_is_verified_before_it_is_imported()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);

    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-start-text"_s),
                 Words::next());
    QCOMPARE(review->importLabel(), Words::importVolumes(3));
    QTRY_VERIFY(drop.named(u"import-start"_s)->property("ready").toBool());
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-steps-on"_s),
             Words::importStep(1));
    QCOMPARE(drop.heardTimes("/commit"), 0);

    QVERIFY(drop.framed());
    for (const QString &zone : {u"review-filters"_s, u"review-rail"_s, u"review-list"_s,
                                u"review-sheet"_s, u"review-footer"_s}) {
        QVERIFY2(shownNamed(drop.window->contentItem(), zone), qPrintable(zone));
        QVERIFY2(drop.zone(zone).width() > 0 && drop.zone(zone).height() > 0,
                 qPrintable(zone));
    }
    QCOMPARE(drop.named(u"review-filter-1"_s)->property("tally").toInt(), 0);
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-steps-on"_s),
             Words::importStep(2));
    // Opened on the one series, its sheet said in its own file.
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-sheet-title"_s),
             u"Koro Quest"_s);
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-import-text"_s), Words::next());
}


/// A volume dragged by its grip past the next one takes its place, and the numbers they
/// held between them follow: the list reads them in the new order, and the one dragged
/// cannot leave its group — dropped far below the last, it is the last.
void CrossesTheSeam::a_volume_dragged_by_its_grip_changes_places_and_numbers()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    auto *review = drop.review();
    review->view()->select(drop.nodeId(u"Koro Quest"_s));
    QVERIFY(laidOut(drop.window));
    const auto names = [&] {
        QStringList out;
        for (const QVariant &row : review->rows()) {
            if (!row.toMap().value(u"header"_s).toBool())
                out << row.toMap().value(u"id"_s).toString();
        }
        return out;
    };
    const QStringList before = names();
    QVERIFY2(before.size() >= 3, qPrintable(before.join(u'|')));

    // The first volume's line is the one after its group's header.
    QQuickItem *grip = nullptr;
    QTRY_VERIFY((grip = drop.named(u"review-line-1-grip"_s)) && grip->isVisible());
    QQuickItem *next = drop.named(u"review-line-2"_s);
    QVERIFY(next);
    const QPointF from = grip->mapToScene(QPointF(grip->width() / 2, grip->height() / 2));
    const qreal travel = next->height() * 1.2;
    QTest::mousePress(drop.window, Qt::LeftButton, Qt::NoModifier, from.toPoint());
    for (int step = 1; step <= 8; ++step)
        QTest::mouseMove(drop.window, QPoint(int(from.x()), int(from.y() + travel * step / 8)),
                         15);
    // Held, the line is the one lifted and its neighbour has made room.
    QVERIFY(drop.named(u"review-line-1"_s)->property("lifted").toBool());
    QTest::mouseRelease(drop.window, Qt::LeftButton, Qt::NoModifier,
                        QPoint(int(from.x()), int(from.y() + travel)));

    // The lines are named by their number, so it is the file that moved: the one dragged
    // is now second, and holds the number its neighbour held.
    QTRY_COMPARE_WITH_TIMEOUT(names().first(), before.at(1), 3000);
    QCOMPARE(names().at(1), before.at(0));

    // Far below the last line it stays in its group: last, not out of the list. The
    // lines slide into their places after a drop; a grip read while they move is a press
    // beside the line (one run in three).
    QTest::qWait(500);
    QQuickItem *top = nullptr;
    QTRY_VERIFY((top = drop.named(u"review-line-1-grip"_s)) && top->isVisible());
    const QPointF again = top->mapToScene(QPointF(top->width() / 2, top->height() / 2));
    QTest::mousePress(drop.window, Qt::LeftButton, Qt::NoModifier, again.toPoint());
    for (int step = 1; step <= 8; ++step)
        QTest::mouseMove(drop.window, QPoint(int(again.x()), int(again.y() + 600.0 * step / 8)),
                         15);
    QTest::mouseRelease(drop.window, Qt::LeftButton, Qt::NoModifier,
                        QPoint(int(again.x()), int(again.y() + 600)));
    QTRY_COMPARE_WITH_TIMEOUT(names().last(), before.at(1), 3000);
    QCOMPARE(names().size(), before.size());
}


/// A file laid on the menu's volume is a reimport of that volume: the window says which,
/// and a file that is another volume stops the card in the alert's red with the two ways
/// out, the file's own number chosen. One press sends it to that volume, aimed at the one
/// the menu named.
void CrossesTheSeam::reimport_of_a_volume_opens_on_that_volume_and_files_a_stray_by_its_own_number()
{
    AReimport drop;
    QVERIFY(drop.drop("ENTRY", "e2", u"Tome 2"_s, {u"Tome 5.cbz"_s},
                      AReimport::match(u"Tome 5.cbz"_s, "OTHER_NUMBER", R"("number":5)"),
                      AReimport::held("e2", 2, 188)));
    QCOMPARE(drop.review()->title(), u"Réimporter le tome 2"_s);
    QVERIFY(drop.framed(u"Tome 5.cbz"_s));

    QVERIFY(shownNamed(drop.window->contentItem(), u"review-alarming"_s));
    QVERIFY(drop.named(u"review-choice-own"_s));
    QVERIFY(drop.named(u"review-choice-aimed"_s));
    QCOMPARE(drop.review()->importLabel(), u"Ranger au tome 5"_s);
    QVERIFY(drop.review()->importable());
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());

    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
    const QJsonObject announced = bodySent(drop.pretend.heard, "POST /import ");
    QCOMPARE(announced.value(u"target"_s).toObject().value(u"id"_s).toString(), u"e2"_s);
}


/// Replacing the aimed volume anyway is one click on the other way out, and the sheet
/// puts the pages of both side by side so nobody does it blind.
void CrossesTheSeam::replacing_the_aimed_volume_anyway_is_one_click_and_says_the_pages()
{
    AReimport drop;
    QVERIFY(drop.drop("ENTRY", "e2", u"Tome 2"_s, {u"Tome 5.cbz"_s},
                      AReimport::match(u"Tome 5.cbz"_s, "OTHER_NUMBER", R"("number":5)",
                                       R"({"pages":200})"),
                      AReimport::held("e2", 2, 188)));
    QVERIFY(drop.framed(u"Tome 5.cbz"_s));

    QVERIFY(drop.clicked(u"review-choice-aimed"_s));
    QVERIFY(shownNamed(drop.window->contentItem(), u"review-compare"_s));
    const QString compare = QString::fromUtf8(
        QJsonDocument::fromVariant(drop.review()->sheet().value(u"compare"_s)).toJson());
    QVERIFY2(compare.contains(u"188"_s) && compare.contains(u"200"_s), qPrintable(compare));
    QCOMPARE(drop.review()->importLabel(), u"Remplacer quand même le tome 2"_s);
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
}


/// A series reimport applies the lines still switched on: the volume whose switch was
/// cut is named nowhere in what is sent, and the button counts one change less.
void CrossesTheSeam::a_series_reimport_applies_the_switched_lines_only()
{
    AReimport drop;
    QVERIFY(drop.drop("SERIES", "ed-1", u"Édition française"_s,
                      {u"Tome 6.cbz"_s, u"Tome 7.cbz"_s},
                      AReimport::match(u"Tome 6.cbz"_s, "REPLACE",
                                       R"("number":6,"differs":["pages"],"present":)"
                                           + AReimport::held("e6", 6, 190),
                                       R"({"pages":200})")
                          + ","
                          + AReimport::match(u"Tome 7.cbz"_s, "REPLACE",
                                             R"("number":7,"differs":["pages"],"present":)"
                                                 + AReimport::held("e7", 7, 190),
                                             R"({"pages":200})"),
                      ""));
    QVERIFY(drop.framed({}));
    const QString before = drop.review()->importLabel();
    QVERIFY(drop.clicked(u"review-switch-Tome 7.cbz"_s));
    QVERIFY(drop.review()->importLabel() != before);
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());

    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
    const QJsonArray replacing =
        bodySent(drop.pretend.heard, "POST /import/imp_r/commit").value(u"replace"_s).toArray();
    QCOMPARE(replacing, QJsonArray{u"Tome 6.cbz"_s});
}


/// Which value of the declaration stays is chosen on the sheet itself: the library's
/// publisher kept, the one the files bring is not written.
void CrossesTheSeam::keeping_a_value_is_chosen_on_the_sheet()
{
    AReimport drop;
    QVERIFY(drop.drop("SERIES", "ed-1", u"Édition française"_s, {u"Tome 6.cbz"_s},
                      AReimport::match(u"Tome 6.cbz"_s, "ADD", R"("number":6)"), "",
                      R"("declarations":[{"path":"work.json","differs":["publisher"],)"
                      R"("present":{"publisher":"Glénat"}}])",
                      true));
    QVERIFY(drop.framed(u"all"_s));
    QVERIFY(drop.clicked(u"review-keep-publisher"_s));
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());

    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
    QString kept = u"<pas de work.json>"_s;
    for (const QJsonValue &one : drop.lastAnnounced().value(u"sidecars"_s).toArray()) {
        if (one.toObject().value(u"path"_s).toString() == u"work.json"_s)
            kept = one.toObject().value(u"json"_s).toString();
    }
    QVERIFY2(kept.contains(u"Glénat"_s) && !kept.contains(u"Pika"_s), qPrintable(kept));
}


/// The question about the reader's place is asked only when the pages change much: four
/// more is a corrected scan, thirty-eight fewer is another book.
void CrossesTheSeam::the_progress_question_is_asked_only_when_the_pages_change_much()
{
    AReimport drop;
    QVERIFY(drop.drop("SERIES", "ed-1", u"Édition française"_s,
                      {u"Tome 1.cbz"_s, u"Tome 2.cbz"_s},
                      AReimport::match(u"Tome 1.cbz"_s, "REPLACE",
                                       R"("number":1,"differs":["pages"],"present":)"
                                           + AReimport::held("e1", 1, 188, 100),
                                       R"({"pages":150})")
                          + ","
                          + AReimport::match(u"Tome 2.cbz"_s, "REPLACE",
                                             R"("number":2,"differs":["pages"],"present":)"
                                                 + AReimport::held("e2", 2, 196, 100),
                                             R"({"pages":200})"),
                      ""));
    QVERIFY(drop.framed(u"Tome 2.cbz"_s));
    QVERIFY(!shownNamed(drop.window->contentItem(), u"review-progress-reset"_s));

    drop.review()->view()->select(u"Tome 1.cbz"_s);
    QVERIFY(laidOut(drop.window));
    QVERIFY(shownNamed(drop.window->contentItem(), u"review-progress-reset"_s));
    QVERIFY(drop.clicked(u"review-progress-reset"_s));
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
    QVERIFY(drop.pretend.heard.contains("\"reset\""));
}


namespace {
/// Puts this process on a display of its own before any Qt object exists, or refuses to run.
///
/// Twice on 22/10/2026 this test drew windows on the desktop of the person who ran it. First a
/// bare `ctest` connected to the desktop's own X display and covered their work with empty
/// blue « Leaf » windows; then, with registration fixed, a direct run of the binary did it
/// again, and so did `xvfb-run -a build/crosses-the-seam` without `QT_QPA_PLATFORM=xcb`:
/// `WAYLAND_DISPLAY` is set in a GNOME session, so Qt chose the Wayland platform and ignored
/// Xvfb altogether. The test also moves the cursor and takes window activation, which are the
/// display server's and not the test's. A registration in CMake protects `ctest` and nothing
/// else, so the protection lives here, in the one place every way of starting the binary goes
/// through.
///
/// Without the marker the binary re-executes itself under `xvfb-run -a` with the platform
/// forced to xcb and the Wayland socket removed; with it, it is that re-executed process and
/// runs the tests. A missing `xvfb-run` is a failure naming the package, never a fall-back to
/// the real display. `execv` replaces the process, so the exit code is the test's own.
constexpr const char *ownDisplay = "LEAF_SEAM_OWN_DISPLAY";

void useXcbOnly()
{
    qputenv("QT_QPA_PLATFORM", "xcb");
    qunsetenv("WAYLAND_DISPLAY");
}

/// Returns only when it could not re-execute; the caller then exits non-zero.
int reexecuteOnItsOwnDisplay(int argc, char *argv[])
{
    const QString xvfb = QStandardPaths::findExecutable(u"xvfb-run"_s);
    if (xvfb.isEmpty()) {
        fprintf(stderr, "crosses-the-seam needs xvfb-run (package xvfb) to run on a display of "
                        "its own, and will not use the real one\n");
        return 1;
    }
    qputenv(ownDisplay, "1");
    useXcbOnly();
    const QByteArray tool = QFile::encodeName(xvfb);
    std::vector<char *> args;
    args.push_back(const_cast<char *>(tool.constData()));
    args.push_back(const_cast<char *>("-a"));
    for (int i = 0; i < argc; ++i)
        args.push_back(argv[i]);
    args.push_back(nullptr);
    execv(tool.constData(), args.data());
    fprintf(stderr, "crosses-the-seam could not start xvfb-run: %s\n", strerror(errno));
    return 1;
}

/// Every case of the class, in the order QTest runs them: its private slots without an
/// argument, less the four QTest calls around them and the `_data` functions that feed one.
QStringList everyCase()
{
    static const QSet<QString> aroundThem{u"initTestCase"_s, u"cleanupTestCase"_s, u"init"_s,
                                          u"cleanup"_s};
    const QMetaObject &meta = CrossesTheSeam::staticMetaObject;
    QStringList cases;
    for (int i = meta.methodOffset(); i < meta.methodCount(); ++i) {
        const QMetaMethod method = meta.method(i);
        const QString name = QString::fromUtf8(method.name());
        if (method.methodType() == QMetaMethod::Slot && method.access() == QMetaMethod::Private
            && method.parameterCount() == 0 && !name.endsWith(u"_data"_s)
            && !aroundThem.contains(name))
            cases << name;
    }
    return cases;
}

/// The cases of share `index` out of `shares`, dealt out one at a time like cards. Dealt, not
/// cut in blocks: the slow ones come in runs — sixteen webtoon cases wait on the bars, one
/// after another — and a block of them would be one share's whole afternoon.
QStringList shareOf(const QStringList &cases, int index, int shares)
{
    QStringList share;
    for (qsizetype i = index; i < cases.size(); i += shares)
        share << cases.at(i);
    return share;
}

/// `1/3` is the second of three shares. Nothing else is a share: a typo in the variable must
/// stop the run, not run everything or nothing.
bool parseShare(const QByteArray &text, int *index, int *shares)
{
    const QList<QByteArray> parts = text.split('/');
    bool one = false;
    bool two = false;
    if (parts.size() != 2)
        return false;
    *index = parts.at(0).toInt(&one);
    *shares = parts.at(1).toInt(&two);
    return one && two && *shares >= 1 && *index >= 0 && *index < *shares;
}

/// `crosses-the-seam --shard-plan 3`: needs no display, and says whether three shares hold
/// every case once and none of them is empty. A share that silently held nothing would pass,
/// and the suite it was cut from would be smaller by that much with nothing to say so.
int checkTheShares(const QByteArray &count)
{
    bool counted = false;
    const int shares = count.toInt(&counted);
    const QStringList cases = everyCase();
    if (!counted || shares < 1 || cases.isEmpty()) {
        fprintf(stderr, "crosses-the-seam --shard-plan needs a number of shares, and cases\n");
        return 1;
    }
    QStringList dealt;
    for (int i = 0; i < shares; ++i) {
        const QStringList share = shareOf(cases, i, shares);
        if (share.isEmpty()) {
            fprintf(stderr, "share %d of %d holds no case\n", i, shares);
            return 1;
        }
        dealt << share;
    }
    dealt.sort();
    QStringList sorted = cases;
    sorted.sort();
    if (dealt != sorted) {
        fprintf(stderr, "the %d shares do not hold the %lld cases, each once\n", shares,
                static_cast<long long>(cases.size()));
        return 1;
    }
    printf("%d shares hold the %lld cases, each once\n", shares,
           static_cast<long long>(cases.size()));
    return 0;
}
} // namespace

int main(int argc, char *argv[])
{
    if (argc == 3 && qstrcmp(argv[1], "--shard-plan") == 0)
        return checkTheShares(argv[2]);
    if (!qEnvironmentVariableIsSet(ownDisplay))
        return reexecuteOnItsOwnDisplay(argc, argv);
    // Defensive: whoever sets the marker by hand still never reaches the real display.
    useXcbOnly();

    // What QTEST_MAIN expands to for a Gui-only target, written out so that nothing runs
    // before the check above.
    QGuiApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    CrossesTheSeam tc;
    QTest::setMainSourcePath(__FILE__);

    // One share of the cases, when asked for one (`LEAF_SHARD=1/3`): QTest runs the functions
    // named after its options, and `initTestCase` and `cleanupTestCase` around them.
    QStringList arguments;
    for (int i = 0; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);
    if (qEnvironmentVariableIsSet("LEAF_SHARD")) {
        int index = 0;
        int shares = 1;
        if (!parseShare(qgetenv("LEAF_SHARD"), &index, &shares)) {
            fprintf(stderr, "LEAF_SHARD is « index/shares », such as 0/3\n");
            return 1;
        }
        const QStringList share = shareOf(everyCase(), index, shares);
        if (share.isEmpty()) {
            fprintf(stderr, "LEAF_SHARD=%d/%d holds no case\n", index, shares);
            return 1;
        }
        arguments << share;
    }
    return QTest::qExec(&tc, arguments);
}
