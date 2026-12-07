#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;


/// A button of the reader's bar, pressed from the keys, acts once: Space and Enter were
/// answered by the button and by the stop round it, and the volume's panel opened and
/// shut again under the one press.
void CrossesTheSeam::a_button_of_the_reader_bar_pressed_from_the_keys_acts_once()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *volume = itemNamed(view, u"reader-volume-button"_s);
    QVERIFY(volume);
    view->setProperty("barsShown", true);
    QTRY_VERIFY(volume->isVisible());
    volume->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(view->property("volumeOpen").toBool());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!view->property("volumeOpen").toBool());
}


/// F11 is the full screen every other application on the desk answers to, and the test
/// of 22/10/2026 pressed it first: it does what `f` does, both ways.
void CrossesTheSeam::f11_toggles_the_full_screen_as_f_does()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();

    QTest::keyClick(window, Qt::Key_F11);
    QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
}


/// Backspace goes back a page, as the back button of the dock does — and from the first
/// page to the end of the volume before, the way that button learned to.
void CrossesTheSeam::backspace_turns_back_and_from_the_first_page_opens_the_volume_before()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.preceded = true;
    extras.unopened = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();

    reader->goToPage(10);
    const int there = reader->display();
    QVERIFY(there > 0);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTRY_COMPARE(reader->display(), there - 1);

    reader->goToPage(0);
    QTRY_COMPARE(reader->display(), 0);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTRY_COMPARE(reader->entryId(), u"e11"_s);
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 30);
    QCOMPARE(reader->firstPage(), 29);
}


/// Alt ← is the way back in every browser and file manager: it leaves the reader for the
/// series, as the bar's arrow does, without peeling a layer at a time as Escape does.
void CrossesTheSeam::alt_left_leaves_the_reader_for_the_series()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    const int before = reader->display();

    QTest::keyClick(view->window(), Qt::Key_Left, Qt::AltModifier);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QCOMPARE(reader->display(), before);
}


/// Ctrl W closes what is open, here the book, even with the volume's panel up over it.
void CrossesTheSeam::ctrl_w_closes_the_reader_whatever_is_open_over_the_page()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(view->property("volumeOpen").toBool());

    QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// + and − alone zoom as Ctrl + and Ctrl − do, from the row of figures and from the
/// keypad alike; the keypad's with Ctrl too.
void CrossesTheSeam::plus_and_minus_alone_and_on_the_keypad_zoom_as_ctrl_does()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const int before = reader->display();

    QTest::keyClick(window, Qt::Key_Plus);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QTest::keyClick(window, Qt::Key_Minus);
    QTRY_COMPARE(zoomOf(view), 1.0);
    QTest::keyClick(window, Qt::Key_Plus, Qt::KeypadModifier);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier | Qt::KeypadModifier);
    QTRY_COMPARE(zoomOf(view), 2.0);
    QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier | Qt::KeypadModifier);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QTest::keyClick(window, Qt::Key_Minus, Qt::KeypadModifier);
    QTRY_COMPARE(zoomOf(view), 1.0);
    QCOMPARE(reader->display(), before);
}


/// Ctrl ← and Ctrl → go to the ends of the book the way it lies: in a manga the last page
/// is on the left, so Ctrl ← goes there, as ← goes on.
void CrossesTheSeam::ctrl_arrows_go_to_the_ends_of_the_book_the_way_it_reads()
{
    for (const QString &direction : {u"RIGHT_TO_LEFT"_s, u"LEFT_TO_RIGHT"_s}) {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        pretend.answerFor = [direction](const QByteArray &request) {
            return aBookAnswers(request, direction);
        };
        qputenv("LEAF_ADDRESS",
                u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

        QQmlApplicationEngine engine;
        Boot::run(engine, *qGuiApp, nowhere());
        Reader *reader = nullptr;
        QQuickItem *view = aReaderAtHand(engine, reader);
        QVERIFY(view);
        auto *window = view->window();
        const bool manga = direction == u"RIGHT_TO_LEFT"_s;

        reader->goToPage(40);
        QTRY_VERIFY(reader->display() > 0);
        QTest::keyClick(window, manga ? Qt::Key_Left : Qt::Key_Right, Qt::ControlModifier);
        QTRY_COMPARE(reader->display(), reader->displayCount() - 1);
        QVERIFY(!reader->atTheEnd());
        QTest::keyClick(window, manga ? Qt::Key_Right : Qt::Key_Left, Qt::ControlModifier);
        QTRY_COMPARE(reader->display(), 0);
    }
}


/// The keys that were there keep working beside the new ones: Page Down and Page Up turn,
/// whole pages, both ways.
void CrossesTheSeam::page_down_and_page_up_still_turn()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const int before = reader->display();

    QTest::keyClick(window, Qt::Key_PageDown);
    QTRY_COMPARE(reader->display(), before + 1);
    QTest::keyClick(window, Qt::Key_PageUp);
    QTRY_COMPARE(reader->display(), before);
}


/// The card of the reader's keys opens from its button in the bar — lit while it is up —
/// and from `?` and F1; each closes what it opened.
void CrossesTheSeam::the_keyboard_button_question_mark_and_f1_open_the_shortcuts_card()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *card = itemNamed(view, u"reader-shortcuts"_s);
    QVERIFY(card);
    QVERIFY(!card->isVisible());

    QQuickItem *button = barsCalled(window, view, u"reader-shortcuts-button"_s);
    QVERIFY(button);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(button));
    QTRY_VERIFY(card->isVisible());
    QTRY_COMPARE(card->opacity(), 1.0);
    QVERIFY(button->property("held").toBool());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(button));
    QTRY_VERIFY(!card->isVisible());
    QVERIFY(!button->property("held").toBool());

    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTRY_VERIFY(card->isVisible());
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTRY_VERIFY(!card->isVisible());
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_VERIFY(card->isVisible());
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_VERIFY(!card->isVisible());
}


/// Escape puts the card away and nothing else; the cross does the same; the reader
/// stays open on the same page, and the keys of the page wait while the card is up.
void CrossesTheSeam::escape_and_the_cross_put_the_shortcuts_card_away_and_nothing_else()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *card = itemNamed(view, u"reader-shortcuts"_s);
    QVERIFY(card);
    const int before = reader->display();

    QTest::keyClick(window, Qt::Key_F1);
    QTRY_VERIFY(card->isVisible());
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(reader->display(), before);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);

    QTest::keyClick(window, Qt::Key_F1);
    QTRY_COMPARE(card->opacity(), 1.0);
    QQuickItem *cross = itemNamed(card, u"reader-shortcuts-close"_s);
    QVERIFY(cross);
    QVERIFY(aFrameDrawn(window));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(cross));
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(reader->display(), before);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);
}


/// A click beside the card puts it away and turns nothing, even on a third of the page.
void CrossesTheSeam::a_click_beside_the_shortcuts_card_puts_it_away_and_turns_nothing()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *card = itemNamed(view, u"reader-shortcuts"_s);
    QQuickItem *face = itemNamed(view, u"reader-shortcuts-card"_s);
    QVERIFY(card && face);
    const int before = reader->display();

    QTest::keyClick(window, Qt::Key_F1);
    QTRY_COMPARE(card->opacity(), 1.0);
    QVERIFY(aFrameDrawn(window));
    // On the card: it stays.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      face->mapToScene(QPointF(face->width() / 2.0, face->height() - 12))
                          .toPoint());
    QVERIFY(aFrameDrawn(window));
    QVERIFY(view->property("shortcutsOpen").toBool());
    // Beside it, low on the left third: it goes, and the page stays.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      view->mapToScene(QPointF(8, view->height() - 8)).toPoint());
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(reader->display(), before);
}


/// One thing hung over the book at a time: the card shuts the volume's panel and the
/// settings card, and either of them shuts it. Nothing opens it over the end card.
void CrossesTheSeam::the_shortcuts_card_is_never_up_with_the_panel_the_settings_or_the_end_card()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto open = [view](const char *what) { return view->property(what).toBool(); };
    // The bars up first: a click in the middle under the card is a click on the card.
    QQuickItem *tune = barsCalled(window, view, u"reader-settings-button"_s);
    QVERIFY(tune);

    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(open("volumeOpen"));
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_VERIFY(open("shortcutsOpen"));
    QVERIFY(!open("volumeOpen"));

    // The bar's buttons answer through the veil.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(tune));
    QTRY_VERIFY(open("settingsOpen"));
    QVERIFY(!open("shortcutsOpen"));
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_VERIFY(open("shortcutsOpen"));
    QVERIFY(!open("settingsOpen"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!open("shortcutsOpen"));

    QVERIFY(raiseTheEndCard(window, view, reader));
    QTest::keyClick(window, Qt::Key_F1);
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QVERIFY(aFrameDrawn(window));
    QVERIFY(!open("shortcutsOpen"));
    QVERIFY(reader->atTheEnd());
}


/// Every word on the card is `Words`': the title, the four groups in their order, each
/// line, the keys — and the card is two columns in a wide window, one in a narrow one.
void CrossesTheSeam::the_shortcuts_card_says_what_words_says_in_two_columns_or_one()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });
    QQuickItem *card = itemNamed(view, u"reader-shortcuts"_s);
    QVERIFY(card);
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_COMPARE(card->opacity(), 1.0);

    QCOMPARE(textNamed(card, u"reader-shortcuts-title"_s), Words::readerShortcuts());
    QStringList said;
    for (QQuickItem *one : itemsNamed(card, u"reader-shortcut-does"_s))
        said << one->property("text").toString();
    using enum Words::ShortcutDoes;
    // A manga: ← goes on, and the arrows' lines say so.
    QCOMPARE(said, (QStringList{
                       Words::shortcutDoes(TurnByArrowRightToLeft),
                       Words::shortcutDoes(TurnBySpace),
                       Words::shortcutDoes(ToTheEndsRightToLeft), Words::shortcutDoes(BackAPage),
                       Words::shortcutDoes(FullScreen), Words::shortcutDoes(VolumeInfo), Words::shortcutDoes(ReaderSettings),
                       Words::shortcutDoes(TheseShortcuts), Words::shortcutDoes(ZoomByKey),
                       Words::shortcutDoes(BackToWhole), Words::shortcutDoes(ZoomByWheel),
                       Words::shortcutDoes(ZoomWhereAimed), Words::shortcutDoes(Pinch),
                       Words::shortcutDoes(CloseWhatIsOpen),
                       Words::shortcutDoes(BackToSeries), Words::shortcutDoes(CloseReader)}));
    QStringList keys;
    for (QQuickItem *one : itemsNamed(card, u"keycap-text"_s)) {
        if (one->isVisible())
            keys << one->property("text").toString();
    }
    QVERIFY2(keys.contains(Words::keyName(Words::KeyName::Escape)), qPrintable(keys.join(u' ')));
    QVERIFY(keys.contains(Words::keyName(Words::KeyName::Shift)));
    QCOMPARE(keys.count(Words::keyName(Words::KeyName::Ctrl)), 5);

    // Navigate and Display on the left, Zoom and Leave on the right, side by side.
    QQuickItem *navigate = itemNamed(card, u"reader-shortcuts-navigate"_s);
    QQuickItem *display = itemNamed(card, u"reader-shortcuts-display"_s);
    QQuickItem *zoom = itemNamed(card, u"reader-shortcuts-zoom"_s);
    QVERIFY(navigate && display && zoom);
    const auto at = [](QQuickItem *item) { return item->mapToScene(QPointF(0, 0)); };
    QVERIFY(at(display).y() > at(navigate).y());
    QVERIFY(at(zoom).x() > at(navigate).x() + 200);
    QCOMPARE(at(zoom).y(), at(navigate).y());

    window->resize(800, 760);
    QTRY_COMPARE(view->width(), 800.0);
    QTRY_COMPARE(at(zoom).x(), at(navigate).x());
    QVERIFY(at(zoom).y() > at(display).y());
}


/// The shortcuts card follows the window as the dock does, its keys and its lines with
/// it; see `aCardThatDoesNotFollow`. Below the wide band it is still one column.
void CrossesTheSeam::the_shortcuts_card_follows_the_window_as_the_dock_does()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });

    struct Line {
        QString name;
        int size;
        int (*role)(int, qreal);
    };
    for (const Line &words : {Line{u"reader-shortcuts-title"_s, 28, Scale::titleFor},
                              Line{u"reader-shortcut-does"_s, 15, Scale::bodyFor},
                              Line{u"keycap-text"_s, 13, Scale::captionFor}}) {
        const QString wrong =
            aCardThatDoesNotFollow(view, u"reader-shortcuts-card"_s, words.name, 1080,
                                   words.size, words.role, 0.9, 32);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    }

    // Two columns in the wide band however large, one below it however small.
    QQuickItem *grid = itemNamed(view, u"reader-shortcuts-grid"_s);
    QVERIFY(grid);
    window->resize(1920, 1200);
    QTRY_COMPARE(grid->property("columns").toInt(), 2);
    window->resize(1099, 700);
    QTRY_COMPARE(grid->property("columns").toInt(), 1);
    window->resize(800, 560);
    QTRY_COMPARE(view->width(), 800.0);
    QCOMPARE(grid->property("columns").toInt(), 1);
}


/// The reader in each of `theWindows`, as asked on 22/10/2026 after trying it
/// on a window of 1920: no text under its floor, nothing outside the window, and each
/// layout switching where it should — the keys' card to one column, the volume's cover
/// above its facts, the dock's chapter steps and the bar's keyboard gone in the narrow
/// band, and a card taller than the window scrolling inside it.
void CrossesTheSeam::the_reader_lays_itself_out_for_each_window()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.chapters = QJsonArray{
        QJsonObject{{u"id"_s, u"c98"_s}, {u"label"_s, u"Chap.098"_s}, {u"number"_s, 98},
                    {u"title"_s, u"Le temps des examens"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 0}},
        QJsonObject{{u"id"_s, u"c99"_s}, {u"label"_s, u"Chap.099"_s}, {u"number"_s, 99},
                    {u"title"_s, u"Coup de sifflet"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 30}},
    };
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });
    QTRY_VERIFY(reader->chapters().size() == 2);
    // The bars up for good, so that what they show is shown: the ones a volume opens with
    // would leave after three seconds.
    view->findChild<QObject *>(u"reader-welcome"_s)->setProperty("running", false);
    view->setProperty("barsShown", true);
    QQuickItem *keys = itemNamed(view, u"reader-shortcuts-card"_s);
    QQuickItem *grid = itemNamed(view, u"reader-shortcuts-grid"_s);
    QQuickItem *sheet = itemNamed(view, u"reader-shortcuts-sheet"_s);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QQuickItem *cover = itemNamed(view, u"reader-volume-cover"_s);
    QQuickItem *facts = itemNamed(view, u"reader-volume-facts"_s);
    QQuickItem *settings = itemNamed(view, u"reader-settings"_s);
    QQuickItem *end = itemNamed(view, u"reader-end-card"_s);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QQuickItem *chapter = itemNamed(view, u"reader-chapter-forward"_s);
    QQuickItem *keyboard = itemNamed(view, u"reader-shortcuts-button"_s);
    QVERIFY(keys && grid && sheet && panel && cover && facts && settings && end && dock
            && bar && chapter && keyboard);
    QList<QQuickItem *> texts;
    textsUnder(view, texts);
    QVERIFY(texts.size() > 40);
    // What is read rather than glanced at, which stops at 13.
    const QStringList read = {u"reader-shortcut-does"_s, u"reader-volume-summary"_s,
                              u"reader-desk-note"_s, u"reader-trouble"_s,
                              u"reader-end-done"_s, u"reader-volume-series"_s};

    for (const AWindow &at : theWindows) {
        QVERIFY(laidOutFor(view, at));
        const QString where = u"%1 × %2"_s.arg(at.width).arg(at.height);
        const QRectF whole(0, 0, at.width, at.height);
        for (QQuickItem *text : std::as_const(texts))
            QVERIFY2(lettersOf(text) >= Scale::CaptionFloor,
                     qPrintable(where + u": "_s + text->objectName()));
        for (const QString &name : read)
            QVERIFY2(lettersOf(itemNamed(view, name)) >= Scale::BodyFloor,
                     qPrintable(where + u": "_s + name));
        for (QQuickItem *card : {keys, panel, settings, end, dock, bar})
            QVERIFY2(whole.contains(placed(card)),
                     qPrintable(where + u": "_s + card->objectName()));

        const bool narrow = at.width < 600;
        QCOMPARE(grid->property("columns").toInt(), at.width >= 1100 ? 2 : 1);
        // A card taller than the window stops at it, and its lines scroll.
        const bool overflows = sheet->property("contentHeight").toReal() > sheet->height();
        QCOMPARE(sheet->property("interactive").toBool(), overflows);
        QVERIFY2(keys->height() <= at.height - 32, qPrintable(where));
        if (at.height <= 600)
            QVERIFY2(overflows, qPrintable(where));
        // The cover above the facts when the card is too narrow for both side by side.
        const bool stacked = at.width <= 900;
        // Placed by the grid at the next frame, not as the window changes.
        QTRY_COMPARE(placed(facts).top() >= placed(cover).bottom(), stacked);
        // Measured against the card as drawn, slide included: it is closed, so slid aside.
        QVERIFY(placed(facts).right()
                <= panel->mapRectToScene(panel->boundingRect()).right() + 0.5);
        QCOMPARE(chapter->isVisible(), !narrow);
        QCOMPARE(keyboard->isVisible(), !narrow);
    }
}


/// The arrows' lines follow the book open: in the test of 22/10/2026 the card said
/// « Page précédente, suivante » over ← → in a manga, where ← goes on. A book read left to
/// right keeps the words the mockup approved.
void CrossesTheSeam::the_shortcuts_card_words_the_arrows_the_way_the_book_reads()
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
    QTRY_VERIFY(!view->property("rightToLeft").toBool());
    auto *window = view->window();
    QQuickItem *card = itemNamed(view, u"reader-shortcuts"_s);
    QVERIFY(card);
    QTest::keyClick(window, Qt::Key_F1);
    QTRY_COMPARE(card->opacity(), 1.0);

    QStringList said;
    for (QQuickItem *one : itemsNamed(card, u"reader-shortcut-does"_s))
        said << one->property("text").toString();
    QVERIFY(said.size() > 2);
    using enum Words::ShortcutDoes;
    QCOMPARE(said.at(0), Words::shortcutDoes(TurnByArrow));
    QCOMPARE(said.at(2), Words::shortcutDoes(ToTheEnds));
    QVERIFY(!said.contains(Words::shortcutDoes(ToTheEndsRightToLeft)));
}


/// At the width fit a page taller than the window is read down before it is turned: the
/// space bar and ↓ go down it and turn at its foot, in a book read left to right.
void CrossesTheSeam::at_the_width_fit_the_keys_read_down_a_tall_page_and_turn_at_its_foot()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto putBack = qScopeGuard([&] {
        preferences->chooseFit(Preferences::Fit::Height);
    });
    preferences->chooseFit(Preferences::Fit::Width);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    QCOMPARE(zoomOf(view), 1.0);
    const int before = reader->display();

    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Space, "atYEnd"));
    QCOMPARE(reader->display(), before);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(reader->display(), before + 1);
    // The page that comes starts at its top.
    QTRY_COMPARE(sheet->property("contentY").toReal(), 0.0);

    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Down, "atYEnd"));
    QCOMPARE(reader->display(), before + 1);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(reader->display(), before + 2);
}


/// Going back from the top of a tall page lands at the foot of the one before, as reading
/// back up does — not at its top, a screen away from the lines just left.
void CrossesTheSeam::at_the_width_fit_a_turn_back_lands_at_the_foot_of_the_page_before()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    const auto single = onePageAtATime(engine);
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto putBack = qScopeGuard([&] {
        preferences->chooseFit(Preferences::Fit::Height);
    });
    preferences->chooseFit(Preferences::Fit::Width);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    QTRY_VERIFY(sheet->property("atYBeginning").toBool());
    const int before = reader->display();

    QTest::keyClick(window, Qt::Key_Space, Qt::ShiftModifier);
    QTRY_COMPARE(reader->display(), before - 1);
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    QTRY_VERIFY(sheet->property("atYEnd").toBool());
    QVERIFY(sheet->property("contentY").toReal() > 0);

    // A jump back from elsewhere — the progress bar — is not reading back up: the page
    // starts at its top.
    reader->goToPage(20);
    QTRY_COMPARE(reader->firstPage(), 20);
    QTRY_COMPARE(sheet->property("contentY").toReal(), 0.0);
}


/// The wheel scrolls a tall page at the width fit and turns it at the foot — with a notch
/// of its own, never with the run of notches that reached the foot.
void CrossesTheSeam::at_the_width_fit_the_wheel_turns_at_the_foot_but_not_with_the_scroll_that_reached_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto putBack = qScopeGuard([&] {
        preferences->chooseFit(Preferences::Fit::Height);
    });
    preferences->chooseFit(Preferences::Fit::Width);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QObject *rest = view->findChild<QObject *>(u"reader-wheel-rest"_s);
    QVERIFY(rest);
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    const int before = reader->display();
    // The rest held for as long as the test needs it, so that no notch below depends
    // on arriving within 300 ms of the last scroll.
    rest->setProperty("interval", 3600000);

    // Down to the foot, a notch at a time; each is handled before `wheelEvent` returns.
    for (int notch = 0; notch < 100 && !sheet->property("atYEnd").toBool(); ++notch)
        wheel(window, across(view, 0.5), QPoint(0, -120));
    QVERIFY(sheet->property("atYEnd").toBool());
    QCOMPARE(reader->display(), before);
    QVERIFY(rest->property("running").toBool());
    // The run goes on past the foot, fresh from the scroll: no turn.
    for (int notch = 0; notch < 3; ++notch)
        wheel(window, across(view, 0.5), QPoint(0, -120));
    QCOMPARE(reader->display(), before);
    // Turned by a key while the rest still runs: the page that comes has no rest to
    // swallow its first notch, which would otherwise wait an hour here.
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(reader->display(), before + 1);
    QVERIFY(!rest->property("running").toBool());
}


/// What a touchpad sends once the fingers are lifted, named as momentum, never turns a
/// page at its foot, however long after the scroll it comes. Sent only once the rest is
/// over, so the phase alone is what holds the page.
void CrossesTheSeam::at_the_width_fit_the_momentum_of_a_touchpad_never_turns_the_page()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto putBack = qScopeGuard([&] {
        preferences->chooseFit(Preferences::Fit::Height);
    });
    preferences->chooseFit(Preferences::Fit::Width);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QObject *rest = view->findChild<QObject *>(u"reader-wheel-rest"_s);
    QVERIFY(rest);
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    const int before = reader->display();
    for (int notch = 0; notch < 100 && !sheet->property("atYEnd").toBool(); ++notch)
        wheel(window, across(view, 0.5), QPoint(0, -120));
    QVERIFY(sheet->property("atYEnd").toBool());
    QTRY_VERIFY(!rest->property("running").toBool());
    for (int sliver = 0; sliver < 3; ++sliver)
        wheel(window, across(view, 0.5), QPoint(0, -120), QPoint(0, 0),
                          Qt::NoModifier, Qt::ScrollMomentum);
    QCOMPARE(reader->display(), before);
    QVERIFY(!rest->property("running").toBool());
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_COMPARE(reader->display(), before + 1);
}


/// What the files say is text wherever the reader shows it: the bar at the top, the line
/// under the progress bar and the bubble over it. Left to Qt's guess, « <b>x</b> & y »
/// came out bold and without its tags in the bar, where the panel beside it already
/// showed it as written.
void CrossesTheSeam::a_chapter_title_with_markup_is_shown_as_written_in_the_bars()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.chapters = QJsonArray{
        QJsonObject{{u"id"_s, u"c99"_s}, {u"label"_s, u"Chap.099"_s}, {u"number"_s, 99},
                    {u"title"_s, u"<b>x</b> & y"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 0}},
        QJsonObject{{u"id"_s, u"c100"_s}, {u"label"_s, u"Chap.100"_s}, {u"number"_s, 100},
                    {u"title"_s, u"Ridicule"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 150}}};
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    const auto single = onePageAtATime(engine);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QCOMPARE(reader->firstPage(), 46);

    for (const QString &name : {u"reader-title"_s, u"reader-where"_s, u"reader-trouble"_s}) {
        QQuickItem *one = itemNamed(view, name);
        QVERIFY2(one, qPrintable(name));
        QVERIFY2(one->property("textFormat").toInt() == int(Qt::PlainText),
                 qPrintable(name));
    }
    QVERIFY(textNamed(view, u"reader-where"_s).contains(u"<b>x</b> & y"_s));
    QObject *tip = view->findChild<QObject *>(u"reader-scrub-tip"_s);
    QVERIFY(tip);
    QCOMPARE(tip->property("textFormat").toInt(), int(Qt::PlainText));
}


/// The line under the progress bar (spec §02): the chapter being read, and where the
/// volume ends — its last chapter, then « fin du tome » — both as the files spell them.
void CrossesTheSeam::the_line_under_the_progress_bar_names_the_chapter_and_the_end()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.chapters = QJsonArray{
        QJsonObject{{u"id"_s, u"c99"_s}, {u"label"_s, u"Chap.099"_s}, {u"number"_s, 99},
                    {u"title"_s, u"<b>x</b> & y"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 0}},
        QJsonObject{{u"id"_s, u"c100"_s}, {u"label"_s, u"Chap.100"_s}, {u"number"_s, 100},
                    {u"title"_s, u"Ridicule"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 150}},
        // Titled by its label, as the files of the test of 22/10/2026 were.
        QJsonObject{{u"id"_s, u"c13"_s}, {u"label"_s, u"#13"_s}, {u"number"_s, 101},
                    {u"title"_s, u"#13"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 170}}};
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    const auto single = onePageAtATime(engine);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QCOMPARE(reader->firstPage(), 46);

    for (const QString &name : {u"reader-scrub-chapter"_s, u"reader-scrub-title"_s,
                                u"reader-scrub-end"_s}) {
        QQuickItem *one = itemNamed(view, name);
        QVERIFY2(one, qPrintable(name));
        QVERIFY2(one->property("textFormat").toInt() == int(Qt::PlainText),
                 qPrintable(name));
    }
    const QChar n = Words::Nbsp;
    QCOMPARE(textNamed(view, u"reader-scrub-chapter"_s), u"Chap.099"_s);
    QCOMPARE(textNamed(view, u"reader-scrub-title"_s), n + u": <b>x</b> & y"_s);
    QCOMPARE(textNamed(view, u"reader-scrub-end"_s), u"#13"_s + n + u"· fin du tome"_s);
    reader->goToPage(160);
    QTRY_COMPARE(textNamed(view, u"reader-scrub-chapter"_s), u"Chap.100"_s);
    QCOMPARE(textNamed(view, u"reader-scrub-title"_s), n + u": Ridicule"_s);

    // A title that only repeats its label is said once, on the line and in the bubble the
    // hand raises over the bar: both read « #13 · #13 » in the test of 22/10/2026.
    reader->goToPage(175);
    QTRY_COMPARE(textNamed(view, u"reader-scrub-chapter"_s), u"#13"_s);
    QCOMPARE(textNamed(view, u"reader-scrub-title"_s), QString());
    QObject *scrub = view->findChild<QObject *>(u"reader-scrub"_s);
    QVERIFY(scrub);
    QObject *tip = view->findChild<QObject *>(u"reader-scrub-tip"_s);
    QVERIFY(tip);
    scrub->setProperty("held", 179);
    QCOMPARE(tip->property("text").toString(), u"#13"_s + n + u"· page 180"_s);
    scrub->setProperty("held", 159);
    QCOMPARE(tip->property("text").toString(),
             u"Chap.100"_s + n + u": Ridicule"_s + n + u"· page 160"_s);
    scrub->setProperty("held", -1);
}


/// The panel opened over the pages changes nothing under it and asks for nothing: the
/// same image, the same file, never not there.
void CrossesTheSeam::opening_the_panel_keeps_the_page_on_screen_and_asks_for_nothing()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const int first = reader->firstPage();
    QQuickItem *picture = nullptr;
    QTRY_VERIFY((picture = itemNamed(view, u"reader-page-image-%1"_s.arg(first)))
                && picture->property("status").toInt() == 1);
    const QUrl source = picture->property("source").toUrl();
    const QByteArray asked = "GET /entries/e12/pages/" + QByteArray::number(first) + "?";
    const qsizetype before = pretend.heard.count(asked);
    QCOMPARE(before, 1);
    QQuickItem *stage = itemNamed(view, u"reader-stage"_s);
    const qreal whole = stage->width();

    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QTest::keyClick(window, Qt::Key_I);
    QTRY_COMPARE(panel->opacity(), 1.0);
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(stage->width(), whole);
    // The same item, the same file, never not there.
    QCOMPARE(itemNamed(view, u"reader-page-image-%1"_s.arg(first)), picture);
    QCOMPARE(picture->property("source").toUrl(), source);
    QCOMPARE(picture->property("status").toInt(), 1);
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(!panel->isVisible());
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(stage->width(), whole);
    QCOMPARE(picture->property("source").toUrl(), source);
    QCOMPARE(picture->property("status").toInt(), 1);
    QCOMPARE(pretend.heard.count(asked), before);
}


/// A window made wider than the step asked at does ask again — the copy would be blurred
/// otherwise — and the page drawn so far stays on screen until the new copy is there.
void CrossesTheSeam::a_page_asked_again_wider_stays_on_screen_until_the_new_copy_comes()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });
    const int first = reader->firstPage();
    QQuickItem *picture = nullptr;
    QTRY_VERIFY((picture = itemNamed(view, u"reader-page-image-%1"_s.arg(first)))
                && picture->property("status").toInt() == 1);
    const int narrow = reader->askedWidth();

    // The copy at the new width held back by the server, as a slow one would.
    pretend.holdBack = [](const QByteArray &request) {
        return request.startsWith("GET /entries/e12/pages/") && request.contains("?width=");
    };
    window->resize(1700, 760);
    QTRY_VERIFY(reader->askedWidth() > narrow);
    QQuickItem *kept = itemNamed(view, u"reader-page-before-%1"_s.arg(first));
    QVERIFY(kept);
    QTRY_COMPARE(picture->property("status").toInt(), 2);
    QVERIFY(kept->isVisible());
    QCOMPARE(kept->property("status").toInt(), 1);
    QVERIFY(itemNamed(view, u"reader-page-%1"_s.arg(first))->height() > 0);

    pretend.holdBack = nullptr;
    pretend.release();
    QTRY_COMPARE(picture->property("status").toInt(), 1);
    QVERIFY(!kept->isVisible());
}


/// The notch that raised the end card is not also the one that opens what follows. One
/// notch raised it and the next, a hand still rolling, opened the next volume under a
/// reader who had not seen the card; a touchpad's momentum did it on its own. Swallowed
/// while the card is fresh (`wheelRest`, started when it rises) and whenever the platform
/// names it momentum; a deliberate notch after that opens it, as a turn does.
void CrossesTheSeam::the_wheel_that_raised_the_card_does_not_also_open_what_follows()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QObject *rest = view->findChild<QObject *>(u"reader-wheel-rest"_s);
    QVERIFY(rest);
    reader->goToPage(189);
    QTRY_VERIFY(!reader->next().isEmpty());
    QTRY_VERIFY(!rest->property("running").toBool());

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QVERIFY(reader->atTheEnd());
    QVERIFY(rest->property("running").toBool());
    wheel(window, across(view, 0.5), QPoint(0, -120));
    wheel(window, across(view, 0.5), QPoint(0, -240));
    QCOMPARE(reader->entryId(), u"e12"_s);
    QVERIFY(reader->atTheEnd());

    QTRY_VERIFY(!rest->property("running").toBool());
    for (int sliver = 0; sliver < 3; ++sliver)
        wheel(window, across(view, 0.5), QPoint(0, -120), QPoint(0, 0),
                          Qt::NoModifier, Qt::ScrollMomentum);
    QCOMPARE(reader->entryId(), u"e12"_s);

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
}


/// At the foot of a webtoon chapter the wheel goes on as the space bar does: the next
/// chapter's offer — and never the next chapter itself, however many notches follow.
/// Scrolling it did nothing, since there was no strip left to scroll; and with the card a
/// notch too many opened what follows, which a strip read in one long scroll gives often.
void CrossesTheSeam::at_the_foot_of_a_webtoon_the_wheel_offers_what_follows_and_never_opens_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    QObject *rest = view->findChild<QObject *>(u"reader-wheel-rest"_s);
    QVERIFY(rest);
    QQuickItem *offer = itemNamed(view, u"reader-next-offer"_s);
    QVERIFY(offer);

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(strip->property("atYEnd").toBool());
    QTRY_COMPARE(reader->firstPage(), 189);
    QTRY_VERIFY(!reader->next().isEmpty());
    QTRY_VERIFY(!rest->property("running").toBool());
    offer->setProperty("shown", false);
    QTRY_VERIFY(!offer->isVisible());

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(offer->isVisible());
    QVERIFY(!reader->atTheEnd());
    for (int notch = 0; notch < 4; ++notch)
        wheel(window, across(view, 0.5), QPoint(0, -120));
    QTest::qWait(300);
    QCOMPARE(reader->entryId(), u"e12"_s);
    QVERIFY(!reader->atTheEnd());
}


/// The bars a click in the middle was about to call stay away when a page is turned
/// before they came: the turn is what sends them away, and they came anyway a moment
/// later, over the page the reader had just turned to.
void CrossesTheSeam::a_turn_right_after_a_click_in_the_middle_keeps_the_bars_away()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QObject *later = view->findChild<QObject *>(u"reader-bars-later"_s);
    QVERIFY(later);
    const int before = reader->display();

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QVERIFY(later->property("running").toBool());
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(reader->display(), before + 1);
    QTRY_VERIFY(!later->property("running").toBool());
    QVERIFY(aFrameDrawn(window));
    QVERIFY(!view->property("barsShown").toBool());
}


/// Nothing opens over the end card: the card is the one decision on the screen, and the
/// volume's panel or the settings put beside it are a second one it hides.
void CrossesTheSeam::nothing_opens_over_the_end_card()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QQuickItem *settings = itemNamed(view, u"reader-settings"_s);
    QVERIFY(panel && settings);

    QTest::keyClick(window, Qt::Key_I);
    QVERIFY(aFrameDrawn(window));
    QVERIFY(!view->property("volumeOpen").toBool());

    // The bars over the card, called by a click on the veil beside it.
    view->setProperty("barsShown", true);
    QQuickItem *book = itemNamed(view, u"reader-volume-button"_s);
    QQuickItem *tune = itemNamed(view, u"reader-settings-button"_s);
    QTRY_VERIFY(book->isVisible() && book->opacity() > 0.99);
    QVERIFY(aFrameDrawn(window));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(book));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(tune));
    QVERIFY(aFrameDrawn(window));
    QVERIFY(!view->property("volumeOpen").toBool());
    QVERIFY(!view->property("settingsOpen").toBool());
    QVERIFY(!panel->isVisible());
    QVERIFY(!settings->isVisible());
    QVERIFY(reader->atTheEnd());
}


/// The wheel over the settings card or the volume's panel is theirs: the page behind was
/// turned by a hand that was only scrolling a list of chapters.
void CrossesTheSeam::the_wheel_over_the_settings_or_the_panel_turns_nothing_behind()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const int before = reader->display();

    QQuickItem *settings = openTheSettings(window, view);
    QVERIFY(settings);
    QVERIFY(aFrameDrawn(window));
    for (int notch = 0; notch < 3; ++notch)
        wheel(window, centreOf(settings), QPoint(0, -120));
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(reader->display(), before);
    QVERIFY(settings->isVisible());

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!settings->isVisible());
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QVERIFY(aFrameDrawn(window));
    for (int notch = 0; notch < 3; ++notch)
        wheel(window, centreOf(panel), QPoint(0, -120));
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(reader->display(), before);
    QVERIFY(panel->isVisible());
}


/// A window closed less than a second after a page was turned waits for that page to be
/// written. The write was left to the reader's destructor, which runs once the event loop
/// has stopped: the request was queued and never left, and the page was lost — the
/// abrupt exit spec §08 is written against.
void CrossesTheSeam::closing_the_window_right_after_a_turn_waits_for_the_page_to_be_written()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    bool writtenWhenHidden = false;
    connect(window, &QWindow::visibleChanged, this, [&](bool visible) {
        if (!visible)
            writtenWhenHidden = pretend.heard.contains("PATCH /entries/e12/progress ");
    });

    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!pretend.heard.contains("PATCH "));
    window->close();
    // Still there: the close waits for the write it just sent.
    QVERIFY(window->isVisible());
    QTRY_VERIFY(!window->isVisible());
    QVERIFY(writtenWhenHidden);
}


/// A server that does not answer does not hold the window open: the wait has a ceiling.
void CrossesTheSeam::a_close_waiting_for_a_write_gives_up_after_a_moment()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    pretend.holdBack = [](const QByteArray &request) { return request.startsWith("PATCH "); };

    QTest::keyClick(window, Qt::Key_Space);
    window->close();
    QVERIFY(window->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(pretend.heard.contains("PATCH "), 1000);
    QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 3000);
    pretend.holdBack = nullptr;
    pretend.release();
}


/// The tile of a book that is a whole book on its own opens the reader on it — the third
/// way in that spec §01 names — and every other tile its series page. It opened the
/// series page for both, a page of one volume to click again.
void CrossesTheSeam::a_book_on_its_own_opens_the_reader_from_its_tile()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QJsonObject alone = aSeries(u"lco"_s, u"Le Combat ordinaire"_s, 1, true);
    alone[u"oneShotEntry"_s] = u"lco-1"_s;
    const QJsonObject death = aSeries(u"dn"_s, u"Death Note"_s, 12, true);
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /series?"))
            return aReply(200, QByteArrayLiteral("application/json"),
                          aPage({alone, death}));
        if (request.startsWith("GET /filters"))
            return aReply(200, QByteArrayLiteral("application/json"), someFilters());
        return "HTTP/1.1 404 .\r\nContent-Length: 0\r\n\r\n";
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    auto *grid = window->findChild<QQuickItem *>(u"shelf-grid"_s);
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), 2);
    QQuickItem *tile = nullptr;
    QTRY_VERIFY((tile = itemNamed(grid, u"tile-lco"_s)) && tile->width() > 0);
    QVERIFY(aFrameDrawn(window));

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(tile, u"cover-frame-lco"_s)));
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Reader);
    QCOMPARE(navigation->parameters().value(u"series"_s).toString(), u"lco"_s);
    QCOMPARE(navigation->parameters().value(u"entry"_s).toString(), u"lco-1"_s);

    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QQuickItem *other = nullptr;
    QTRY_VERIFY((other = itemNamed(grid, u"tile-dn"_s)) && other->isVisible());
    QVERIFY(aFrameDrawn(window));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(other, u"cover-frame-dn"_s)));
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QCOMPARE(navigation->parameters().value(u"series"_s).toString(), u"dn"_s);
}


void CrossesTheSeam::theme_resolves_and_follows_the_desktop_palette()
{
    const RestoresThePalette restoreOnExit;
    QPalette night;
    night.setColor(QPalette::Window, QColor(u"#101010"_s));
    QGuiApplication::setPalette(night);

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());

    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    QVERIFY(theme->dark());
}


/// The square is there with a single profile — it is the way to « Ajouter » — and it
/// opens « Qui lit ? » over the whole window; the cross puts the shelf back, and the
/// keyboard where it was.
void CrossesTheSeam::the_square_opens_who_reads()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);

    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(square);
    QVERIFY(whoReads);
    QTRY_VERIFY(square->isVisible());
    // Laid out at the far right once it appears, not where the row first put it.
    QTRY_VERIFY(square->mapToScene(QPointF(0, 0)).x() > window->width() / 2);
    QCOMPARE(textNamed(square, u"profile-square-face-initial"_s), u"P"_s);
    QVERIFY(shownNamed(square, u"profile-square-face-badge"_s));
    // One profile: nobody to choose between, so the launch does not ask.
    QVERIFY(!whoReads->isVisible());

    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QCOMPARE(textNamed(whoReads, u"who-reads-title"_s), Words::whoReads());
    QVERIFY(itemNamed(whoReads, u"who-reads-tile-p"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-current-p"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-add"_s));

    QVERIFY(shownNamed(whoReads, u"who-reads-close"_s));
    clickOn(window, itemNamed(whoReads, u"who-reads-close"_s));
    QTRY_VERIFY(!whoReads->isVisible());
    QTRY_VERIFY(square->hasActiveFocus());
}


/// The shelf, its field and its covers are still there under « Qui lit ? »: no key may
/// reach them. Tab once walked into the hidden field, and Enter opened a series behind
/// the screen.
void CrossesTheSeam::who_reads_keeps_the_keyboard_to_itself()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, false);
    const QByteArray shelf =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"aa"_s, u"Derrière"_s, 3, true)}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : shelf;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *searchField = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(whoReads);
    QVERIFY(searchField);
    QTRY_VERIFY(whoReads->isVisible());
    QTRY_VERIFY(whoReads->hasActiveFocus());

    const auto inside = [whoReads, window] {
        for (QQuickItem *at = window->activeFocusItem(); at; at = at->parentItem()) {
            if (at == whoReads)
                return true;
        }
        return false;
    };
    for (int i = 0; i < 12; ++i) {
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY2(inside(), qPrintable(u"Tab %1 left « Qui lit ? »"_s.arg(i + 1)));
    }
    QTest::keyClick(window, Qt::Key_Slash);
    QTest::qWait(50);
    QVERIFY(!searchField->hasActiveFocus());
    QVERIFY(inside());
}


/// Another profile sees another shelf: what the first one was shown — its tiles, their
/// covers, its search, the page it had open — goes, and the wall is asked again for the
/// second, once.
void CrossesTheSeam::switching_profile_reloads_the_shelf_and_drops_the_covers()
{
    const QJsonArray both{
        aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
        aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s),
    };
    const QByteArray before = aSeating(both, u"p"_s, true);
    const QByteArray after = aSeating(both, u"r"_s, false);
    const QByteArray firstShelf =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"aa"_s, u"Pour le principal"_s, 3, true)}));
    const QByteArray secondShelf =
        aReply(200, QByteArrayLiteral("application/json"),
               aPage({aSeries(u"bb"_s, u"Pour le lecteur"_s, 2, false)}));
    const QByteArray cover = aReply(200, QByteArrayLiteral("image/png"), aCover());
    const QByteArray nothing = aReply(200, QByteArrayLiteral("application/json"), "[]");
    auto changed = std::make_shared<bool>(false);

    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) -> QByteArray {
        if (request.startsWith("GET /profiles "))
            return *changed ? after : before;
        if (request.startsWith("PUT /profiles/active")) {
            *changed = true;
            return after;
        }
        if (request.startsWith("GET /series?"))
            return *changed ? secondShelf : firstShelf;
        if (request.contains("/cover"))
            return cover;
        return nothing;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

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
    QQuickItem *found = nullptr;
    QTRY_VERIFY((found = itemNamed(grid, u"cover-aa"_s)));
    const QPointer<QQuickItem> oldCover(found);
    QTRY_COMPARE(oldCover->property("status").toInt(), 1);

    // A search under way and a series open: the change of profile has to undo both.
    shelf->searchFor(u"pour"_s);
    QTRY_VERIFY(pretend.heard.contains("pour"));
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"aa"_s}}));
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    QVERIFY(square);
    QTRY_VERIFY(square->isVisible());
    QTRY_VERIFY(square->mapToScene(QPointF(0, 0)).x() > window->width() / 2);
    clickOn(window, square);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(whoReads);
    QTRY_VERIFY(whoReads->isVisible());

    pretend.heard.clear();
    QQuickItem *reader = itemNamed(whoReads, u"who-reads-square-r"_s);
    QVERIFY(reader);
    clickOn(window, reader);

    QTRY_VERIFY(pretend.heard.contains("PUT /profiles/active"));
    QVERIFY(!pretend.heard.contains("\"code\""));
    QTRY_VERIFY(!whoReads->isVisible());
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Shelf);
    QCOMPARE(navigation->property("canGoBack").toBool(), false);
    QCOMPARE(shelf->query(), QString());
    QTRY_VERIFY(itemNamed(grid, u"tile-bb"_s));
    QVERIFY(!itemNamed(grid, u"tile-aa"_s));
    // The first profile's cover went with its tile rather than waiting on screen for the
    // second profile's answer.
    QVERIFY(oldCover.isNull());
    // Once: clearing the search and letting go of the wall were two requests, of which
    // the first was thrown away.
    // Seen twice once on CI and never again in 32 runs alone nor 9 shares side by side:
    // the request lines are said, so that the next failure names the one in excess.
    QTest::qWait(400);
    QByteArrayList asked;
    for (const QByteArray &line : pretend.heard.split('\n')) {
        if (line.startsWith("GET ") || line.startsWith("PUT "))
            asked << line.trimmed();
    }
    QVERIFY2(pretend.heard.count("GET /series?") == 1, asked.join(" | ").constData());
    QCOMPARE(textNamed(square, u"profile-square-face-initial"_s), u"L"_s);
    QTRY_VERIFY(square->hasActiveFocus());
}


/// Ticking « Retenir » and choosing the profile already reading changes where this
/// device opens, nothing else: no shelf is asked again.
void CrossesTheSeam::keeping_your_own_profile_does_not_reload_the_shelf()
{
    const QJsonArray both{
        aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
        aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s),
    };
    const QByteArray loose = aSeating(both, u"p"_s, false);
    const QByteArray kept = aSeating(both, u"p"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return loose;
        if (request.startsWith("PUT /profiles/active"))
            return kept;
        return empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(whoReads);
    QTRY_VERIFY(whoReads->isVisible());
    QQuickItem *keep = itemNamed(whoReads, u"who-reads-keep"_s);
    QQuickItem *mine = itemNamed(whoReads, u"who-reads-square-p"_s);
    QVERIFY(keep);
    QVERIFY(mine);
    clickOn(window, keep);
    QTRY_VERIFY(keep->property("checked").toBool());

    QTest::qWait(200);
    pretend.heard.clear();
    clickOn(window, mine);
    QTRY_VERIFY(pretend.heard.contains("PUT /profiles/active"));
    QVERIFY(pretend.heard.contains(R"("keep":true)"));
    QTRY_VERIFY(!whoReads->isVisible());
    QTest::qWait(300);
    QVERIFY(!pretend.heard.contains("GET /series?"));
}


/// Several profiles and none kept on this device: the launch asks who reads, before the
/// shelf is anybody's.
void CrossesTheSeam::who_reads_opens_at_start_when_several_profiles_and_none_kept()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, false);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(whoReads);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(itemNamed(whoReads, u"who-reads-tile-p"_s));
    QVERIFY(itemNamed(whoReads, u"who-reads-tile-r"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-keep"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-manage"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-close"_s));
}


/// A restricted profile leaves only with the code: no tile that adds, no cross, no
/// Escape, no settings — the sentence that says why, and the way back to its shelf.
void CrossesTheSeam::a_restricted_profile_sees_neither_add_nor_close()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"l"_s, u"Enfant"_s, u"azur"_s, u"restricted"_s, false, 10)},
        u"l"_s, false, u"restricted"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(square);
    QVERIFY(whoReads);
    QTRY_VERIFY(square->isVisible());
    QTRY_VERIFY(square->mapToScene(QPointF(0, 0)).x() > window->width() / 2);
    // Not asked at launch: a restricted device opens on its profile, kept or not.
    QVERIFY(!whoReads->isVisible());
    QVERIFY(shownNamed(square, u"profile-square-face-badge"_s));

    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(hiddenNamed(whoReads, u"who-reads-add"_s));
    QVERIFY(hiddenNamed(whoReads, u"who-reads-close"_s));
    QVERIFY(hiddenNamed(whoReads, u"who-reads-manage"_s));
    QVERIFY(hiddenNamed(whoReads, u"who-reads-keep"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-needs-code"_s));
    QCOMPARE(textNamed(whoReads, u"who-reads-needs-code"_s), Words::switchNeedsCode());
    QVERIFY(shownNamed(whoReads, u"who-reads-back"_s));

    // Choosing the principal goes to the code, never straight to the server.
    QQuickItem *principal = itemNamed(whoReads, u"who-reads-square-p"_s);
    QVERIFY(principal);
    pretend.heard.clear();
    clickOn(window, principal);
    QTest::qWait(200);
    QVERIFY(!pretend.heard.contains("PUT /profiles/active"));

    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(whoReads->isVisible());

    clickOn(window, itemNamed(whoReads, u"who-reads-back"_s));
    QTRY_VERIFY(!whoReads->isVisible());
}


/// Without the right, the bar does not offer the import: the server would refuse it.
void CrossesTheSeam::a_reader_does_not_see_import()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"r"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    auto *importButton = window->findChild<QQuickItem *>(u"import-button"_s);
    auto *sortButton = window->findChild<QQuickItem *>(u"sort-button"_s);
    QVERIFY(square);
    QVERIFY(importButton);
    QVERIFY(sortButton);
    QTRY_VERIFY(square->isVisible());
    QCOMPARE(textNamed(square, u"profile-square-face-initial"_s), u"L"_s);
    // A reader carries no badge: neither crowned nor locked.
    QVERIFY(hiddenNamed(square, u"profile-square-face-badge"_s));
    QVERIFY(sortButton->isVisible());
    QVERIFY(!importButton->isVisible());
}


/// A command a profile has no right to is not in its menu for the keys either: hidden,
/// « Réimporter » and « Supprimer » were still items the arrows reached.
void CrossesTheSeam::a_command_hidden_from_a_profile_is_out_of_the_reach_of_the_keys()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"r"_s, true);
    const auto elfes = anElfesPage(false);
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : elfes(request);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    QVERIFY(navigation);
    QTRY_VERIFY(shownNamed(window->contentItem(), u"profile-square"_s));
    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"albums"_s}}));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(window->contentItem(), u"series-view"_s)));
    QTRY_VERIFY(shownNamed(page, u"volume-v2"_s));
    QQuickItem *series = itemNamed(page, u"commands-albums"_s);
    QVERIFY(series);
    QVERIFY2(pressedUntil(window, u"commands-albums"_s), qPrintable(holderName(window)));
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(series->property("opened").toBool());
    QStringList walked;
    for (int i = 0; i < 10; ++i) {
        QTest::keyClick(window, Qt::Key_Down);
        walked << focusedName(window);
    }
    for (const QString &one : walked)
        QVERIFY2(!one.startsWith(u"command-erase"_s) && !one.startsWith(u"command-reimport"_s),
                 qPrintable(walked.join(u" → "_s)));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!series->property("opened").toBool());
    QVERIFY(!pretend.heard.contains("DELETE "));
}


/// Eight rounds, always: how many are filled says how much was typed, never how long the
/// code is — and nothing past eight is taken, since no code is longer.
void CrossesTheSeam::the_code_dialog_shows_eight_rounds_whatever_the_length()
{
    const QByteArray before = aRestrictedSeat();
    const QByteArray after = aRestrictedSeat(u"p"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    auto changed = std::make_shared<bool>(false);
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("PUT /profiles/active")) {
            *changed = true;
            return after;
        }
        if (request.startsWith("GET /profiles "))
            return *changed ? after : before;
        return empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    QCOMPARE(textNamed(dialog, u"code-title"_s), Words::switchToProfile(u"Principal"_s));
    QCOMPARE(textNamed(dialog, u"code-sentence"_s), Words::leaveNeedsCode());
    QVERIFY(shownNamed(dialog, u"code-from"_s));
    QVERIFY(shownNamed(dialog, u"code-to"_s));

    const auto filled = [dialog] {
        int count = 0;
        for (int i = 0; i < 8; ++i) {
            QQuickItem *round = itemNamed(dialog, u"code-round-%1"_s.arg(i));
            if (!round)
                return -1;
            count += round->property("filled").toBool() ? 1 : 0;
        }
        return itemNamed(dialog, u"code-round-8"_s) ? -1 : count;
    };
    QCOMPARE(filled(), 0);
    typeInto(window, u"ab"_s);
    QTRY_COMPARE(filled(), 2);
    typeInto(window, u"cdéfghijk"_s);
    QTRY_COMPARE(filled(), 8);

    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains("PUT /profiles/active"));
    QVERIFY(pretend.heard.contains(u"\"code\":\"abcdéfgh\""_s.toUtf8()));
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_VERIFY(!window->findChild<QQuickItem *>(u"who-reads"_s)->isVisible());
}


/// A wrong code empties the rounds and says so, and the window stays for another try.
void CrossesTheSeam::a_wrong_code_clears_the_rounds_and_says_so()
{
    const QByteArray seat = aRestrictedSeat();
    const QByteArray refused =
        aReply(403, QByteArrayLiteral("application/json"), R"({"error":"code"})");
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("PUT /profiles/active"))
            return refused;
        return request.startsWith("GET /profiles ") ? seat : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    QVERIFY(hiddenNamed(dialog, u"code-trouble"_s));
    typeInto(window, u"faux"_s);
    clickOn(window, itemNamed(dialog, u"code-confirm"_s));

    QTRY_VERIFY(shownNamed(dialog, u"code-trouble"_s));
    QCOMPARE(textNamed(dialog, u"code-trouble"_s), Words::wrongCode());
    QCOMPARE(textNamed(dialog, u"code-field"_s), QString());
    QVERIFY(!itemNamed(dialog, u"code-round-0"_s)->property("filled").toBool());
    QVERIFY(dialog->isVisible());
}


/// « Code oublié ? » takes the recovery code and a new code, twice, and says where the code
/// is replaced when there is no recovery code, as a command that can be selected and
/// copied; « Retour » brings the rounds back.
void CrossesTheSeam::a_forgotten_code_takes_the_recovery_code_and_shows_the_server_command()
{
    const QByteArray seat = aRestrictedSeat();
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
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    QVERIFY(hiddenNamed(dialog, u"code-command"_s));

    clickOn(window, itemNamed(dialog, u"code-forgot"_s));
    QTRY_VERIFY(shownNamed(dialog, u"code-command"_s));
    QCOMPARE(textNamed(dialog, u"code-command"_s), Words::resetCodeCommand());
    QCOMPARE(itemNamed(dialog, u"code-command"_s)->property("selectByMouse").toBool(), true);
    QCOMPARE(textNamed(dialog, u"code-sentence"_s), Words::recoverExplained());
    QVERIFY(shownNamed(dialog, u"code-recovery-field"_s));
    QVERIFY(shownNamed(dialog, u"code-new-field"_s));
    QVERIFY(shownNamed(dialog, u"code-new-again-field"_s));
    QVERIFY(shownNamed(dialog, u"code-replace"_s));
    QCOMPARE(textNamed(dialog, u"code-no-recovery"_s), Words::noRecoveryCommand());
    QVERIFY(hiddenNamed(dialog, u"code-rounds"_s));
    QVERIFY(hiddenNamed(dialog, u"code-confirm"_s));

    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(dialog, u"code-back"_s));
    QTRY_VERIFY(shownNamed(dialog, u"code-rounds"_s));
    QVERIFY(hiddenNamed(dialog, u"code-command"_s));
}


/// Cancelling the code from a restricted profile goes back to « Qui lit ? », still locked:
/// the shelf is reached by its own button there, never by backing out of the code.
void CrossesTheSeam::cancelling_the_code_from_a_restricted_profile_keeps_who_reads_open()
{
    const QByteArray seat = aRestrictedSeat();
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
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    typeInto(window, u"abc"_s);
    pretend.heard.clear();
    clickOn(window, itemNamed(dialog, u"code-cancel"_s));

    QTRY_VERIFY(!dialog->isVisible());
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QTest::qWait(100);
    QVERIFY(whoReads->isVisible());
    QVERIFY(shownNamed(whoReads, u"who-reads-needs-code"_s));
    QVERIFY(!pretend.heard.contains("PUT /profiles/active"));
    // What was typed went with the window.
    QCOMPARE(textNamed(dialog, u"code-field"_s), QString());
}


/// From a profile free to leave, towards the principal its code protects: nothing is
/// being left behind a lock, so the window only asks for the code.
void CrossesTheSeam::a_reader_going_to_the_protected_principal_is_asked_the_code()
{
    const QByteArray seat = aReaderSeatBehindTheCode();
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
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    QCOMPARE(textNamed(dialog, u"code-sentence"_s), Words::enterCode());
}


/// A device whose reader was deleted must choose, and sits on the principal only to hold
/// its key. Read as the principal, touching the protected principal's tile sent the switch
/// without the code, and the server's refusal had no window to be said in: nothing
/// happened at all.
void CrossesTheSeam::a_device_that_must_choose_reaches_the_protected_principal_through_the_code()
{
    const QByteArray seat = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(
            QJsonObject{
                {u"profiles"_s,
                 QJsonArray{aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s,
                                     u"principal"_s, true),
                            aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)}},
                {u"active"_s, u"p"_s},
                {u"kept"_s, false},
                {u"choosing"_s, true},
                {u"held"_s, false},
                {u"code"_s, u"everything"_s},
            })
            .toJson(QJsonDocument::Compact));
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    const QByteArray seated = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, false, u"everything"_s);
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("PUT /profiles/active") ? seated : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *popup = window->findChild<QObject *>(u"code-dialog"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"code-dialog-body"_s);
    QVERIFY(whoReads);
    QVERIFY(popup);
    QVERIFY(dialog);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(laidOut(window));
    pretend.heard.clear();
    clickOn(window, itemNamed(whoReads, u"who-reads-square-p"_s));
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(popup->property("mode").toString(), u"switch"_s);
    QVERIFY(!pretend.heard.contains("PUT /profiles/active"));

    // Adding is the principal's power, and this device is not the principal's: the door
    // is the code, not the principal's whole form.
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(dialog, u"code-cancel"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QMetaObject::invokeMethod(whoReads, "add");
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(popup->property("mode").toString(), u"add"_s);
    QVERIFY(!window->findChild<QQuickItem *>(u"profile-dialog-body"_s)->isVisible());

    // And the code, once typed, seats it there: the principal it already sat on is still
    // a profile chosen, so both windows go.
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(dialog, u"code-cancel"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(whoReads, u"who-reads-square-p"_s));
    QTRY_VERIFY(dialog->isVisible());
    typeInto(window, u"secret"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains(R"("code":"secret")"));
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_VERIFY(!whoReads->isVisible());
}


/// The principal read on the family laptop without « Retenir » and closed Leaf; whoever
/// opens it next finds « Qui lit ? » on the principal. With the code guarding the way back,
/// the cross, Escape or the principal's own tile left anyone on the principal without it.
/// Now nothing leaves but a profile, and the principal's tile asks the code. Later in the
/// session the screen closes freely, but the device still does not retain the principal:
/// its tile asks the code again, and a reader stays free.
void CrossesTheSeam::a_principal_left_unkept_behind_the_code_is_asked_it_at_launch()
{
    const QByteArray loose = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, false, u"everything"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") || request.startsWith("PUT /profiles/active")
                   ? loose
                   : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *popup = window->findChild<QObject *>(u"code-dialog"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"code-dialog-body"_s);
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    QVERIFY(whoReads);
    QVERIFY(popup);
    QVERIFY(dialog);
    QVERIFY(square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(hiddenNamed(whoReads, u"who-reads-close"_s));
    QVERIFY(hiddenNamed(whoReads, u"who-reads-add"_s));
    QVERIFY(hiddenNamed(whoReads, u"who-reads-manage"_s));
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(whoReads->isVisible());

    QVERIFY(laidOut(window));
    pretend.heard.clear();
    clickOn(window, itemNamed(whoReads, u"who-reads-square-p"_s));
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(popup->property("mode").toString(), u"switch"_s);
    QVERIFY(!pretend.heard.contains("PUT /profiles/active"));
    typeInto(window, u"secret"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains(R"("code":"secret")"));
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_VERIFY(!whoReads->isVisible());

    // Opened from the square later, the screen is the principal's to leave.
    QVERIFY(laidOut(window));
    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(shownNamed(whoReads, u"who-reads-close"_s));
    QVERIFY(shownNamed(whoReads, u"who-reads-add"_s));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!whoReads->isVisible());

    // But a seat not retained is not a way round the code: the server asks it to stay.
    QVERIFY(laidOut(window));
    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(laidOut(window));
    pretend.heard.clear();
    clickOn(window, itemNamed(whoReads, u"who-reads-square-p"_s));
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(!pretend.heard.contains("PUT /profiles/active"));
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(dialog, u"code-cancel"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(whoReads, u"who-reads-square-r"_s));
    QTRY_VERIFY(pretend.heard.contains("PUT /profiles/active"));
    QVERIFY(!pretend.heard.contains(R"("code")"));
    QVERIFY(!dialog->isVisible());
}


/// A device that keeps the principal opens on it, code or no code — the principal chose
/// it there — and « Qui lit ? » opened from the square is the principal's to leave.
void CrossesTheSeam::a_principal_kept_here_opens_on_it_and_leaves_who_reads_freely()
{
    const QByteArray kept = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, true, u"everything"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? kept : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"code-dialog-body"_s);
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    QVERIFY(whoReads);
    QVERIFY(dialog);
    QVERIFY(square);
    QTRY_VERIFY(square->isVisible()
                && square->mapToScene(QPointF(0, 0)).x() > window->width() / 2);
    QTest::qWait(100);
    QVERIFY(!whoReads->isVisible());

    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(shownNamed(whoReads, u"who-reads-close"_s));
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(whoReads, u"who-reads-square-p"_s));
    QTRY_VERIFY(!whoReads->isVisible());
    QVERIFY(!dialog->isVisible());
}


/// Ten wrong codes and the server pauses: said as tries from this device, the way the
/// link says it, and not as the wrong keys `Server` would word a 429 as.
void CrossesTheSeam::too_many_wrong_codes_say_how_long_to_wait()
{
    const QByteArray seat = aRestrictedSeat();
    // `aReply` with the one header it does not write.
    const QByteArray paused =
        aReply(429, QByteArrayLiteral("application/json"), R"({"error":"slow down"})")
            .replace("HTTP/1.1 429 .\r\n", "HTTP/1.1 429 .\r\nRetry-After: 30\r\n");
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("PUT /profiles/active"))
            return paused;
        return request.startsWith("GET /profiles ") ? seat : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = askedForTheCode(window);
    QVERIFY(dialog);
    typeInto(window, u"abcd"_s);
    QTest::keyClick(window, Qt::Key_Return);

    QTRY_VERIFY(shownNamed(dialog, u"code-trouble"_s));
    QCOMPARE(textNamed(dialog, u"code-trouble"_s), Words::tooManyTries(u"30"_s));
    QVERIFY(dialog->isVisible());
}


/// Adding from another profile: the code is only collected here, for the profile window
/// to send with the profile it creates — the server is not asked anything yet.
void CrossesTheSeam::adding_hands_the_code_on_without_asking_the_server()
{
    const QByteArray seat = aReaderSeatBehindTheCode();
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
    auto *popup = window->findChild<QObject *>(u"code-dialog"_s);
    QVERIFY(popup);
    QSignalSpy typed(popup, SIGNAL(codeTyped(QString)));
    QQuickItem *dialog = askedForTheCode(window, u"who-reads-add"_s);
    QVERIFY(dialog);
    QCOMPARE(textNamed(dialog, u"code-title"_s), Words::addAProfile());
    QCOMPARE(textNamed(dialog, u"code-sentence"_s), Words::addNeedsCode());
    QVERIFY(shownNamed(dialog, u"code-from"_s));
    QVERIFY(hiddenNamed(dialog, u"code-to"_s));

    pretend.heard.clear();
    typeInto(window, u"secret"_s);
    QTest::keyClick(window, Qt::Key_Return);

    QTRY_COMPARE(typed.count(), 1);
    QCOMPARE(typed.first().first().toString(), u"secret"_s);
    QTRY_VERIFY(!dialog->isVisible());
    QTest::qWait(200);
    QVERIFY(!pretend.heard.contains("PUT "));
    QVERIFY(!pretend.heard.contains("POST "));
}


/// The principal's window offers the kind and the rights, none ticked for a new profile,
/// and sends what was ticked. A refusal is said in the window, which stays open.
void CrossesTheSeam::adding_a_reader_from_the_principal_sends_the_checked_rights()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray taken = aReply(409, QByteArrayLiteral("application/json"),
                                    QByteArrayLiteral(R"({"error":"name taken"})"));
    const QByteArray made = aReply(201, QByteArrayLiteral("application/json"),
                                   QByteArrayLiteral("{}"));
    int posts = 0;
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [&](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("POST /profiles "))
            return ++posts == 1 ? taken : made;
        return empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFromAdd(window);
    QVERIFY(dialog);
    QCOMPARE(textNamed(dialog, u"profile-title"_s), Words::newProfile());
    QVERIFY(shownNamed(dialog, u"profile-kind"_s));
    QVERIFY(shownNamed(dialog, u"profile-may-import"_s));
    QVERIFY(hiddenNamed(dialog, u"profile-code"_s));
    for (const QString &right : {u"import"_s, u"edit"_s, u"erase"_s})
        QVERIFY(!itemNamed(dialog, u"profile-may-"_s + right)->property("checked").toBool());
    // The principal's colour is taken: the new profile starts on the next one.
    QVERIFY(!itemNamed(dialog, u"profile-colour-emeraude"_s)->isEnabled());

    typeInto(window, u"Inès"_s);
    clickOn(window, itemNamed(dialog, u"profile-may-edit"_s));
    QCOMPARE(textNamed(window->contentItem(), u"profile-confirm-text"_s), u"Ajouter Inès"_s);
    pretend.heard.clear();
    clickOn(window, itemNamed(window->contentItem(), u"profile-confirm"_s));
    QTRY_VERIFY(shownNamed(dialog, u"profile-trouble"_s));
    QVERIFY(dialog->isVisible());

    pretend.heard.clear();
    clickOn(window, itemNamed(window->contentItem(), u"profile-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    const QJsonObject sent = bodySent(pretend.heard, "POST /profiles ");
    QCOMPARE(sent.value(u"name"_s).toString(), u"Inès"_s);
    QCOMPARE(sent.value(u"kind"_s).toString(), u"reader"_s);
    QCOMPARE(sent.value(u"color"_s).toString(), u"sapin"_s);
    QCOMPARE(sent.value(u"rights"_s).toObject(),
             (QJsonObject{{u"import"_s, false}, {u"edit"_s, true}, {u"delete"_s, false}}));
    QVERIFY(!sent.contains(u"code"_s));
    QVERIFY(!sent.contains(u"principalCode"_s));
    // The lists refresh by themselves: the window asked again once the profile was made.
    QTRY_VERIFY(pretend.heard.contains("GET /profiles "));
}


/// The first restricted profile makes the code in the same window, typed twice.
void CrossesTheSeam::adding_a_restricted_profile_with_no_code_sends_code_and_code_again()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray made = aReply(201, QByteArrayLiteral("application/json"),
                                   QByteArrayLiteral("{}"));
    const QByteArray recovery = aReply(
        200, QByteArrayLiteral("application/json"),
        QByteArrayLiteral(R"({"recoveryCode":"K7QM-2XWD-HP9T-C4VN"})"));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("POST /profiles/code/recovery "))
            return recovery;
        return request.startsWith("POST /profiles ") ? made : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFromAdd(window);
    QVERIFY(dialog);
    typeInto(window, u"Léo"_s);
    clickOn(window, itemNamed(dialog, u"profile-kind-lock"_s));
    QTRY_VERIFY(shownNamed(dialog, u"profile-code"_s));
    QVERIFY(laidOut(window));
    QVERIFY(hiddenNamed(dialog, u"profile-may-import"_s));
    // The age is worked out from a birth month, never typed: nothing is said, and the form
    // is not ready, until there is one.
    QVERIFY(hiddenNamed(dialog, u"profile-age"_s));
    clickOn(window, itemNamed(dialog, u"profile-born-month"_s));
    typeInto(window, u"01"_s);
    QVERIFY(hiddenNamed(dialog, u"profile-age"_s));
    clickOn(window, itemNamed(dialog, u"profile-born-year"_s));
    const int thisYear = QDate::currentDate().year();
    typeInto(window, QString::number(thisYear - 11));
    // January of eleven years ago: eleven, whatever month it is now.
    QTRY_COMPARE(textNamed(dialog, u"profile-age"_s), Words::yearsOld(11));
    // Not ready until the code is typed twice.
    QVERIFY(!itemNamed(window->contentItem(), u"profile-confirm"_s)->property("ready").toBool());

    clickOn(window, itemNamed(dialog, u"profile-code"_s));
    typeInto(window, u"1234"_s);
    clickOn(window, itemNamed(dialog, u"profile-code-again"_s));
    typeInto(window, u"1235"_s);
    pretend.heard.clear();
    clickOn(window, itemNamed(window->contentItem(), u"profile-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    const QJsonObject sent = bodySent(pretend.heard, "POST /profiles ");
    QCOMPARE(sent.value(u"kind"_s).toString(), u"restricted"_s);
    QCOMPARE(sent.value(u"born"_s).toString(), u"%1-01"_s.arg(thisYear - 11));
    QVERIFY(!sent.contains(u"maxAge"_s));
    QCOMPARE(sent.value(u"code"_s).toString(), u"1234"_s);
    QCOMPARE(sent.value(u"codeAgain"_s).toString(), u"1235"_s);
    QVERIFY(!sent.contains(u"rights"_s));
    // Nothing typed outlives the window.
    QCOMPARE(itemNamed(dialog, u"profile-code"_s)->property("text").toString(), QString());
}


/// From a reader, the window is a name and a colour; the code typed before it goes with
/// the request, and not one moment longer.
void CrossesTheSeam::a_readers_new_profile_shows_neither_kind_nor_rights_and_sends_the_principal_code()
{
    const QByteArray seat = aReaderSeatBehindTheCode();
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray made = aReply(201, QByteArrayLiteral("application/json"),
                                   QByteArrayLiteral("{}"));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("POST /profiles ") ? made : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QVERIFY(askedForTheCode(window, u"who-reads-add"_s));
    typeInto(window, u"secret"_s);
    QTest::keyClick(window, Qt::Key_Return);

    auto *popup = window->findChild<QObject *>(u"profile-dialog"_s);
    auto *dialog = window->findChild<QQuickItem *>(u"profile-dialog-body"_s);
    QVERIFY(popup);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(laidOut(window));
    QVERIFY(hiddenNamed(dialog, u"profile-kind"_s));
    QVERIFY(hiddenNamed(dialog, u"profile-may-import"_s));
    QVERIFY(shownNamed(dialog, u"profile-manages"_s));
    QCOMPARE(textNamed(dialog, u"profile-manages"_s), Words::principalManages(u"Principal"_s));

    typeInto(window, u"Hugo"_s);
    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!dialog->isVisible());
    const QJsonObject sent = bodySent(pretend.heard, "POST /profiles ");
    QCOMPARE(sent.value(u"name"_s).toString(), u"Hugo"_s);
    QCOMPARE(sent.value(u"kind"_s).toString(), u"reader"_s);
    QCOMPARE(sent.value(u"principalCode"_s).toString(), u"secret"_s);
    QVERIFY(!sent.contains(u"rights"_s));
    QCOMPARE(popup->property("principalCode").toString(), QString());
}


/// Nobody could leave a restricted profile without the code, so the switch that removes
/// it is locked while one exists, and says which.
void CrossesTheSeam::the_code_switch_is_locked_while_a_restricted_profile_exists()
{
    const QByteArray seat = aRestrictedSeat(u"p"_s);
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
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    QVERIFY(square);
    QTRY_VERIFY(square->isVisible());
    const QVariantMap me{{u"id"_s, u"p"_s}, {u"name"_s, u"Principal"_s},
                         {u"color"_s, u"emeraude"_s}, {u"kind"_s, u"principal"_s},
                         {u"initial"_s, u"P"_s},
                         {u"rights"_s, QVariantMap{{u"import"_s, true}, {u"edit"_s, false},
                                                   {u"erase"_s, false}}}};
    QVERIFY(QMetaObject::invokeMethod(window, "openProfileDialog",
                                      Q_ARG(QVariant, u"self"_s), Q_ARG(QVariant, me),
                                      Q_ARG(QVariant, QString())));
    auto *dialog = window->findChild<QQuickItem *>(u"profile-dialog-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(laidOut(window));
    QCOMPARE(textNamed(dialog, u"profile-title"_s), Words::yourProfile());
    QQuickItem *lever = itemNamed(dialog, u"profile-code-switch"_s);
    QVERIFY(lever);
    QVERIFY(lever->property("on").toBool());
    QVERIFY(!lever->isEnabled());
    QCOMPARE(textNamed(dialog, u"profile-code-hint"_s), Words::codeHintHeld(u"Enfant"_s));
    QVERIFY(hiddenNamed(dialog, u"profile-kind"_s));

    clickOn(window, lever);
    QTest::qWait(100);
    QVERIFY(lever->property("on").toBool());
}


/// Deleting is asked first, says what it erases, and only then goes to the server.
void CrossesTheSeam::deleting_a_profile_asks_for_confirmation_and_sends_delete()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray gone = aReply(204, QByteArrayLiteral("application/json"), {});
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("DELETE ") ? gone : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    const QVariantMap reader{{u"id"_s, u"r"_s}, {u"name"_s, u"Lecteur"_s}};
    pretend.heard.clear();
    QVERIFY(QMetaObject::invokeMethod(window, "removeProfile", Q_ARG(QVariant, reader)));
    auto *dialog = window->findChild<QQuickItem *>(u"profile-removal-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(laidOut(window));
    QCOMPARE(textNamed(dialog, u"profile-removal-title"_s), Words::eraseProfile(u"Lecteur"_s));
    QTest::qWait(100);
    QVERIFY(!pretend.heard.contains("DELETE "));

    clickOn(window, itemNamed(window->contentItem(), u"profile-removal-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(pretend.heard.contains("DELETE /profiles/r "));
}


/// « Cet appareil » left the library tab for the devices tab, whole: the name, the date it
/// was linked, linking another device and unlinking. The address stays with the library.
void CrossesTheSeam::the_device_block_moved_to_devices()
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
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *view = settingsOn(engine, window, u"library"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"bond-address"_s));
    QVERIFY(shownNamed(view, u"bond-move"_s));
    for (const QString &moved : {u"bond-name"_s, u"bond-unlink"_s, u"bond-rename-field"_s})
        QVERIFY2(!shownNamed(view, moved), qPrintable(moved));

    view->setProperty("section", u"devices"_s);
    QTRY_VERIFY(shownNamed(view, u"bond-name"_s));
    QVERIFY(shownNamed(view, u"settings-this-device"_s));
    QVERIFY(!shownNamed(view, u"bond-address"_s));
}


/// A reader manages no one else: their own row, the pencil that opens « Votre profil », and
/// who to ask for the rest — never the others' rows, the bins or the rights.
void CrossesTheSeam::a_reader_sees_only_their_own_profile()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Camille"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s),
         aProfile(u"l"_s, u"Enfant"_s, u"azur"_s, u"restricted"_s, false, 10)},
        u"r"_s, true);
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
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"profile-row-r"_s));
    QVERIFY(!itemNamed(view, u"profile-row-p"_s));
    QVERIFY(!itemNamed(view, u"profile-row-l"_s));
    QVERIFY(!shownNamed(view, u"profile-row-r-remove"_s));
    QVERIFY(!shownNamed(view, u"profiles-add"_s));
    QVERIFY(!shownNamed(view, u"settings-rights"_s));
    QCOMPARE(textNamed(view, u"profiles-managed"_s),
             Words::managedByPrincipal(u"Camille"_s));
    QCOMPARE(textNamed(view, u"profile-row-r-note"_s),
             Words::profileLine(Api::Kind::Reader, std::nullopt,
                                {Words::youMark(), Words::retainedHere()}));
    // Nor the tabs of what a reader does not manage.
    QVERIFY(itemNamed(view, u"settings-tab-profiles"_s));
    QVERIFY(!itemNamed(view, u"settings-tab-devices"_s));
    QVERIFY(!itemNamed(view, u"settings-tab-library"_s));
}


/// A right is given the moment its box is ticked, the other two sent as they stand.
void CrossesTheSeam::a_rights_checkbox_sends_the_right_at_once()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s, false, 0, true)},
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
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = itemNamed(view, u"rights-r-import"_s)) && box->isVisible());
    QVERIFY(laidOut(window));
    pretend.heard.clear();
    clickOn(window, box);
    QTRY_VERIFY(pretend.heard.contains("PATCH /profiles/r "));
    const QJsonObject rights =
        bodySent(pretend.heard, "PATCH /profiles/r ").value(u"rights"_s).toObject();
    QCOMPARE(rights.value(u"import"_s).toBool(), true);
    QCOMPARE(rights.value(u"edit"_s).toBool(), true);
    QCOMPARE(rights.value(u"delete"_s).toBool(), false);
}


/// Ticked from the keys, a right keeps the keys: the list of profiles is drawn again from
/// the server's answer, and the box ticked went with the row it stood in, the keys with it.
void CrossesTheSeam::a_right_ticked_from_the_keys_keeps_them()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s, false, 0, true)},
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
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"rights-r-import"_s));
    QVariant took;
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"rights-r-import"_s));
    QQuickItem *ticked = itemNamed(view, u"rights-r-import"_s);
    QVERIFY(ticked);
    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(pretend.heard.contains("PATCH /profiles/r "));
    QTRY_VERIFY(pretend.heard.contains("GET /profiles "));
    QTest::qWait(300);
    QCOMPARE(focusedName(window), u"rights-r-import"_s);
    // The same box, not one built again after the answer: the list said again is not a
    // new list, and nothing under it was torn down.
    QCOMPARE(itemNamed(view, u"rights-r-import"_s), ticked);
    // A key held down is one press: its repeats do not ask the server again.
    pretend.heard.clear();
    QKeyEvent held(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, u" "_s, true);
    QCoreApplication::sendEvent(window, &held);
    QTest::qWait(300);
    QVERIFY(!pretend.heard.contains("PATCH /profiles/r "));
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(focusedName(window), u"rights-r-edit"_s);
}


/// Removing a device cuts its key with the answer, so it is asked first.
void CrossesTheSeam::removing_a_device_asks_then_sends_delete()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        false);
    const QByteArray devices = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{
                          {u"devices"_s,
                           QJsonArray{QJsonObject{{u"id"_s, u"d1"_s},
                                                  {u"name"_s, u"Ordinateur"_s},
                                                  {u"profile"_s, u"p"_s},
                                                  {u"kept"_s, false},
                                                  {u"here"_s, true}},
                                      QJsonObject{{u"id"_s, u"d2"_s},
                                                  {u"name"_s, u"Tablette"_s},
                                                  {u"seenAt"_s, 1792931520000.0},
                                                  {u"profile"_s, u"p"_s},
                                                  {u"kept"_s, true},
                                                  {u"here"_s, false}}}}})
            .toJson(QJsonDocument::Compact));
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray gone = aReply(204, QByteArrayLiteral("application/json"), {});
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("GET /devices "))
            return devices;
        return request.startsWith("DELETE ") ? gone : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *view = settingsOn(engine, window, u"devices"_s);
    QVERIFY(view);
    QQuickItem *bin = nullptr;
    QTRY_VERIFY((bin = itemNamed(view, u"device-row-d2-remove"_s)) && bin->isVisible());
    QCOMPARE(textNamed(view, u"device-row-d2-opens"_s), Words::opensOn(u"Principal"_s));
    QCOMPARE(textNamed(view, u"device-row-d2-seen"_s), Words::deviceSeen(1792931520000));
    QVERIFY(!Words::deviceSeen(1792931520000).isEmpty());
    QVERIFY(!itemNamed(view, u"device-row-d1"_s));
    QVERIFY(laidOut(window));
    pretend.heard.clear();
    clickOn(window, bin);
    auto *dialog = window->findChild<QQuickItem *>(u"device-removal-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(laidOut(window));
    QCOMPARE(textNamed(window->contentItem(), u"device-removal-title"_s),
             Words::removeDeviceQuestion(u"Tablette"_s));
    QTest::qWait(100);
    QVERIFY(!pretend.heard.contains("DELETE "));

    clickOn(window, itemNamed(window->contentItem(), u"device-removal-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_VERIFY(pretend.heard.contains("DELETE /devices/d2 "));
}


/// A name is typed on another device, by anyone with a profile: « <b>x</b> » is shown as
/// typed. Qt's default reads anything that looks like markup as markup, so the brackets
/// vanished and the name came out bold — and an `<img>` would have been fetched.
void CrossesTheSeam::a_name_that_looks_like_markup_is_shown_as_typed()
{
    const QString marked = u"<b>x</b>"_s;
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, marked, u"corail"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray devices = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{
                          {u"devices"_s,
                           QJsonArray{QJsonObject{{u"id"_s, u"d2"_s},
                                                  {u"name"_s, u"<i>y</i>"_s},
                                                  {u"profile"_s, u"r"_s},
                                                  {u"kept"_s, true},
                                                  {u"here"_s, false}}}}})
            .toJson(QJsonDocument::Compact));
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("GET /devices ") ? devices : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    // Asked of the item rather than of its pixels: the default format decides per string,
    // so only the format set on the item says every name will be read as typed.
    const auto plain = [](QQuickItem *text) {
        return text && text->property("textFormat").toInt() == 0 /* Text.PlainText */;
    };
    QQuickItem *name = nullptr;
    QTRY_VERIFY((name = itemNamed(view, u"profile-row-r-name"_s)));
    QVERIFY(plain(name));
    QCOMPARE(name->property("text").toString(), marked);
    QVERIFY(plain(itemNamed(view, u"profile-row-r-note"_s)));

    view->setProperty("section", u"devices"_s);
    QQuickItem *device = nullptr;
    QTRY_VERIFY((device = itemNamed(view, u"device-row-d2-name"_s)));
    QVERIFY(plain(device));
    QCOMPARE(device->property("text").toString(), u"<i>y</i>"_s);
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(view, u"device-row-d2-remove"_s));
    auto *dialog = window->findChild<QQuickItem *>(u"device-removal-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(plain(itemNamed(window->contentItem(), u"device-removal-title"_s)));

    // « Qui lit ? » is the screen every profile sees, a child's included: the name a
    // reader gave itself must not draw there, nor in any window that says it.
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(whoReads);
    QQuickItem *tile = itemNamed(whoReads, u"who-reads-name-r"_s);
    QVERIFY(plain(tile));
    QCOMPARE(tile->property("text").toString(), marked);
    const std::pair<QString, QString> sayings[] = {
        {u"code-dialog-body"_s, u"code-title"_s},
        {u"profile-removal-body"_s, u"profile-removal-title"_s},
        {u"profile-removal-commands"_s, u"profile-removal-confirm-text"_s},
        {u"profile-dialog-body"_s, u"profile-title"_s},
        {u"profile-dialog-body"_s, u"profile-manages"_s},
        {u"profile-dialog-body"_s, u"profile-code-hint"_s},
        {u"profile-dialog-commands"_s, u"profile-confirm-text"_s},
    };
    for (const auto &[body, name] : sayings) {
        auto *holder = window->findChild<QQuickItem *>(body);
        QVERIFY2(holder, qPrintable(body));
        QVERIFY2(plain(itemNamed(holder, name)), qPrintable(name));
    }
}


/// The principal changing a reader sends its kind and what goes with it: the rights for a
/// reader, the age for a restricted profile — never both.
void CrossesTheSeam::editing_a_profile_sends_its_kind_and_its_rights_or_its_age()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, true, u"restricted"_s);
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
    const QVariantMap reader = aListedProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s);
    QQuickItem *dialog = profileDialogFor(window, u"edit"_s, reader);
    QVERIFY(dialog);
    QCOMPARE(textNamed(dialog, u"profile-title"_s), Words::editProfile(u"Lecteur"_s));
    QCOMPARE(textNamed(window->contentItem(), u"profile-confirm-text"_s), Words::saveProfile());
    // Its own colour stays its own to keep.
    QVERIFY(itemNamed(dialog, u"profile-colour-corail"_s)->isEnabled());
    clickOn(window, itemNamed(dialog, u"profile-may-import"_s));
    pretend.heard.clear();
    clickOn(window, itemNamed(window->contentItem(), u"profile-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    QJsonObject sent = bodySent(pretend.heard, "PATCH /profiles/r ");
    QCOMPARE(sent.value(u"kind"_s).toString(), u"reader"_s);
    QCOMPARE(sent.value(u"rights"_s).toObject(),
             (QJsonObject{{u"import"_s, true}, {u"edit"_s, false}, {u"delete"_s, false}}));
    QVERIFY(!sent.contains(u"maxAge"_s));

    dialog = profileDialogFor(window, u"edit"_s, reader);
    QVERIFY(dialog);
    clickOn(window, itemNamed(dialog, u"profile-kind-lock"_s));
    QTRY_VERIFY(shownNamed(dialog, u"profile-born-month"_s));
    QVERIFY(laidOut(window));
    // A code exists: restricting asks for none.
    QVERIFY(hiddenNamed(dialog, u"profile-code"_s));
    clickOn(window, itemNamed(dialog, u"profile-born-month"_s));
    typeInto(window, u"01"_s);
    clickOn(window, itemNamed(dialog, u"profile-born-year"_s));
    const int nineYearsAgo = QDate::currentDate().year() - 9;
    typeInto(window, QString::number(nineYearsAgo));
    pretend.heard.clear();
    clickOn(window, itemNamed(window->contentItem(), u"profile-confirm"_s));
    QTRY_VERIFY(!dialog->isVisible());
    sent = bodySent(pretend.heard, "PATCH /profiles/r ");
    QCOMPARE(sent.value(u"kind"_s).toString(), u"restricted"_s);
    QCOMPARE(sent.value(u"born"_s).toString(), u"%1-01"_s.arg(nineYearsAgo));
    QVERIFY(!sent.contains(u"rights"_s));
}


/// The code is required from the first restricted profile, made or turned: restricting a
/// reader when there is no code makes it in the same window, before the change.
void CrossesTheSeam::restricting_a_reader_with_no_code_makes_the_code_first()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray set = aReply(204, QByteArrayLiteral("application/json"), {});
    const QByteArray recovery = aReply(
        200, QByteArrayLiteral("application/json"),
        QByteArrayLiteral(R"({"recoveryCode":"K7QM-2XWD-HP9T-C4VN"})"));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        if (request.startsWith("POST /profiles/code/recovery "))
            return recovery;
        return request.startsWith("PUT /profiles/code ") ? set : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFor(
        window, u"edit"_s, aListedProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s));
    QVERIFY(dialog);
    QVERIFY(hiddenNamed(dialog, u"profile-code"_s));
    clickOn(window, itemNamed(dialog, u"profile-kind-lock"_s));
    QTRY_VERIFY(shownNamed(dialog, u"profile-code"_s));
    QVERIFY(laidOut(window));
    QQuickItem *confirm = itemNamed(window->contentItem(), u"profile-confirm"_s);
    // A restricted profile is given its birth month first.
    clickOn(window, itemNamed(dialog, u"profile-born-month"_s));
    typeInto(window, u"01"_s);
    clickOn(window, itemNamed(dialog, u"profile-born-year"_s));
    typeInto(window, QString::number(QDate::currentDate().year() - 9));
    clickOn(window, itemNamed(dialog, u"profile-code"_s));
    typeInto(window, u"1234"_s);
    // Half a code is not a code.
    QVERIFY(!confirm->property("ready").toBool());
    clickOn(window, itemNamed(dialog, u"profile-code-again"_s));
    typeInto(window, u"1234"_s);
    QVERIFY(confirm->property("ready").toBool());
    pretend.heard.clear();
    clickOn(window, confirm);
    QTRY_VERIFY(!dialog->isVisible());
    const qsizetype code = pretend.heard.indexOf("PUT /profiles/code ");
    const qsizetype change = pretend.heard.indexOf("PATCH /profiles/r ");
    QVERIFY(code >= 0);
    QVERIFY(change > code);
    const QJsonObject made = bodySent(pretend.heard, "PUT /profiles/code ");
    QCOMPARE(made, (QJsonObject{{u"code"_s, u"1234"_s}, {u"codeAgain"_s, u"1234"_s},
                                {u"scope"_s, u"restricted"_s}}));
    QCOMPARE(bodySent(pretend.heard, "PATCH /profiles/r ").value(u"kind"_s).toString(),
             u"restricted"_s);

    // The recovery code comes up as the window closes, and keeps the keys on its one
    // button: the window closing under it must not hand them back to what opened it.
    auto *recoveryBody = window->findChild<QQuickItem *>(u"recovery-dialog-body"_s);
    QVERIFY(recoveryBody);
    QTRY_VERIFY(recoveryBody->isVisible());
    QTest::qWait(100);
    QCOMPARE(focusedName(window), u"recovery-noted"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!recoveryBody->isVisible());
}


/// The principal's own window sends the change of name first, then the code with what it
/// is for — one after the other, so that a refusal of the first is not lost.
void CrossesTheSeam::saving_your_own_profile_sends_the_change_then_the_code()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        true, u"restricted"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray set = aReply(204, QByteArrayLiteral("application/json"), {});
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("PUT /profiles/code ") ? set : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFor(
        window, u"self"_s,
        aListedProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true));
    QVERIFY(dialog);
    typeInto(window, u"e"_s);
    QQuickItem *confirm = itemNamed(window->contentItem(), u"profile-confirm"_s);
    QVERIFY(confirm->property("ready").toBool());
    // A code typed once, even where none is needed, is half a code.
    clickOn(window, itemNamed(dialog, u"profile-code"_s));
    typeInto(window, u"abcd"_s);
    QVERIFY(!confirm->property("ready").toBool());
    // Changing what the code is for means typing it again.
    clickOn(window, itemNamed(dialog, u"profile-code-scope-crown"_s));
    QTRY_VERIFY(!confirm->property("ready").toBool());
    clickOn(window, itemNamed(dialog, u"profile-code-again"_s));
    typeInto(window, u"abcd"_s);
    // Replacing a code that stands means proving one holds it.
    QVERIFY(!confirm->property("ready").toBool());
    QVERIFY(laidOut(window));
    clickOn(window, itemNamed(dialog, u"profile-code-current"_s));
    // Under four characters it cannot be a code, and nothing is sent for it.
    typeInto(window, u"vie"_s);
    QVERIFY(!confirm->property("ready").toBool());
    typeInto(window, u"ux"_s);
    QTRY_VERIFY(confirm->property("ready").toBool());
    pretend.heard.clear();
    clickOn(window, confirm);
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(pretend.heard.contains("\"currentCode\":\"vieux\""));
    const qsizetype change = pretend.heard.indexOf("PATCH /profiles/p ");
    const qsizetype code = pretend.heard.indexOf("PUT /profiles/code ");
    QVERIFY(change >= 0);
    QVERIFY(code > change);
    QCOMPARE(bodySent(pretend.heard, "PATCH /profiles/p ").value(u"name"_s).toString(),
             u"Principale"_s);
    QCOMPARE(bodySent(pretend.heard, "PUT /profiles/code ").value(u"scope"_s).toString(),
             u"everything"_s);
}


/// With no restricted profile, the code can go: the switch off sends the removal, and
/// nothing else when nothing else changed.
void CrossesTheSeam::turning_the_code_off_removes_it()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        true, u"restricted"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray gone = aReply(204, QByteArrayLiteral("application/json"), {});
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("DELETE ") ? gone : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFor(
        window, u"self"_s,
        aListedProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true));
    QVERIFY(dialog);
    QQuickItem *lever = itemNamed(dialog, u"profile-code-switch"_s);
    QVERIFY(lever->isEnabled());
    QCOMPARE(textNamed(dialog, u"profile-code-hint"_s), Words::codeHintFree());
    clickOn(window, lever);
    QTRY_VERIFY(!lever->property("on").toBool());
    QVERIFY(laidOut(window));
    // Removing a code asks for the code, as changing it does.
    QQuickItem *confirm = itemNamed(window->contentItem(), u"profile-confirm"_s);
    QVERIFY(!confirm->property("ready").toBool());
    clickOn(window, itemNamed(dialog, u"profile-code-current"_s));
    typeInto(window, u"vieux"_s);
    QVERIFY(confirm->property("ready").toBool());
    pretend.heard.clear();
    clickOn(window, confirm);
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(pretend.heard.contains("DELETE /profiles/code "));
    QVERIFY(pretend.heard.contains("\"currentCode\":\"vieux\""));
    QVERIFY(!pretend.heard.contains("PATCH "));
}


/// A refused deletion says why where it was asked, and the profile stays.
void CrossesTheSeam::a_refused_deletion_is_said_in_its_window()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray refused = aReply(409, QByteArrayLiteral("application/json"),
                                      QByteArrayLiteral(R"({"error":"refused"})"));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("DELETE ") ? refused : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QVERIFY(QMetaObject::invokeMethod(
        window, "removeProfile",
        Q_ARG(QVariant, aListedProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s))));
    auto *dialog = window->findChild<QQuickItem *>(u"profile-removal-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(laidOut(window));
    QVERIFY(hiddenNamed(dialog, u"profile-removal-trouble"_s));
    clickOn(window, itemNamed(window->contentItem(), u"profile-removal-confirm"_s));
    QTRY_VERIFY(shownNamed(dialog, u"profile-removal-trouble"_s));
    QVERIFY(!textNamed(dialog, u"profile-removal-trouble"_s).isEmpty());
    QVERIFY(dialog->isVisible());
}


/// Every control of the settings is a stop for Tab and for the arrows, and past either end
/// the keys go to the bar and come back. None was: from the first tab, Tab and Down stayed
/// on it, and nothing under the tabs — a pencil, a box, the way to add a profile — could
/// be reached without the mouse.
void CrossesTheSeam::the_keys_reach_every_control_of_the_settings_and_go_round_through_the_bar()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"sauge"_s, u"reader"_s)},
        u"p"_s, true, u"restricted"_s);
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
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"rights-r-erase"_s));
    QVariant took;
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    // The way back leads the page's strip, before the tabs.
    QCOMPARE(focusedName(window), u"back-button"_s);

    QStringList walked;
    for (int i = 0; i < 60 && keysWithin(window, view); ++i) {
        walked << focusedName(window);
        QTest::keyClick(window, Qt::Key_Tab);
    }
    for (const QString &stop :
         {u"back-button"_s, u"settings-tab-general"_s, u"settings-tab-profiles"_s, u"settings-tab-devices"_s,
          u"settings-tab-about"_s, u"profile-row-p-edit"_s, u"profile-row-r-edit"_s,
          u"profile-row-r-remove"_s, u"profiles-add"_s, u"rights-r-import"_s,
          u"rights-r-edit"_s, u"rights-r-erase"_s, u"recovery-current"_s})
        QVERIFY2(walked.contains(stop), qPrintable(walked.join(u" → "_s)));
    // Out of the screen and into the bar, which hands the keys back.
    QVERIFY2(!keysWithin(window, view), qPrintable(walked.join(u" → "_s)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"back-button"_s, 10));

    // The arrows walk the same chain, and Up before the first stop leaves for the bar, by
    // its last: the square.
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(focusedName(window), u"settings-tab-general"_s);
    QTest::keyClick(window, Qt::Key_Up);
    QCOMPARE(focusedName(window), u"back-button"_s);
    QTest::keyClick(window, Qt::Key_Up);
    QCOMPARE(focusedName(window), u"profile-square"_s);

    // Enter shows the tab it is on, and the list of keys there says where they stop.
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"settings-tab-about"_s));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(view, u"shortcuts-scope"_s));
    QCOMPARE(textNamed(view, u"shortcuts-scope"_s), Words::appShortcutsScope());
}


/// The pencil of a profile, pressed from the keyboard, opens its window on the name; every
/// control of it is walked by Tab and the arrows without leaving it, « / » types nothing
/// behind it, and Escape puts the keys back on the pencil. They went to the page instead,
/// and « / » on a button of the window put them in the search field behind it, where
/// Escape could no longer close the window.
void CrossesTheSeam::a_pencil_pressed_from_the_keyboard_opens_the_window_and_escape_comes_back_to_it()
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
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    auto *dialog = window->findChild<QQuickItem *>(u"profile-dialog-body"_s);
    auto *searchField = window->findChild<QQuickItem *>(u"search-field"_s);
    QVERIFY(dialog);
    QVERIFY(searchField);
    QTRY_VERIFY(shownNamed(view, u"profile-row-r-edit"_s));
    QVariant took;
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-row-r-edit"_s));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-name"_s);

    // The window is its words and its commands, which stand beside each other.
    QQuickItem *commands = window->findChild<QQuickItem *>(u"profile-dialog-commands"_s);
    QVERIFY(commands);
    QQuickItem *whole = commands->parentItem();

    QStringList walked;
    for (int i = 0; i < 14; ++i) {
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY2(keysWithin(window, whole), qPrintable(walked.join(u" → "_s)));
        walked << focusedName(window);
    }
    for (const QString &stop :
         {u"profile-colour-sauge"_s, u"profile-kind-book"_s,
          u"profile-may-import"_s, u"profile-may-edit"_s, u"profile-may-erase"_s,
          u"profile-cancel"_s, u"profile-confirm"_s, u"profile-name"_s})
        QVERIFY2(walked.contains(stop), qPrintable(walked.join(u" → "_s)));

    // Down goes on as Tab does, down the two rows of colours and out of them onto the kind
    // chosen. The two kinds
    // are one stop, as the colours are, and Right and Left walk them and choose: each was
    // a stop of its own, and Tab went through both to reach the rights under them.
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-colour-sauge"_s));
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(focusedName(window), u"profile-colour-violet"_s);
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(focusedName(window), u"profile-kind-book"_s);
    QTest::keyClick(window, Qt::Key_Right);
    QCOMPARE(focusedName(window), u"profile-kind-lock"_s);
    QTest::keyClick(window, Qt::Key_Left);
    QCOMPARE(focusedName(window), u"profile-kind-book"_s);

    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-cancel"_s));
    QTest::keyClick(window, Qt::Key_Slash);
    QTest::qWait(50);
    QVERIFY(!searchField->hasActiveFocus());
    QCOMPARE(focusedName(window), u"profile-cancel"_s);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-row-r-edit"_s);
    QVERIFY(window->findChild<QQuickItem *>(u"settings-view"_s));
}


/// Your own profile, with the code: switched off from the keyboard, the window asks for the
/// current code, Tab reaches its field, and Enter there does nothing until it is typed.
void CrossesTheSeam::taking_the_code_off_waits_in_the_window_for_the_current_one()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"sauge"_s, u"reader"_s)},
        u"p"_s, true, u"everything"_s);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    const QByteArray gone = aReply(204, QByteArrayLiteral("application/json"), {});
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("DELETE ") ? gone : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *dialog = profileDialogFor(
        window, u"self"_s,
        aListedProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true));
    QVERIFY(dialog);
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-code-switch"_s));
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(shownNamed(dialog, u"profile-code-current"_s));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-code-current"_s));

    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(100);
    QVERIFY(dialog->isVisible());
    QVERIFY(!pretend.heard.contains("DELETE "));

    typeInto(window, u"1234"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains("DELETE /profiles/code "));
    QCOMPARE(bodySent(pretend.heard, "DELETE /profiles/code ")
                 .value(u"currentCode"_s).toString(),
             u"1234"_s);
}


/// « Code oublié ? » pressed from the keyboard puts the keys on the recovery code. It hid
/// itself with the focus on it, and the focus went nowhere: the first thing typed was lost.
void CrossesTheSeam::a_forgotten_code_asked_from_the_keyboard_lands_on_the_recovery_code()
{
    const QByteArray seat = aRestrictedSeat();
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
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    auto *square = window->findChild<QQuickItem *>(u"profile-square"_s);
    QVERIFY(whoReads);
    QVERIFY(square);
    QTRY_VERIFY(square->isVisible()
                && square->mapToScene(QPointF(0, 0)).x() > window->width() / 2);
    clickOn(window, square);
    QTRY_VERIFY(whoReads->isVisible());
    QVERIFY(laidOut(window));
    // To the principal's tile from the keyboard, and the code asked there.
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"who-reads-tile-p"_s));
    QTest::keyClick(window, Qt::Key_Return);
    auto *dialog = window->findChild<QQuickItem *>(u"code-dialog-body"_s);
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QCOMPARE(focusedName(window), u"code-field"_s);

    QVERIFY(pressUntil(window, Qt::Key_Tab, u"code-forgot"_s));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(focusedName(window), u"code-recovery-field"_s);
    QStringList walked;
    for (int i = 0; i < 6; ++i) {
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY(keysWithin(window, dialog));
        walked << focusedName(window);
    }
    // The command that makes a new recovery code is a stop, so that it can be copied
    // without the mouse.
    QCOMPARE(walked, QStringList({u"code-new-field"_s, u"code-new-again-field"_s,
                                  u"code-command"_s, u"code-back"_s, u"code-replace"_s,
                                  u"code-recovery-field"_s}));

    // Escape closes the window and leaves the profile where it was, its tile in hand.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->isVisible());
    QVERIFY(whoReads->isVisible());
    QTRY_COMPARE(focusedName(window), u"who-reads-tile-p"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(whoReads->isVisible());
}


/// The recovery code is shown once, and its window opens on the one button that closes it:
/// with the focus nowhere, Enter did nothing, and Escape rightly does nothing either.
void CrossesTheSeam::the_recovery_code_window_opens_on_the_button_that_closes_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *recovery = window->findChild<QObject *>(u"recovery-dialog"_s);
    auto *body = window->findChild<QQuickItem *>(u"recovery-dialog-body"_s);
    QVERIFY(recovery);
    QVERIFY(body);
    QVERIFY(QMetaObject::invokeMethod(recovery, "show", Q_ARG(QVariant, u"ABCD-EFGH"_s)));
    QTRY_VERIFY(body->isVisible());
    QTRY_COMPARE(focusedName(window), u"recovery-noted"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(body->isVisible());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!body->isVisible());
}


/// Removing a profile or a device, unlinking, linking another: each window opens on the
/// way that loses nothing, which Tab reaches — « Annuler » was out of the keys' reach
/// altogether, and the window opened on nothing. Enter there cancels and sends nothing.
void CrossesTheSeam::the_confirmations_open_on_the_way_that_loses_nothing()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"sauge"_s, u"reader"_s)},
        u"p"_s, true);
    const QByteArray devices = aReply(
        200, QByteArrayLiteral("application/json"),
        QJsonDocument(QJsonObject{
                          {u"devices"_s,
                           QJsonArray{QJsonObject{{u"id"_s, u"d1"_s},
                                                  {u"name"_s, u"Ordinateur"_s},
                                                  {u"profile"_s, u"p"_s},
                                                  {u"kept"_s, true},
                                                  {u"here"_s, true}},
                                      QJsonObject{{u"id"_s, u"d2"_s},
                                                  {u"name"_s, u"Tablette"_s},
                                                  {u"profile"_s, u"p"_s},
                                                  {u"kept"_s, true},
                                                  {u"here"_s, false}}}}})
            .toJson(QJsonDocument::Compact));
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        if (request.startsWith("GET /profiles "))
            return seat;
        return request.startsWith("GET /devices ") ? devices : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QVariant took;

    // A profile, by its bin.
    QQuickItem *view = settingsOn(engine, window, u"profiles"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"profile-row-r-remove"_s));
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"profile-row-r-remove"_s));
    QTest::keyClick(window, Qt::Key_Return);
    auto *removal = window->findChild<QQuickItem *>(u"profile-removal-body"_s);
    QVERIFY(removal);
    QTRY_VERIFY(removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-removal-cancel"_s);
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(focusedName(window), u"profile-removal-confirm"_s);
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(focusedName(window), u"profile-removal-cancel"_s);
    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-row-r-remove"_s);
    QVERIFY(!pretend.heard.contains("DELETE "));
    // Opened again, it opens on the same way and not on the button it was left on: a
    // window is a scope, which gives the keys back to what last held them.
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-removal-cancel"_s);
    QTest::keyClick(window, Qt::Key_Tab);
    QCOMPARE(focusedName(window), u"profile-removal-confirm"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-row-r-remove"_s);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-removal-cancel"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!removal->isVisible());
    QTRY_COMPARE(focusedName(window), u"profile-row-r-remove"_s);
    QVERIFY(!pretend.heard.contains("DELETE "));

    // A device, by its bin, from the tab the keys reach.
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"settings-tab-devices"_s));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(view, u"device-row-d2-remove"_s));
    // The choice of what opens here is one stop, on the answer it holds.
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"opening-bookmark"_s));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"device-row-d2-choose"_s));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"device-row-d2-remove"_s));
    QTest::keyClick(window, Qt::Key_Return);
    auto *device = window->findChild<QQuickItem *>(u"device-removal-body"_s);
    QVERIFY(device);
    QTRY_VERIFY(device->isVisible());
    QTRY_COMPARE(focusedName(window), u"device-removal-cancel"_s);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!device->isVisible());
    QTRY_COMPARE(focusedName(window), u"device-row-d2-remove"_s);

    // Unlinking and linking another, whichever button opened them.
    for (const auto &[popup, first] :
         {std::pair{u"unlink-dialog"_s, u"unlink-cancel"_s},
          std::pair{u"relay-dialog"_s, u"relay-close"_s}}) {
        auto *one = window->findChild<QObject *>(popup);
        QVERIFY2(one, qPrintable(popup));
        QVERIFY(QMetaObject::invokeMethod(one, "open"));
        QTRY_VERIFY(one->property("opened").toBool());
        QTRY_COMPARE(focusedName(window), first);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!one->property("visible").toBool());
    }
    QVERIFY(!pretend.heard.contains("DELETE "));
}


/// The name of this device, changed from the keyboard: Enter on the pencil opens the field,
/// Left stays in it, and Escape leaves the name as it was — and leaves nothing else. It
/// left the settings, the window's « back » taking the key before the field could.
void CrossesTheSeam::escape_in_a_field_of_the_settings_puts_the_field_away_and_stays()
{
    const QByteArray seat = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true)}, u"p"_s,
        true);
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
    QQuickItem *view = settingsOn(engine, window, u"devices"_s);
    QVERIFY(view);
    QVariant took;
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"bond-rename"_s));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(focusedName(window), u"bond-rename-field"_s);
    typeInto(window, u"x"_s);
    QTest::keyClick(window, Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Left);
    QCOMPARE(focusedName(window), u"bond-rename-field"_s);

    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(hiddenNamed(view, u"bond-rename-field"_s));
    QCOMPARE(window->findChild<QQuickItem *>(u"settings-view"_s), view);
    QCOMPARE(focusedName(window), u"bond-rename"_s);
    QTest::qWait(100);
    QVERIFY(!pretend.heard.contains("PATCH /device "));
}


/// The corner the bubbles come out of, chosen with the keys: the picture was the one
/// setting of its tab that Tab went past. Then six stops, each ringed over its neighbours,
/// the ring on one zone while another was lit (25/10/2026): one stop now, the
/// picture, ringed round its edge, and the arrows move the bubbles inside it, as in any
/// group of radio buttons — and out of it past its edge.
void CrossesTheSeam::the_corner_of_the_bubbles_is_chosen_from_the_keyboard()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    QQuickItem *view = settingsOn(engine, window, u"notifications"_s);
    QVERIFY(view);
    QTRY_VERIFY(shownNamed(view, u"bubble-corner"_s));
    preferences->putBubbles(static_cast<Preferences::Corner>(5));
    QTRY_COMPARE(preferences->property("corner").toInt(), 5);
    QVariant took;
    QVERIFY(QMetaObject::invokeMethod(view, "takeFocus", Q_RETURN_ARG(QVariant, took),
                                      Q_ARG(QVariant, true)));
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"bubble-corner"_s));
    // No zone is a stop of its own.
    for (int zone = 0; zone < 6; ++zone) {
        QQuickItem *one = itemNamed(view, u"bubble-corner-zone-%1"_s.arg(zone));
        QVERIFY(one);
        QVERIFY(!one->activeFocusOnTab());
    }
    QVERIFY(shownNamed(view, u"bubble-corner-focus"_s));

    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(preferences->property("corner").toInt(), 4);
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_COMPARE(preferences->property("corner").toInt(), 1);
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(preferences->property("corner").toInt(), 0);
    QCOMPARE(focusedName(window), u"bubble-corner"_s);
    // Past the edge the keys leave the picture, and the corner stays.
    QTest::keyClick(window, Qt::Key_Left);
    QVERIFY(focusedName(window) != u"bubble-corner"_s);
    QCOMPARE(preferences->property("corner").toInt(), 0);
}


/// « Qui lit ? » opens on the profile reading now, and the arrows go from tile to tile as
/// Tab does. It opened on nothing, and the arrows did nothing at all there.
void CrossesTheSeam::who_reads_opens_on_the_profile_reading_and_the_arrows_walk_its_tiles()
{
    const QByteArray seating = aSeating(
        {aProfile(u"p"_s, u"Principal"_s, u"emeraude"_s, u"principal"_s, true),
         aProfile(u"r"_s, u"Lecteur"_s, u"corail"_s, u"reader"_s)},
        u"p"_s, false);
    const QByteArray empty =
        aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [=](const QByteArray &request) {
        return request.startsWith("GET /profiles ") ? seating : empty;
    };
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *whoReads = window->findChild<QQuickItem *>(u"who-reads"_s);
    QVERIFY(whoReads);
    QTRY_VERIFY(whoReads->isVisible());
    QTRY_COMPARE(focusedName(window), u"who-reads-tile-p"_s);
    QTest::keyClick(window, Qt::Key_Right);
    QCOMPARE(focusedName(window), u"who-reads-tile-r"_s);
    QTest::keyClick(window, Qt::Key_Left);
    QCOMPARE(focusedName(window), u"who-reads-tile-p"_s);
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(focusedName(window), u"who-reads-tile-r"_s);

    pretend.heard.clear();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(pretend.heard.contains("PUT /profiles/active"));
}


/// The import window opens on its first way in, Tab walks every control of it without
/// leaving it, and Escape puts the keys back where they were. The pickers, the box and
/// the cross were out of reach, and the window opened on nothing.
void CrossesTheSeam::the_import_window_opens_on_its_first_way_in_and_tab_walks_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    auto *popup = window->findChild<QObject *>(u"import-dialog"_s);
    QVERIFY(popup);
    QVERIFY(QMetaObject::invokeMethod(popup, "show"));
    QTRY_VERIFY(popup->property("opened").toBool());
    QTRY_COMPARE(focusedName(window), u"import-choose-files"_s);
    auto *body = qvariant_cast<QQuickItem *>(popup->property("contentItem"));
    QVERIFY(body);

    QStringList walked;
    for (int i = 0; i < 6; ++i) {
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY2(keysWithin(window, body), qPrintable(walked.join(u" → "_s)));
        walked << focusedName(window);
    }
    for (const QString &stop : {u"import-choose-folder"_s, u"import-verify"_s,
                                u"import-back"_s, u"import-close"_s})
        QVERIFY2(walked.contains(stop), qPrintable(walked.join(u" → "_s)));

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(!keysWithin(window, body));
}
