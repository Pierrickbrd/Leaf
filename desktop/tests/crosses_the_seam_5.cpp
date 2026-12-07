#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;


/// A whole edition is erased by typing its name: the window opens on the field, and Enter
/// there erases only once the name is right. One volume opens on « Annuler ».
void CrossesTheSeam::erasing_from_the_keyboard_opens_on_the_name_or_on_the_way_back()
{
    const QByteArray one = QJsonDocument(QJsonObject{
        {u"id"_s, u"albums"_s}, {u"workId"_s, u"elfes"_s},
        {u"name"_s, u"Terres d'Arran · Elfes"_s}, {u"work"_s, u"Elfes"_s},
        {u"edition"_s, u"Albums"_s}, {u"medium"_s, u"bd"_s}, {u"ownedVolumes"_s, 1},
        {u"entryCount"_s, 1}, {u"chapterCount"_s, 0}, {u"arcCount"_s, 0},
    }).toJson(QJsonDocument::Compact);
    const QByteArray files = QJsonDocument(QJsonArray{QJsonObject{
        {u"id"_s, u"v1"_s}, {u"type"_s, u"VOLUME"_s}, {u"number"_s, 1},
        {u"title"_s, u"Un"_s}, {u"pageCount"_s, 54}, {u"chapterCount"_s, 0},
        {u"file"_s, u"Tome 1.cbz"_s}, {u"size"_s, 48000000}}}).toJson(QJsonDocument::Compact);
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /series/albums/entries "))
            return aReply(200, QByteArrayLiteral("application/json"), files);
        if (request.startsWith("GET /series/albums "))
            return aReply(200, QByteArrayLiteral("application/json"), one);
        return empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *erasure = engine.singletonInstance<Erasure *>(qmlTypeId("Leaf", 1, 0, "Erasure"));
    auto *popup = window->findChild<QObject *>(u"erase-dialog"_s);
    QVERIFY(erasure);
    QVERIFY(popup);

    erasure->aboutSeries(u"albums"_s);
    QTRY_VERIFY(popup->property("opened").toBool());
    QTRY_COMPARE(focusedName(window), u"erase-confirm"_s);
    pretend.heard.clear();
    typeInto(window, u"Terres"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(100);
    QVERIFY(popup->property("visible").toBool());
    QVERIFY(!pretend.heard.contains("DELETE "));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"erase-cancel"_s, 4));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    erasure->aboutEntry(u"v1"_s, u"albums"_s);
    QTRY_VERIFY(popup->property("opened").toBool());
    QTRY_COMPARE(focusedName(window), u"erase-cancel"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(!pretend.heard.contains("DELETE "));

    // Asked again, it opens again on the name, and empty: the last answer is forgotten.
    erasure->aboutSeries(u"albums"_s);
    QTRY_VERIFY(popup->property("opened").toBool());
    QTRY_COMPARE(focusedName(window), u"erase-confirm"_s);
    QCOMPARE(textNamed(window->contentItem(), u"erase-confirm"_s), QString());
}


/// The swatches answer the keyboard: Tab reaches the chosen one, the arrows go from one
/// free colour to the next over the taken ones, Space or Enter picks. Each is named by its
/// palette name, and a taken one by its owner too.
void CrossesTheSeam::a_colour_is_chosen_from_the_keyboard()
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

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFromAdd(window);
    QVERIFY(dialog);
    auto *popup = window->findChild<QObject *>(u"profile-dialog"_s);
    QVERIFY(popup);
    QCOMPARE(popup->property("color").toString(), u"sapin"_s);
    QQuickItem *sapin = itemNamed(dialog, u"profile-colour-sapin"_s);
    QQuickItem *olive = itemNamed(dialog, u"profile-colour-olive"_s);
    QQuickItem *bleu = itemNamed(dialog, u"profile-colour-bleu"_s);
    QVERIFY(sapin && olive && bleu);

    QAccessibleInterface *named =
        QAccessible::queryAccessibleInterface(itemNamed(dialog, u"profile-colour-emeraude"_s));
    QVERIFY(named);
    QCOMPARE(named->text(QAccessible::Name), Words::colourName(u"emeraude"_s, u"Principal"_s));
    QCOMPARE(QAccessible::queryAccessibleInterface(sapin)->text(QAccessible::Name),
             u"Sapin"_s);

    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(sapin->hasActiveFocus());
    QVERIFY(shownNamed(sapin, u"profile-colour-sapin-focus"_s));
    // Émeraude is taken and first: nowhere to go on the left.
    QTest::keyClick(window, Qt::Key_Left);
    QVERIFY(sapin->hasActiveFocus());
    // Sauge is taken: the right arrow goes over it.
    QTest::keyClick(window, Qt::Key_Right);
    QVERIFY(olive->hasActiveFocus());
    QCOMPARE(popup->property("color").toString(), u"sapin"_s);
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(popup->property("color").toString(), u"olive"_s);
    QTest::keyClick(window, Qt::Key_Down);
    QVERIFY(itemNamed(dialog, u"profile-colour-indigo"_s)->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QVERIFY(bleu->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(popup->property("color").toString(), u"bleu"_s);
    QVERIFY(dialog->isVisible());
}


/// The three dots were the only way in with a mouse: a right click on the cover of a
/// series, where every desktop puts a context menu, did nothing at all.
void CrossesTheSeam::a_right_click_on_a_cover_opens_its_menu_and_not_its_series()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(navigation);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);

    QQuickItem *tile = itemNamed(grid, u"tile-s0"_s);
    QQuickItem *commands = itemNamed(grid, u"commands-s0"_s);
    QVERIFY(tile);
    QVERIFY(commands);
    const QPointF middle = tile->mapToScene(QPointF(tile->width() / 2, tile->height() / 3));
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, middle.toPoint());
    QTRY_VERIFY(commands->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);
}


/// « Réimporter… » in the menu of a tile on the shelf did nothing: the tile said it, and
/// only a series page had anyone listening. The dialog belongs to the window, and now the
/// tile reaches it, aimed at that series and named as the shelf names it.
void CrossesTheSeam::the_reimport_of_a_shelf_tile_opens_the_import_on_that_series()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    // Seated as a profile that may import: the menu offers nothing the server refuses.
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    pretend.answerFor = [pageReply, seat](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canImport());

    QQuickItem *commands = nullptr;
    QTRY_VERIFY((commands = itemNamed(grid, u"commands-s0"_s)));
    QVERIFY(QMetaObject::invokeMethod(commands, "show"));
    QQuickItem *reimport = nullptr;
    QTRY_VERIFY((reimport = itemNamed(window->contentItem(), u"command-reimport-s0"_s))
                && reimport->isVisible());
    QVERIFY(QMetaObject::invokeMethod(reimport, "triggered"));

    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QQuickItem *title = nullptr;
    QTRY_VERIFY((title = itemNamed(window->contentItem(), u"import-title"_s)));
    QVERIFY2(title->property("text").toString().contains(u"Série 0"_s),
             qPrintable(title->property("text").toString()));
    // And under it, what the library holds of that series: the name asked about, with its
    // size, while the files are awaited.
    QQuickItem *held = itemNamed(window->contentItem(), u"import-subtitle"_s);
    QVERIFY(held);
    QTRY_VERIFY(held->isVisible());
    QCOMPARE(held->property("text").toString(), u"Série · 3 tomes dans la bibliothèque"_s);
}


/// The menu of a series offers « Ajouter des éditions… » to a profile that may import, and
/// the import it opens is titled by what it does.
void CrossesTheSeam::the_menu_of_a_series_offers_to_add_editions_to_who_may_import()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    pretend.answerFor = [pageReply, seat](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canImport());

    QQuickItem *commands = nullptr;
    QTRY_VERIFY((commands = itemNamed(grid, u"commands-s0"_s)));
    QVERIFY(QMetaObject::invokeMethod(commands, "show"));
    QQuickItem *add = nullptr;
    QTRY_VERIFY((add = itemNamed(window->contentItem(), u"command-editions-s0"_s))
                && add->isVisible());
    QCOMPARE(add->property("text").toString(), u"Ajouter des éditions…"_s);
    QVERIFY(QMetaObject::invokeMethod(add, "triggered"));

    auto *dialog = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QQuickItem *title = nullptr;
    QTRY_VERIFY((title = itemNamed(window->contentItem(), u"import-title"_s)));
    QCOMPARE(title->property("text").toString(), u"Ajouter des éditions à Série 0"_s);
}


/// « Sens de lecture… » was offered on a webtoon, which scrolls and ignores the choice
/// without a word. A manga keeps it.
void CrossesTheSeam::a_webtoon_menu_does_not_offer_a_reading_direction()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonObject strip = aSeries(u"s1"_s, u"Strip"_s, 0, false);
    strip.insert(u"medium"_s, u"WEBTOON"_s);
    strip.insert(u"entryCount"_s, 12);
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false), strip}));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    pretend.answerFor = [pageReply, seat](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);

    QQuickItem *commands = nullptr;
    QTRY_VERIFY((commands = itemNamed(grid, u"commands-s0"_s)));
    QVERIFY(QMetaObject::invokeMethod(commands, "show"));
    QQuickItem *direction = nullptr;
    QTRY_VERIFY((direction = itemNamed(window->contentItem(), u"command-direction-s0"_s))
                && direction->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);

    QTRY_VERIFY((commands = itemNamed(grid, u"commands-s1"_s)));
    QVERIFY(QMetaObject::invokeMethod(commands, "show"));
    QTRY_VERIFY((direction = itemNamed(window->contentItem(), u"command-direction-s1"_s)));
    QVERIFY(!direction->isVisible());
}


/// A profile that may take a series out is offered « Exporter… » in its menu, and the entry
/// is the one word the export is reached by.
void CrossesTheSeam::the_menu_of_a_series_offers_the_export_to_a_profile_that_may()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    pretend.answerFor = [pageReply, seat](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canExport());

    QQuickItem *commands = nullptr;
    QTRY_VERIFY((commands = itemNamed(grid, u"commands-s0"_s)));
    QVERIFY(QMetaObject::invokeMethod(commands, "show"));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = itemNamed(window->contentItem(), u"command-export-s0"_s))
                && entry->isVisible());
    QCOMPARE(entry->property("text").toString(), u"Exporter…"_s);
}


/// The right click's spot was kept after the menu closed, and the three dots, which open
/// it themselves, then opened it where the pointer had been rather than beside them.
void CrossesTheSeam::the_dots_open_the_menu_beside_themselves_after_a_right_click()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);

    QQuickItem *tile = itemNamed(grid, u"tile-s0"_s);
    QQuickItem *commands = itemNamed(grid, u"commands-s0"_s);
    QVERIFY(tile);
    QVERIFY(commands);
    const QPointF low = tile->mapToScene(QPointF(tile->width() / 2, tile->height() * 0.7));
    // The menu is a child of the dots, and `y` is where it sits in them.
    const auto menuY = [commands]() {
        for (QObject *child : commands->children()) {
            if (child->property("contentItem").isValid() && child->property("y").isValid())
                return child->property("y").toReal();
        }
        return qQNaN();
    };
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, low.toPoint());
    QTRY_VERIFY(commands->property("opened").toBool());
    const qreal underPointer = menuY();
    QVERIFY(qAbs(underPointer) > commands->height() + 40);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!commands->property("opened").toBool());

    const QPointF dots =
        commands->mapToScene(QPointF(commands->width() / 2, commands->height() / 2));
    // The dots appear at the hover, faded in: pressed before that, the click misses them.
    QTest::mouseMove(window, dots.toPoint());
    QTRY_VERIFY(commands->isVisible());
    QTRY_COMPARE(commands->opacity(), 1.0);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, dots.toPoint());
    QTRY_VERIFY(commands->property("opened").toBool());
    QVERIFY2(qAbs(menuY()) <= commands->height() + 40,
             qPrintable(QString::number(menuY())));
}


/// The keys reached every cover of the shelf and opened none: Enter on a cover went
/// past the tile, the grid and the page, and nothing heard it. The Menu key, beside it,
/// always worked — which is how the tile came to hold the focus in the first place.
void CrossesTheSeam::enter_on_a_cover_the_keys_reached_opens_its_series()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(
        200, QByteArrayLiteral("application/json"),
        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false),
               aSeries(u"s1"_s, u"Série 1"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(navigation);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);

    QVERIFY2(pressedUntil(window, u"tile-s0"_s), qPrintable(holderName(window)));
    // The menu answers the key, and Escape puts it away without leaving the shelf.
    QQuickItem *commands = itemNamed(grid, u"commands-s0"_s);
    QVERIFY(commands);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(commands->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!commands->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);

    QTRY_COMPARE(holderName(window), u"tile-s0"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QCOMPARE(navigation->parameters().value(u"series"_s).toString(), u"s0"_s);

    // And the keys go on from there, into the page that opened rather than through the
    // shelf hidden under it; Escape, and they find the shelf again.
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-view"_s));
    QVERIFY2(pressedUntil(window, u"back-button"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QVERIFY2(pressedUntil(window, u"tile-s1"_s), qPrintable(holderName(window)));
}


/// Enter after a click did nothing: once the pointer had been used, the first Enter was
/// taken from the focused item to show its ring again, and only the second one acted. A
/// key that does nothing the first time is a key a reader concludes does not work. It
/// acts now, on what holds the focus, and the ring comes back with it.
void CrossesTheSeam::enter_after_a_click_acts_on_what_holds_the_focus()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(200, QByteArrayLiteral("application/json"),
                                        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    pretend.answerFor = [pageReply, filtersReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *pills = window->findChild<QQuickItem *>(u"filter-pills"_s);
    QVERIFY(pills);
    QTRY_VERIFY(pills->isVisible());
    QQuickItem *chip = nullptr;
    QTRY_VERIFY((chip = itemNamed(pills, u"chip-UNREAD"_s)));
    QQuickItem *ring = itemNamed(pills, u"chip-UNREAD-focus"_s);
    QVERIFY(ring);

    QVERIFY2(pressedUntil(window, u"chip-UNREAD"_s), qPrintable(holderName(window)));
    QTRY_VERIFY(ring->isVisible());
    clickOn(window, chip);
    QTRY_VERIFY(chip->property("lit").toBool());
    QTRY_VERIFY(!ring->isVisible());

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!chip->property("lit").toBool());
    QVERIFY(ring->isVisible());
    QCOMPARE(holderName(window), u"chip-UNREAD"_s);
}


/// A series page had no stop the keys could reach. Its shell asked it for its first stop
/// and it had no way to say, so the bar's last button handed the focus back to its first:
/// Tab went round the gear and the square forever, and no volume, tab or way back was
/// ever reached. It is walked now in the order it is drawn, and round to the bar.
void CrossesTheSeam::the_keys_walk_a_series_page_in_the_order_it_is_drawn_and_round_to_the_bar()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));
    QTRY_VERIFY(shownNamed(page, u"genre-Heroic Fantasy"_s));

    QVERIFY2(pressedUntil(window, u"back-button"_s), qPrintable(holderName(window)));
    // The page as it is drawn, from its way back, then the bar, then the page again: the
    // window's order, bar then screen then bar.
    const QStringList drawn{u"back-button"_s,      u"series-universe"_s,
                            u"commands-albums"_s,  u"genre-Fantasy"_s,
                            u"genre-Heroic Fantasy"_s, u"series-tab-0"_s,
                            u"series-tab-1"_s,     u"volume-search"_s,
                            u"volume-view"_s,      u"volume-v1"_s,
                            u"volume-v2"_s,        u"settings-button"_s};
    QStringList walked{holderName(window)};
    for (qsizetype i = 1; i < drawn.size(); ++i) {
        QTest::keyClick(window, Qt::Key_Tab);
        walked << holderName(window);
    }
    QCOMPARE(walked, drawn);

    // Past the bar the keys come round to the way back, and back the same way, Shift+Tab
    // and Up alike, through the bar into the last volume. Backtab, which is what a
    // keyboard sends for Shift+Tab.
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(holderName(window), u"back-button"_s);
    QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(holderName(window), u"settings-button"_s);
    QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(holderName(window), u"volume-v2"_s);
    QTest::keyClick(window, Qt::Key_Up);
    QCOMPARE(holderName(window), u"volume-v1"_s);
    QQuickItem *ring = itemNamed(page, u"volume-v1-focus"_s);
    QVERIFY(ring);
    QVERIFY(ring->isVisible());

    // End and Home go to the last and the first volume, and not out of the list.
    QTest::keyClick(window, Qt::Key_End);
    QCOMPARE(holderName(window), u"volume-v2"_s);
    QTest::keyClick(window, Qt::Key_Home);
    QCOMPARE(holderName(window), u"volume-v1"_s);
}


/// A series page opened by the hand — a click on its cover, a click among the results of a
/// search — is walked by the keys like one opened from them. From the search, the focus
/// stayed in the field the page hides, and Tab went from it to the bar and stayed there.
void CrossesTheSeam::a_series_opened_by_the_hand_is_walked_by_the_keys()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(true);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(navigation);
    QVERIFY(shelf);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);
    QQuickItem *cover = nullptr;
    QTRY_VERIFY((cover = itemNamed(grid, u"cover-frame-albums"_s)) && cover->isVisible());
    QVERIFY(aFrameDrawn(window));

    clickOn(window, cover);
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));
    QVERIFY2(pressedUntil(window, u"volume-v1"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(holderName(window), u"volume-v2"_s);

    // From a search: typed in the field, the series clicked among the results.
    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);
    clickOn(window, field);
    QTRY_VERIFY(field->hasActiveFocus());
    typeInto(window, u"elf"_s);
    QTRY_COMPARE(shelf->query(), u"elf"_s);
    auto *workspace = window->findChild<QQuickItem *>(u"search-workspace"_s);
    QVERIFY(workspace);
    QTRY_VERIFY(workspace->isVisible());
    // The one cover of it shown: the overview and the series' scope draw one each.
    const auto shownCover = [&]() -> QQuickItem * {
        for (QQuickItem *one : itemsNamed(workspace, u"cover-frame-albums"_s)) {
            if (one->isVisible())
                return one;
        }
        return nullptr;
    };
    QQuickItem *found = nullptr;
    QTRY_VERIFY((found = shownCover()));
    QVERIFY(aFrameDrawn(window));
    clickOn(window, found);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));
    QVERIFY(!field->hasActiveFocus());
    QVERIFY2(pressedUntil(window, u"volume-v1"_s), qPrintable(holderName(window)));
}


/// A series left with the keys in it hands the focus to the Loader that drew it, which is
/// no stop: the next series opened found the focus « still on something shown » and
/// answered no key at all, the bar included — whichever series it was.
void CrossesTheSeam::a_series_opened_after_the_keys_left_another_answers_the_keys()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(true);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);

    for (int round = 0; round < 3; ++round) {
        QQuickItem *cover = nullptr;
        QTRY_VERIFY((cover = itemNamed(grid, u"cover-frame-albums"_s)) && cover->isVisible());
        clickOn(window, cover);
        QQuickItem *page = nullptr;
        QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
        QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));
        // The keys go in, and are still in the page when it is left.
        QVERIFY2(pressedUntil(window, u"volume-v1"_s), qPrintable(holderName(window)));
        navigation->back();
        QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    }
}


/// Opening the settings from a series and coming back drew the page again from nothing:
/// the models were forgotten on the way out and asked for again on the way back, the page
/// came up at its first tab, and what it showed arrived in seven stages. The series is
/// still in the stack under the settings: nothing is asked for twice, nothing is lost.
void CrossesTheSeam::a_series_comes_back_from_the_settings_as_it_was_left_and_asks_nothing()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *series = engine.singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    QVERIFY(navigation);
    QVERIFY(series);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(series->available());
    QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));

    QQuickItem *tab = nullptr;
    QTRY_VERIFY((tab = itemNamed(page, u"series-tab-1"_s)) && tab->width() > 0);
    clickOn(window, tab);
    QTRY_VERIFY(shownNamed(page, u"series-description"_s));

    pretend.heard.clear();
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));
    QTRY_VERIFY(!page->isVisible());
    QVERIFY(series->available());
    navigation->back();
    QTRY_VERIFY(page->isVisible());
    // The same page, on the same tab, and not one drawn again.
    QCOMPARE(itemNamed(window->contentItem(), u"series-view"_s), page);
    QVERIFY(series->available());
    QVERIFY(shownNamed(page, u"series-description"_s));
    QTest::qWait(300);
    QVERIFY2(!pretend.heard.contains("GET /series/albums"), pretend.heard.constData());

    // The gear of the bar, clicked from the series page, opens the settings.
    auto *gear = window->findChild<QQuickItem *>(u"settings-button"_s);
    QVERIFY(gear);
    clickOn(window, gear);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Settings);
    navigation->back();
    QTRY_VERIFY(page->isVisible());

    // And the keys with it: the stop they held is held again, where the page stands, and not
    // the first of the page — which scrolled it to the top to show it.
    QVERIFY2(pressedUntil(window, u"series-tab-1"_s), qPrintable(holderName(window)));
    QVERIFY(navigation->open(Navigation::Destination::Settings, {}));
    QTRY_VERIFY(!page->isVisible());
    navigation->back();
    QTRY_VERIFY(page->isVisible());
    QTRY_COMPARE(holderName(window), u"series-tab-1"_s);

    // Another series on that same page: its first tab again, not the last one's.
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"integrale"_s}}));
    QTRY_COMPARE(series->identifier(), u"integrale"_s);
    QTRY_VERIFY(!shownNamed(page, u"series-description"_s));
}


/// The shelf, left scrolled for a series and come back to, drew itself where it had been
/// left, and then the 150 ms timer put it at the top: a frame or ten of the band under the
/// bar. A page is entered at its beginning, before it is seen, and no frame between shows
/// anything else.
void CrossesTheSeam::the_shelf_is_entered_at_its_beginning_and_never_seen_anywhere_else()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 40; ++i)
        many.append(aSeries(u"s%1"_s.arg(i), u"Serie %1"_s.arg(i), 3, i == 0));
    const QByteArray list = aReply(200, "application/json", aPage(many));
    const QByteArray offer = aReply(200, "application/json", anOffer());
    const auto elfes = anElfesPage(false);
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return offer;
        if (request.startsWith("GET /series?"))
            return list;
        return elfes(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(1100, 800);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    auto *appBar = window->findChild<QQuickItem *>(u"app-bar"_s);
    QVERIFY(grid && band && appBar);
    QTRY_COMPARE(grid->property("count").toInt(), 40);
    QTRY_VERIFY(band->height() > 0);
    const auto atTheBeginning = [&] {
        return qFuzzyCompare(grid->property("contentY").toReal() + 1,
                             grid->property("originY").toReal() + 1);
    };
    QTRY_VERIFY(atTheBeginning());

    // Scrolled far down, as a reader does with the wheel.
    QTest::mouseMove(window, QPoint(window->width() / 2, window->height() / 2));
    for (int i = 0; i < 12; ++i)
        wheel(window, QPoint(window->width() / 2, window->height() / 2),
                          QPoint(0, -120));
    QTRY_VERIFY(!atTheBeginning());
    // Until the wheel has finished: a notch is glided over 140 ms, and the twelve of them are
    // sent at once, so the last glide is still carrying the shelf to its bottom when the
    // test goes on. On a busy machine it was still going when the shelf was left and entered
    // again, and drew the 1147 px it had been sent to — twenty-two runs of forty, alone,
    // with sixteen busy loops beside it. Waited for where it ends, which is the bottom, and
    // not for a time.
    const auto atTheBottom = [&] {
        return qAbs(grid->property("contentY").toReal()
                    - (grid->property("originY").toReal() + grid->property("contentHeight").toReal()
                       - grid->height())) < 1;
    };
    QTRY_VERIFY(atTheBottom());
    // The wheel is a hand on the shelf as much as a drag is: a refresh that changes the
    // height afterwards must not take the reader back up.
    QVERIFY(grid->property("followed").toBool());

    // And a search closed shows its list from the beginning, not from where this one was.
    auto *shelfModel = engine.singletonInstance<QObject *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(shelfModel);
    QVERIFY(QMetaObject::invokeMethod(shelfModel, "searchFor", Q_ARG(QString, u"Serie"_s)));
    QTest::qWait(300);
    QVERIFY(QMetaObject::invokeMethod(shelfModel, "searchFor", Q_ARG(QString, QString())));
    QTRY_VERIFY(atTheBeginning());

    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-view"_s));

    // Every frame drawn from the moment the shelf is back. Read while the scene is
    // synchronised — the window thread stopped, what is read is what the frame is about to
    // show — and not after rendering: there the render thread read the live position while
    // the window thread was still moving it, and `frames.clear()` raced its `append`. A
    // frame that showed 141 px was then a position the shelf held for a moment, not one
    // that was drawn: one run in fifteen, alone, on a busy machine.
    QList<qreal> frames;
    const auto watch = QObject::connect(window, &QQuickWindow::beforeSynchronizing, window, [&] {
        if (grid->isVisible() && grid->window())
            frames.append(grid->property("contentY").toReal()
                          - grid->property("originY").toReal());
    }, Qt::DirectConnection);
    // Cut however the test ends: a `QTRY` that failed returned with this still connected,
    // and the window drew its next frame into a `frames` that had been destroyed.
    const auto unwatch = qScopeGuard([&] { QObject::disconnect(watch); });
    navigation->back();
    QTRY_VERIFY(grid->isVisible());
    QTest::qWait(500);
    QObject::disconnect(watch);
    QVERIFY(!frames.isEmpty());
    for (const qreal off : frames)
        QVERIFY2(qFuzzyIsNull(off), qPrintable(u"a frame drew the shelf %1 px from its beginning"_s.arg(off)));
    QVERIFY(atTheBeginning());
    QCOMPARE(band->mapToItem(nullptr, QPointF(0, 0)).y(), qreal(appBar->height()));
}


/// The band arriving, or going, over a shelf that is at its beginning: the header grows
/// under a view that keeps its `contentY`, which is then no longer the beginning — the band
/// was drawn under the bar until the timer put it back. No frame shows it.
void CrossesTheSeam::a_band_that_arrives_or_leaves_never_moves_a_shelf_off_its_beginning()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 40; ++i)
        many.append(aSeries(u"s%1"_s.arg(i), u"Serie %1"_s.arg(i), 3, i == 0));
    const QByteArray list = aReply(200, "application/json", aPage(many));
    const QByteArray offer = aReply(200, "application/json", anOffer());
    const QByteArray none = "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    auto offering = std::make_shared<bool>(false);
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return *offering ? offer : aReply(200, "application/json", "[]");
        if (request.startsWith("GET /series?"))
            return list;
        return none;
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(1100, 800);
    auto *resume = engine.singletonInstance<QObject *>(qmlTypeId("Leaf", 1, 0, "Resume"));
    QVERIFY(resume);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *band = window->findChild<QQuickItem *>(u"resume-band"_s);
    QVERIFY(grid && band);
    QTRY_COMPARE(grid->property("count").toInt(), 40);
    QTest::qWait(400);

    QList<qreal> frames;
    const auto watch = QObject::connect(window, &QQuickWindow::beforeSynchronizing, window, [&] {
        frames.append(grid->property("contentY").toReal()
                      - grid->property("originY").toReal());
    }, Qt::DirectConnection);
    const auto unwatch = qScopeGuard([&] { QObject::disconnect(watch); });
    const auto allAtTheBeginning = [&](const char *when) {
        for (const qreal off : frames)
            QVERIFY2(qFuzzyIsNull(off),
                     qPrintable(u"%1: a frame drew the shelf %2 px from its beginning"_s
                                    .arg(QString::fromUtf8(when)).arg(off)));
    };
    *offering = true;
    QVERIFY(QMetaObject::invokeMethod(resume, "reload"));
    QTRY_VERIFY(band->height() > 0);
    QTest::qWait(400);
    allAtTheBeginning("arriving");
    if (QTest::currentTestFailed())
        return;
    frames.clear();
    *offering = false;
    QVERIFY(QMetaObject::invokeMethod(resume, "reload"));
    QTRY_VERIFY(![&] {
        for (QQuickItem *one : itemsNamed(window->contentItem(), u"resume-card"_s)) {
            if (one->isVisible() && one->width() > 0)
                return true;
        }
        return false;
    }());
    QTest::qWait(400);
    allAtTheBeginning("leaving");
    QObject::disconnect(watch);
}


/// A cover the keys reach is shown whole, and not behind what stays on screen: the pills
/// row is out of the scroll and stops at the top, so a cover scrolled up to the view's
/// edge sits under it. Going down and coming back up are both held to it.
void CrossesTheSeam::a_cover_the_keys_reach_is_never_left_under_the_pills_or_cut_by_the_edge()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonArray many;
    for (int i = 0; i < 60; ++i)
        many.append(aSeries(u"s%1"_s.arg(i), u"Serie %1"_s.arg(i), 3, i == 0));
    const QByteArray list = aReply(200, "application/json", aPage(many));
    const QByteArray offer = aReply(200, "application/json", anOffer());
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /next"))
            return offer;
        if (request.startsWith("GET /series?"))
            return list;
        return QByteArray("HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n");
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(1100, 800);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *pills = window->findChild<QQuickItem *>(u"filter-pills"_s);
    QVERIFY(grid);
    QVERIFY(pills);
    QTRY_COMPARE(grid->property("count").toInt(), 60);
    QTest::qWait(400);
    QObject *glide = shelfGlide(grid);
    QVERIFY(glide);

    for (int i = 0; i < 6 && grid->property("keyboardIndex").toInt() < 0; ++i)
        QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY2(grid->property("keyboardIndex").toInt() >= 0, qPrintable(holderName(window)));

    const auto whole = [&](const char *when) {
        QTRY_VERIFY(!glide->property("running").toBool());
        const int index = grid->property("keyboardIndex").toInt();
        QQuickItem *tile = nullptr;
        QTRY_VERIFY((QMetaObject::invokeMethod(grid, "itemAtIndex",
                                               Q_RETURN_ARG(QQuickItem *, tile),
                                               Q_ARG(int, index)),
                     tile));
        const qreal top = tile->mapToScene(QPointF(0, 0)).y();
        const qreal bottom = top + tile->height();
        const qreal floor = pills->mapToScene(QPointF(0, pills->height())).y();
        const qreal edge = grid->mapToScene(QPointF(0, grid->height())).y();
        QVERIFY2(top >= floor - 0.5, qPrintable(u"%1: cover %2 at %3, under the pills ending at %4"_s
                                                   .arg(QString::fromUtf8(when)).arg(index)
                                                   .arg(top).arg(floor)));
        QVERIFY2(bottom <= edge + 0.5, qPrintable(u"%1: cover %2 ends at %3, past the edge %4"_s
                                                     .arg(QString::fromUtf8(when)).arg(index)
                                                     .arg(bottom).arg(edge)));
    };
    for (int i = 0; i < 7; ++i) {
        QTest::keyClick(window, Qt::Key_Down);
        whole("down");
        if (QTest::currentTestFailed())
            return;
    }
    for (int i = 0; i < 7; ++i) {
        QTest::keyClick(window, Qt::Key_Up);
        whole("up");
        if (QTest::currentTestFailed())
            return;
    }
}


/// Tabbing through the settings brings each control into the scroll. A Flickable shows
/// nothing of the sort by itself: a window short enough to cut the page left the keys on
/// controls below its edge.
void CrossesTheSeam::the_settings_scroll_to_the_control_the_keys_reach()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seat : empty;
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(1100, 300);
    for (const QString &section : QStringList{u"library"_s, u"profiles"_s}) {
        QQuickItem *view = settingsOn(engine, window, section);
        QVERIFY(view);
        auto *sheet = view->findChild<QQuickItem *>(u"settings-sheet"_s);
        QVERIFY(sheet);
        QStringList cut;
        int looked = 0;
        for (int i = 0; i < 40; ++i) {
            QTest::keyClick(window, Qt::Key_Tab);
            QQuickItem *held = window->activeFocusItem();
            if (!held || !sheet->isAncestorOf(held))
                continue;
            ++looked;
            const QRectF at(held->mapToScene(QPointF(0, 0)), held->size());
            const QRectF room(sheet->mapToScene(QPointF(0, 0)), sheet->size());
            if (at.top() < room.top() - 0.5 || at.bottom() > room.bottom() + 0.5)
                cut << u"%1 (%2..%3 in %4..%5)"_s.arg(held->objectName()).arg(at.top())
                           .arg(at.bottom()).arg(room.top()).arg(room.bottom());
        }
        QVERIFY2(looked > 2, qPrintable(section + u": the keys never entered the sheet"_s));
        QVERIFY2(cut.isEmpty(), qPrintable(section + u": "_s + cut.join(u", "_s)));

        // A tab chosen is read from its top, whatever the last one was scrolled to.
        sheet->setProperty("contentY", 60);
        QVERIFY(sheet->property("contentY").toReal() > 0);
        view->setProperty("section", section == u"library"_s ? u"profiles"_s : u"library"_s);
        QTRY_COMPARE(sheet->property("contentY").toReal(), 0.0);
    }
}


/// A menu is as wide as its words: « Marquer toute la série comme non lue » was cut to
/// « … comme n… » in a window with room for twice that, because every row claimed the
/// same constant. And it opens on the side that has room: from a line near the bottom of
/// the window it lay over the button that had opened it.
void CrossesTheSeam::a_menu_shows_its_words_whole_and_does_not_cover_its_own_button()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(1100, 520);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    // The series' menu: its two longest words, whole.
    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QQuickItem *unread = nullptr;
    QTRY_VERIFY((unread = itemNamed(window->contentItem(), u"command-unread-albums"_s))
                && unread->isVisible());
    const auto cut = [&](QQuickItem *row) {
        for (QQuickItem *one : row->findChildren<QQuickItem *>()) {
            if (one->inherits("QQuickText") && one->property("truncated").toBool())
                return true;
        }
        return false;
    };
    QVERIFY2(!cut(unread), "« Marquer toute la série comme non lue » is elided");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!series->property("opened").toBool());

    // The last line's menu, opened where the window ends: beside its button, not over it.
    QQuickItem *dots = itemNamed(page, u"commands-v2"_s);
    QVERIFY(dots);
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));
    QQuickItem *read = nullptr;
    QTRY_VERIFY((read = itemNamed(window->contentItem(), u"command-read-v2"_s))
                && read->isVisible());
    QQuickItem *erase = itemNamed(window->contentItem(), u"command-erase-v2"_s);
    const QRectF button(dots->mapToScene(QPointF(0, 0)), dots->size());
    QRectF menu(read->mapToScene(QPointF(0, 0)), read->size());
    if (erase && erase->isVisible())
        menu = menu.united(QRectF(erase->mapToScene(QPointF(0, 0)), erase->size()));
    QVERIFY2(!menu.intersects(button),
             qPrintable(u"the menu %1,%2 %3x%4 lies over its button %5,%6"_s
                            .arg(menu.x()).arg(menu.y()).arg(menu.width()).arg(menu.height())
                            .arg(button.x()).arg(button.y())));
    // Near the bottom edge there is more room above the line than below it.
    QVERIFY2(menu.bottom() <= button.top() + 1, "the menu opened below, over the window's edge");
    QVERIFY(menu.bottom() <= window->height());
    QVERIFY(menu.top() >= 0);
}


/// The reader's habits are in the general settings, and choosing there is choosing for
/// the reader: four choices had been reachable only from inside an open volume.
void CrossesTheSeam::the_general_settings_hold_the_readers_habits()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seat : empty;
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto motion = preferences->motion();
    const auto restore = qScopeGuard([=] { preferences->chooseMotion(motion); });
    QQuickItem *view = settingsOn(engine, window, u"general"_s);
    QVERIFY(view);
    for (const QString &name : {u"layout"_s, u"fit"_s, u"backdrop"_s, u"motion"_s})
        QVERIFY2(shownNamed(view, u"general-reader-"_s + name), qPrintable(name));
    QQuickItem *choice = itemNamed(view, u"general-reader-motion"_s);
    const auto other = motion == Preferences::Motion::Instant ? Preferences::Motion::Fade
                                                              : Preferences::Motion::Instant;
    QVERIFY(QMetaObject::invokeMethod(choice, "picked", Q_ARG(int, int(other))));
    QCOMPARE(preferences->motion(), other);
}


/// « Informations » on a volume says what the file is — its name, what it weighs, how many
/// pages — and a series has no such entry, since a series is not a file.
void CrossesTheSeam::a_volume_tells_what_its_file_is_and_a_series_has_no_such_entry()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    QQuickItem *dots = itemNamed(page, u"commands-v2"_s);
    QVERIFY(dots);
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = itemNamed(window->contentItem(), u"command-info-v2"_s))
                && entry->isVisible());
    QVERIFY(QMetaObject::invokeMethod(entry, "triggered"));
    QQuickItem *dialog = nullptr;
    QTRY_VERIFY((dialog = itemNamed(window->contentItem(), u"file-info-value-0"_s))
                && dialog->isVisible());
    // The file's own name is among the facts, beside the cover, as the reader's card has
    // them; where it falls depends on what the volume has.
    bool named = false;
    for (int i = 0; i < 8 && !named; ++i)
        named = textNamed(window->contentItem(), u"file-info-value-%1"_s.arg(i)) == u"T2.cbz"_s;
    QVERIFY(named);
    QVERIFY(itemNamed(window->contentItem(), u"file-info-cover"_s));
    // The name a copy is offered under is the server's, not the file's.
    auto *entries =
        engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QVERIFY(entries);
    QCOMPARE(entries->describe(u"v2"_s).value(u"copyName"_s).toString(),
             u"elfes_tome_002.cbz"_s);
    QVERIFY(!textNamed(window->contentItem(), u"file-info-value-0-name"_s).isEmpty());
    QTest::keyClick(window, Qt::Key_Escape);

    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"command-read-albums"_s)
                && itemNamed(window->contentItem(), u"command-read-albums"_s)->isVisible());
    QQuickItem *none = itemNamed(window->contentItem(), u"command-info-albums"_s);
    QVERIFY(!none || !none->isVisible());

    // The way a series is read is chosen from its own menu, and a volume has no such entry.
    QQuickItem *way = itemNamed(window->contentItem(), u"command-direction-albums"_s);
    QVERIFY(way && way->isVisible());
    QVERIFY(QMetaObject::invokeMethod(way, "triggered"));
    QQuickItem *rtl = nullptr;
    QTRY_VERIFY((rtl = itemNamed(window->contentItem(), u"direction-1-albums"_s))
                && rtl->isVisible());
    QVERIFY(itemNamed(window->contentItem(), u"direction--1-albums"_s));
    QQuickItem *volumeWay = itemNamed(window->contentItem(), u"command-direction-v2"_s);
    QVERIFY(!volumeWay || !volumeWay->isVisible());
}


/// « Modifier » opens the window of what it commands: a series its fields, a volume its
/// own and the warning that the file is rewritten. A profile without the right is offered
/// neither.
void CrossesTheSeam::the_menus_offer_to_edit_a_series_and_a_volume_and_say_the_file_is_rewritten()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    const auto rest = anElfesPage(false);
    pretend.answerFor = [seat, rest](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seat : rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canEdit());

    QQuickItem *dots = itemNamed(page, u"commands-v2"_s);
    QVERIFY(dots);
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));
    QQuickItem *edit = nullptr;
    QTRY_VERIFY((edit = itemNamed(window->contentItem(), u"command-edit-v2"_s))
                && edit->isVisible());
    QVERIFY(QMetaObject::invokeMethod(edit, "triggered"));
    QQuickItem *warning = nullptr;
    QTRY_VERIFY((warning = itemNamed(window->contentItem(), u"entry-edit-warning"_s))
                && warning->isVisible());
    QVERIFY(warning->property("text").toString().contains(u"réécrit"_s));
    // It starts from what the file says: its number is already there.
    auto *number = itemNamed(window->contentItem(), u"entry-edit-number-field"_s);
    QVERIFY(number);
    QCOMPARE(number->property("text").toString(), u"2"_s);
    QTest::keyClick(window, Qt::Key_Escape);

    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QTRY_VERIFY((edit = itemNamed(window->contentItem(), u"command-edit-albums"_s))
                && edit->isVisible());
    QVERIFY(QMetaObject::invokeMethod(edit, "triggered"));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-edit-title-field"_s));
    QVERIFY(itemNamed(window->contentItem(), u"series-edit-save"_s));
}


/// A volume whose credits nobody touched says nothing of them: what it draws on is the
/// series' word, shown greyed and with no × — written into the file as its own, it would
/// no longer follow the series when the series changes.
void CrossesTheSeam::a_volume_left_alone_sends_no_credits()
{
    EntryEdit edit;
    QVERIFY(edit.open(true));
    QQuickItem *drawing = nullptr;
    QTRY_VERIFY((drawing = edit.named(u"entry-edit-artists-chip-0"_s)));
    QVERIFY(drawing->property("inherited").toBool());
    QCOMPARE(drawing->property("word").toString(), u"Morris"_s);
    QVERIFY(!edit.named(u"entry-edit-artists-chip-0-remove"_s)->isVisible());
    QQuickItem *writing = edit.named(u"entry-edit-authors-chip-0"_s);
    QVERIFY(writing && !writing->property("inherited").toBool());
    QVERIFY(edit.named(u"entry-edit-authors-chip-0-remove"_s)->isVisible());
    edit.type(u"entry-edit-title-field"_s, u"L'Honneur des elfes"_s);
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /entries/v2 ");
    QCOMPARE(sent.keys(), QStringList{u"title"_s});
}


/// The last name of a volume's own list taken away sends an empty list, which is how the
/// server hears « the series' word again », and the series' name comes back greyed.
void CrossesTheSeam::emptying_a_volume_credit_sends_an_empty_list()
{
    EntryEdit edit;
    QVERIFY(edit.open(true));
    QQuickItem *remove = nullptr;
    QTRY_VERIFY((remove = edit.named(u"entry-edit-authors-chip-0-remove"_s)));
    QVERIFY(QMetaObject::invokeMethod(remove, "triggered"));
    QQuickItem *writing = nullptr;
    QTRY_VERIFY((writing = edit.named(u"entry-edit-authors-chip-0"_s))
                && writing->property("inherited").toBool());
    QCOMPARE(writing->property("word").toString(), u"René Goscinny"_s);
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /entries/v2 ");
    QCOMPARE(sent.keys(), QStringList{u"authors"_s});
    QVERIFY(sent.value(u"authors"_s).isArray());
    QVERIFY(sent.value(u"authors"_s).toArray().isEmpty());
}


/// A date typed as one line, JJ/MM/AAAA, is sent as the one string the server keeps.
void CrossesTheSeam::a_date_typed_as_day_month_and_year_is_sent_as_one_date()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"04/03/2011"_s);
    QCOMPARE(edit.chosen(), u"2011-03-04"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).isEmpty());
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /entries/v2 ");
    QCOMPARE(sent.value(u"publishedOn"_s).toString(), u"2011-03-04"_s);
    // Nothing else changed, so nothing else is sent.
    QCOMPARE(sent.size(), 1);
}


/// A year alone is a date, as the files write it, and so is a month and a year.
void CrossesTheSeam::a_date_may_stop_at_the_year_or_at_the_month()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"1998"_s);
    QCOMPARE(edit.chosen(), u"1998"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).isEmpty());
    edit.type(u"entry-edit-published-field"_s, u"10/1998"_s);
    QCOMPARE(edit.chosen(), u"1998-10"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).isEmpty());
    QVERIFY(edit.named(u"entry-edit-save"_s)->property("ready").toBool());
}


/// « 2011-02-30 » went to the file as it was typed and the reader showed it back untouched,
/// since a string that is no date is printed as it came: it is refused where it is typed.
void CrossesTheSeam::a_date_with_a_day_that_does_not_exist_is_refused_before_it_is_sent()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *save = edit.named(u"entry-edit-save"_s);
    edit.type(u"entry-edit-published-field"_s, u"30/02/2011"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).contains(u"n’existe pas"_s));
    QVERIFY(!save->property("ready").toBool());
    // The 29th of February exists in a leap year only.
    edit.type(u"entry-edit-published-field"_s, u"29/02/2011"_s);
    QVERIFY(!edit.said(u"entry-edit-published-problem"_s).isEmpty());
    edit.type(u"entry-edit-published-field"_s, u"29/02/2012"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).isEmpty());
    QVERIFY(save->property("ready").toBool());
}


/// A day with no year, a day with no month, a month that is not one and a year of two
/// digits are not dates, and the button stays grey on each.
void CrossesTheSeam::a_day_without_a_year_or_a_month_and_a_short_year_are_said_under_the_date()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"04/03/"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).contains(u"année"_s));
    edit.type(u"entry-edit-published-field"_s, u"04/03/11"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).contains(u"quatre chiffres"_s));
    edit.type(u"entry-edit-published-field"_s, u"04//2011"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).contains(u"mois"_s));
    QVERIFY(!edit.named(u"entry-edit-save"_s)->property("ready").toBool());
    edit.type(u"entry-edit-published-field"_s, u"04/13/2011"_s);
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).contains(u"n’existe pas"_s));
    QVERIFY(!edit.named(u"entry-edit-save"_s)->property("ready").toBool());
}


/// A date emptied takes the field away, one the file spelled « 2011-3-4 » is not sent back
/// for the sake of its zero, and text that is no date is left alone unless typed over.
void CrossesTheSeam::a_date_emptied_is_taken_away_and_one_spelled_differently_is_not_rewritten()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *date = edit.named(u"entry-edit-published"_s);
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"2011-3-4"_s)));
    QCOMPARE(date->property("value").toString(), u"2011-03-04"_s);
    QCOMPARE(edit.written(), u"04/03/2011"_s);
    QCOMPARE(date->property("value").toString(), date->property("initial").toString());
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"printemps"_s)));
    QCOMPARE(date->property("value").toString(), QString());
    QCOMPARE(date->property("initial").toString(), QString());
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"2011-03-04"_s)));
    edit.type(u"entry-edit-published-field"_s, QString());
    QCOMPARE(date->property("value").toString(), QString());
    QVERIFY(edit.said(u"entry-edit-published-problem"_s).isEmpty());
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /entries/v2 ");
    QVERIFY(sent.contains(u"publishedOn"_s) && sent.value(u"publishedOn"_s).isNull());
}


/// A date loaded in any of the three shapes the files use is written back in the line the
/// way it is typed, and sends nothing while it is left alone.
void CrossesTheSeam::a_date_loaded_at_the_year_or_the_month_is_written_the_way_it_is_typed()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *date = edit.named(u"entry-edit-published"_s);
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"1998"_s)));
    QCOMPARE(edit.written(), u"1998"_s);
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"1998-10"_s)));
    QCOMPARE(edit.written(), u"10/1998"_s);
    QCOMPARE(date->property("value").toString(), date->property("initial").toString());
}


/// The calendar opens on the month the line names and a click on a day writes the whole date.
void CrossesTheSeam::a_day_chosen_in_the_calendar_with_the_pointer_fills_the_line()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"10/1998"_s);
    QTest::mouseClick(edit.window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(edit.named(u"entry-edit-published-calendar-button"_s)));
    QTRY_VERIFY(edit.shows(u"1998-10-12"_s));
    QVERIFY(!edit.shows(u"1998-12-12"_s));
    QTest::mouseClick(edit.window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(edit.named(u"entry-edit-published-calendar-1998-10-12"_s)));
    QTRY_VERIFY(!edit.shows(u"1998-10-12"_s));
    QCOMPARE(edit.written(), u"12/10/1998"_s);
    QCOMPARE(edit.chosen(), u"1998-10-12"_s);
    QVERIFY(edit.dialog->isVisible());
}


/// The calendar is walked with the keys alone: the arrows a day or a week, Page Down a month,
/// Enter takes the day; Escape shuts it, keeps the line and leaves the window open.
void CrossesTheSeam::the_calendar_is_walked_with_the_keys_alone()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"12/10/1998"_s);
    edit.openCalendar();
    QTest::keyClick(edit.window, Qt::Key_Right);
    QTest::keyClick(edit.window, Qt::Key_Down);
    QTest::keyClick(edit.window, Qt::Key_PageDown);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_VERIFY(!edit.shows(u"1998-11-20"_s));
    QCOMPARE(edit.chosen(), u"1998-11-20"_s);
    QCOMPARE(holderName(edit.window), u"entry-edit-published-field"_s);

    edit.openCalendar();
    QTest::keyClick(edit.window, Qt::Key_Left);
    QTest::keyClick(edit.window, Qt::Key_Escape);
    QTRY_VERIFY(!edit.shows(u"1998-11-20"_s));
    QCOMPARE(edit.chosen(), u"1998-11-20"_s);
    QVERIFY(edit.dialog->isVisible());
    QCOMPARE(holderName(edit.window), u"entry-edit-published-field"_s);
}


/// A pointer left over a day of the calendar does not take the day the keys went to: the
/// list of the series window lost its row to one, and the calendar must not.
void CrossesTheSeam::a_still_pointer_does_not_take_the_day_the_keys_chose()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.type(u"entry-edit-published-field"_s, u"12/10/1998"_s);
    QTest::mouseMove(edit.window, centreOf(edit.named(u"entry-edit-published-calendar-button"_s)));
    edit.openCalendar();
    QTRY_VERIFY(edit.shows(u"1998-10-12"_s));
    QTest::mouseMove(edit.window, centreOf(edit.named(u"entry-edit-published-calendar-1998-10-03"_s)));
    QTest::keyClick(edit.window, Qt::Key_Right);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_VERIFY(!edit.shows(u"1998-10-12"_s));
    QCOMPARE(edit.chosen(), u"1998-10-13"_s);
}


/// Years of decades back are reached by typing the year in the header, and the day chosen
/// there is the day of that year.
void CrossesTheSeam::the_year_of_the_calendar_is_typed_over_to_reach_an_old_album()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.openCalendar();
    QQuickItem *year = edit.named(u"entry-edit-published-calendar-year"_s);
    QVERIFY(year);
    year->forceActiveFocus(Qt::TabFocusReason);
    QVERIFY(QMetaObject::invokeMethod(year, "selectAll"));
    typeInto(edit.window, u"1987"_s);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_COMPARE(holderName(edit.window), u"entry-edit-published-calendar-grid"_s);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_VERIFY(edit.chosen().startsWith(u"1987-"_s));
}


/// A calendar closed without a choice leaves a date as the file spelled it, and sends nothing.
void CrossesTheSeam::a_calendar_closed_without_a_choice_does_not_rewrite_the_date()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *date = edit.named(u"entry-edit-published"_s);
    QVERIFY(QMetaObject::invokeMethod(date, "load", Q_ARG(QString, u"2011-3-4"_s)));
    edit.openCalendar();
    QTest::keyClick(edit.window, Qt::Key_Escape);
    QTRY_VERIFY(!edit.shows(u"2011-03-04"_s));
    QCOMPARE(date->property("value").toString(), date->property("initial").toString());
}


/// The button was grey for an empty number and nothing said why; « 2abc » was read as 2 and
/// sent. The number is judged as it is typed, and its line says what is wrong with it.
void CrossesTheSeam::a_number_that_is_missing_or_not_a_number_is_said_under_its_field()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *save = edit.named(u"entry-edit-save"_s);
    QVERIFY(edit.said(u"entry-edit-number-problem"_s).isEmpty());
    edit.type(u"entry-edit-number-field"_s, QString());
    QVERIFY(edit.said(u"entry-edit-number-problem"_s).contains(u"obligatoire"_s));
    QVERIFY(!save->property("ready").toBool());
    edit.type(u"entry-edit-number-field"_s, u"2abc"_s);
    QVERIFY(edit.said(u"entry-edit-number-problem"_s).contains(u"nombre"_s));
    QVERIFY(!save->property("ready").toBool());
    edit.type(u"entry-edit-number-field"_s, u"2,5"_s);
    QVERIFY(edit.said(u"entry-edit-number-problem"_s).isEmpty());
    QVERIFY(save->property("ready").toBool());
    QVERIFY(QMetaObject::invokeMethod(save, "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    QCOMPARE(bodySent(edit.pretend.heard, "PATCH /entries/v2 ").value(u"number"_s).toDouble(),
             2.5);
}


/// A series offers an image from the disk and, once one is chosen, the way back to its first
/// volume; the image is sent after the fields, as bytes.
void CrossesTheSeam::a_series_cover_is_an_image_from_the_disk_and_can_go_back_to_the_first_volume()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString file = folder.filePath(u"elfes.png"_s);
    {
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(aCover());
    }
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true, true)},
        u"p"_s, false);
    const auto rest = anElfesPage(false);
    pretend.answerFor = [seat, rest](const QByteArray &request) {
        if (request.startsWith("PUT /series/albums/cover ")
            || request.startsWith("DELETE /series/albums/cover "))
            return QByteArray("HTTP/1.1 204 .\r\nContent-Length: 0\r\n\r\n");
        return request.startsWith("GET /profiles ") ? seat : rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canEdit());
    QQuickItem *dots = nullptr;
    QTRY_VERIFY((dots = itemNamed(page, u"commands-albums"_s)));
    QVERIFY(QMetaObject::invokeMethod(dots, "show"));
    QQuickItem *edit = nullptr;
    QTRY_VERIFY((edit = itemNamed(window->contentItem(), u"command-edit-albums"_s))
                && edit->isVisible());
    QVERIFY(QMetaObject::invokeMethod(edit, "triggered"));

    QQuickItem *chooser = nullptr;
    QTRY_VERIFY((chooser = itemNamed(window->contentItem(), u"series-edit-cover"_s))
                && chooser->isVisible());
    QVERIFY(!chooser->property("canRevert").toBool());
    // One control for the cover, which opens the ways: a volume, an image — and no page,
    // a series has none.
    QQuickItem *change = itemNamed(window->contentItem(), u"series-edit-cover-change"_s);
    QVERIFY(change);
    QCOMPARE(change->property("label").toString(), u"Changer…"_s);
    QVERIFY(change->property("activeFocusOnTab").toBool());
    QTRY_COMPARE(chooser->property("volumes").toList().size(), 2);
    QQuickItem *pick = coverWay(window, u"series-edit-cover"_s, u"pick-image"_s);
    QVERIFY(pick);
    QCOMPARE(pick->property("text").toString(), u"Choisir une image…"_s);
    QQuickItem *pickVolume = itemNamed(window->contentItem(), u"series-edit-cover-pick-volume"_s);
    QVERIFY(pickVolume && pickVolume->isVisible());
    QCOMPARE(pickVolume->property("text").toString(), u"Choisir un tome…"_s);
    QVERIFY(!itemNamed(window->contentItem(), u"series-edit-cover-pick-page"_s)->isVisible());
    QVERIFY(!itemNamed(window->contentItem(), u"series-edit-cover-revert"_s)->isVisible());

    QVERIFY(QMetaObject::invokeMethod(chooser, "chooseFile",
                                      Q_ARG(QVariant, QUrl::fromLocalFile(file).toString())));
    QTRY_VERIFY(chooser->property("canRevert").toBool());
    QCOMPARE(chooser->property("revertLabel").toString(), u"Revenir à l\u2019album 1"_s);

    QQuickItem *save = itemNamed(window->contentItem(), u"series-edit-save"_s);
    QTRY_VERIFY(save->property("ready").toBool());
    QVERIFY(QMetaObject::invokeMethod(save, "triggered"));
    QTRY_VERIFY(pretend.heard.contains("PUT /series/albums/cover "));
    QTRY_VERIFY(pretend.heard.contains(aCover()));
    QVERIFY(!pretend.heard.contains("PATCH /series/albums "));
}


/// The cover of a series is picked among its volumes as thumbnails, not typed as a number, and
/// sent as the number the contract names: the second volume is the volume numbered 2.
void CrossesTheSeam::a_series_cover_is_picked_among_its_volumes_and_sent_as_a_number()
{
    SeriesEdit edit;
    QVERIFY(edit.open());
    QCOMPARE(edit.said(u"series-edit-cover-status"_s), u"Couverture de l\u2019album 1"_s);
    QVERIFY(!edit.named(u"series-edit-cover-field"_s));

    QQuickItem *way = coverWay(edit.window, u"series-edit-cover"_s, u"pick-volume"_s);
    QVERIFY(way);
    QVERIFY(QMetaObject::invokeMethod(way, "triggered"));
    QQuickItem *grid = nullptr;
    QTRY_VERIFY((grid = edit.named(u"series-edit-cover-volumes-grid"_s)) && grid->isVisible());
    QTRY_VERIFY(grid->hasActiveFocus());
    QCOMPARE(grid->property("count").toInt(), 2);
    QTest::keyClick(edit.window, Qt::Key_Right);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_VERIFY(!grid->isVisible());

    QCOMPARE(edit.said(u"series-edit-cover-status"_s), u"Tome 2"_s);
    QVERIFY(edit.chooser->property("canRevert").toBool());
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"series-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /series/albums "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /series/albums ");
    QCOMPARE(sent.value(u"coverVolume"_s).toDouble(-1), 2.0);
    QCOMPARE(sent.size(), 1);
    QVERIFY(!edit.pretend.heard.contains("PUT /series/albums/cover"));
    QVERIFY(!edit.pretend.heard.contains("DELETE /series/albums/cover"));
}


/// The picture is the series' own, on the line of its title and at its left as the volume's
/// window has it, so that the window does not end on a section nobody scrolls to.
void CrossesTheSeam::the_cover_of_a_series_stands_on_the_line_of_its_title()
{
    SeriesEdit edit;
    QVERIFY(edit.open());
    QQuickItem *picture = edit.named(u"series-edit-cover-preview"_s);
    QQuickItem *title = edit.named(u"series-edit-title"_s);
    QVERIFY(picture && title);
    const QPointF pictureAt = picture->mapToScene(QPointF(0, 0));
    const QPointF titleAt = title->mapToScene(QPointF(0, 0));
    QCOMPARE(pictureAt.y(), titleAt.y());
    QVERIFY(pictureAt.x() < titleAt.x());
    // And above everything else the window asks.
    QVERIFY(pictureAt.y() < edit.named(u"series-edit-summary"_s)->mapToScene(QPointF(0, 0)).y());
}


/// « Revenir au tome 1 » takes a chosen volume back by a DELETE, which is the server's one way
/// of forgetting the volume and the image together; nothing else is sent.
void CrossesTheSeam::going_back_to_the_first_volume_sends_a_delete_and_is_offered_for_a_volume_already_kept()
{
    SeriesEdit edit;
    QVERIFY(edit.open(2.0));
    QCOMPARE(edit.said(u"series-edit-cover-status"_s), u"Tome 2"_s);
    QVERIFY(edit.chooser->property("canRevert").toBool());

    QQuickItem *revert = coverWay(edit.window, u"series-edit-cover"_s, u"revert"_s);
    QVERIFY(revert);
    QCOMPARE(revert->property("text").toString(), u"Revenir à l\u2019album 1"_s);
    QVERIFY(QMetaObject::invokeMethod(revert, "triggered"));
    QCOMPARE(edit.said(u"series-edit-cover-status"_s), u"Couverture de l\u2019album 1"_s);
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"series-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("DELETE /series/albums/cover "));
    QVERIFY(!edit.pretend.heard.contains("PATCH /series/albums "));
}


/// Choosing the volume the series already names is not a change: nothing is sent, and the
/// window does not pretend otherwise.
void CrossesTheSeam::choosing_the_volume_already_kept_changes_nothing()
{
    SeriesEdit edit;
    QVERIFY(edit.open(2.0));
    QVERIFY(QMetaObject::invokeMethod(edit.chooser, "chooseVolume", Q_ARG(QVariant, 1)));
    QVERIFY(!edit.chooser->property("changed").toBool());
    QVERIFY(edit.chooser->property("pickedVolume").isNull());
}


/// Every picture of a cover asks again once a volume is chosen and once it is taken back, so
/// that the new one is drawn without a scan and without a restart (the stamp is what makes the
/// address new; `a_cover_changed_from_the_window_is_drawn_again_without_a_restart` holds the
/// drawing itself).
void CrossesTheSeam::choosing_a_volume_and_going_back_each_renew_the_pictures_of_covers()
{
    {
        SeriesEdit edit;
        QVERIFY(edit.open());
        auto *server = edit.engine.singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
        QVERIFY(server);
        const int before = server->coverStamp();
        QVERIFY(QMetaObject::invokeMethod(edit.chooser, "chooseVolume", Q_ARG(QVariant, 1)));
        QVERIFY(QMetaObject::invokeMethod(edit.named(u"series-edit-save"_s), "triggered"));
        QTRY_VERIFY(server->coverStamp() > before);
    }
    {
        SeriesEdit edit;
        QVERIFY(edit.open(2.0));
        auto *server = edit.engine.singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
        QVERIFY(server);
        const int before = server->coverStamp();
        QQuickItem *revert = coverWay(edit.window, u"series-edit-cover"_s, u"revert"_s);
        QVERIFY(revert);
        QVERIFY(QMetaObject::invokeMethod(revert, "triggered"));
        QVERIFY(QMetaObject::invokeMethod(edit.named(u"series-edit-save"_s), "triggered"));
        QTRY_VERIFY(server->coverStamp() > before);
    }
}


/// **Measured before it was corrected:** the cover of a series is asked for under the same
/// address after it changed, and the `Image` answered it from the pixmap it already held, so
/// the old picture stayed until the restart. Changed, it is asked for again and the new
/// picture is the one drawn.
void CrossesTheSeam::a_cover_changed_from_the_window_is_drawn_again_without_a_restart()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const auto rest = anElfesPage(false);
    const auto plain = [](const QColor &colour) {
        QImage image(2, 3, QImage::Format_RGB32);
        image.fill(colour);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return aReply(200, "image/png", bytes);
    };
    const QByteArray before = plain(QColor(u"#2B3550"_s));
    const QByteArray after = plain(QColor(u"#B03030"_s));
    auto *now = new QByteArray(before);
    const auto release = qScopeGuard([now] { delete now; });
    pretend.answerFor = [rest, now](const QByteArray &request) {
        return request.startsWith("GET /series/albums/cover") ? *now : rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *picture = nullptr;
    QTRY_VERIFY((picture = itemNamed(window->contentItem(), u"series-header-picture"_s)));
    QTRY_COMPARE(picture->property("status").toInt(), 1);
    const auto seen = [&] {
        const QImage rendered = window->grabWindow();
        const QPointF at = picture->mapToScene(QPointF(picture->width() / 2, picture->height() / 2));
        const qreal scale = rendered.width() / qreal(window->width());
        return rendered.pixelColor(qRound(at.x() * scale), qRound(at.y() * scale));
    };
    QTRY_COMPARE(seen(), QColor(u"#2B3550"_s));

    *now = after;
    auto *server = engine.singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    QVERIFY(server);
    server->coverChanged();
    QTRY_VERIFY2(picture->property("source").toString().contains(u"?v=1"_s),
                 qPrintable(picture->property("source").toString()));
    QTRY_COMPARE(picture->property("status").toInt(), 1);
    QTRY_COMPARE(seen(), QColor(u"#B03030"_s));
}


/// The cover is a page of the volume, picked among all of them as thumbnails and sent as the
/// contract counts: the fifth page is the page numbered 4. Reached with the keys alone.
void CrossesTheSeam::a_cover_page_is_picked_in_a_grid_and_sent_from_zero()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *save = edit.named(u"entry-edit-save"_s);
    QVERIFY(edit.named(u"entry-edit-cover-preview"_s));
    QVERIFY(!edit.named(u"entry-edit-cover"_s)->property("canRevert").toBool());
    QVERIFY(!edit.named(u"entry-edit-cover-field"_s));

    QQuickItem *page = coverWay(edit.window, u"entry-edit-cover"_s, u"pick-page"_s);
    QVERIFY(page);
    QVERIFY(!edit.named(u"entry-edit-cover-pick-volume"_s)->isVisible());
    QVERIFY(QMetaObject::invokeMethod(page, "triggered"));
    QQuickItem *grid = nullptr;
    QTRY_VERIFY((grid = edit.named(u"entry-edit-cover-pages-grid"_s)) && grid->isVisible());
    QTRY_VERIFY(grid->hasActiveFocus());
    for (int i = 0; i < 4; ++i)
        QTest::keyClick(edit.window, Qt::Key_Right);
    QTest::keyClick(edit.window, Qt::Key_Return);
    QTRY_VERIFY(!grid->isVisible());

    QVERIFY(edit.named(u"entry-edit-cover"_s)->property("canRevert").toBool());
    QCOMPARE(edit.said(u"entry-edit-cover-status"_s), u"Page 5 du tome"_s);
    QVERIFY(QMetaObject::invokeMethod(save, "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PATCH /entries/v2 "));
    const QJsonObject sent = bodySent(edit.pretend.heard, "PATCH /entries/v2 ");
    QCOMPARE(sent.value(u"coverPage"_s).toInt(-1), 4);
    QCOMPARE(sent.size(), 1);
    QVERIFY(!edit.pretend.heard.contains("PUT /entries/v2/cover"));
    QVERIFY(!edit.pretend.heard.contains("DELETE /entries/v2/cover"));
}


/// An image chosen on the reader's disk is read here and sent as bytes, never as a path; it
/// replaces a page chosen before it, and « Revenir par défaut » appears only once something is
/// chosen and sends a DELETE.
void CrossesTheSeam::an_image_chosen_on_the_disk_is_sent_as_bytes_and_can_be_taken_back()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString file = folder.filePath(u"ma couverture.png"_s);
    {
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(aCover());
    }

    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *chooser = edit.named(u"entry-edit-cover"_s);
    QVERIFY(chooser);
    QVERIFY(!chooser->property("canRevert").toBool());

    QVERIFY(QMetaObject::invokeMethod(chooser, "choosePage", Q_ARG(QVariant, 2)));
    QVERIFY(QMetaObject::invokeMethod(chooser, "chooseFile",
                                      Q_ARG(QVariant, QUrl::fromLocalFile(file).toString())));
    QCOMPARE(chooser->property("pickedPage").toInt(), -1);
    QTRY_VERIFY(chooser->property("canRevert").toBool());
    QCOMPARE(edit.said(u"entry-edit-cover-status"_s), u"ma couverture.png"_s);
    QCOMPARE(chooser->property("revertLabel").toString(), u"Revenir par défaut"_s);

    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("PUT /entries/v2/cover "));
    QTRY_VERIFY(edit.pretend.heard.contains(aCover()));
    QVERIFY(!edit.pretend.heard.contains(folder.path().toUtf8()));
    QVERIFY(!edit.pretend.heard.contains("PATCH /entries/v2 "));
}


void CrossesTheSeam::going_back_to_the_default_sends_a_delete()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    QQuickItem *chooser = edit.named(u"entry-edit-cover"_s);
    QVERIFY(QMetaObject::invokeMethod(chooser, "choosePage", Q_ARG(QVariant, 2)));
    QTRY_VERIFY(chooser->property("canRevert").toBool());
    QQuickItem *revert = coverWay(edit.window, u"entry-edit-cover"_s, u"revert"_s);
    QVERIFY(revert);
    QVERIFY(QMetaObject::invokeMethod(revert, "triggered"));
    QTRY_VERIFY(!chooser->property("canRevert").toBool());
    QCOMPARE(edit.said(u"entry-edit-cover-status"_s), u"Couverture par défaut"_s);
    QVERIFY(QMetaObject::invokeMethod(edit.named(u"entry-edit-save"_s), "triggered"));
    QTRY_VERIFY(edit.pretend.heard.contains("DELETE /entries/v2/cover "));
    QVERIFY(!edit.pretend.heard.contains("PATCH /entries/v2 "));
}


/// The cover stands at the left on the line of the title, and the number, the date and the ISBN
/// share the line under them on three equal columns, as the series window lays out its own.
void CrossesTheSeam::the_cover_and_the_title_share_a_line_and_so_do_the_number_the_date_and_the_isbn()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    const auto top = [&](const QString &name) {
        QQuickItem *item = edit.named(name);
        return item ? item->mapToScene(QPointF(0, 0)) : QPointF(-1, -1);
    };
    const QPointF picture = top(u"entry-edit-cover-preview"_s);
    const QPointF title = top(u"entry-edit-title"_s);
    const QPointF number = top(u"entry-edit-number"_s);
    const QPointF published = top(u"entry-edit-published"_s);
    const QPointF isbn = top(u"entry-edit-isbn"_s);
    QVERIFY(picture.x() >= 0 && title.x() > picture.x());
    QCOMPARE(title.y(), picture.y());
    QVERIFY(number.y() > title.y());
    QCOMPARE(isbn.y(), number.y());
    QVERIFY(isbn.x() > number.x());
    QCOMPARE(published.y(), number.y());
    QVERIFY(published.x() > number.x() && isbn.x() > published.x());
    QCOMPARE(number.x(), picture.x());
}


/// Tab walks the date line, then the button that opens its calendar, then on.
void CrossesTheSeam::tab_walks_the_date_line_then_the_calendar_button()
{
    EntryEdit edit;
    QVERIFY(edit.open());
    edit.named(u"entry-edit-number-field"_s)->forceActiveFocus(Qt::TabFocusReason);
    QVERIFY(pressedUntil(edit.window, u"entry-edit-published-field"_s, Qt::Key_Tab,
                         Qt::NoModifier, 3));
    QTest::keyClick(edit.window, Qt::Key_Tab);
    QCOMPARE(holderName(edit.window), u"entry-edit-published-calendar-button"_s);
    QTest::keyClick(edit.window, Qt::Key_Backtab);
    QCOMPARE(holderName(edit.window), u"entry-edit-published-field"_s);
}


/// A word typed with one letter wrong is offered as the word the library already has, ahead
/// of its creation, and ↓ then Enter takes it: « Horeur » next to « Horreur » was two
/// genres until a filter listed both.
void CrossesTheSeam::a_tag_one_letter_off_is_offered_as_the_word_that_exists_before_being_created()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    const auto rest = anElfesPage(false);
    const QByteArray vocabulary = aReply(
        200, QByteArrayLiteral("application/json"),
        QByteArrayLiteral(R"({"tags":[{"value":"Horreur","count":3},{"value":"Magie","count":1}]})"));
    pretend.answerFor = [seat, rest, vocabulary](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /filters"))
            return vocabulary;
        return rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canEdit());
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QQuickItem *edit = nullptr;
    QTRY_VERIFY((edit = itemNamed(window->contentItem(), u"command-edit-albums"_s))
                && edit->isVisible());
    QVERIFY(QMetaObject::invokeMethod(edit, "triggered"));
    QQuickItem *field = nullptr;
    QTRY_VERIFY((field = itemNamed(window->contentItem(), u"series-edit-tags-field"_s))
                && field->isVisible());
    // The vocabulary has arrived once the field suggests from it.
    field->forceActiveFocus();
    QTest::qWait(300);
    field->setProperty("text", u"horeur"_s);
    QQuickItem *first = nullptr;
    QTRY_VERIFY((first = itemNamed(window->contentItem(), u"series-edit-tags-suggestion-0"_s))
                && first->isVisible());
    QCOMPARE(textIn(first), u"Horreur"_s);
    // And the creation of what was typed comes after, never before.
    QQuickItem *creation = itemNamed(window->contentItem(), u"series-edit-tags-suggestion-1"_s);
    QVERIFY(creation);
    QVERIFY(textIn(creation).contains(u"horeur"_s));

    field->forceActiveFocus();
    QVERIFY2(window->activeFocusItem() == field,
             qPrintable(window->activeFocusItem()
                            ? window->activeFocusItem()->objectName() : u"nothing"_s));
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QQuickItem *chip = nullptr;
    QTRY_VERIFY((chip = itemNamed(window->contentItem(), u"series-edit-tags-chip-0"_s)));
    QCOMPARE(textIn(chip), u"Horreur"_s);
}


/// The type of a series is chosen from a list opened and walked with the keys alone, and
/// Escape shuts that list and not the window it stands in: nine pills wrapped onto two
/// lines and made the series window taller than the screens it opens on.
void CrossesTheSeam::the_dropdown_of_the_series_window_is_walked_with_the_keys_alone()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    const auto rest = anElfesPage(false);
    pretend.answerFor = [seat, rest](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canEdit());
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));
    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QQuickItem *edit = nullptr;
    QTRY_VERIFY((edit = itemNamed(window->contentItem(), u"command-edit-albums"_s))
                && edit->isVisible());
    QVERIFY(QMetaObject::invokeMethod(edit, "triggered"));
    QQuickItem *medium = nullptr;
    QTRY_VERIFY((medium = itemNamed(window->contentItem(), u"series-edit-medium"_s))
                && medium->isVisible());
    // The language is held as its tag and read as its name.
    QQuickItem *tag = itemNamed(window->contentItem(), u"series-edit-language"_s);
    QVERIFY(tag);
    tag->setProperty("words", QStringList{u"fr"_s});
    QQuickItem *language = nullptr;
    QTRY_VERIFY((language = itemNamed(window->contentItem(), u"series-edit-language-held"_s))
                && language->isVisible());
    QCOMPARE(textIn(language), u"Français"_s);
    window->resize(900, 520);
    QQuickItem *field = nullptr;
    QVERIFY((field = itemNamed(medium, u"series-edit-medium-text"_s)));
    QQuickItem *button = field->parentItem();
    QVERIFY(button);
    QCOMPARE(button->property("activeFocusOnTab").toBool(), true);

    // The window gives its title the focus a turn after it shows; a key sent before that
    // turn has the focus taken back from the row it went to.
    QTRY_VERIFY(window->activeFocusItem()
                && window->activeFocusItem()->objectName() == u"series-edit-title-field"_s);
    button->forceActiveFocus(Qt::TabFocusReason);
    QCOMPARE(medium->property("opened").toBool(), false);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(medium->property("opened").toBool(), true);
    // The list never covers the field it belongs to, whichever side it opened on.
    QQuickItem *surface = itemNamed(window->contentItem(), u"series-edit-medium--1"_s);
    QVERIFY(surface);
    const QRectF held = button->mapRectToScene(QRectF(0, 0, button->width(), button->height()));
    const QRectF drawn = surface->mapRectToScene(QRectF(0, 0, surface->width(), surface->height()));
    QVERIFY2(!drawn.intersects(held), qPrintable(u"%1 over %2"_s.arg(drawn.y()).arg(held.y())));
    // The row under the keys has the real focus, which is what a screen reader follows.
    QTRY_VERIFY(window->activeFocusItem()
                && window->activeFocusItem()->objectName().startsWith(u"series-edit-medium-"_s));

    // « B » goes to the first word that begins with it, then Enter takes it.
    QTest::keyClick(window, Qt::Key_B);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(medium->property("opened").toBool(), false);
    QCOMPARE(textIn(field), u"BD"_s);
    QVERIFY2(window->activeFocusItem() == button,
             qPrintable(window->activeFocusItem()
                            ? window->activeFocusItem()->objectName() : u"nothing"_s));

    // Escape shuts the list, keeps the value and leaves the window open.
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(medium->property("opened").toBool(), true);
    // The arrows, and the ends, move the row the keys are on.
    QCOMPARE(medium->property("pointed").toInt(), 2);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(medium->property("pointed").toInt(), 3);
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_COMPARE(medium->property("pointed").toInt(), 2);
    QTest::keyClick(window, Qt::Key_End);
    QTRY_COMPARE(medium->property("pointed").toInt(), 8);
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_COMPARE(medium->property("pointed").toInt(), 0);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(medium->property("opened").toBool(), false);
    QCOMPARE(textIn(field), u"BD"_s);
    window->resize(1100, 760);
    QVERIFY(itemNamed(window->contentItem(), u"series-edit-save"_s));
    QVERIFY(itemNamed(window->contentItem(), u"series-edit-save"_s)->isVisible());
}


/// A series is read again from its files by asking for that one series: the menu of a
/// profile that may edit offers it, and what it sends is aimed at the series, not at the
/// library — a full scan is minutes on a remote disk.
void CrossesTheSeam::a_series_is_rescanned_by_itself_from_its_menu()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true, 0, true,
                  true)},
        u"p"_s, false);
    const auto rest = anElfesPage(false);
    pretend.answerFor = [seat, rest](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return rest(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *seated = engine.singletonInstance<Profiles *>(qmlTypeId("Leaf", 1, 0, "Profiles"));
    QVERIFY(seated);
    QTRY_VERIFY(seated->canEdit());
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY(QMetaObject::invokeMethod(series, "show"));
    QQuickItem *rescan = nullptr;
    QTRY_VERIFY((rescan = itemNamed(window->contentItem(), u"command-rescan-albums"_s))
                && rescan->isVisible());
    pretend.heard.clear();
    QVERIFY(QMetaObject::invokeMethod(rescan, "triggered"));
    QTRY_VERIFY(pretend.heard.contains("POST /series/albums/rescan"));
    QVERIFY(!pretend.heard.contains("POST /scan"));

    // And a volume of it, by its own route.
    QQuickItem *volume = itemNamed(page, u"commands-v2"_s);
    QVERIFY(volume);
    QVERIFY(QMetaObject::invokeMethod(volume, "show"));
    QTRY_VERIFY((rescan = itemNamed(window->contentItem(), u"command-rescan-v2"_s))
                && rescan->isVisible());
    pretend.heard.clear();
    QVERIFY(QMetaObject::invokeMethod(rescan, "triggered"));
    QTRY_VERIFY(pretend.heard.contains("POST /entries/v2/rescan"));
}


/// A finding of the scan is three lines until asked for the rest: nine kinds of them, each
/// up to sixteen lines, were a wall in the library tab.
void CrossesTheSeam::a_scan_finding_shows_three_lines_and_unfolds_on_request()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    QJsonArray items;
    for (int i = 1; i <= 7; ++i)
        items << u"Dossier %1 — rien"_s.arg(i);
    const QByteArray scan = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{
            {u"state"_s, u"IDLE"_s},
            {u"startedAt"_s, 1792931520000.0},
            {u"finishedAt"_s, 1792931580000.0},
            {u"report"_s,
             QJsonObject{{u"counts"_s, QJsonObject{{u"universes"_s, 0}, {u"works"_s, 1}, {u"editions"_s, 1},
                                                   {u"entries"_s, 7}, {u"chapters"_s, 0},
                                                   {u"pages"_s, 0}, {u"reanalysed"_s, 0}}},
                         {u"findings"_s, QJsonArray{QJsonObject{{u"kind"_s, u"DISREGARDED"_s},
                                                                {u"total"_s, 7},
                                                                {u"items"_s, items}}}}}}})
            .toJson(QJsonDocument::Compact));
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("GET /scan") ? scan : empty;
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *view = settingsOn(engine, window, u"library"_s);
    QVERIFY(view);
    QQuickItem *fold = nullptr;
    QTRY_VERIFY((fold = itemNamed(view, u"scan-finding-fold"_s)) && fold->isVisible());
    const auto shownLines = [&] {
        int count = 0;
        std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
            if (item->isVisible() && item->property("text").toString().contains(u"Dossier "_s))
                ++count;
            for (QQuickItem *child : item->childItems())
                walk(child);
        };
        walk(view);
        return count;
    };
    QTRY_COMPARE(shownLines(), 3);
    clickOn(window, fold);
    QTRY_COMPARE(shownLines(), 7);
    clickOn(window, fold);
    QTRY_COMPARE(shownLines(), 3);
}


/// What the keys reach on a series page, they act on: a tab, a genre, a volume, and the
/// two menus — the series' and a volume's — opened by the Menu key or Shift+F10.
void CrossesTheSeam::enter_and_the_menu_key_act_on_what_the_keys_reached_on_a_series_page()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    // The list and not the covers, whatever a run before this one left — and left so
    // afterwards: the choice is kept on disk, and a test that ends on the covers hands
    // them to every series page drawn after it.
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->showVolumesAsGrid(false);
    const auto asAList = qScopeGuard([preferences] { preferences->showVolumesAsGrid(false); });
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    // A tab, chosen by Enter, and the first one again.
    QVERIFY2(pressedUntil(window, u"series-tab-1"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(page, u"series-description"_s));
    QTest::keyClick(window, Qt::Key_Left);
    QCOMPARE(holderName(window), u"series-tab-0"_s);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));

    // The series' menu, from a stop that has none of its own.
    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(series->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!series->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Series);
    // Shut, it leaves the keys on its button rather than on nothing.
    QTRY_COMPARE(holderName(window), u"commands-albums"_s);

    // A volume's own, from the volume — Escape shuts it and the page stays.
    QVERIFY2(pressedUntil(window, u"volume-v1"_s), qPrintable(holderName(window)));
    QQuickItem *volume = itemNamed(page, u"commands-v1"_s);
    QVERIFY(volume);
    QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
    QTRY_VERIFY(volume->property("opened").toBool());
    QVERIFY(!series->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!volume->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Series);
    // The focus came back where the menu was opened from, so the next key goes on.
    QTRY_COMPARE(holderName(window), u"volume-v1"_s);

    // The same volumes as covers: the switch is a stop, and so is each cover.
    QVERIFY2(pressedUntil(window, u"volume-view"_s, Qt::Key_Backtab, Qt::ShiftModifier),
             qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(page, u"tile-volume-v2"_s));
    QVERIFY2(pressedUntil(window, u"tile-volume-v2"_s), qPrintable(holderName(window)));
    QQuickItem *cover = itemNamed(page, u"commands-tile-v2"_s);
    QVERIFY(cover);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(cover->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cover->property("opened").toBool());
    QTRY_COMPARE(holderName(window), u"tile-volume-v2"_s);
    QVERIFY2(pressedUntil(window, u"volume-view"_s, Qt::Key_Backtab, Qt::ShiftModifier),
             qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(page, u"volume-v1"_s));
    QVERIFY2(pressedUntil(window, u"volume-v1"_s), qPrintable(holderName(window)));

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Reader);
    QCOMPARE(navigation->parameters().value(u"entry"_s).toString(), u"v1"_s);
}


/// A genre reached by the keys is pressed by Enter: the shelf, narrowed to it.
void CrossesTheSeam::enter_on_a_genre_the_keys_reached_narrows_the_shelf_to_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(navigation);
    QVERIFY(shelf);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"genre-Fantasy"_s));

    QVERIFY2(pressedUntil(window, u"genre-Fantasy"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QCOMPARE(shelf->narrowing().value(u"genre"_s).toStringList(), QStringList{u"Fantasy"_s});
}


/// The edition switch is a stop like the rest: Enter opens its list, the arrows move in
/// it, Enter takes the edition they are on, and Escape shuts it without leaving.
void CrossesTheSeam::the_edition_switch_is_opened_walked_and_chosen_from_the_keys()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(true);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *series = engine.singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    QVERIFY(navigation);
    QVERIFY(series);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QQuickItem *switcher = nullptr;
    QTRY_VERIFY((switcher = itemNamed(page, u"edition-switch"_s)) && switcher->isVisible()
                && switcher->opacity() == 1.0);
    auto *menu = switcher->findChild<QObject *>(u"editions-menu"_s);
    QVERIFY(menu);

    QVERIFY2(pressedUntil(window, u"edition-switch"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Series);
    QTRY_COMPARE(holderName(window), u"edition-switch"_s);

    // Opened with a click and walked with the arrows, the ring follows the keys: the
    // arrows moved the edition pointed at, and no ring showed which.
    clickOn(window, switcher);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QQuickItem *other = itemNamed(window->contentItem(), u"edition-integrale-focus"_s);
    QVERIFY(other);
    QTRY_VERIFY(other->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QTRY_COMPARE(holderName(window), u"edition-switch"_s);

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QTRY_COMPARE(series->identifier(), u"integrale"_s);

    // The other edition is also a tile of the last tab, which the keys reach and open.
    QVERIFY2(pressedUntil(window, u"series-tab-2"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(page, u"elsewhere-tab"_s));
    QVERIFY2(pressedUntil(window, u"tile-albums"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(series->identifier(), u"albums"_s);
}


/// Escape on a series opened from the results of a search emptied that search — the
/// shelf's question, which nobody on this page could see — and stayed. It goes back to
/// the results now, the question still in the field.
void CrossesTheSeam::escape_on_a_series_opened_from_a_search_goes_back_to_the_search()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    QVERIFY(navigation);
    QVERIFY(shelf);
    shelf->searchFor(u"elf"_s);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-view"_s));

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QCOMPARE(shelf->query(), u"elf"_s);
}


/// The volumes narrowed by the page's own field are a layer of the page: Escape empties
/// the field first, and leaves the page only once it is empty — as on the shelf.
void CrossesTheSeam::escape_empties_the_volume_search_before_it_leaves_the_series()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *volumes = engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QVERIFY(navigation);
    QVERIFY(volumes);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));

    QVERIFY2(pressedUntil(window, u"volume-search"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_C);
    QTRY_COMPARE(volumes->query(), u"c"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(volumes->query(), QString());
    QCOMPARE(navigation->destination(), Navigation::Destination::Series);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
}


/// « / » on a page that is not the shelf gave the focus to the shelf's field, hidden on
/// that page: what was typed next went nowhere. It brings the shelf back with its field
/// ready, and Escape returns to the page it was pressed on.
void CrossesTheSeam::slash_away_from_the_shelf_brings_its_search_back()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = anElfesPage(false);
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QTRY_VERIFY(itemNamed(window->contentItem(), u"series-view"_s));
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);
    QVERIFY(!field->isVisible());

    QTest::keyClick(window, Qt::Key_Slash);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QTRY_VERIFY(field->hasActiveFocus());
    QVERIFY(field->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// The filter panel opened from the keys took the focus and gave it to none of its rows:
/// Tab and the arrows reached nothing in it. They walk it now, round and round, Enter
/// lights a value, and Escape shuts the panel alone and leaves the keys on its button.
void CrossesTheSeam::the_filter_panel_is_walked_by_the_keys_and_escape_shuts_it_alone()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(200, QByteArrayLiteral("application/json"),
                                        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    const QByteArray filtersReply =
        aReply(200, QByteArrayLiteral("application/json"), someFilters());
    pretend.answerFor = [pageReply, filtersReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /filters"))
            return filtersReply;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = reachableFilterButton(window)));
    auto *panel = button->findChild<QObject *>(u"filter-panel"_s);
    QVERIFY(panel);

    QVERIFY2(pressedUntil(window, u"filter-button"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(panel->property("opened").toBool());

    pretend.heard.clear();
    QVERIFY2(pressedUntil(window, u"filter-value-Horreur"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains("genre=Horreur"));
    QVERIFY(panel->property("opened").toBool());

    // The longest axis is folded: Enter on its heading unfolds it, and the walk goes on
    // through all fourteen of its values, built one after another as they are reached.
    QVERIFY2(pressedUntil(window, u"filter-axis-head-author"_s),
             qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY2(pressedUntil(window, u"filter-value-Auteur 14"_s, Qt::Key_Down),
             qPrintable(holderName(window)));

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!panel->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QTRY_COMPARE(holderName(window), u"filter-button"_s);
}


/// The order's menu, opened and chosen from the keys, and shut by Escape alone. It always
/// was — a `Menu` walks itself — and is held here beside the panel that was not.
void CrossesTheSeam::the_order_menu_is_opened_and_chosen_from_the_keys()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(200, QByteArrayLiteral("application/json"),
                                        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *shelf = engine.singletonInstance<Shelf *>(qmlTypeId("Leaf", 1, 0, "Shelf"));
    auto *menu = window->findChild<QObject *>(u"sort-menu"_s);
    QVERIFY(navigation);
    QVERIFY(shelf);
    QVERIFY(menu);

    QVERIFY2(pressedUntil(window, u"sort-button"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QCOMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QTRY_COMPARE(holderName(window), u"sort-button"_s);

    const QString before = shelf->sort();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QTRY_VERIFY(shelf->sort() != before);
}


/// « / » in the reader gave the focus to the shelf's field, under a bar the reader does
/// not show: the reader's own keys then went to that field, and the arrows turned nothing.
void CrossesTheSeam::slash_in_the_reader_leaves_its_keys_to_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);

    QTest::keyClick(window, Qt::Key_Slash);
    QTest::qWait(100);
    QVERIFY(!field->hasActiveFocus());
    QVERIFY(view->hasActiveFocus());
    const int before = reader->display();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(reader->display() > before);
}


/// « / » under a confirmation took the focus out of it, for a field behind its veil: the
/// shortcut was the application's, and an application's shortcut is not stopped by a
/// modal. What is typed belongs to the window in front.
void CrossesTheSeam::slash_under_a_confirmation_leaves_the_focus_in_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(200, QByteArrayLiteral("application/json"),
                                        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(field);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    auto *erasure = engine.singletonInstance<Erasure *>(qmlTypeId("Leaf", 1, 0, "Erasure"));
    QVERIFY(erasure);
    erasure->aboutSeries(u"s0"_s);
    auto *dialog = window->findChild<QObject *>(u"erase-dialog"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());

    QTest::keyClick(window, Qt::Key_Slash);
    QTest::qWait(100);
    QVERIFY(!field->hasActiveFocus());
    QVERIFY(dialog->property("opened").toBool());
}


/// A bubble's action and its cross were for the pointer only: the keys went from the
/// last cover round to the bar and never through the bubble standing over the shelf.
/// They pass through it now, both ways, and Enter on the cross closes it.
void CrossesTheSeam::the_keys_reach_a_bubble_between_the_screen_and_the_bar()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply = aReply(200, QByteArrayLiteral("application/json"),
                                        aPage({aSeries(u"s0"_s, u"Série 0"_s, 3, false)}));
    pretend.answerFor = [pageReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    auto *bubbles = engine.singletonInstance<Toasts *>(qmlTypeId("Leaf", 1, 0, "Toasts"));
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(grid);
    QVERIFY(bubbles);
    QVERIFY(preferences);
    QTRY_COMPARE(grid->property("count").toInt(), 1);
    preferences->showBubble(Preferences::Warns::Downloads, true);
    auto *warnings = engine.singletonInstance<Warnings *>(qmlTypeId("Leaf", 1, 0, "Warnings"));
    QVERIFY(warnings);
    warnings->copySaved(u"/tmp/T1.cbz"_s);
    QTRY_VERIFY(shownNamed(window->contentItem(), u"toast-0-action"_s));

    QVERIFY2(pressedUntil(window, u"tile-s0"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(holderName(window), u"toast-0-action"_s);
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(holderName(window), u"toast-0-close"_s);
    // Held while the keys are on its cross, and let go once they leave: it went on
    // counting, and went with the focus.
    QQuickItem *bubble = itemNamed(window->contentItem(), u"toast-0"_s);
    QVERIFY(bubble);
    QVERIFY(bubble->property("holding").toBool());
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(holderName(window), u"search-field"_s);
    QVERIFY(!bubble->property("holding").toBool());
    QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(holderName(window), u"toast-0-close"_s);

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(bubbles->count(), 0);
}


/// What a search found is opened by Enter: a series on its page, a file in the reader.
/// Neither was — a file line only took the selection, from the days before the reader.
void CrossesTheSeam::enter_opens_a_series_or_a_file_a_search_found()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray pageReply =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"pd"_s, u"Parasite · Édition Deluxe"_s, 8, false)}));
    QJsonArray hits;
    for (int number = 1; number <= 2; ++number) {
        hits << QJsonObject{{u"kind"_s, u"ENTRY"_s},
                            {u"id"_s, u"pd-v%1"_s.arg(number)},
                            {u"label"_s, u"Tome %1"_s.arg(number)},
                            {u"seriesId"_s, u"pd"_s},
                            {u"seriesName"_s, u"Parasite · Édition Deluxe"_s},
                            {u"entryId"_s, u"pd-v%1"_s.arg(number)},
                            {u"entryKind"_s, u"VOLUME"_s},
                            {u"entryNumber"_s, double(number)},
                            {u"entryPageCount"_s, 190}};
    }
    const QByteArray hitsReply = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{{u"items"_s, hits},
                                  {u"total"_s, 2},
                                  {u"fileTotal"_s, 2},
                                  {u"page"_s, 0},
                                  {u"size"_s, 50}})
            .toJson(QJsonDocument::Compact));
    pretend.answerFor = [pageReply, hitsReply](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /search"))
            return hitsReply;
        if (request.startsWith("GET /series?"))
            return pageReply;
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    auto *field = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(field);
    field->forceActiveFocus(Qt::OtherFocusReason);
    QTest::keyClick(window, Qt::Key_P);
    QQuickItem *files = nullptr;
    QTRY_VERIFY((files = window->findChild<QQuickItem *>(u"search-overview-files"_s))
                && files->isVisible() && files->property("count").toInt() == 2);

    QVERIFY2(pressedUntil(window, u"search-result-pd-v1"_s, Qt::Key_Down),
             qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Reader);
    QCOMPARE(navigation->parameters().value(u"entry"_s).toString(), u"pd-v1"_s);

    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    field->forceActiveFocus(Qt::OtherFocusReason);
    QVERIFY2(pressedUntil(window, u"tile-pd"_s, Qt::Key_Down),
             qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QCOMPARE(navigation->parameters().value(u"series"_s).toString(), u"pd"_s);
}


/// The principal who opens the application on a sealed common library found a shelf that

/// The principal who opens the application on a sealed common library found a shelf that

/// said nothing; the page now says it is closed and offers the one field that can open it.
void CrossesTheSeam::a_sealed_common_library_shows_its_page_with_the_field_to_the_principal()
{
    SealedCommon sealed;
    QVERIFY(sealed.open(true));
    QVERIFY(QTest::qWaitFor([&] { return sealed.showsSealed(); }, 5000));
    QVERIFY(QTest::qWaitFor(
        [&] { return sealed.named(u"sealed-key-field"_s) && sealed.named(u"sealed-key-field"_s)->isVisible(); },
        5000));
    QVERIFY(sealed.named(u"sealed-open"_s)->isVisible());
    QVERIFY(!sealed.named(u"sealed-progress"_s)->isVisible());
    QVERIFY(!textNamed(sealed.window->contentItem(), u"sealed-title"_s).isEmpty());
}


/// A reader profile cannot open the library: a field it cannot use is an invitation to try,
/// so the page tells it who can, and has neither field nor button.
void CrossesTheSeam::a_reader_profile_is_told_who_opens_the_library_and_has_no_field()
{
    SealedCommon sealed;
    QVERIFY(sealed.open(false));
    QVERIFY(QTest::qWaitFor([&] { return sealed.showsSealed(); }, 5000));
    QVERIFY(!sealed.named(u"sealed-key-field"_s)->isVisible());
    QVERIFY(!sealed.named(u"sealed-open"_s)->isVisible());
    QVERIFY(textNamed(sealed.window->contentItem(), u"sealed-body"_s).contains(u"principal"_s));
}


/// A key the server refuses left the page as it was; it now marks the field and says so,
/// and typing again takes the mark off.
void CrossesTheSeam::a_refused_key_marks_the_field_and_typing_clears_it()
{
    SealedCommon sealed;
    QVERIFY(sealed.open(true));
    QVERIFY(QTest::qWaitFor([&] { return sealed.showsSealed(); }, 5000));
    auto *field = sealed.named(u"sealed-key-field"_s);
    QVERIFY(field);
    field->forceActiveFocus();
    typeInto(sealed.window, u"7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM0"_s);
    QVERIFY(QMetaObject::invokeMethod(sealed.named(u"sealed-open"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] { return sealed.named(u"sealed-trouble"_s)->isVisible(); }, 5000));
    QVERIFY(!textNamed(sealed.window->contentItem(), u"sealed-trouble"_s).isEmpty());
    QTest::keyClick(sealed.window, Qt::Key_A);
    QVERIFY(QTest::qWaitFor([&] { return !sealed.named(u"sealed-trouble"_s)->isVisible(); }, 5000));
}


/// Accepted for opening, the page swaps the field for the bar and the sentence about the
/// wait, and goes away when the server says the library is open.
void CrossesTheSeam::an_opening_library_shows_the_bar_then_the_shelf()
{
    SealedCommon sealed;
    sealed.unlockStatus = 202;
    QVERIFY(sealed.open(true));
    QVERIFY(QTest::qWaitFor([&] { return sealed.showsSealed(); }, 5000));
    auto *field = sealed.named(u"sealed-key-field"_s);
    field->forceActiveFocus();
    typeInto(sealed.window, u"7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM0"_s);
    sealed.state = u"opening"_s;
    QVERIFY(QMetaObject::invokeMethod(sealed.named(u"sealed-open"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] { return sealed.named(u"sealed-progress"_s)->isVisible(); }, 5000));
    QVERIFY(!sealed.named(u"sealed-key-field"_s)->isVisible());
    sealed.state = u"open"_s;
    QVERIFY(QTest::qWaitFor([&] { return !sealed.showsSealed(); }, 8000));
}


/// After a wrong guess the server's brake says how long to wait; the page counts it in
/// words and shuts the button, so the key is not retyped into a wall.
void CrossesTheSeam::the_brake_shuts_the_button_and_says_how_long()
{
    SealedCommon sealed;
    sealed.unlockStatus = 429;
    sealed.unlockExtra = "Retry-After: 30\r\n";
    QVERIFY(sealed.open(true));
    QVERIFY(QTest::qWaitFor([&] { return sealed.showsSealed(); }, 5000));
    sealed.named(u"sealed-key-field"_s)->forceActiveFocus();
    typeInto(sealed.window, u"7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM2-Q9X4-TW6Z-3DNC-7KM0"_s);
    QVERIFY(QMetaObject::invokeMethod(sealed.named(u"sealed-open"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] { return sealed.named(u"sealed-trouble"_s)->isVisible(); }, 5000));
    const QString said = textNamed(sealed.window->contentItem(), u"sealed-trouble"_s);
    QVERIFY2(said.contains(u"Réessayez"_s), qPrintable(said));
    QVERIFY(!sealed.named(u"sealed-key-field"_s)->isEnabled());
}


/// The padlock is for the profiles the server lists a personal library for: a shelf that

/// showed it to everybody sent a reader to a window that could only refuse.
void CrossesTheSeam::the_padlock_is_shown_only_when_the_server_lists_a_personal_library()
{
    PersonalLibrary yes;
    QVERIFY(yes.open());
    QVERIFY(yes.padlockShown());

    PersonalLibrary no;
    no.listed = false;
    QVERIFY(no.open());
    QVERIFY(QTest::qWaitFor([&] { return no.named(u"profile-square"_s)->isVisible(); }, 5000));
    QTest::qWait(500);
    QVERIFY(!no.named(u"personal-button"_s)->isVisible());
}


/// A library that does not exist is made, one that does is opened with its password: the same
/// padlock, the window that fits where it stands.
void CrossesTheSeam::the_padlock_asks_for_a_creation_or_for_the_password()
{
    PersonalLibrary locked;
    QVERIFY(locked.open());
    QVERIFY(locked.pressPadlock());
    QVERIFY(!locked.named(u"personal-field-2"_s)->isVisible());
    QVERIFY(locked.named(u"personal-forgot"_s)->isVisible());

    PersonalLibrary absent;
    absent.personalState = u"absent"_s;
    QVERIFY(absent.open());
    QVERIFY(absent.pressPadlock());
    QVERIFY(absent.named(u"personal-field-2"_s)->isVisible());
    QVERIFY(absent.named(u"personal-colours"_s)->isVisible());
}


/// Opened, the library wears its colour from the bar to the paper, and leaving gives the
/// application's own back.
/// Sixty gigabytes took two minutes to open and the application said « Operation Timeout » on a
/// library that opened behind it. Now the password is answered at once, and what stands in the
/// library's place says it is being prepared, until the list says it is open.
void CrossesTheSeam::a_personal_library_still_opening_shows_its_page_and_then_the_shelf()
{
    PersonalLibrary lib;
    lib.slowOpening = true;
    QVERIFY(lib.open());
    QObject *libraries = lib.singleton("Libraries");
    QVERIFY(lib.pressPadlock());
    lib.typePassword(u"un mot de passe"_s);
    QVERIFY(QTest::qWaitFor([&] { return libraries->property("inPersonal").toBool(); }, 5000));
    QVERIFY(QTest::qWaitFor([&] {
        QQuickItem *page = lib.named(u"sealed-page"_s);
        return page && page->isVisible();
    }, 5000));
    QCOMPARE(lib.named(u"sealed-title"_s)->property("text").toString(), u"Ouverture…"_s);
    QVERIFY(lib.named(u"sealed-body"_s)->property("text").toString().contains(u"perso"_s));
    QVERIFY(lib.named(u"sealed-progress"_s)->isVisible());
    QVERIFY(!lib.named(u"sealed-field-label"_s)->isVisible());

    lib.personalState = u"open"_s;
    QVERIFY(QTest::qWaitFor([&] {
        QQuickItem *page = lib.named(u"sealed-page"_s);
        return !page || !page->isVisible();
    }, 8000));
    QVERIFY(libraries->property("inPersonal").toBool());
}


void CrossesTheSeam::entering_the_personal_library_dresses_the_application_in_its_palette()
{
    PersonalLibrary lib;
    QVERIFY(lib.open());
    QObject *theme = lib.singleton("Theme");
    QObject *libraries = lib.singleton("Libraries");
    QVERIFY(theme && libraries);
    const QColor commune = theme->property("accent").value<QColor>();
    QVERIFY(lib.pressPadlock());
    lib.typePassword(u"un mot de passe"_s);
    QVERIFY(QTest::qWaitFor([&] { return libraries->property("inPersonal").toBool(); }, 5000));
    QCOMPARE(theme->property("palette").toString(), u"prune"_s);
    QVERIFY(theme->property("accent").value<QColor>() != commune);
    QVERIFY(QTest::qWaitFor([&] { return lib.named(u"personal-line"_s)->isVisible(); }, 5000));

    clickOn(lib.window, lib.named(u"personal-button"_s));
    QVERIFY(QTest::qWaitFor([&] { return !libraries->property("inPersonal").toBool(); }, 5000));
    QVERIFY(theme->property("palette").toString().isEmpty());
    QCOMPARE(theme->property("accent").value<QColor>(), commune);
}


/// The key is drawn once, in groups of four, and the window will not close on anything but the
/// box that says it was noted.
void CrossesTheSeam::a_created_library_shows_its_key_once_and_closes_only_on_the_noted_box()
{
    PersonalLibrary lib;
    lib.personalState = u"absent"_s;
    QVERIFY(lib.open());
    QObject *libraries = lib.singleton("Libraries");
    QVERIFY(lib.pressPadlock());
    QVERIFY(lib.named(u"personal-field-1"_s));
    lib.named(u"personal-field-1"_s)->forceActiveFocus();
    typeInto(lib.window, u"un mot de passe"_s);
    QVERIFY(lib.named(u"personal-field-2"_s));
    lib.named(u"personal-field-2"_s)->forceActiveFocus();
    typeInto(lib.window, u"un mot de passe"_s);
    QVERIFY(QMetaObject::invokeMethod(lib.named(u"personal-confirm"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] {
        QQuickItem *box = lib.named(u"personal-key-box"_s);
        return box && box->isVisible();
    }, 5000));
    QCOMPARE(lib.named(u"personal-key"_s)->property("text").toString(),
             u"7KM2-Q9X4-TW6Z-3DNC\n7KM2-Q9X4-TW6Z-3DNC\n7KM2-Q9X4-TW6Z-3DNC\n7KM0"_s);
    QVERIFY(lib.named(u"personal-confirm"_s));
    QVERIFY(!lib.named(u"personal-confirm"_s)->property("ready").toBool());
    QVERIFY(lib.named(u"personal-dialog-body"_s));
    QVERIFY(lib.named(u"personal-dialog-body"_s)->isVisible());
    QMetaObject::invokeMethod(lib.named(u"personal-key-noted"_s), "toggled", Q_ARG(bool, true));
    QVERIFY(QTest::qWaitFor([&] { return lib.named(u"personal-confirm"_s)->property("ready").toBool(); }, 5000));
    QVERIFY(QMetaObject::invokeMethod(lib.named(u"personal-confirm"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] {
        QQuickItem *body = lib.named(u"personal-dialog-body"_s);
        return !body || !body->isVisible();
    }, 5000));
    QVERIFY(libraries->property("recoveryKey").toString().isEmpty());
}


/// « Qui lit ? » from inside the personal library asks first, and « Rester » keeps the
/// library: another profile reading is another person at the screen.
void CrossesTheSeam::asking_who_reads_inside_the_personal_library_asks_before_locking_it()
{
    PersonalLibrary lib;
    QVERIFY(lib.open());
    QObject *libraries = lib.singleton("Libraries");
    QVERIFY(lib.pressPadlock());
    lib.typePassword(u"un mot de passe"_s);
    QVERIFY(QTest::qWaitFor([&] { return libraries->property("inPersonal").toBool(); }, 5000));

    clickOn(lib.window, lib.named(u"profile-square"_s));
    QQuickItem *ask = nullptr;
    QVERIFY(QTest::qWaitFor([&] {
        return (ask = lib.named(u"leave-dialog-body"_s)) && ask->isVisible();
    }, 5000));
    QVERIFY(QMetaObject::invokeMethod(lib.named(u"leave-stay"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] { return !ask->isVisible(); }, 5000));
    QVERIFY(libraries->property("inPersonal").toBool());

    clickOn(lib.window, lib.named(u"profile-square"_s));
    QVERIFY(QTest::qWaitFor([&] { return ask->isVisible(); }, 5000));
    QVERIFY(QMetaObject::invokeMethod(lib.named(u"leave-go"_s), "triggered"));
    QVERIFY(QTest::qWaitFor([&] { return !libraries->property("inPersonal").toBool(); }, 5000));
}
