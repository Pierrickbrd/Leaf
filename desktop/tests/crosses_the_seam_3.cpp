#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;


/// Enter on the end card is its button: what follows opens, as a turn forward would.
void CrossesTheSeam::enter_on_the_end_card_opens_what_follows()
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
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QVERIFY(raiseTheEndCard(window, view, reader));
    QTRY_VERIFY(!reader->next().isEmpty());

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
    QVERIFY(!reader->atTheEnd());
}


/// The back button on the first page opens the volume before, at its last page, and in
/// the first volume of the series going back does nothing. Tried by hand on 22/10/2026,
/// the button did nothing on a first page.
void CrossesTheSeam::back_from_the_first_page_opens_the_volume_before_at_its_end()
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
    QCOMPARE(reader->firstPage(), 0);

    QQuickItem *back = barsCalled(window, view, u"reader-page-backward"_s);
    QVERIFY(back);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(back));
    QTRY_COMPARE(reader->entryId(), u"e11"_s);
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 30);
    QCOMPARE(reader->firstPage(), 29);
    QQuickItem *last = nullptr;
    QTRY_VERIFY((last = itemNamed(view, u"reader-page-29"_s)) && last->isVisible());

    // Tome 11 is the first: back from its first page stays there. In a manga, back is
    // the arrow on the right.
    reader->goToPage(0);
    QTRY_VERIFY(!reader->next().isEmpty());
    window->requestActivate();
    QVERIFY(QTest::qWaitFor([&] { return window->isActive() && view->hasActiveFocus(); }));
    QTest::keyClick(window, Qt::Key_Right);
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(reader->entryId(), u"e11"_s);
    QCOMPARE(reader->firstPage(), 0);
    QVERIFY(!reader->loading());
}


void CrossesTheSeam::escape_closes_the_card_and_stays_on_the_last_page()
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
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!card->isVisible());
    QTest::qWait(50);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);
    QCOMPARE(reader->entryId(), u"e12"_s);
    QCOMPARE(reader->firstPage(), 189);

    // And the next Escape leaves the reader, as it always did.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// Nothing follows: the card says so and keeps the one way out, back to the series.
void CrossesTheSeam::the_last_volume_offers_only_the_way_back()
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
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);

    QTRY_COMPARE(textNamed(card, u"reader-end-done"_s),
                 u"Tome 12 terminé"_s + QChar(0x00A0) + u"· dernier tome de la série"_s);
    QVERIFY(!itemNamed(card, u"reader-end-go"_s)->isVisible());
    QVERIFY(!itemNamed(card, u"reader-end-stay"_s)->isVisible());
    QVERIFY(!itemNamed(card, u"reader-end-title"_s)->isVisible());
    QQuickItem *back = itemNamed(card, u"reader-end-back"_s);
    QVERIFY(back->isVisible());

    // A turn forward has nothing to open, and the card stays.
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QVERIFY(reader->atTheEnd());
    QCOMPARE(reader->entryId(), u"e12"_s);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(back));
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// A webtoon is scrolled and not turned, yet its last chapter ends like any book: forward
/// at the bottom of the strip raises the card instead of scrolling a strip that has no
/// more to give — and not the offer, which has nothing to offer.
void CrossesTheSeam::the_bottom_of_a_last_webtoon_chapter_raises_the_card_on_the_next_forward()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(strip->property("atYEnd").toBool());
    QTRY_COMPARE(reader->firstPage(), 189);
    QVERIFY(!reader->atTheEnd());
    QQuickItem *card = itemNamed(view, u"reader-end"_s);
    QVERIFY(card);
    QVERIFY(!card->isVisible());

    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(reader->atTheEnd());
    QTRY_VERIFY(card->isVisible());
    QVERIFY(!itemNamed(view, u"reader-next-offer"_s)->isVisible());
}


/// A turn back with the card up puts it away in a book, on the same page.
void CrossesTheSeam::turning_back_closes_the_card_in_a_book()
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
    QTest::keyClick(window, Qt::Key_Space, Qt::ShiftModifier);
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(reader->firstPage(), 189);
    QCOMPARE(reader->entryId(), u"e12"_s);
}


/// And in a webtoon, whose turn back used to scroll the strip and leave the card up. The
/// last chapter: before one that has a next, the card never comes.
void CrossesTheSeam::turning_back_closes_the_card_in_a_webtoon()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(strip->property("atYEnd").toBool());
    QTRY_COMPARE(reader->firstPage(), 189);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(reader->atTheEnd());
    QQuickItem *card = itemNamed(view, u"reader-end"_s);
    QTRY_VERIFY(card->isVisible());

    QTest::keyClick(window, Qt::Key_Space, Qt::ShiftModifier);
    QTRY_VERIFY(!card->isVisible());
    QVERIFY(strip->property("atYEnd").toBool());
    QCOMPARE(reader->firstPage(), 189);
}


/// While the rest of the series has not answered, nothing is known of what follows: the
/// card says the volume is finished, never that it is the last, and offers no button.
void CrossesTheSeam::the_card_does_not_claim_the_last_volume_while_the_way_on_is_out()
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
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    pretend.holdBack = [](const QByteArray &request) {
        return request.startsWith("GET /series/s1/entries");
    };
    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);
    QCOMPARE(textNamed(card, u"reader-end-done"_s), u"Tome 12 terminé"_s);
    QVERIFY(!itemNamed(card, u"reader-end-go"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-back"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-stay"_s)->isVisible());

    pretend.holdBack = nullptr;
    pretend.release();
    QTRY_VERIFY(itemNamed(card, u"reader-end-go"_s)->isVisible());
}


/// A way on that failed is not « nothing follows »: the card does not say last volume, and
/// the next turn asks again, then the card offers the volume and the one after opens it.
void CrossesTheSeam::a_failed_way_on_is_asked_again_by_the_next_turn()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    extras.entriesFail = true;
    // The rest of the series asked near the end of the volume, which is the reader's way
    // on: the series page under the reader asks for the same list, at page 46.
    Reader *reader = nullptr;
    int wayOnAsked = 0;
    pretend.answerFor = [&extras, &reader, &wayOnAsked](const QByteArray &request) {
        if (request.startsWith("GET /series/s1/entries ") && reader
            && reader->firstPage() > 180)
            ++wayOnAsked;
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);
    // A turn asks again only once the refusal before it has landed, so the turns go on
    // until the server hears the question that many times. A fixed wait in place of this
    // was a guess at how long a refusal takes to come back, and a loaded machine guessed
    // longer.
    const auto askedAgain = [&](int times) {
        if (wayOnAsked >= times)
            return true;
        QTest::keyClick(window, Qt::Key_Space);
        return false;
    };
    QTRY_VERIFY(askedAgain(2));
    QCOMPARE(textNamed(card, u"reader-end-done"_s), u"Tome 12 terminé"_s);
    QVERIFY(!itemNamed(card, u"reader-end-go"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-back"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-stay"_s)->isVisible());

    extras.entriesFail = false;
    QTRY_VERIFY(askedAgain(3));
    QTRY_VERIFY(itemNamed(card, u"reader-end-go"_s)->isVisible());
    QVERIFY(card->isVisible());
    QCOMPARE(reader->entryId(), u"e12"_s);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
}


/// What follows may be a chapter, and the button says so.
void CrossesTheSeam::the_card_offers_a_chapter_as_a_chapter()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followedByChapter = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QTRY_COMPARE(itemNamed(card, u"reader-end-go"_s)->property("label").toString(),
                 u"Lire le chapitre 108"_s);
}


/// The bars a volume opens with leave on the first turn, without waiting their three
/// seconds — and come back with the next volume opened.
void CrossesTheSeam::the_bars_a_volume_opens_with_leave_on_the_first_turn()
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
    QObject *welcome = view->findChild<QObject *>(u"reader-welcome"_s);
    QVERIFY(welcome);
    QVERIFY(view->property("barsShown").toBool());
    QVERIFY(welcome->property("running").toBool());
    window->requestActivate();
    QVERIFY(QTest::qWaitFor([&] { return window->isActive() && view->hasActiveFocus(); }));

    const int before = reader->display();
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(reader->display(), before + 1);
    QVERIFY(!view->property("barsShown").toBool());
    QVERIFY(!welcome->property("running").toBool());

    // Opened again, the volume comes with its bars.
    reader->open(u"s1"_s, u"e12"_s);
    QTRY_VERIFY(!reader->loading());
    QTRY_VERIFY(view->property("barsShown").toBool());
    QVERIFY(welcome->property("running").toBool());
}


/// The dock, the bar and what the reader says in place of a book follow the window: tried
/// by hand on 22/10/2026 in full screen on a window of 1920, the dock was a strip of specks
/// at the foot of the page at its drawn size; on a small window its words kept that size
/// over a page that had shrunk.
void CrossesTheSeam::the_dock_follows_the_window_both_ways()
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
    QQuickItem *forward = barsCalled(window, view, u"reader-page-forward"_s);
    QVERIFY(forward);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QQuickItem *number = itemNamed(view, u"reader-page-number"_s);
    QQuickItem *title = itemNamed(view, u"reader-title"_s);
    // What went wrong instead of the book, said where the bar and the dock are.
    QQuickItem *trouble = itemNamed(view, u"reader-trouble"_s);
    QVERIFY(number && title && trouble);
    const auto letters = [](QQuickItem *text) {
        return text->property("font").value<QFont>().pixelSize();
    };

    // Drawn for 1280, and exactly as drawn there.
    window->resize(1280, 800);
    QTRY_COMPARE(view->width(), 1280.0);
    QTRY_COMPARE(forward->width(), 26.0);
    QCOMPARE(bar->height(), 58.0);
    QCOMPARE(letters(number), 13);
    QCOMPARE(letters(title), 19);
    QCOMPARE(letters(trouble), 15);
    const qreal tall = dock->height();

    // Half as large again at 2560, and still inside the window, centred; its words at
    // their drawn size, which on 23/10/2026 at 1920 had grown with the rest and read too
    // big, and its glyphs at half the rate.
    window->resize(2560, 1440);
    QTRY_COMPARE(view->width(), 2560.0);
    QTRY_COMPARE(forward->width(), 39.0);
    QCOMPARE(forward->property("side").toInt(), 25);
    QCOMPARE(bar->height(), 87.0);
    QVERIFY(dock->height() >= tall * 1.2);
    QCOMPARE(letters(number), 13);
    QCOMPARE(letters(title), 19);
    QCOMPARE(letters(trouble), 15);
    QVERIFY(dock->width() <= view->width());
    QVERIFY(qAbs(dock->x() + dock->width() / 2 - view->width() / 2) <= 1);

    // Smaller on a small window, 0.85 at 900 and no further, and its words with it down
    // to their floors: a caption to 11, the title to 15, what is read to 13.
    window->resize(900, 700);
    QTRY_COMPARE(view->width(), 900.0);
    QTRY_COMPARE(forward->width(), 22.0);
    QCOMPARE(bar->height(), 49.0);
    QCOMPARE(letters(number), 11);
    QCOMPARE(letters(title), 15);
    QCOMPARE(letters(trouble), 13);
    QVERIFY(dock->width() <= view->width());

    window->resize(800, 560);
    QTRY_COMPARE(view->width(), 800.0);
    QCOMPARE(forward->width(), 22.0);
    QCOMPARE(letters(number), 11);
    QVERIFY(dock->x() >= 0 && dock->x() + dock->width() <= view->width());
}


/// The screen is 2560 × 1600 at a scale of 1.333, so the window Qt lays out in
/// full screen is 1920 × 1200. In the test of 22/10/2026 the dock was a strip of specks
/// there at its drawn size, and too large at half as large again: a quarter, now.
void CrossesTheSeam::the_dock_is_a_quarter_larger_at_a_full_screen_of_1920_by_1200()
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
    QQuickItem *forward = barsCalled(window, view, u"reader-page-forward"_s);
    QVERIFY(forward);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);

    window->resize(1920, 1200);
    QTRY_COMPARE(view->width(), 1920.0);
    QTRY_COMPARE(forward->width(), 33.0);
    QCOMPARE(bar->height(), 73.0);
    QCOMPARE(dock->width(), 800.0);
    // On 23/10/2026 there its words and glyphs read too big and its buttons had gained no
    // room between them: the words at their drawn size, the glyphs an eighth larger, and
    // the gaps between a step and the progress bar twice the window's growth: 4 and 6
    // drawn, 6 and 9 here.
    QQuickItem *scrub = itemNamed(view, u"reader-scrub"_s);
    QVERIFY(scrub);
    const QRectF step = placed(forward);
    const QRectF progress = placed(scrub);
    QCOMPARE(std::max(step.left() - progress.right(), progress.left() - step.right()), 15.0);
    QCOMPARE(forward->property("side").toInt(), 23);
    QCOMPARE(itemNamed(view, u"reader-page-number"_s)->property("font").value<QFont>()
                 .pixelSize(), 13);
    QCOMPARE(itemNamed(view, u"reader-title"_s)->property("font").value<QFont>().pixelSize(),
             19);
}


/// The settings card follows the window as the dock does; see `aCardThatDoesNotFollow`.
void CrossesTheSeam::the_settings_card_follows_the_window_as_the_dock_does()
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
    const auto putBack = qScopeGuard([&] { view->window()->resize(1100, 760); });

    const QString wrong =
        aCardThatDoesNotFollow(view, u"reader-settings"_s, u"reader-settings-title"_s, 640,
                               17, Scale::titleFor, 1, 24);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    // Its pills with it, which the Settings screen draws at their own size: smaller on a
    // small window, never larger on a large one.
    QQuickItem *pill = itemNamed(view, u"reader-direction-0-text"_s);
    QVERIFY(pill);
    view->window()->resize(1920, 1200);
    QTRY_COMPARE(view->width(), 1920.0);
    QCOMPARE(pill->property("font").value<QFont>().pixelSize(), 14);
    view->window()->resize(900, 700);
    QTRY_COMPARE(pill->property("font").value<QFont>().pixelSize(), 13);
}


/// The volume's card follows the window as the dock does: its words by the dock's factor,
/// its width by its share of the window up to its drawn width so grown.
void CrossesTheSeam::the_volume_panel_follows_the_window_as_the_dock_does()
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
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QVERIFY(panel);
    const auto letters = [view](const QString &name) {
        QQuickItem *text = itemNamed(view, name);
        return text ? text->property("font").value<QFont>().pixelSize() : -1;
    };

    // At 1280, as drawn.
    window->resize(1280, 800);
    QTRY_COMPARE(view->width(), 1280.0);
    QTRY_COMPARE(panel->width(), 460.8);
    QCOMPARE(letters(u"reader-volume-head"_s), 17);
    QCOMPARE(letters(u"reader-volume-summary"_s), 14);
    QCOMPARE(letters(u"reader-volume-series-name"_s), 13);

    // Wider at half the window's rate, its words at their drawn size (23/10/2026).
    window->resize(1920, 1200);
    QTRY_COMPARE(view->width(), 1920.0);
    QTRY_COMPARE(panel->width(), 540.0);
    QCOMPARE(letters(u"reader-volume-head"_s), 17);
    QCOMPARE(letters(u"reader-volume-summary"_s), 14);
    QCOMPARE(letters(u"reader-volume-series-name"_s), 13);

    window->resize(2560, 1600);
    QTRY_COMPARE(view->width(), 2560.0);
    QTRY_COMPARE(panel->width(), 600.0);
    QCOMPARE(letters(u"reader-volume-head"_s), 17);

    window->resize(900, 700);
    QTRY_COMPARE(view->width(), 900.0);
    QTRY_COMPARE(letters(u"reader-volume-head"_s), 15);
    QCOMPARE(letters(u"reader-volume-summary"_s), 13);
    // Never more than two fifths of a window that has the pages beside it.
    QVERIFY(panel->width() <= 900 * 0.4);

    window->resize(800, 560);
    QTRY_COMPARE(view->width(), 800.0);
    QTRY_VERIFY(panel->width() <= 800 - 2 * Scale::roomFor(Space::Gutter,
                                                           Widths::controlsFor(800)));
}


void CrossesTheSeam::a_click_in_the_middle_shows_the_bars_and_a_second_hides_them()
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
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QVERIFY(bar && dock);
    // Up as the volume opens; a click in the middle sends them away, and leaving on
    // their own is no longer theirs to do.
    QTRY_VERIFY(bar->isVisible() && dock->isVisible());
    QTRY_COMPARE(bar->opacity(), 1.0);
    QVERIFY(aFrameDrawn(window));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_VERIFY(!bar->isVisible() && !dock->isVisible());
    QVERIFY(!view->findChild<QObject *>(u"reader-welcome"_s)->property("running").toBool());

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_VERIFY(bar->isVisible() && dock->isVisible());
    QTRY_COMPARE(bar->opacity(), 1.0);
    // The bar is the application's height for this window — drawn for 1280, and the test
    // window is narrower — and the card floats clear of the edge.
    QCOMPARE(bar->height(), qRound(58 * Widths::controlsFor(int(view->width()))) * 1.0);
    QVERIFY(dock->y() + dock->height() < view->height());
    // The book's name and where in it, as the bar's two lines.
    QCOMPARE(textNamed(bar, u"reader-title"_s), u"Assassination Classroom"_s);
    QCOMPARE(textNamed(dock, u"reader-page-number"_s),
             QString::number(reader->firstPage() + 1));
    // A click on the bar is the bar's: it does not reach the page under it.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      bar->mapToScene(QPointF(bar->width() / 2.0, bar->height() / 2.0))
                          .toPoint());
    QTest::qWait(50);
    // The view's own state and not the bar's visibility, which a fade keeps true for a
    // moment whatever was decided.
    QVERIFY(view->property("barsShown").toBool());

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_VERIFY(!bar->isVisible() && !dock->isVisible());

    // Turning a page sends them away too.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_VERIFY(bar->isVisible());
    const int before = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_COMPARE(reader->display(), before + 1);
    QTRY_VERIFY(!bar->isVisible() && !dock->isVisible());
}


/// The bars leave with the keys on one of their buttons, and the keys still turn the page:
/// the button went with its bar, Qt took the focus from it and gave it to nothing, and no
/// arrow, Escape or Space reached the reader again until a click. Tab calls the bars back,
/// on the button it reaches.
void CrossesTheSeam::the_keys_still_turn_pages_after_the_bars_leave_with_the_focus_on_them()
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
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QVERIFY(bar);
    QTRY_VERIFY(bar->isVisible());

    QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY2(keysWithin(window, bar) || keysWithin(window, itemNamed(view, u"reader-dock"_s)),
             qPrintable(focusedName(window)));
    QVERIFY(QMetaObject::invokeMethod(view, "sendTheBarsAway"));
    QTRY_VERIFY(!bar->isVisible());
    QTRY_VERIFY(!keysWithin(window, bar));

    const int before = reader->display();
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(reader->display() != before);
    // Space turns the page, and does not press the way back the bars took with them.
    const int turned = reader->display();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(reader->display() != turned);
    QVERIFY(itemNamed(window->contentItem(), u"reader-view"_s));

    // Tab calls them back, and lands in them.
    QVERIFY(!view->property("barsShown").toBool());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(view->property("barsShown").toBool());
    QTRY_VERIFY(bar->isVisible());
    // Focus somewhere, and not on the view's own catcher: the second half alone was true
    // for a focus that had been lost altogether.
    QVERIFY2(window->activeFocusItem(), "Tab left the focus nowhere");
    QVERIFY2(!keysWithin(window, view) || window->activeFocusItem() != view,
             qPrintable(focusedName(window)));
}


/// Leaving straight after a turn: the volume's line shows the page just reached, once the
/// server has kept it. Asked at the moment of leaving, the server could still answer with
/// the page before — and nothing asked again after.
void CrossesTheSeam::leaving_right_after_a_turn_shows_the_page_reached_once_it_is_kept()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    int recorded = 46;
    pretend.answerFor = [&recorded](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, &recorded);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QTRY_VERIFY(itemNamed(window->contentItem(), u"reader-view"_s));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);

    pretend.holdBack = [](const QByteArray &request) { return request.startsWith("PATCH "); };
    reader->forward();
    const int reached = std::max(reader->firstPage(), reader->secondPage());
    QVERIFY(reached > 46);
    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    QTRY_VERIFY(pretend.heard.contains("PATCH /entries/e12/progress"));
    QTest::qWait(300);

    pretend.holdBack = nullptr;
    pretend.release();
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = itemNamed(window->contentItem(), u"volume-e12"_s)));
    QTRY_COMPARE(row->property("howFarRead").toReal(), reached / 190.0);
}


/// Escape takes away one thing at a time: the full screen first, and only then the
/// reader — a reader who pressed it to get their desktop back did not mean to close
/// the book.
void CrossesTheSeam::escape_leaves_full_screen_before_it_leaves_the_reader()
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
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QTRY_VERIFY(itemNamed(window->contentItem(), u"reader-view"_s));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    QTest::keyClick(window, Qt::Key_F);
    QTRY_COMPARE(window->visibility(), QWindow::FullScreen);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
    QTest::qWait(50);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// A direction chosen in the card is the direction the next page is turned: a book that
/// declared left to right, chosen right to left, goes forward by the left third. The card
/// is under `tune`, which stays lit while it is open, and a click on the page outside it
/// closes it and does nothing else.
void CrossesTheSeam::choosing_a_direction_in_the_reader_turns_the_next_page_the_new_way()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QString chosen;
    pretend.answerFor = [&chosen](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s, nullptr, u"manga"_s, &chosen);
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
    QVERIFY(!itemNamed(view, u"reader-settings"_s)->isVisible());

    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    QCOMPARE(itemNamed(view, u"reader-settings-button"_s)->property("held").toBool(), true);
    // Under the button, inside the window.
    QQuickItem *tune = itemNamed(view, u"reader-settings-button"_s);
    QVERIFY(card->mapToScene(QPointF(0, 0)).y() >= tune->mapToScene(QPointF(0, 0)).y());
    QVERIFY(card->mapToScene(QPointF(card->width(), 0)).x() <= view->width());
    // The four directions are words alone, « Par défaut » lit, the line names the files'.
    QQuickItem *ltr = itemNamed(card, u"reader-direction-0"_s);
    QQuickItem *rtl = itemNamed(card, u"reader-direction-1"_s);
    QQuickItem *byDefault = itemNamed(card, u"reader-direction--1"_s);
    QVERIFY(ltr && rtl && byDefault && itemNamed(card, u"reader-direction-2"_s));
    QCOMPARE(textNamed(card, u"reader-direction-1-text"_s), u"De droite à gauche"_s);
    QVERIFY(byDefault->property("lit").toBool());
    QVERIFY(textNamed(card, u"reader-declares"_s).contains(u"gauche"_s));

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(rtl));
    QTRY_COMPARE(reader->direction(), int(Reader::Direction::RightToLeft));
    QTRY_VERIFY(rtl->property("lit").toBool());
    QVERIFY(!byDefault->property("lit").toBool());
    QVERIFY(pretend.heard.contains("PUT /series/s1/reading-direction"));
    QCOMPARE(chosen, u"RIGHT_TO_LEFT"_s);

    // A click on the page outside the card shuts it and turns nothing.
    const int before = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(itemNamed(view, u"reader-settings-button"_s)->property("held").toBool(), false);
    QCOMPARE(reader->display(), before);
    // The next one turns it the new way: the left third goes forward.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_COMPARE(reader->display(), before + 1);
}


/// The card has a title and a cross, as the mockup draws it, and the cross closes it the
/// way Escape does — without touching the page under it.
void CrossesTheSeam::the_cross_on_the_settings_card_closes_it_and_leaves_the_page_alone()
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
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    QCOMPARE(textNamed(card, u"reader-settings-title"_s), u"Lecture"_s);
    QQuickItem *cross = itemNamed(card, u"reader-settings-close"_s);
    QVERIFY(cross && cross->isVisible());

    const int before = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(cross));
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(reader->display(), before);
    QVERIFY(view->property("barsShown").toBool());
}


/// Escape takes the settings card first, then the full screen, then the reader.
void CrossesTheSeam::escape_closes_the_settings_card_before_the_full_screen_and_the_reader()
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
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::keyClick(window, Qt::Key_F);
    QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(window->visibility(), QWindow::FullScreen);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// A refused choice leaves no pill lit for it: the pill that was lit stays, and the
/// refusal is said. A pill lit on the click and put back on the answer would flicker a
/// lie for as long as the server took.
void CrossesTheSeam::a_direction_the_server_refused_leaves_the_previous_pill_lit()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QString chosen;
    bool refuse = false;
    pretend.answerFor = [&chosen, &refuse](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s, nullptr, u"manga"_s, &chosen,
                            &refuse);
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
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    QQuickItem *rtl = itemNamed(card, u"reader-direction-1"_s);
    QQuickItem *vertical = itemNamed(card, u"reader-direction-2"_s);
    QVERIFY(rtl && vertical);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(rtl));
    QTRY_VERIFY(rtl->property("lit").toBool());

    refuse = true;
    QSignalSpy refused(reader, &Reader::refused);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(vertical));
    QTRY_COMPARE(refused.count(), 1);
    QTest::qWait(50);
    QVERIFY(!vertical->property("lit").toBool());
    QVERIFY(rtl->property("lit").toBool());
    QCOMPARE(reader->chosenDirection(), int(Reader::Direction::RightToLeft));
    QCOMPARE(reader->direction(), int(Reader::Direction::RightToLeft));
}


/// The book button lays a card over the right of the pages, which keep their width: it
/// took the right half and shrank the pages into the left one until the test of
/// 22/10/2026. Closing it — the cross, `i`, Escape, a click on the page — and Escape
/// closes it before the reader.
void CrossesTheSeam::the_book_button_lays_a_card_over_the_pages_and_leaves_their_width_alone()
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
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QQuickItem *stage = itemNamed(view, u"reader-stage"_s);
    QVERIFY(stage);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QVERIFY(panel);
    QVERIFY(!panel->isVisible());
    const qreal whole = stage->width();
    const int askedAt = reader->pageWidth();
    QQuickItem *page = itemNamed(view, u"reader-page-%1"_s.arg(reader->firstPage()));
    QVERIFY(page);
    const qreal pageWide = page->width();

    QQuickItem *opened = openTheVolumePanel(window, view);
    QVERIFY(opened);
    QCOMPARE(itemNamed(view, u"reader-volume-button"_s)->property("held").toBool(), true);
    // Slid in and faded in, then still: on the right of the window, inside it.
    QTRY_COMPARE(panel->opacity(), 1.0);
    const qreal left = panel->mapToScene(QPointF(0, 0)).x();
    QVERIFY(left > view->width() / 2);
    QVERIFY(panel->mapToScene(QPointF(panel->width(), 0)).x() <= view->width());
    // Over the pages, which have not moved nor shrunk.
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(stage->width(), whole);
    QCOMPARE(reader->pageWidth(), askedAt);
    QCOMPARE(page->width(), pageWide);

    // The cross closes it, fading, and the pages are as they were.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(panel, u"reader-volume-close"_s)));
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(stage->width(), whole);
    QCOMPARE(itemNamed(view, u"reader-volume-button"_s)->property("held").toBool(), false);

    // `i` toggles it, with no bar called.
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(panel->isVisible());
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(!panel->isVisible());

    // A click on the page closes it and turns nothing.
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(panel->isVisible());
    const int before = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(reader->display(), before);

    // Escape closes it first and only then leaves the reader.
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(panel->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!panel->isVisible());
    QTest::qWait(50);
    QCOMPARE(navigation->destination(), Navigation::Destination::Reader);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
}


/// A webtoon the same: the strip keeps the width of the window under the card, and the
/// page being read stays at its top.
void CrossesTheSeam::a_webtoon_under_the_panel_keeps_its_width_and_the_page_being_read()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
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
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 46);
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    const qreal wide = strip->width();
    QCOMPARE(wide, view->width());
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QTRY_COMPARE(panel->opacity(), 1.0);
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(strip->width(), wide);
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 46);
    QTRY_VERIFY(!strip->property("moving").toBool());
    QCOMPARE(reader->firstPage(), 46);
}


/// The chapters are listed, the one being read is lit, a click goes to its page — and a
/// chapter that does not say where it begins is listed and goes nowhere.
void CrossesTheSeam::a_chapter_clicked_in_the_panel_jumps_to_its_page()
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
        QJsonObject{{u"id"_s, u"c100"_s}, {u"label"_s, u"Chap.100"_s}, {u"number"_s, 100},
                    {u"title"_s, u"Ridicule"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}},
        QJsonObject{{u"id"_s, u"c101"_s}, {u"label"_s, u"Chap.101"_s}, {u"number"_s, 101},
                    {u"title"_s, u"Le temps des remords"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 120}},
    };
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);

    // « Chapitres 98 à 101 », four rows, the one holding page 46 lit.
    QCOMPARE(textNamed(panel, u"reader-volume-chapters"_s), u"98 à 101"_s);
    for (int i = 0; i < 4; ++i)
        QVERIFY(drawn(panel, u"reader-volume-chapter-%1"_s.arg(i)));
    QVERIFY(itemNamed(panel, u"reader-volume-chapter-1"_s)->property("current").toBool());
    QVERIFY(!itemNamed(panel, u"reader-volume-chapter-0"_s)->property("current").toBool());
    QVERIFY(textNamed(panel, u"reader-volume-chapter-2-text"_s).contains(u"Ridicule"_s));
    QCOMPARE(textNamed(panel, u"reader-volume-chapter-3-page"_s), u"p. 121"_s);
    QVERIFY(textNamed(panel, u"reader-volume-chapter-2-page"_s).isEmpty());

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(panel, u"reader-volume-chapter-3"_s)));
    QTRY_COMPARE(reader->firstPage(), 120);
    QTRY_VERIFY(itemNamed(panel, u"reader-volume-chapter-3"_s)->property("current").toBool());
    // The panel stays open while the reader reads on beside it.
    QVERIFY(panel->isVisible());

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(panel, u"reader-volume-chapter-2"_s)));
    QTest::qWait(100);
    QCOMPARE(reader->firstPage(), 120);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(panel, u"reader-volume-chapter-0"_s)));
    QTRY_COMPARE(reader->firstPage(), 0);
}


/// The panel says what the volume has and nothing else: an ISBN is a line when there is
/// one, and a label over nothing when there is not is the one thing it must never be.
void CrossesTheSeam::a_volume_without_an_isbn_has_no_isbn_line()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"publishedOn"_s, u"2015-03-04"_s},
                                {u"summary"_s, u"Les examens approchent."_s}};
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);

    QVERIFY(!drawn(panel, u"reader-volume-isbn"_s));
    QVERIFY(!drawn(panel, u"reader-volume-isbn-name"_s));
    QVERIFY(!drawn(panel, u"reader-volume-isbn-key"_s));
    QCOMPARE(textNamed(panel, u"reader-volume-published"_s), u"4 mars 2015"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-pages"_s), u"190"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-series"_s), u"Assassination Classroom"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-head"_s),
             u"Tome 12 · Le temps des examens"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-summary"_s), u"Les examens approchent."_s);
    QCOMPARE(textNamed(panel, u"reader-volume-read"_s), u"page 47 / 190"_s);
    // No chapters: no line for them and no list.
    QVERIFY(!drawn(panel, u"reader-volume-chapters"_s));
    QVERIFY(!drawn(panel, u"reader-volume-chapters-heading"_s));
}


/// What the server wrote is shown as written: a ComicInfo summary or title with markup in
/// it is characters, not formatting.
void CrossesTheSeam::markup_in_a_summary_or_a_title_is_shown_as_text()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"title"_s, u"Le <i>temps</i>"_s},
                                {u"isbn"_s, u"<b>978</b>"_s},
                                {u"summary"_s, u"<b>x</b> & <3"_s}};
    extras.chapters = QJsonArray{QJsonObject{
        {u"id"_s, u"c1"_s}, {u"label"_s, u"Chap.<b>1</b>"_s}, {u"number"_s, 1},
        {u"title"_s, u"A & <br>B"_s}, {u"kind"_s, u"CHAPTER"_s},
        {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 0}}};
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    for (const QString &name : {u"reader-volume-summary"_s, u"reader-volume-head"_s,
                                u"reader-volume-isbn"_s}) {
        QQuickItem *one = itemNamed(panel, name);
        QVERIFY(one);
        QCOMPARE(one->property("textFormat").toInt(), int(Qt::PlainText));
    }
    // Not an ISBN, so no key: the line shows it as written.
    QVERIFY(!drawn(panel, u"reader-volume-isbn-key"_s));
    QCOMPARE(textNamed(panel, u"reader-volume-isbn"_s), u"<b>978</b>"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-summary"_s), u"<b>x</b> & <3"_s);
    QVERIFY(textNamed(panel, u"reader-volume-head"_s).contains(u"<i>temps</i>"_s));
    QQuickItem *chapter = itemNamed(panel, u"reader-volume-chapter-0-text"_s);
    QVERIFY(chapter);
    QCOMPARE(chapter->property("textFormat").toInt(), int(Qt::PlainText));
    QVERIFY(textNamed(panel, u"reader-volume-chapter-0-text"_s)
                .contains(u"Chap.<b>1</b>"_s));
    QVERIFY(textNamed(panel, u"reader-volume-chapter-0-text"_s).contains(u"A & <br>B"_s));
}


/// The card opens at its top, on what the volume is, with the chapter being read lit far
/// down a list of forty and not scrolled to — opened on that chapter, it hid the cover and
/// the facts it is opened for (the test of 22/10/2026). Once open, it follows the
/// reader into the next chapter; closed and opened again, it is back at its top. A title
/// that is only the volume's label again is not said twice over it.
void CrossesTheSeam::the_panel_opens_at_its_top_and_follows_the_reader_once_open()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"title"_s, u"tome 12 "_s},
                                {u"summary"_s, u"Les examens approchent."_s}};
    for (int i = 0; i < 40; ++i)
        extras.chapters.append(QJsonObject{
            {u"id"_s, u"c%1"_s.arg(i)}, {u"label"_s, u"Chap.%1"_s.arg(i)},
            {u"number"_s, i}, {u"kind"_s, u"CHAPTER"_s}, {u"entryId"_s, u"e12"_s},
            {u"startPage"_s, i * 4}});
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);

    const auto inView = [&](int chapter) {
        QQuickItem *row = itemNamed(panel, u"reader-volume-chapter-%1"_s.arg(chapter));
        if (!row)
            return false;
        const qreal top = row->mapToScene(QPointF(0, 0)).y();
        return top >= panel->mapToScene(QPointF(0, 0)).y()
               && top + row->height()
                      <= panel->mapToScene(QPointF(0, panel->height())).y() + 1;
    };
    QCOMPARE(textNamed(panel, u"reader-volume-head"_s), u"Tome 12"_s);
    QQuickItem *sheet = itemNamed(panel, u"reader-volume-sheet"_s);
    QVERIFY(sheet);
    // Page 46 is in chapter 11: lit, and left where it is, under the cover and the facts.
    QTRY_VERIFY(itemNamed(panel, u"reader-volume-chapter-11"_s));
    QTRY_VERIFY(itemNamed(panel, u"reader-volume-chapter-11"_s)->property("current").toBool());
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    QVERIFY(aFrameDrawn(window));
    QTest::qWait(100);
    QCOMPARE(sheet->property("contentY").toReal(), 0.0);
    QVERIFY(!inView(37));
    // A turn within a chapter moves nothing but the lit row: the rows are the same items.
    QQuickItem *rowBefore = itemNamed(panel, u"reader-volume-chapter-11"_s);
    reader->goToPage(150);
    QTRY_VERIFY(inView(37));
    QVERIFY(sheet->property("contentY").toReal() > 0);
    QCOMPARE(itemNamed(panel, u"reader-volume-chapter-11"_s), rowBefore);
    QVERIFY(itemNamed(panel, u"reader-volume-chapter-37"_s)->property("current").toBool());

    // Closed, and opened again: at its top, the reader still in chapter 37.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(panel, u"reader-volume-close"_s)));
    QTRY_VERIFY(!panel->isVisible());
    QVERIFY(openTheVolumePanel(window, view));
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(sheet->property("contentY").toReal(), 0.0);
    QVERIFY(itemNamed(panel, u"reader-volume-chapter-37"_s)->property("current").toBool());
}


/// An ISBN that does not add up — 978-2-505-06215 checks to 8, not 9 — is no barcode: it
/// stays a line, in the same place as every other, shown as the file wrote it.
void CrossesTheSeam::an_isbn_that_does_not_add_up_stays_a_line()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"isbn"_s, u"978-2-505-06215-9"_s}};
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QCOMPARE(textNamed(panel, u"reader-volume-isbn"_s), u"978-2-505-06215-9"_s);
    QVERIFY(drawn(panel, u"reader-volume-isbn-name"_s));
    QVERIFY(!drawn(panel, u"reader-volume-isbn-key"_s));
    QVERIFY(!drawn(panel, u"reader-volume-published"_s));
    QVERIFY(!drawn(panel, u"reader-volume-summary"_s));
}


/// An ISBN that adds up is the key chosen on 22/10/2026: bars and the number as
/// the file hyphenated it, the last thing in the sheet after the chapters and scrolled
/// with them — never over them, as when it stood at the foot of the card and cut the
/// seventeenth chapter in half (the test of 22/10/2026) — and no line among the facts. A click copies the thirteen digits and a bubble says so;
/// Enter does the same from the keyboard.
void CrossesTheSeam::a_volume_with_an_isbn_shows_it_as_a_key_that_copies_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"isbn"_s, u"978-2-505-06533-3"_s},
                                {u"summary"_s, u"Les examens approchent."_s}};
    // Long enough that the sheet scrolls: the key comes after its last row.
    for (int i = 0; i < 40; ++i)
        extras.chapters.append(QJsonObject{
            {u"id"_s, u"c%1"_s.arg(i)}, {u"label"_s, u"Chap.%1"_s.arg(i)},
            {u"number"_s, i}, {u"kind"_s, u"CHAPTER"_s}, {u"entryId"_s, u"e12"_s},
            {u"startPage"_s, i * 4}});
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QTRY_COMPARE(panel->opacity(), 1.0);

    QQuickItem *key = itemNamed(panel, u"reader-volume-isbn-key"_s);
    QQuickItem *sheet = itemNamed(panel, u"reader-volume-sheet"_s);
    QQuickItem *bars = itemNamed(panel, u"reader-volume-isbn-bars"_s);
    QVERIFY(key && sheet && bars);
    QVERIFY(key->isVisible());
    QVERIFY(!drawn(panel, u"reader-volume-isbn"_s));
    QVERIFY(!drawn(panel, u"reader-volume-isbn-name"_s));
    QCOMPARE(textNamed(panel, u"reader-volume-isbn-line-0"_s), u"978-2-505"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-isbn-line-1"_s), u"06533-3"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-isbn-label"_s), u"ISBN"_s);
    QCOMPARE(textNamed(panel, u"reader-volume-isbn-hint"_s), u"Cliquer pour copier"_s);
    // Dark bars on a lighter face in both themes, or the code reads inverted.
    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    QQuickItem *face = itemNamed(panel, u"reader-volume-isbn-face"_s);
    QVERIFY(face);
    const bool wasDark = theme->dark();
    for (const bool dark : {false, true}) {
        theme->setDark(dark);
        QQuickItem *bar = nullptr;
        for (QQuickItem *one : bars->childItems())
            if (one->inherits("QQuickRectangle"))
                bar = one;
        QVERIFY(bar);
        QTRY_VERIFY2(bar->property("color").value<QColor>().lightnessF()
                         < face->property("color").value<QColor>().lightnessF(),
                     dark ? "dark" : "light");
    }
    theme->setDark(wasDark);
    // Thirty bars, as every EAN-13 has; the Repeater that made them is an item too.
    const QList<QQuickItem *> drawnBars = bars->childItems();
    QCOMPARE(std::count_if(drawnBars.begin(), drawnBars.end(),
                           [](QQuickItem *one) { return one->inherits("QQuickRectangle"); }),
             30);

    // The key is in the scrolled content, after the last chapter; the sheet runs to the
    // foot of the card. Scrolled to the end, the key is whole inside the sheet.
    QVERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    auto *content = sheet->property("contentItem").value<QQuickItem *>();
    QVERIFY(content);
    QVERIFY(content->isAncestorOf(key));
    QQuickItem *last = itemNamed(panel, u"reader-volume-chapter-39"_s);
    QVERIFY(last);
    QVERIFY(key->mapToItem(content, QPointF(0, 0)).y()
            >= last->mapToItem(content, QPointF(0, last->height())).y());
    QVERIFY(qAbs(placed(panel).bottom() - panel->property("padding").toReal()
                 - placed(sheet).bottom())
            < 1);
    sheet->setProperty("contentY", sheet->property("contentHeight").toReal()
                                       - sheet->height());
    QVERIFY(aFrameDrawn(window));
    QVERIFY(placed(sheet).contains(placed(key)));
    QVERIFY(placed(key).left() > placed(panel).left());
    QVERIFY(placed(key).right() < placed(panel).right());

    auto *bubbles = engine.singletonInstance<Toasts *>(qmlTypeId("Leaf", 1, 0, "Toasts"));
    QVERIFY(bubbles);
    QClipboard *board = QGuiApplication::clipboard();
    board->setText(u"rien"_s);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(key));
    QTRY_COMPARE(board->text(), u"9782505065333"_s);
    QTRY_COMPARE(bubbles->count(), 1);
    QCOMPARE(bubbles->data(bubbles->index(0, 0), qToUnderlying(Toasts::Role::Headline))
                 .toString(),
             u"ISBN copié"_s);

    board->setText(u"rien"_s);
    key->forceActiveFocus();
    QTRY_VERIFY(key->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(board->text(), u"9782505065333"_s);
    board->setText(u"rien"_s);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(board->text(), u"9782505065333"_s);
}


/// The key follows the window as the rest of the card does: its words at what their role
/// makes of their drawn size, its bars a whole number of the screen's pixels per module,
/// and inside the sheet — at 1280, where it is drawn, and at the 1920.
void CrossesTheSeam::the_isbn_key_follows_the_window()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.volume = QJsonObject{{u"isbn"_s, u"9782505065333"_s}};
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
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QQuickItem *key = itemNamed(view, u"reader-volume-isbn-key"_s);
    QQuickItem *sheet = itemNamed(view, u"reader-volume-sheet"_s);
    QQuickItem *bars = itemNamed(view, u"reader-volume-isbn-bars"_s);
    QQuickItem *number = itemNamed(view, u"reader-volume-isbn-number"_s);
    QQuickItem *label = itemNamed(view, u"reader-volume-isbn-label"_s);
    QQuickItem *line = itemNamed(view, u"reader-volume-isbn-line-0"_s);
    QVERIFY(panel && key && sheet && bars && number && label && line);
    auto *content = sheet->property("contentItem").value<QQuickItem *>();
    QVERIFY(content && content->isAncestorOf(key));
    // Bare digits: grouped, never hyphenated by guess.
    QCOMPARE(line->property("text").toString(), u"978 2505"_s);

    const qreal ratio = window->devicePixelRatio();
    for (const AWindow &at : {AWindow{1280, 800}, AWindow{1920, 1200}, AWindow{800, 560}}) {
        QVERIFY(laidOutFor(view, at));
        const QString where = u"%1 × %2"_s.arg(at.width).arg(at.height);
        const qreal factor = Widths::controlsFor(at.width);
        const int padding = Scale::sizeFor(Space::Card, factor);
        QTRY_VERIFY2(qAbs(key->width() - (panel->width() - 2 * padding)) < 0.01,
                     qPrintable(where));
        QCOMPARE(lettersOf(label), Scale::captionFor(11, factor));
        QCOMPARE(lettersOf(line), Scale::titleFor(19, factor));
        QCOMPARE(key->property("radius").toReal(), qreal(Scale::sizeFor(12, factor)));
        // A module in whole pixels of the screen, as drawn and scaled and rounded up, and
        // never under one.
        const qreal module = bars->width() / 95;
        QVERIFY2(module * ratio >= 1, qPrintable(where));
        QCOMPARE(module * ratio, std::round(module * ratio));
        if (at.width >= 1280)
            QCOMPARE(module, std::max(1.0, std::ceil(1.6 * factor * ratio)) / ratio);
        // The bars and the number inside the face, beside one another or one under the
        // other; and the sheet, scrolled to its end, holding the key whole.
        const QRectF face = placed(key);
        QVERIFY2(face.contains(placed(bars)), qPrintable(where));
        QVERIFY2(face.contains(placed(number)), qPrintable(where));
        QVERIFY2(!placed(bars).intersects(placed(number)), qPrintable(where));
        sheet->setProperty("contentY",
                           std::max(0.0, sheet->property("contentHeight").toReal()
                                             - sheet->height()));
        QVERIFY2(placed(sheet).contains(placed(key)), qPrintable(where));
        sheet->setProperty("contentY", 0.0);
    }
}


/// A volume nobody has opened has no « Lu » line and no bar on its cover.
void CrossesTheSeam::a_volume_never_opened_has_no_read_line()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.unopened = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s, nullptr, u"manga"_s, nullptr,
                            nullptr, &extras);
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
    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QVERIFY(!drawn(panel, u"reader-volume-read"_s));
    QVERIFY(!drawn(panel, u"reader-volume-read-name"_s));
    QVERIFY(!drawn(panel, u"read-so-far-e12"_s));
    QVERIFY(!drawn(panel, u"reader-volume-read-bar"_s));
}


/// The settings card and the volume's panel are one or the other: opening either puts
/// the other away, and the button of the one put away goes out.
void CrossesTheSeam::the_settings_card_and_the_volume_panel_never_stand_together()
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

    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QQuickItem *card = itemNamed(view, u"reader-settings"_s);
    QVERIFY(card);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(view, u"reader-settings-button"_s)));
    QTRY_VERIFY(card->isVisible());
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(itemNamed(view, u"reader-volume-button"_s)->property("held").toBool(), false);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(view, u"reader-volume-button"_s)));
    QTRY_VERIFY(panel->isVisible());
    QTRY_VERIFY(!card->isVisible());
    QCOMPARE(itemNamed(view, u"reader-settings-button"_s)->property("held").toBool(), false);
}


/// A strip has no sense, no pair and no fit: the card keeps the paper, and a strip opens
/// the first time at its files' own width, centred, which the series keeps as its 100 %.
/// « Largeur » drew a laptop's strip at twice the size its panels were drawn at.
void CrossesTheSeam::a_webtoon_offers_no_fit_and_opens_at_its_files_width()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    const auto putBack = qScopeGuard([&] {
        preferences->chooseFit(Preferences::Fit::Height);
        window->resize(1100, 760);
    });
    preferences->chooseFit(Preferences::Fit::Height);
    Reader *reader = readerOpenOnTheBook(engine);
    QVERIFY(reader);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());

    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    const auto shown = [&](const QString &name) {
        QQuickItem *one = itemNamed(card, name);
        return one && one->isVisible();
    };
    QVERIFY(!shown(u"reader-direction"_s));
    QVERIFY(!shown(u"reader-direction-1"_s));
    QVERIFY(!shown(u"reader-layout"_s));
    QVERIFY(!shown(u"reader-declares"_s));
    QVERIFY(!shown(u"reader-fit"_s));
    QVERIFY(!shown(u"reader-fit-original"_s));
    QVERIFY(!shown(u"reader-pages"_s));
    QVERIFY(shown(u"reader-backdrop"_s));

    // The file's own width — 1000 in a window of 1100 — centred, and kept as the series'.
    QTRY_VERIFY(itemNamed(strip, u"strip-image-46"_s));
    QQuickItem *image = itemNamed(strip, u"strip-image-46"_s);
    QTRY_COMPARE(image->width(), 1000.0);
    QCOMPARE(image->x(), (strip->width() - 1000) / 2);
    QCOMPARE(image->height(), 1500.0);
    QTRY_COMPARE(reader->stripWidth(), 1000.0);
    QCOMPARE(reader->stripBase(), 1000.0);

    // A file wider than the window is held to the window, not cut by it, and what the
    // series keeps is not the window's.
    window->resize(800, window->height());
    QTRY_COMPARE(strip->width(), 800.0);
    QTRY_COMPARE(itemNamed(strip, u"strip-image-46"_s)->width(), 800.0);
    QCOMPARE(reader->stripWidth(), 1000.0);
    QCOMPARE(preferences->fit(), Preferences::Fit::Height);
}


/// Narrowing the window re-measures every page, and a strip left alone stays at the same
/// pixel offset while the pages above it get shorter: the page being read slid up out of
/// the top. It is put back at the top, as the scrub puts it there.
void CrossesTheSeam::narrowing_the_window_keeps_the_page_being_read_at_the_top_of_a_strip()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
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
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });

    reader->goToPage(120);
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 120);
    QTRY_VERIFY(!strip->property("moving").toBool());
    // Part-way down the page, as a reader is: a list keeps the offset inside the page it
    // keeps on screen, which is not the page's top.
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(!strip->property("moving").toBool());
    QQuickItem *page = itemNamed(strip, u"strip-page-120"_s);
    QVERIFY(page);
    const auto offsetInPage = [&] {
        return strip->property("contentY").toReal() - page->y();
    };
    QTRY_VERIFY(offsetInPage() > 50);
    QCOMPARE(reader->firstPage(), 120);

    window->resize(800, window->height());
    QTRY_COMPARE(strip->width(), 800.0);
    QTRY_COMPARE(offsetInPage(), 0.0);
    QCOMPARE(reader->firstPage(), 120);
}


/// Ctrl + zooms a step at a time, and a zoomed page is moved by the arrows rather than
/// turned; Ctrl − steps back, Ctrl 0 goes straight back to the whole page, and whole, the
/// arrow turns again (spec §09).
void CrossesTheSeam::ctrl_plus_zooms_and_the_arrow_then_moves_the_page()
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
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QCOMPARE(zoomOf(view), 1.0);
    const int before = reader->display();

    // Three steps, 150 then 200 then 300 %: a portrait page in a landscape window runs
    // off the sides only from there, and the arrows have somewhere to move it.
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 2.0);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 3.0);
    QTRY_VERIFY(sheet->property("contentWidth").toReal() > sheet->width());
    QTRY_VERIFY(sheet->property("contentHeight").toReal() > sheet->height());

    const qreal x = sheet->property("contentX").toReal();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(sheet->property("contentX").toReal() > x);
    const qreal y = sheet->property("contentY").toReal();
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(sheet->property("contentY").toReal() > y);
    QCOMPARE(reader->display(), before);

    QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 2.0);
    QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 1.0);
    QCOMPARE(reader->display(), before);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(reader->display(), before + 1);
}


/// The arrow moves a zoomed page until its edge is in view, and the next press turns it;
/// the space bar goes down the page the same way, and turns at its foot.
void CrossesTheSeam::at_the_edge_of_a_zoomed_page_the_arrow_turns_it()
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
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    const int before = reader->display();

    for (int step = 0; step < 3; ++step)
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 3.0);
    QVERIFY(!sheet->property("atXEnd").toBool());
    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Right, "atXEnd"));
    QCOMPARE(reader->display(), before);
    // A zoomed page turned does not slide: nothing moves while the page is enlarged.
    QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
    QObject *fade = view->findChild<QObject *>(u"reader-fade"_s);
    QVERIFY(slide && fade);
    QSignalSpy slid(slide, SIGNAL(started()));
    QSignalSpy faded(fade, SIGNAL(started()));
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(reader->display(), before + 1);
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(slid.count(), 0);
    QCOMPARE(faded.count(), 0);

    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QVERIFY(!sheet->property("atYEnd").toBool());
    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Space, "atYEnd"));
    QCOMPARE(reader->display(), before + 1);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(reader->display(), before + 2);
}


/// A turn slides the screen that comes in from the side reading goes towards, and the one
/// left out the other way: from the left going on in a manga, from the right in a book
/// read left to right, and the reverse going back. Tried by hand on 22/10/2026, a page
/// replaced in one frame read as a flash. The screen leaving is drawn from the image
/// cache: its page is never asked of the server twice.
void CrossesTheSeam::a_turn_slides_in_from_the_side_reading_goes_towards()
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
        QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
        QObject *in = view->findChild<QObject *>(u"reader-turn-in"_s);
        QObject *out = view->findChild<QObject *>(u"reader-turn-out"_s);
        QQuickItem *ghost = itemNamed(view, u"reader-ghost"_s);
        QObject *shift = view->findChild<QObject *>(u"reader-sheet-shift"_s);
        QVERIFY(slide && in && out && ghost && shift);
        QSignalSpy slid(slide, SIGNAL(started()));
        const int left = reader->firstPage();
        QTRY_VERIFY(itemNamed(view, u"reader-page-image-%1"_s.arg(left))
                        ->property("status").toInt() == 1);
        const QByteArray asked =
            "GET /entries/e12/pages/" + QByteArray::number(left) + "?";
        QCOMPARE(pretend.heard.count(asked), 1);

        // Going on: the arrow on the side the next page lies.
        const int before = reader->display();
        QTest::keyClick(window, manga ? Qt::Key_Left : Qt::Key_Right);
        QTRY_COMPARE(reader->display(), before + 1);
        QTRY_COMPARE(slid.count(), 1);
        QCOMPARE(in->property("property").toString(), u"x"_s);
        const qreal from = in->property("from").toReal();
        QVERIFY2(manga ? from < 0 : from > 0, qPrintable(QString::number(from)));
        QCOMPARE(in->property("to").toReal(), 0.0);
        QCOMPARE(out->property("to").toReal(), -from);
        // What leaves is the screen that was there.
        QCOMPARE(ghost->property("first").toInt(), left);
        QTRY_VERIFY(!slide->property("running").toBool());
        QCOMPARE(shift->property("x").toReal(), 0.0);
        QVERIFY(!ghost->isVisible());
        QCOMPARE(pretend.heard.count(asked), 1);
        // And the page turned to was fetched ahead once, and drawn from that.
        const QByteArray arrived =
            "GET /entries/e12/pages/" + QByteArray::number(reader->firstPage()) + "?";
        QCOMPARE(pretend.heard.count(arrived), 1);

        // Going back: the other side.
        QTest::keyClick(window, manga ? Qt::Key_Right : Qt::Key_Left);
        QTRY_COMPARE(reader->display(), before);
        QTRY_COMPARE(slid.count(), 2);
        const qreal back = in->property("from").toReal();
        QVERIFY2(manga ? back > 0 : back < 0, qPrintable(QString::number(back)));
        QTRY_VERIFY(!slide->property("running").toBool());
        QCOMPARE(pretend.heard.count(asked), 1);
    }
}


/// Turns made faster than they slide never queue: each ends the one running, and three
/// quick turns land on the third screen with nothing left moving.
void CrossesTheSeam::three_quick_turns_end_on_the_third_screen()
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
    QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
    QObject *shift = view->findChild<QObject *>(u"reader-sheet-shift"_s);
    QQuickItem *ghost = itemNamed(view, u"reader-ghost"_s);
    QVERIFY(slide && shift && ghost);
    const int before = reader->display();

    for (int i = 0; i < 3; ++i)
        QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(reader->display(), before + 3);
    QTRY_VERIFY(!slide->property("running").toBool()
                && view->property("pending").toString().isEmpty());
    QCOMPARE(shift->property("x").toReal(), 0.0);
    QVERIFY(!ghost->isVisible());
    QQuickItem *page = itemNamed(view, u"reader-page-%1"_s.arg(reader->firstPage()));
    QVERIFY(page && page->isVisible());
    const QPointF at = page->mapToScene(QPointF(0, 0));
    QVERIFY(at.x() >= 0 && at.x() < view->width());
}


/// A jump — here the progress bar's — fades across and slides nothing.
void CrossesTheSeam::a_jump_fades_and_slides_nothing()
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
    QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
    QObject *fade = view->findChild<QObject *>(u"reader-fade"_s);
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(slide && fade && sheet);
    QSignalSpy slid(slide, SIGNAL(started()));
    QSignalSpy faded(fade, SIGNAL(started()));

    reader->goToPage(100);
    QTRY_COMPARE(faded.count(), 1);
    QTRY_VERIFY(!fade->property("running").toBool());
    QCOMPARE(slid.count(), 0);
    QCOMPARE(sheet->opacity(), 1.0);
}


/// « Sur cet appareil » names what each of its rows chooses, under « Pages » and
/// « Confort »: the critique of 22/10/2026 was four anonymous rows of pills. The
/// names stand in one column with every row's pills starting at one edge; the pills are
/// words alone, the paper's three showing the paper; and on a card too narrow for both
/// side by side, each name goes above its pills.
void CrossesTheSeam::the_desk_rows_are_named_beside_their_pills_and_above_them_when_narrow()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"LEFT_TO_RIGHT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto putBack = qScopeGuard([&] { window->resize(1100, 760); });
    window->resize(1280, 900);
    QTRY_COMPARE(view->width(), 1280.0);
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);

    using Group = Words::ReaderDeskGroup;
    using Row = Words::ReaderSetting;
    QCOMPARE(textNamed(card, u"reader-pages-heading"_s), Words::readerDeskGroup(Group::Pages));
    QCOMPARE(textNamed(card, u"reader-comfort-heading"_s),
             Words::readerDeskGroup(Group::Comfort));
    const QList<std::pair<QString, Row>> rows = {{u"reader-layout"_s, Row::Layout},
                                                  {u"reader-fit"_s, Row::Fit},
                                                  {u"reader-backdrop"_s, Row::Backdrop},
                                                  {u"reader-motion"_s, Row::Motion}};
    for (const auto &[key, row] : rows)
        QCOMPARE(textNamed(card, key + u"-name"_s), Words::readerSetting(row));
    for (const QString &name : {u"reader-pages-heading"_s, u"reader-comfort-heading"_s,
                                u"reader-layout-name"_s, u"reader-fit-name"_s,
                                u"reader-backdrop-name"_s, u"reader-motion-name"_s}) {
        QQuickItem *text = itemNamed(card, name);
        QVERIFY2(text && text->isVisible() && text->width() > 0, qPrintable(name));
    }

    // Beside: each name left of its pills, and the pills of all four rows on one edge.
    const auto pillsOf = [&](const QString &key) {
        // The row's own `SettingsChoice`, and not the reader's paper of the same name.
        return itemNamed(itemNamed(card, key + u"-row"_s), key);
    };
    QVERIFY(!card->property("stacked").toBool());
    const qreal edge = placed(pillsOf(u"reader-layout"_s)).left();
    for (const auto &[key, row] : rows) {
        const QRectF name = placed(itemNamed(card, key + u"-name"_s));
        const QRectF pills = placed(pillsOf(key));
        QVERIFY2(name.right() <= pills.left(), qPrintable(key));
        QVERIFY2(qAbs(pills.left() - edge) < 0.5, qPrintable(key));
        QVERIFY2(name.top() < pills.bottom() && pills.top() < name.bottom(), qPrintable(key));
    }

    // Words alone: no picto in any of the twelve pills, and the paper's three show it.
    const QStringList pills = {u"reader-layout-single"_s,   u"reader-layout-double"_s,
                               u"reader-layout-auto"_s,     u"reader-fit-height"_s,
                               u"reader-fit-width"_s,       u"reader-fit-original"_s,
                               u"reader-backdrop-black"_s,  u"reader-backdrop-grey"_s,
                               u"reader-backdrop-white"_s,  u"reader-motion-slide"_s,
                               u"reader-motion-fade"_s,     u"reader-motion-instant"_s};
    for (const QString &name : pills) {
        QQuickItem *pill = itemNamed(card, name);
        QVERIFY2(pill && pill->isVisible(), qPrintable(name));
        QVERIFY2(!pill->property("pictured").toBool(), qPrintable(name));
        for (const QQuickItem *inside : pill->childItems())
            QVERIFY2(!QString::fromUtf8(inside->metaObject()->className()).startsWith(u"Glyph")
                         || !inside->isVisible(),
                     qPrintable(name));
    }
    QCOMPARE(textNamed(card, u"reader-motion-instant-text"_s),
             Words::readerMotion(Preferences::Motion::Instant));
    const QList<std::pair<QString, QColor>> papers = {
        {u"reader-backdrop-black-swatch"_s, theme->readerBlack()},
        {u"reader-backdrop-grey-swatch"_s, theme->readerGrey()},
        {u"reader-backdrop-white-swatch"_s, theme->readerWhite()}};
    for (const auto &[name, colour] : papers) {
        QQuickItem *swatch = itemNamed(card, name);
        QVERIFY2(swatch && swatch->isVisible(), qPrintable(name));
        QCOMPARE(swatch->property("color").value<QColor>(), colour);
    }
    QVERIFY(!itemNamed(card, u"reader-fit-height-swatch"_s)->isVisible());

    // Narrow: each name above its pills, both on the card's left edge. At 420 the three
    // pills of a row still stand beside a name; at 360 they no longer do. Neither is a
    // window anyone can make since 23/10/2026, and the minimum is lifted on purpose: this
    // is the card's own rule for a width it is not given, kept until the reader's cards
    // are measured at 800.
    window->setMinimumSize(QSize(0, 0));
    window->resize(420, 760);
    QTRY_COMPARE(view->width(), 420.0);
    QVERIFY(!card->property("stacked").toBool());
    window->resize(360, 760);
    QTRY_COMPARE(view->width(), 360.0);
    QTRY_VERIFY(card->property("stacked").toBool());
    for (const auto &[key, row] : rows) {
        const QRectF name = placed(itemNamed(card, key + u"-name"_s));
        const QRectF pills = placed(pillsOf(key));
        QVERIFY2(name.bottom() <= pills.top(), qPrintable(key));
        QVERIFY2(qAbs(name.left() - pills.left()) < 0.5, qPrintable(key));
        QVERIFY2(pills.right() <= placed(card).right(), qPrintable(key));
    }
}


/// The backdrop and the motion chosen on the card are this desk's: lit when the book is
/// opened again, and read back from the file by a later run. « Blanc » paints what is
/// behind the pages — sampled in the margin beside them — and not only a property.
void CrossesTheSeam::the_backdrop_and_the_motion_are_kept_when_the_book_is_opened_again()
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
        preferences->chooseBackdrop(Preferences::Backdrop::Black);
        preferences->chooseMotion(Preferences::Motion::Slide);
    });
    preferences->chooseBackdrop(Preferences::Backdrop::Black);
    preferences->chooseMotion(Preferences::Motion::Slide);
    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto sampled = [window](const QPointF &point) {
        const QImage rendered = window->grabWindow();
        if (rendered.isNull())
            return QColor();
        const qreal xScale = rendered.width() / qreal(window->width());
        const qreal yScale = rendered.height() / qreal(window->height());
        return rendered.pixelColor(qRound(point.x() * xScale), qRound(point.y() * yScale));
    };
    // The margin beside the page, halfway down: nothing but the backdrop is drawn there.
    const QPointF margin = view->mapToScene(QPointF(1, view->height() / 2.0));

    // « Noir » is chosen for the pages, not for the application: black in the light theme
    // too, where the reader's paper used to be cream.
    const bool wasDark = theme->dark();
    const auto themeBack = qScopeGuard([&] { theme->setDark(wasDark); });
    theme->setDark(false);
    QTRY_COMPARE(sampled(margin), theme->readerBlack());
    QVERIFY2(sampled(margin).lightness() < 20, qPrintable(sampled(margin).name()));

    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    QVERIFY(aFrameDrawn(window));
    // A short window scrolls the card's groups: a pill is brought into sight before it is
    // aimed at, or the click lands on whatever is drawn where it would be.
    const auto aimAt = [&](const QString &name) {
        QQuickItem *pill = itemNamed(card, name);
        auto *sheet = qobject_cast<QQuickItem *>(itemNamed(card, u"reader-settings-sheet"_s));
        if (!pill || !sheet)
            return QPoint(-1, -1);
        auto *content = sheet->property("contentItem").value<QQuickItem *>();
        const qreal top = pill->mapToItem(content, QPointF(0, 0)).y();
        const qreal most =
            std::max(0.0, sheet->property("contentHeight").toReal() - sheet->height());
        sheet->setProperty("contentY", std::clamp(top - 10.0, 0.0, most));
        (void)aFrameDrawn(window);
        return centreOf(pill);
    };
    using B = Preferences::Backdrop;
    using M = Preferences::Motion;
    QCOMPARE(textNamed(card, u"reader-backdrop-black-text"_s), Words::readerBackdrop(B::Black));
    QCOMPARE(textNamed(card, u"reader-backdrop-grey-text"_s),
             Words::readerBackdrop(B::Grey));
    QCOMPARE(textNamed(card, u"reader-backdrop-white-text"_s), Words::readerBackdrop(B::White));
    QCOMPARE(textNamed(card, u"reader-motion-slide-text"_s), Words::readerMotion(M::Slide));
    QCOMPARE(textNamed(card, u"reader-motion-fade-text"_s), Words::readerMotion(M::Fade));
    QCOMPARE(textNamed(card, u"reader-motion-instant-text"_s),
             Words::readerMotion(M::Instant));
    QVERIFY(itemNamed(card, u"reader-backdrop-black"_s)->property("lit").toBool());
    QVERIFY(itemNamed(card, u"reader-motion-slide"_s)->property("lit").toBool());

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      aimAt(u"reader-backdrop-white"_s));
    QTRY_COMPARE(preferences->backdrop(), B::White);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      aimAt(u"reader-motion-instant"_s));
    QTRY_COMPARE(preferences->motion(), M::Instant);
    QQuickItem *backdrop = itemNamed(view, u"reader-backdrop"_s);
    QVERIFY(backdrop);
    QCOMPARE(backdrop->property("color").value<QColor>(), theme->readerWhite());

    // Painted: the margin beside the page, with the card and the bars gone.
    view->setProperty("settingsOpen", false);
    QVERIFY(atRest(view));
    QTRY_COMPARE(sampled(margin), theme->readerWhite());

    // The book opened again finds both as they were left.
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    navigation->open(Navigation::Destination::Reader,
                     {{u"series"_s, u"s1"_s}, {u"entry"_s, u"e12"_s}});
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    card = openTheSettings(window, view);
    QVERIFY(card);
    QVERIFY(itemNamed(card, u"reader-backdrop-white"_s)->property("lit").toBool());
    QVERIFY(!itemNamed(card, u"reader-backdrop-black"_s)->property("lit").toBool());
    QVERIFY(itemNamed(card, u"reader-motion-instant"_s)->property("lit").toBool());
    QCOMPARE(itemNamed(view, u"reader-backdrop"_s)->property("color").value<QColor>(),
             theme->readerWhite());

    // And a later run reads them from the file.
    const Preferences later;
    QCOMPARE(later.backdrop(), B::White);
    QCOMPARE(later.motion(), M::Instant);
}


/// « Sans effet »: a turn puts the next page up with nothing running — no slide, no fade — and
/// still never on bare paper: until its images are there the new screen is hidden and the
/// old one stands.
void CrossesTheSeam::with_no_motion_a_turn_changes_the_page_and_moves_nothing()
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
    const auto putBack =
        qScopeGuard([&] { preferences->chooseMotion(Preferences::Motion::Slide); });
    preferences->chooseMotion(Preferences::Motion::Instant);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
    QObject *fade = view->findChild<QObject *>(u"reader-fade"_s);
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QQuickItem *ghost = itemNamed(view, u"reader-ghost"_s);
    QVERIFY(slide && fade && sheet && ghost);
    QSignalSpy slid(slide, SIGNAL(started()));
    QSignalSpy faded(fade, SIGNAL(started()));

    const int before = reader->display();
    QTest::keyClick(window, Qt::Key_Right);
    QCOMPARE(reader->display(), before + 1);
    // Shown only with its images: either they are there, or the screen is hidden.
    QVERIFY(view->property("pagesReady").toBool() || sheet->opacity() == 0.0);
    QTRY_VERIFY(view->property("pending").toString().isEmpty());
    QCOMPARE(sheet->opacity(), 1.0);
    QVERIFY(!ghost->isVisible());
    QVERIFY(!slide->property("running").toBool());
    QVERIFY(!fade->property("running").toBool());
    QCOMPARE(slid.count(), 0);
    QCOMPARE(faded.count(), 0);
    QQuickItem *page = itemNamed(view, u"reader-page-%1"_s.arg(reader->firstPage()));
    QVERIFY(page && page->isVisible() && page->property("loaded").toBool());

    // A jump neither.
    reader->goToPage(100);
    QTRY_VERIFY(reader->firstPage() == 100 || reader->secondPage() == 100);
    QTRY_VERIFY(view->property("pending").toString().isEmpty());
    QCOMPARE(sheet->opacity(), 1.0);
    QCOMPARE(slid.count(), 0);
    QCOMPARE(faded.count(), 0);
}


/// « Fondu »: a turn fades across as a jump does, and slides nothing.
void CrossesTheSeam::with_the_fade_chosen_a_turn_fades()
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
    const auto putBack =
        qScopeGuard([&] { preferences->chooseMotion(Preferences::Motion::Slide); });
    preferences->chooseMotion(Preferences::Motion::Fade);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QObject *slide = view->findChild<QObject *>(u"reader-turn"_s);
    QObject *fade = view->findChild<QObject *>(u"reader-fade"_s);
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(slide && fade && sheet);
    QSignalSpy slid(slide, SIGNAL(started()));
    QSignalSpy faded(fade, SIGNAL(started()));

    const int before = reader->display();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(reader->display(), before + 1);
    QTRY_COMPARE(faded.count(), 1);
    QTRY_VERIFY(!fade->property("running").toBool());
    QCOMPARE(slid.count(), 0);
    QCOMPARE(sheet->opacity(), 1.0);
}


/// However a page is left — here from the progress bar — the one that comes is seen whole,
/// from its top (spec §09).
void CrossesTheSeam::a_turned_page_starts_whole()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"RIGHT_TO_LEFT"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    const auto single = onePageAtATime(engine);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);

    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 2.0);
    const qreal y = sheet->property("contentY").toReal();
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(sheet->property("contentY").toReal() > y);

    reader->goToPage(120);
    QTRY_COMPARE(reader->firstPage(), 120);
    QTRY_COMPARE(zoomOf(view), 1.0);
    QTRY_COMPARE(sheet->property("contentY").toReal(), 0.0);
    QTRY_COMPARE(sheet->property("contentX").toReal(), 0.0);
    QCOMPARE(sheet->property("contentHeight").toReal(), sheet->height());
}


/// A double click zooms with the point it aimed at staying under the pointer, and a
/// second one gives the whole page back. Neither calls the bars, which a single click in
/// the middle does.
void CrossesTheSeam::a_double_click_zooms_where_it_points()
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
    // Narrow enough for a page at 200 % to run off both sides, which is where the point
    // aimed at can be held under the pointer across as well as down: the smallest window
    // there is.
    const QSize sized = window->size();
    const auto putBack = qScopeGuard([&] { window->resize(sized); });
    window->resize(800, 760);
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    QTRY_VERIFY(sheet->width() < 800);
    QVERIFY(aFrameDrawn(window));
    const int before = reader->display();

    // Off the middle on both axes, so that a zoom about the centre would move the point.
    const QPointF aimed = view->mapToScene(QPointF(view->width() * 0.45,
                                                   view->height() * 0.3));
    QPointF was;
    QQuickItem *page = nullptr;
    // Once the pages are laid out: the row places them a frame after they are made.
    QTRY_VERIFY((page = pageUnder(view, reader, aimed, was)));
    // And once the narrower window has given the stage its narrower margin: a page whose
    // height is fitted starts at the stage's top.
    QTRY_COMPARE(page->mapToScene(QPointF()).y(), sheet->mapToScene(QPointF()).y());
    QVERIFY(pageUnder(view, reader, aimed, was) == page);
    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, aimed.toPoint());
    QTRY_COMPARE(zoomOf(view), 2.0);
    const QPointF now = page->mapFromScene(aimed);
    QVERIFY(sheet->property("contentWidth").toReal() > sheet->width());
    QVERIFY(sheet->property("contentHeight").toReal() > sheet->height());
    QVERIFY2(qAbs(now.x() - was.x()) < 1.5 && qAbs(now.y() - was.y()) < 1.5,
             qPrintable(u"aimed at %1,%2 of the page, and %3,%4 is under the pointer"_s
                            .arg(was.x()).arg(was.y()).arg(now.x()).arg(now.y())));
    QCOMPARE(reader->display(), before);
    QObject *later = view->findChild<QObject *>(u"reader-bars-later"_s);
    QVERIFY(later);
    QVERIFY(!later->property("running").toBool());
    QVERIFY(!view->property("barsShown").toBool());

    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, aimed.toPoint());
    QTRY_COMPARE(zoomOf(view), 1.0);
    QVERIFY(!later->property("running").toBool());
    QVERIFY(!view->property("barsShown").toBool());
    QCOMPARE(reader->display(), before);
}


/// The level reached is said in the bar at the foot of the page for a second, and then
/// nothing is (spec §09) — with a narrow space before the sign, which never breaks.
void CrossesTheSeam::the_zoom_level_is_said_in_the_bottom_bar_for_a_second()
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
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QQuickItem *level = itemNamed(view, u"reader-zoom-level"_s);
    QVERIFY(dock && level);
    QVERIFY(!level->isVisible());

    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QElapsedTimer since;
    since.start();
    QTRY_VERIFY(level->isVisible());
    QCOMPARE(level->property("text").toString(), u"200 %"_s);
    QVERIFY(dock->isAncestorOf(level));
    QTRY_VERIFY_WITH_TIMEOUT(!level->isVisible(), 5000);
    QVERIFY2(since.elapsed() >= 900, qPrintable(QString::number(since.elapsed())));
    QVERIFY(!view->property("barsShown").toBool());
}


/// Under the end card, the settings card or the volume's panel a zoom key does nothing to
/// the page: what is up is what the reader is looking at.
void CrossesTheSeam::a_zoom_key_under_a_card_leaves_the_page_alone()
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

    // Escape after the key, and its effect awaited: keys are handled in the order they
    // come, so once the card is gone the zoom key before it has been handled too.
    QQuickItem *settings = openTheSettings(window, view);
    QVERIFY(settings);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!settings->isVisible());
    QCOMPARE(zoomOf(view), 1.0);

    QQuickItem *panel = openTheVolumePanel(window, view);
    QVERIFY(panel);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(zoomOf(view), 1.0);

    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!reader->atTheEnd());
    QCOMPARE(zoomOf(view), 1.0);
}


/// Past the width it was fetched at, a zoomed page asks for its file as it is, once,
/// rather than drawing the screen's copy larger and blurred.
void CrossesTheSeam::a_page_zoomed_past_its_width_asks_for_its_file_whole()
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
    const QByteArray whole = "GET /entries/e12/pages/"
                             + QByteArray::number(reader->firstPage()) + " HTTP";
    QTRY_VERIFY(pretend.heard.contains("GET /entries/e12/pages/"
                                       + QByteArray::number(reader->firstPage()) + "?width="));
    QVERIFY(!pretend.heard.contains(whole));

    for (int step = 0; step < 4; ++step)
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 4.0);
    QTRY_VERIFY2(pretend.heard.contains(whole), whole.constData());
}


/// A webtoon zooms by itself, apart from the books: Ctrl and the wheel, Ctrl + and −,
/// Ctrl 0 back, the column never wider than the window, and the page being read still the
/// one at the middle. It opens at its files' own width, not the window's (test of
/// 24/11/2026: a laptop's strip drew its panels twice the size they were drawn at).
void CrossesTheSeam::ctrl_and_the_wheel_zoom_a_webtoon_and_not_a_book()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 46);
    const auto width46 = [&] {
        QQuickItem *image = itemNamed(strip, u"strip-image-46"_s);
        return image ? image->width() : -1.0;
    };
    // Its file's width, 1000, in a window wider than that.
    QVERIFY(strip->width() > 1000);
    QTRY_COMPARE(width46(), 1000.0);
    const qreal middle = strip->property("contentY").toReal() + strip->height() / 2;
    const int read = stripPageAt(strip, middle);

    // A notch down with Ctrl is a tenth smaller, and the strip did not scroll away from
    // the page at the middle.
    wheel(window, across(view, 0.5), QPoint(0, -120), QPoint(0, 0), Qt::ControlModifier);
    QTRY_COMPARE(width46(), double(qRound(1000 / 1.1)));
    QVERIFY(qAbs(reader->stripWidth() - 1000 / 1.1) < 0.001);
    QVERIFY(!reader->stripOwn());
    QCOMPARE(stripPageAt(strip, strip->property("contentY").toReal() + strip->height() / 2),
             read);

    // Ctrl 0 puts it back at its 100 %. Ctrl + past the files' own width is this
    // chapter's alone, and twice is held to the window; Ctrl 0 forgets it.
    QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
    QTRY_COMPARE(width46(), 1000.0);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(width46(), strip->width());
    QVERIFY(reader->stripOwn());
    QCOMPARE(preferences->strip(reader->seriesId(), u"other"_s).width, 1000.0);
    QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
    QTRY_COMPARE(width46(), 1000.0);
    QVERIFY(!reader->stripOwn());
    // The book's zoom was never touched.
    QCOMPARE(zoomOf(view), 1.0);
}


/// A webtoon's card is its own row (maquette « Bande du bas »): the chapter among the
/// others and the steps to its neighbours, the zoom − % +, the A — and none of a book's
/// scrub nor its pages, which said nothing of where a strip is.
void CrossesTheSeam::a_webtoons_card_names_the_chapter_among_the_others_and_steps_to_them()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.preceded = true;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr, nullptr,
                            &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QTRY_COMPARE(reader->entryCount(), 3);
    QVERIFY(!itemNamed(view, u"reader-book-row"_s)->isVisible());
    QQuickItem *back = barsCalled(window, view, u"reader-entry-backward"_s);
    QVERIFY(back);
    const auto text = [&](const QString &name) {
        return itemNamed(view, name)->property("text").toString();
    };
    QCOMPARE(text(u"reader-entry-name"_s), reader->entryLabel());
    QCOMPARE(text(u"reader-entry-among"_s), Words::readerAmong(3));
    QTRY_COMPARE(text(u"reader-strip-level"_s), Words::readerZoom(1));

    // − is a lasting zoom, said in the card.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(view, u"reader-zoom-out"_s)));
    QTRY_VERIFY(qAbs(reader->stripWidth() - 1000 / 1.1) < 0.001);
    QCOMPARE(text(u"reader-strip-level"_s), Words::readerZoom(1 / 1.1));

    // « goes to the chapter before, and » back to this one.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(back));
    QTRY_VERIFY(!reader->loading() && reader->entryId() == u"e11"_s);
    QTRY_COMPARE(reader->entryPosition(), 1);
    QVERIFY(!reader->hasPrevious());
    QQuickItem *forward = barsCalled(window, view, u"reader-entry-forward"_s);
    QVERIFY(forward);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(forward));
    QTRY_VERIFY(!reader->loading() && reader->entryId() == u"e12"_s);
}


/// Going down a strip is reading it: the bars go at the first notch down, and stay going
/// up — a reader going back up a few panels has not asked for them (24/11/2026).
void CrossesTheSeam::a_webtoon_sends_its_bars_away_going_down_and_not_going_up()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QVERIFY(barsCalled(qobject_cast<QQuickWindow *>(window), view, u"reader-auto-read"_s));
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const qreal from = strip->property("contentY").toReal();

    wheel(window, across(view, 0.5), QPoint(0, 120));
    QTRY_VERIFY(strip->property("contentY").toReal() < from);
    QVERIFY(view->property("barsShown").toBool());

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(!view->property("barsShown").toBool());
}


/// The A sends the strip down by itself, green while it does; the bars go a moment after
/// it is pressed, and a hand on the strip — a notch of the wheel — stops it.
void CrossesTheSeam::the_a_reads_a_webtoon_by_itself_until_a_hand_moves_it()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *a = barsCalled(window, view, u"reader-auto-read"_s);
    QVERIFY(a);
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const qreal from = strip->property("contentY").toReal();

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(a));
    QTRY_VERIFY(strip->property("autoRead").toBool());
    auto *theme = engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    QTRY_COMPARE(a->property("color").value<QColor>(), theme->accent());
    QTRY_VERIFY(strip->property("contentY").toReal() > from + 20);
    QTRY_VERIFY(!view->property("barsShown").toBool());

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(!strip->property("autoRead").toBool());
    const qreal stopped = strip->property("contentY").toReal();
    QTest::qWait(300);
    QCOMPARE(strip->property("contentY").toReal(), stopped);
}


/// The mark on the right edge says how far down the chapter the strip is, and a click on
/// it goes there: three quarters down the mark is three quarters down the chapter.
void CrossesTheSeam::the_mark_on_the_right_of_a_strip_says_how_far_and_jumps()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *mark = barsCalled(window, view, u"reader-strip-mark"_s);
    QVERIFY(mark);
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto fraction = [&] { return strip->property("fraction").toReal(); };
    // Opened at page 46 of 190: about a quarter down.
    QVERIFY(qAbs(fraction() - 46.0 / 189) < 0.05);
    QVERIFY(qAbs(itemNamed(mark, u"reader-strip-mark-read"_s)->height()
                 - mark->height() * fraction()) < 1);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      mark->mapToScene(QPointF(mark->width() / 2, mark->height() * 0.75))
                          .toPoint());
    QTRY_VERIFY(qAbs(fraction() - 0.75) < 0.05);
    QTRY_VERIFY(reader->firstPage() > 130);
}


/// A webtoon's desk, after the validated mockup: two sliders under « Défilement », when the
/// bars go under « Commandes » with the line saying what the pill chosen does, the box
/// « à l'arrêt » unless scrolling never sends them away, the paper, and its own note.
void CrossesTheSeam::a_webtoons_desk_offers_its_scrolling_its_controls_and_the_paper()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    const auto shown = [&](const QString &name) {
        QQuickItem *one = itemNamed(card, name);
        return one && one->isVisible();
    };
    for (const QString &name : {u"reader-sensitivity"_s, u"reader-auto-speed"_s,
                                u"reader-controls"_s, u"reader-at-rest"_s,
                                u"reader-backdrop"_s})
        QVERIFY2(shown(name), qPrintable(name));
    QVERIFY(!shown(u"reader-motion"_s));
    QCOMPARE(itemNamed(card, u"reader-desk-note"_s)->property("text").toString(),
             Words::readerStripDeskNote());

    // « Au clic »: the line says so, and the box has nothing left to add.
    // The pointer arrives before it presses, as a hand's does: a press out of nowhere
    // is the first thing a pill's hover has not yet seen.
    QTest::mouseMove(window, centreOf(itemNamed(card, u"reader-controls-click"_s)));
    QTest::qWait(100);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(card, u"reader-controls-click"_s)));
    QTRY_COMPARE(preferences->stripControls(), Preferences::StripControls::OnClick);
    QCOMPARE(itemNamed(card, u"reader-controls-hint"_s)->property("text").toString(),
             Words::readerStripControlsHint(Preferences::StripControls::OnClick));
    QTRY_VERIFY(!shown(u"reader-at-rest"_s));

    // The slider's far end is its last step, and the A goes five times as fast as at its
    // third: a quarter faster each step.
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const qreal before = strip->property("autoSpeed").toReal();
    QQuickItem *speed = itemNamed(card, u"reader-auto-speed"_s);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      speed->mapToScene(QPointF(speed->width() - 2, 4)).toPoint());
    QTRY_COMPARE(preferences->stripAutoSpeed(), 10);
    QVERIFY(qAbs(strip->property("autoSpeed").toReal() / before - std::pow(10, 0.7)) < 0.01);
}


/// The arrows ↓ and ↑ scroll a webtoon while they are held and stop at the release: the
/// reader opens with its bars up, and a click in the middle calling them again must not
/// take the keys away from the page.
void CrossesTheSeam::a_webtoons_arrows_scroll_while_held_with_the_bars_up_or_not()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    const auto held = [&](Qt::Key key, qreal atLeast) {
        return heldUntilMoved(window, key, y, atLeast);
    };

    // Straight after opening, with the keys where the volume left them.
    qreal moved = held(Qt::Key_Down, 101);
    QVERIFY2(moved > 100, qPrintable(u"down on opening moved %1"_s.arg(moved)));
    // Let the strip come to rest: the speed it had is not given up at the release.
    QVERIFY(comesToRest(y));
    moved = held(Qt::Key_Up, -51);
    QVERIFY2(moved < -50, qPrintable(u"up moved %1"_s.arg(moved)));
    QVERIFY(comesToRest(y));

    // And after the bars were called by a click in the middle.
    QVERIFY(barsCalled(window, view, u"reader-auto-read"_s));
    moved = held(Qt::Key_Down, 101);
    QVERIFY2(moved > 100, qPrintable(u"down after a click moved %1"_s.arg(moved)));
    // Let go, it stops: two readings apart say the same line.
    QVERIFY(comesToRest(y));
    const qreal rest = y();
    QTest::qWait(100);
    QCOMPARE(y(), rest);
}


/// What a reader on the touchpad does: calls the bars with a click, presses one of their
/// buttons, sweeps two fingers down — the bars go — and then uses the arrows. Wherever the
/// focus was left by the click, the arrows still scroll; the pad's phases (begin, updates in
/// pixels, end) take the bars away and, under « En remontant », bring them back.
void CrossesTheSeam::a_webtoons_arrows_and_bars_follow_a_reader_on_the_touchpad()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripControls(Preferences::StripControls::OnTheWayUp);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    const auto bars = [&] { return view->property("barsShown").toBool(); };
    const auto sweep = [&](int pixels, int updates) {
        wheel(window, across(view, 0.5), {}, {}, Qt::NoModifier, Qt::ScrollBegin);
        for (int i = 0; i < updates; ++i) {
            wheel(window, across(view, 0.5), QPoint(0, pixels), QPoint(0, pixels),
                  Qt::NoModifier, Qt::ScrollUpdate);
            QTest::qWait(8);
        }
        wheel(window, across(view, 0.5), {}, {}, Qt::NoModifier, Qt::ScrollEnd);
    };

    // The bars called, a button of theirs pressed by the pointer: it keeps the focus.
    QVERIFY(barsCalled(window, view, u"reader-auto-read"_s));
    QQuickItem *button = itemNamed(view, u"reader-auto-read"_s);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(button));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(button));
    QVERIFY(!strip->property("autoRead").toBool());

    // Two fingers down: the bars go.
    sweep(-40, 6);
    QTRY_VERIFY(!bars());
    QTest::qWait(900);

    // The arrows, after all that.
    const qreal moved = heldUntilMoved(window, Qt::Key_Down, y, 101);
    QVERIFY2(moved > 100,
             qPrintable(u"down moved %1, focus on %2"_s.arg(moved)
                            .arg(window->activeFocusItem()
                                     ? window->activeFocusItem()->objectName()
                                     : u"nothing"_s)));
    QVERIFY(comesToRest(y));
    // Held up until the arrow has climbed more than a quarter of the window, which is
    // what brings the bars back, by the way chosen.
    const qreal climbed = heldUntilMoved(window, Qt::Key_Up, y, -(window->height() / 4.0 + 20));
    QVERIFY2(climbed < -50, qPrintable(u"up moved %1"_s.arg(climbed)));
    QVERIFY(comesToRest(y));
    QTRY_VERIFY(bars());

    // Gone again by two fingers down, and back by two fingers up.
    sweep(-40, 6);
    QTRY_VERIFY(!bars());
    QTest::qWait(900);
    sweep(40, 40);
    QTRY_VERIFY(bars());
}


/// The settings used, then put away: the pill clicked in them held the keys, and with the
/// card gone the arrows must scroll the strip again, not go to a control nobody can see.
void CrossesTheSeam::a_webtoons_arrows_work_after_the_settings_were_used()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    QQuickItem *card = openTheSettings(window, view);
    QVERIFY(card);
    QQuickItem *pill = itemNamed(card, u"reader-controls"_s);
    QVERIFY(pill);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centreOf(pill));
    QTest::qWait(200);
    // Put away by its own button, as a reader does.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(card, u"reader-settings-close"_s)));
    QTRY_VERIFY(!card->isVisible());
    QTest::qWait(400); // the focus goes back to the strip once the card has left

    const qreal moved = heldUntilMoved(window, Qt::Key_Down, y, 101);
    QVERIFY2(moved > 100,
             qPrintable(u"down moved %1, focus on %2"_s.arg(moved)
                            .arg(window->activeFocusItem()
                                     ? window->activeFocusItem()->objectName()
                                     : u"nothing"_s)));
    QVERIFY(comesToRest(y));

    // The S opens the settings, and closes them.
    QTest::keyClick(window, Qt::Key_S);
    QTRY_VERIFY(card->isVisible());
    QTest::keyClick(window, Qt::Key_S);
    QTRY_VERIFY(!card->isVisible());
}


/// The dock's A has a key: pressed, the strip reads itself down, and the same key stops it.
/// The card of keys, asked for a webtoon, says so — with the arrows that scroll, and none
/// of the book's « page précédente » over the left and right arrows.
void CrossesTheSeam::the_A_key_reads_a_webtoon_by_itself_and_the_card_of_keys_says_so()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    QVERIFY(!strip->property("autoRead").toBool());

    QTest::keyClick(window, Qt::Key_A);
    QTRY_VERIFY(strip->property("autoRead").toBool());
    QTest::keyClick(window, Qt::Key_A);
    QTRY_VERIFY(!strip->property("autoRead").toBool());

    ReaderCaptions captions;
    const auto doesOf = [&captions](bool webtoon) {
        QStringList does;
        for (const QVariant &group : captions.shortcutGroups(false, webtoon)) {
            for (const QVariant &line : group.toMap().value(u"rows"_s).toList())
                does << line.toMap().value(u"does"_s).toString();
        }
        return does;
    };
    QVERIFY(doesOf(true).contains(Words::shortcutDoes(Words::ShortcutDoes::AutoRead)));
    QVERIFY(doesOf(true).contains(Words::shortcutDoes(Words::ShortcutDoes::ScrollByArrow)));
    QVERIFY(!doesOf(true).contains(Words::shortcutDoes(Words::ShortcutDoes::TurnByArrow)));
    QVERIFY(!doesOf(false).contains(Words::shortcutDoes(Words::ShortcutDoes::AutoRead)));
}


/// The A stopped, « À l'arrêt » counts from there: the bars it sent away come back five
/// seconds after the pause, which nothing moving the strip would otherwise start.
void CrossesTheSeam::the_bars_come_back_at_rest_once_the_A_stops()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripAtRest(true);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QVERIFY(barsCalled(qobject_cast<QQuickWindow *>(window), view, u"reader-auto-read"_s));
    const auto bars = [&] { return view->property("barsShown").toBool(); };
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);

    QTest::keyClick(window, Qt::Key_A);
    QTRY_VERIFY(strip->property("autoRead").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!bars(), 3000);
    QTest::keyClick(window, Qt::Key_A);
    QTRY_VERIFY(!strip->property("autoRead").toBool());
    QVERIFY(!bars());
    QTRY_VERIFY_WITH_TIMEOUT(bars(), 7000);
}


/// The bars and the strip's way down, by the mode chosen: « Au clic » leaves them up going
/// down; « En remontant » brings them back after a quarter of a screen up, and not a notch.
void CrossesTheSeam::a_webtoons_bars_come_back_by_the_way_chosen()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripControls(Preferences::StripControls::OnClick);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QVERIFY(barsCalled(qobject_cast<QQuickWindow *>(window), view, u"reader-auto-read"_s));
    const auto bars = [&] { return view->property("barsShown").toBool(); };

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTest::qWait(200);
    QVERIFY(bars());

    preferences->chooseStripControls(Preferences::StripControls::OnTheWayUp);
    // The second step: a notch is 108 pixels, a quarter of the window's 760 being 190.
    preferences->chooseStripSensitivity(1);
    wheel(window, across(view, 0.5), QPoint(0, -120));
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(!bars());
    // A notch up is 108, less than a quarter of the window.
    wheel(window, across(view, 0.5), QPoint(0, 120));
    QTest::qWait(200);
    QVERIFY(!bars());
    wheel(window, across(view, 0.5), QPoint(0, 120));
    QTRY_VERIFY(bars());
}


/// « Reviennent aussi à l'arrêt »: five seconds with the strip still after it sent them
/// away going down, and they are back.
void CrossesTheSeam::a_webtoons_bars_come_back_at_rest_when_asked()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripAtRest(true);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QVERIFY(barsCalled(qobject_cast<QQuickWindow *>(window), view, u"reader-auto-read"_s));
    const auto bars = [&] { return view->property("barsShown").toBool(); };

    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(!bars());
    QTest::qWait(3000);
    QVERIFY(!bars());
    QTRY_VERIFY_WITH_TIMEOUT(bars(), 4000);
}


/// The sensitivity moves a notch six times as far at its last step, and two
/// fingers lifted from the pad leave the strip going on a little — unless the reader asked
/// for no motion.
void CrossesTheSeam::a_webtoon_scrolls_by_its_sensitivity_and_coasts_after_the_pad()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripSensitivity(10);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };

    qreal from = y();
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_COMPARE(y(), from + 720);

    from = y();
    wheel(window, across(view, 0.5), {}, {}, Qt::NoModifier, Qt::ScrollBegin);
    for (int i = 0; i < 4; ++i) {
        wheel(window, across(view, 0.5), QPoint(0, -30), QPoint(0, -30), Qt::NoModifier,
              Qt::ScrollUpdate);
        QTest::qWait(10);
    }
    wheel(window, across(view, 0.5), {}, {}, Qt::NoModifier, Qt::ScrollEnd);
    const qreal lifted = y();
    QCOMPARE(lifted, from + 4 * 180);
    QTRY_VERIFY(y() > lifted + 20);
    QTRY_VERIFY(!strip->property("coasting").toReal());
}


/// The pad's two fingers, as a desktop really sends them, move the strip by the sensitivity:
/// the same swipe goes six times as far at the last step as at the first — the thing the settings promise, which the real pad never got.
void CrossesTheSeam::a_pad_swipe_goes_as_far_as_the_sensitivity_says()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    const auto swiped = [&](int step) {
        preferences->chooseStripSensitivity(step);
        // The previous gesture's coast is over when the strip stands still; a result of
        // false is read by the comparison that follows, as a distance that is wrong.
        static_cast<void>(comesToRest(y));
        const qreal from = y();
        swipe(window, across(view, 0.5), 20, -3);
        // Read as the fingers lift, before the strip coasts on: how far it coasts follows
        // the speed of the strokes by the wall clock, and on a loaded CI runner the same
        // twenty strokes came 7.3 times as far at the last step as at the first, not 6.
        return y() - from;
    };
    QCOMPARE(swiped(0), 20 * 3);
    QTRY_VERIFY(!strip->property("coasting").toReal());
    QCOMPARE(swiped(10), 20 * 3 * 6);
}


/// A click held and dragged moves the strip by the sensitivity too: one for one at the
/// middle step, and by the sixth root and a half of the curve either side.
void CrossesTheSeam::a_dragged_strip_follows_the_sensitivity_too()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    const auto dragged = [&](int step) {
        preferences->chooseStripSensitivity(step);
        // The previous gesture's coast is over when the strip stands still; a result of
        // false is read by the comparison that follows, as a distance that is wrong.
        static_cast<void>(comesToRest(y));
        const qreal from = y();
        const QPoint start = across(view, 0.5) + QPoint(0, 250);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        for (int i = 1; i <= 20; ++i) {
            QTest::mouseMove(window, start - QPoint(0, 10 * i));
            QTest::qWait(8);
        }
        // Held still before it lets go, so that nothing goes on after.
        QTest::qWait(250);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, start - QPoint(0, 200));
        QTest::qWait(600);
        return y() - from;
    };
    const qreal middle = dragged(5);
    QVERIFY2(middle > 150 && middle < 250, qPrintable(u"middle moved %1"_s.arg(middle)));
    const qreal slow = dragged(0);
    const qreal fast = dragged(10);
    QVERIFY2(fast > slow * 2.3 && fast < slow * 3.6,
             qPrintable(u"slow %1, fast %2"_s.arg(slow).arg(fast)));
}


/// A webtoon turns nothing, so a click on its left or its right calls the bars like one in
/// the middle; and bars put away by a click stay away however the strip is scrolled.
void CrossesTheSeam::a_webtoons_bars_answer_a_click_anywhere_and_stay_away_once_clicked_away()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripAtRest(true);
    preferences->chooseStripControls(Preferences::StripControls::Discreet);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto bars = [&] { return view->property("barsShown").toBool(); };

    // The welcome's three seconds, and the bars are gone by themselves.
    QTRY_VERIFY_WITH_TIMEOUT(!bars(), 6000);
    for (const qreal side : {0.1, 0.9}) {
        QTest::mouseMove(window, across(view, side));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, side));
        QTRY_VERIFY(bars());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, side));
        QTRY_VERIFY(!bars());
    }
    // A click put them away for good: scrolling alone never calls them back.
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTest::qWait(6000);
    QVERIFY(!bars());
}


/// The bars the welcome took away, after three seconds, come back at rest once the strip was
/// scrolled, as the ones scrolling sent away do: the reader never touched a bar, and
/// « À l'arrêt » did nothing for them.
void CrossesTheSeam::a_webtoons_bars_the_welcome_took_come_back_at_rest()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    auto *preferences =
        engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences"));
    QVERIFY(preferences);
    preferences->chooseStripAtRest(true);
    preferences->chooseStripControls(Preferences::StripControls::Discreet);
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = view->window();
    const auto bars = [&] { return view->property("barsShown").toBool(); };
    QTRY_VERIFY_WITH_TIMEOUT(!bars(), 6000);
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTest::qWait(1000);
    QVERIFY(!bars());
    QTRY_VERIFY_WITH_TIMEOUT(bars(), 7000);
}


/// The foot of a webtoon's chapter offers the next one at the middle of the screen, its
/// first pages already asked for, and the offer goes by itself after fifteen seconds; at the
/// foot, going on brings it back rather than the book's card, and its button opens it.
void CrossesTheSeam::the_foot_of_a_webtoon_chapter_offers_the_next_for_fifteen_seconds()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr, nullptr,
                            &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QTRY_COMPARE(reader->entryCount(), 2);
    QQuickItem *offer = itemNamed(view, u"reader-next-offer"_s);
    QVERIFY(offer);
    QVERIFY(!offer->isVisible());

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(offer->isVisible() && offer->opacity() == 1.0);
    // The card says what it is, « Chapitre suivant », over the chapter's name, and the number
    // of the chapter is written large and faint on its picture.
    QCOMPARE(itemNamed(offer, u"reader-next-offer-caption"_s)->property("text").toString(),
             reader->next().value(u"caption"_s).toString());
    QCOMPARE(itemNamed(offer, u"reader-next-offer-title"_s)->property("text").toString(),
             reader->next().value(u"label"_s).toString());
    QCOMPARE(itemNamed(offer, u"reader-next-offer-number"_s)->property("text").toString(),
             reader->next().value(u"number"_s).toString());
    QTRY_VERIFY(pretend.heard.contains("GET /entries/e13/pages/0 HTTP"));
    QVERIFY(!reader->atTheEnd());
    QTRY_VERIFY_WITH_TIMEOUT(!offer->isVisible(), 17000);

    // Going on at the foot is the offer again, never the book's card.
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(offer->isVisible());
    QVERIFY(!reader->atTheEnd());
    QTRY_VERIFY(offer->opacity() == 1.0);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(offer, u"reader-next-offer-go"_s)));
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
    QTRY_VERIFY(!offer->isVisible());
}


/// The offer has a cross: it puts the card away, and the card does not come back at the
/// foot of this chapter however many times the reader reaches it again — they said no once.
/// Another chapter opened asks again.
void CrossesTheSeam::the_cross_of_the_next_chapter_offer_puts_it_away_for_this_chapter()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr, nullptr,
                            &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QTRY_COMPARE(reader->entryCount(), 2);
    QQuickItem *offer = itemNamed(view, u"reader-next-offer"_s);
    QObject *held = view->findChild<QObject *>(u"reader-next-offer-held"_s);
    QVERIFY(offer && held);
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    QVERIFY(strip);

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(offer->isVisible() && offer->opacity() == 1.0);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(offer, u"reader-next-offer-close"_s)));
    QTRY_VERIFY(!offer->isVisible());
    QVERIFY(!held->property("running").toBool());
    QVERIFY(!reader->atTheEnd());
    QCOMPARE(reader->entryId(), u"e12"_s);

    // Going on at the foot is nothing now; so is leaving it and reaching it again.
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(400);
    QVERIFY(!offer->isVisible());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_VERIFY(!strip->property("atYEnd").toBool());
    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(strip->property("atYEnd").toBool());
    QTest::qWait(400);
    QVERIFY(!offer->isVisible());
    QVERIFY(!view->property("nextOfferClosed").isNull());
    QVERIFY(view->property("nextOfferClosed").toBool());

    // Another chapter opened is another reading: what was put away is forgotten with the
    // chapter it was put away for.
    reader->openNextEntry();
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
    QTRY_VERIFY(!view->property("nextOfferClosed").toBool());
}


/// Escape puts the offer away as the cross does, and before it leaves anything else: with
/// the temporary zoom up it is the zoom that goes first and the offer stays, and the reader
/// stays open after the offer goes.
void CrossesTheSeam::escape_puts_the_next_chapter_offer_away_after_the_temporary_zoom()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr, nullptr,
                            &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QTRY_COMPARE(reader->entryCount(), 2);
    QQuickItem *offer = itemNamed(view, u"reader-next-offer"_s);
    QQuickItem *strip = itemNamed(view, u"reader-strip"_s);
    QVERIFY(offer && strip);

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(offer->isVisible() && offer->opacity() == 1.0);
    strip->setProperty("loupe", 2.0);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(strip->property("loupe").toReal(), 1.0);
    QVERIFY(offer->isVisible());
    QVERIFY(offer->property("shown").toBool());

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!offer->isVisible());
    QVERIFY(itemNamed(window->contentItem(), u"reader-view"_s));
    QCOMPARE(reader->entryId(), u"e12"_s);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(400);
    QVERIFY(!offer->isVisible());
}


/// The cross is a stop of the keys like the button beside it, and says what it does to
/// whoever reads the screen aloud; pressed with the keys, it puts the offer away and the
/// keys stay with the reader.
void CrossesTheSeam::the_cross_of_the_next_chapter_offer_is_reached_by_tab_and_named()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.followed = true;
    pretend.answerFor = [&extras](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s, nullptr, nullptr,
                            &extras);
    };
    qputenv("LEAF_ADDRESS", u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    Boot::run(engine, *qGuiApp, nowhere());
    Reader *reader = nullptr;
    QQuickItem *view = aReaderAtHand(engine, reader);
    QVERIFY(view);
    auto *window = qobject_cast<QQuickWindow *>(view->window());
    QTRY_COMPARE(reader->entryCount(), 2);
    QQuickItem *offer = itemNamed(view, u"reader-next-offer"_s);
    QVERIFY(offer);

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(offer->isVisible() && offer->opacity() == 1.0);
    QQuickItem *cross = itemNamed(offer, u"reader-next-offer-close"_s);
    QVERIFY(cross);
    QCOMPARE(cross->property("label").toString(), Words::closeNextOffer());
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"reader-next-offer-close"_s, 40));
    QVERIFY(!offer->isVisible() || offer->property("shown").toBool());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!offer->isVisible());
    QVERIFY2(focusedName(window) != u"reader-next-offer-close"_s, qPrintable(focusedName(window)));
}


/// A pinch over a strip is a glass and keeps nothing: what is under the fingers grows,
/// the bar at the foot says how to leave, and the width the series keeps is untouched.
/// Escape puts it away before it leaves anything else, and so does a double click.
void CrossesTheSeam::a_pinch_over_a_webtoon_is_a_glass_that_keeps_nothing()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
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
    QTRY_COMPARE(reader->stripWidth(), 1000.0);
    // Said in the chapter's place in the card, which comes up for as long as it is there.
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QQuickItem *said = itemNamed(view, u"reader-entry-name"_s);
    QVERIFY(dock && said);
    const auto glass = [&] { return strip->property("loupe").toReal(); };

    pinch(window, QPointF(across(view, 0.5)), 0.5);
    QTRY_VERIFY(glass() > 1.4);
    QTRY_VERIFY(dock->isVisible() && dock->opacity() > 0);
    QCOMPARE(said->property("text").toString(), Words::readerLoupe());
    QCOMPARE(reader->stripWidth(), 1000.0);
    QVERIFY(!reader->stripOwn());

    // Escape takes the glass and leaves the reader where it is.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(glass(), 1.0);
    QVERIFY(view->isVisible());
    QCOMPARE(said->property("text").toString(), reader->entryLabel());

    pinch(window, QPointF(across(view, 0.5)), 0.5);
    QTRY_VERIFY(glass() > 1.4);
    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_COMPARE(glass(), 1.0);
    QCOMPARE(reader->stripWidth(), 1000.0);
}


/// A held arrow drives a webtoon: it starts at once, moves a little every frame and never
/// by a jump, keeps on through the key's own repeat, and comes to rest soon after the key
/// is let go. A screen at a time, glided, read as jolts (test of 24/11/2026).
void CrossesTheSeam::a_held_arrow_scrolls_a_webtoon_without_a_jolt()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = [](const QByteArray &request) {
        return aBookAnswers(request, u"VERTICAL"_s, nullptr, u"webtoon"_s);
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
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 46);
    const auto y = [&] { return strip->property("contentY").toReal(); };
    const qreal screen = strip->height();
    const qreal top = y();

    // Held for most of a second, with the key's own repeat arriving as it does from a
    // keyboard: presses marked as repeats, which must change nothing.
    QTest::keyPress(window, Qt::Key_Down);
    qreal last = y();
    qreal largest = 0;
    QElapsedTimer held;
    held.start();
    while (held.elapsed() < 700) {
        QTest::qWait(16);
        if (held.elapsed() > 400) {
            QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), true);
            QCoreApplication::sendEvent(window, &repeat);
        }
        largest = qMax(largest, y() - last);
        QVERIFY2(y() >= last, "a held ↓ moved the strip up");
        last = y();
    }
    // It went somewhere, in steps a reader's eye follows: no frame moved a fifth of a
    // screen, where a glided screen moved most of one in a handful of frames.
    QVERIFY(y() - top > screen * 0.2);
    QVERIFY2(largest < screen * 0.2, qPrintable(u"a step of %1 px"_s.arg(largest)));

    // Let go, it comes to rest within a short way and stays there.
    QTest::keyRelease(window, Qt::Key_Down);
    const qreal released = y();
    QTRY_VERIFY(qAbs(strip->property("speed").toReal()) < 0.001);
    const qreal rested = y();
    QVERIFY(rested - released < screen * 0.3);
    QTest::qWait(100);
    QCOMPARE(y(), rested);
    QCOMPARE(reader->firstPage(), stripPageAt(strip, rested + screen / 2));

    // A tap is a short way, not a screen: and ↑ brings it back the same way.
    // Waited for moving first: the speed is still nought before the first frame of it.
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(y() < rested);
    QTRY_VERIFY(qAbs(strip->property("speed").toReal()) < 0.001);
    QVERIFY(rested - y() < screen * 0.3);
}


/// A double click on a third of a whole page is two turns and no zoom, deliberately:
/// telling it from a click would hold back every turn by click for the double-click
/// interval. Only the middle zooms.
void CrossesTheSeam::a_double_click_on_a_third_turns_two_pages_and_zooms_nothing()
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

    QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_COMPARE(reader->display(), before + 2);
    QCOMPARE(zoomOf(view), 1.0);
    QObject *later = view->findChild<QObject *>(u"reader-bars-later"_s);
    QVERIFY(later);
    QVERIFY(!later->property("running").toBool());
}


/// In a manga the page read next is on the left: ← moves a zoomed page towards its left
/// edge, and at that edge turns forward, as the left third does.
void CrossesTheSeam::in_a_manga_the_left_edge_of_a_zoomed_page_turns_it_forward()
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
    QQuickItem *sheet = itemNamed(view, u"reader-sheet"_s);
    QVERIFY(sheet);
    const int before = reader->display();

    for (int step = 0; step < 3; ++step)
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 3.0);
    const qreal x = sheet->property("contentX").toReal();
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_VERIFY(sheet->property("contentX").toReal() < x);
    QCOMPARE(reader->display(), before);
    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Left, "atXBeginning"));
    QCOMPARE(reader->display(), before);
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(reader->display(), before + 1);

    // And → towards the right edge, which turns back, as the right third does.
    for (int step = 0; step < 3; ++step)
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 3.0);
    QVERIFY(!sheet->property("atXEnd").toBool());
    QVERIFY(pressedToTheEdge(window, view, Qt::Key_Right, "atXEnd"));
    QCOMPARE(reader->display(), before + 1);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(reader->display(), before);
}


/// Ctrl = zooms as Ctrl + does — the + needs Shift on many keyboards — and on a French
/// one the key of 0 sends À: Ctrl À gives the whole page back as Ctrl 0 does.
void CrossesTheSeam::ctrl_equals_zooms_and_ctrl_a_grave_gives_the_whole_page_back()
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

    QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 1.5);
    QTest::keyClick(window, Qt::Key_Agrave, Qt::ControlModifier);
    QTRY_COMPARE(zoomOf(view), 1.0);
}
