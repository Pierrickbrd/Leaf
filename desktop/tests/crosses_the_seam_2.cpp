#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;


/// The whole frame of a reimport is reached with the keys: Tab arrives on a switch and
/// Space turns it, with no pointer.
void CrossesTheSeam::the_reimport_frame_is_walked_with_the_keys_alone()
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
    bool onASwitch = false;
    for (int step = 0; step < 40 && !onASwitch; ++step) {
        QTest::keyClick(drop.window, Qt::Key_Tab);
        const QQuickItem *at = qobject_cast<QQuickItem *>(drop.window->activeFocusItem());
        for (const QQuickItem *up = at; up && !onASwitch; up = up->parentItem())
            onASwitch = up->objectName().startsWith(u"review-switch-"_s);
    }
    QVERIFY(onASwitch);
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_VERIFY(drop.review()->importLabel() != before);
}


/// A chapter is replaced from the pages of another volume: nothing travels while the
/// range is looked at, narrowing it asks the server again with the pages counted from 0,
/// and only « Remplacer le chapitre » sends the archive.
void CrossesTheSeam::a_chapter_is_replaced_from_a_volume_menu()
{
    AReimport drop;
    const QByteArray chapters =
        R"([{"id":"c5","number":5,"title":null,"from":0,"to":61,"becomesFrom":0,"becomesTo":61,)"
        R"("outcome":"KEEP"},{"id":"c6","number":6,"title":"Couleurs froides","from":62,)"
        R"("to":120,"becomesFrom":62,"becomesTo":123,"outcome":"REPLACE"}])";
    QVERIFY(drop.drop("CHAPTER", "c6", u"Couleurs froides"_s, {u"Tome 2 v2.cbz"_s}, "",
                      AReimport::held("e2", 2, 188),
                      R"("splice":{"pagesBefore":188,"pagesAfter":191,"chapters":)" + chapters
                          + R"(,"page":111,"pageBecomes":111})"));
    QCOMPARE(drop.review()->title(), u"Remplacer un chapitre du tome 2"_s);
    QVERIFY(drop.framed({}));
    QVERIFY(shownNamed(drop.window->contentItem(), u"review-splice"_s));
    QCOMPARE(drop.heardTimes("PUT /import/"), 0);

    QQuickItem *to = drop.named(u"review-splice-to"_s);
    QVERIFY(to);
    clickOn(drop.window, to);
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    for (const char digit : {'1', '2', '4'})
        QTest::keyClick(drop.window, digit);
    // Leaving the field is what applies it, as Return does.
    QTest::keyClick(drop.window, Qt::Key_Tab);
    const auto asked = [&drop] {
        return drop.lastAnnounced()
            .value(u"files"_s)
            .toArray()
            .first()
            .toObject()
            .value(u"splice"_s)
            .toObject()
            .value(u"to"_s)
            .toInt();
    };
    QTRY_COMPARE(asked(), 123);
    QVERIFY(drop.heardTimes("DELETE /import/") >= 1);
    QCOMPARE(drop.heardTimes("PUT /import/"), 0);

    QCOMPARE(drop.review()->importLabel(), u"Remplacer le chapitre"_s);
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
}


/// An universe is reimported from the header of one of its series: the series the
/// library holds elsewhere is moved in on one click, and the commit names that move
/// and creates nothing in its place.
void CrossesTheSeam::a_universe_is_reimported_from_a_series_header()
{
    AReimport drop;
    QVERIFY(drop.drop("UNIVERSE", "u1", u"Dragon Ball"_s,
                      {u"Dragon Ball/Tome 01.cbz"_s, u"Dragon Ball Super/Tome 01.cbz"_s},
                      AReimport::match(u"Dragon Ball/Tome 01.cbz"_s, "SAME") + ","
                          + AReimport::match(u"Dragon Ball Super/Tome 01.cbz"_s, "REPLACE",
                                             R"("number":1,"differs":["pages"],"present":)"
                                                 + AReimport::held("e9", 1, 180),
                                             R"({"pages":200})"),
                      "",
                      R"("moves":[{"workId":"w-super","name":"Dragon Ball Super","from":"",)"
                      R"("at":"Dragon Ball Super","matched":"TITLE"}])"));
    QCOMPARE(drop.review()->title(), u"Réimporter Dragon Ball"_s);
    QVERIFY(drop.framed(u"Dragon Ball Super"_s));

    QVERIFY(shownNamed(drop.window->contentItem(), u"review-alarming"_s));
    QVERIFY(drop.clicked(u"review-choice-move"_s));
    QTRY_VERIFY(drop.heardTimes("POST /import ") >= 2);
    QTRY_COMPARE(drop.imports->cards().at(0).stage, Card::Stage::Reviewing);
    QVERIFY2(drop.review()->importable(), qPrintable(drop.review()->importLabel()));
    QVERIFY(drop.clicked(u"review-import"_s));
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.heardTimes("/commit") >= 1);
    const QJsonObject commit = bodySent(drop.pretend.heard, "POST /import/imp_r/commit");
    QVERIFY(commit.value(u"move"_s).toArray().contains(u"w-super"_s));
    QVERIFY(drop.lastAnnounced().value(u"target"_s).toObject().value(u"kind"_s).toString()
            == u"UNIVERSE"_s);
}


/// A ComicInfo folder stops, and the frame opens on what it lacks: the series, whose reading
/// direction nobody said. That is the one thing on the sheet in red — its chip on the
/// alert's wash, and the sentence under the fields in the alert's ink. The bar counts the
/// card while the window is shut, and opening it again goes back to the question rather
/// than to a transfer that never began.
void CrossesTheSeam::a_comicInfo_folder_opens_on_what_it_lacks_and_says_it_in_red()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    auto *theme = drop.engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);

    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-start-text"_s),
                 Words::next());
    QVERIFY(drop.framed());
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-sheet-title"_s),
             u"Blue Period"_s);
    QQuickItem *lack = drop.named(u"review-lack-readingDirection"_s);
    QVERIFY(lack && lack->isVisible());
    QCOMPARE(lack->property("color").value<QColor>(), theme->alert());
    QCOMPARE(spokenName(lack), Words::missing());
    // Taken from a ComicInfo, the title says so nowhere: it shows what it holds.
    QVERIFY(!drop.named(u"review-chip-title"_s));
    QQuickItem *titleLack = drop.named(u"review-lack-title"_s);
    QVERIFY(titleLack && !titleLack->isVisible());
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-sheet-note-0-text"_s),
             Words::readingDirectionUnsaid());
    QQuickItem *note = drop.named(u"review-sheet-note-0-text"_s);
    QCOMPARE(note->property("color").value<QColor>(), theme->alert());

    QQuickItem *cross = drop.named(u"import-close"_s);
    QVERIFY(cross);
    QVERIFY(QMetaObject::invokeMethod(cross, "triggered"));
    QTRY_VERIFY(!drop.dialog->property("visible").toBool());
    QTRY_COMPARE(drop.named(u"import-button"_s)->property("value").toString(),
                 Words::decisionsWaiting(1));
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "show"));
    QTRY_VERIFY(drop.dialog->property("opened").toBool());
    // Shut on the frame, reopened on the frame: nothing was sent, so nothing moved the
    // reader on.
    QCOMPARE(drop.phase(), drop.phaseNamed("verifying"));
}


/// A card refused for a declaration out of place is opened on first, and its sheet's
/// « Retirer » takes it away from the keys alone, the way any button of the frame is
/// pressed: until then, nothing on screen could take a failed card out of the queue.
void CrossesTheSeam::a_failed_card_is_removed_from_its_sheet_with_the_keys()
{
    ADroppedFolder drop;
    drop.alsoMisnested = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-sheet-title"_s),
                 u"Monde"_s);
    QQuickItem *remove = drop.named(u"review-remove"_s);
    QVERIFY(remove);
    QTRY_VERIFY(remove->isVisible());
    QCOMPARE(remove->property("label").toString(), Words::removeIt());
    QVERIFY(remove->property("activeFocusOnTab").toBool());

    remove->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(remove->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(drop.imports->rowCount({}), 1);
    QTRY_VERIFY(!drop.named(u"review-remove"_s)->isVisible());
    // The keys are not left on a button that is gone.
    QTRY_VERIFY(drop.window->activeFocusItem()
                && drop.window->activeFocusItem()->isVisible());
}


/// What is typed in the sheet is what travels: Enter puts it on the card, « Importer »
/// drops the session it was announced with and announces the folder again carrying it,
/// and the window goes on to watch the transfer.
void CrossesTheSeam::a_value_typed_in_the_sheet_is_what_the_library_receives()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QVERIFY(drop.saysTheDirection());
    QVERIFY(drop.framed());
    QQuickItem *title = drop.named(u"review-field-title"_s);
    QVERIFY(title);
    clickOn(drop.window, title);
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    typeInto(drop.window, u"Période bleue"_s);
    drop.pretend.heard.clear();
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(textOn(drop.review(), u"title"_s), u"Période bleue"_s);
    // Nothing travels on Enter: a session per key pressed is a session nobody claims.
    QVERIFY2(!drop.pretend.heard.contains("POST /import "), drop.pretend.heard.constData());

    QQuickItem *go = drop.named(u"review-import"_s);
    QVERIFY(go);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    // « Suivant » sends nothing: the corrected card is announced again at « Importer ».
    QVERIFY2(!drop.pretend.heard.contains("POST /import "), drop.pretend.heard.constData());
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.pretend.heard.contains("POST /import "));
    const qsizetype dropped = drop.pretend.heard.indexOf("DELETE /import/imp_d");
    QVERIFY2(dropped >= 0, drop.pretend.heard.constData());
    QVERIFY(drop.pretend.heard.indexOf("POST /import ") > dropped);
    const QJsonArray sidecars =
        bodySent(drop.pretend.heard, "POST /import ").value(u"sidecars"_s).toArray();
    const auto work = std::ranges::find_if(sidecars, [](const QJsonValue &one) {
        return one.toObject().value(u"path"_s).toString() == u"work.json"_s;
    });
    QVERIFY2(work != sidecars.end(), drop.pretend.heard.constData());
    QCOMPARE(QJsonDocument::fromJson(work->toObject().value(u"json"_s).toString().toUtf8())
                 .object()
                 .value(u"title"_s)
                 .toString(),
             u"Période bleue"_s);
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-steps-on"_s),
             Words::importStep(3));
}


/// The foot of each step carries two buttons, each with a capital: « Vider » and
/// « Suivant » over the cards, « Précédent » and « Suivant » over the frame, « Précédent »
/// and « Importer tout » over the transfers not yet sent. « Voir le détail » is nowhere.
void CrossesTheSeam::each_step_wears_its_two_buttons_and_the_detail_link_is_gone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QQuickItem *root = drop.window->contentItem();
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::emptyTheQueue());
    QCOMPARE(textNamed(root, u"import-start-text"_s), Words::next());
    QVERIFY(hiddenNamed(root, u"import-send"_s));
    QVERIFY(!itemNamed(root, u"import-see-detail"_s));

    QVERIFY(drop.framed());
    QCOMPARE(drop.named(u"review-back"_s)->property("label").toString(), Words::previous());
    QCOMPARE(textNamed(root, u"review-import-text"_s), Words::next());

    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::previous());
    QCOMPARE(textNamed(root, u"import-send-text"_s), Words::importAll());
    QVERIFY(hiddenNamed(root, u"import-start"_s));
    QVERIFY(!itemNamed(root, u"import-see-detail"_s));
}


/// « Suivant » over the frame goes to the third step without sending, the lines there are
/// ready with a round button each, and only a button starts a transfer — after which the
/// foot still says « Précédent » and « Importer tout » stays for what is left.
void CrossesTheSeam::the_third_step_waits_for_a_button_before_anything_is_sent()
{
    ADroppedFolder drop;
    drop.transfers = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QCOMPARE(drop.imports->cards().at(0).stage, Card::Stage::Ready);
    QVERIFY(!drop.imports->cards().at(0).road.confirmed);
    QCOMPARE(drop.heardTimes("/commit"), 0);
    QCOMPARE(drop.heardTimes("PUT /import/"), 0);
    QCOMPARE(drop.tally->launched(), 0);

    QVERIFY(drop.importNow());
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QTRY_VERIFY(drop.tally->launched() > 0);
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::previous());
    // Nothing is left that « Importer tout » would send: the button is grey.
    QTRY_VERIFY(!drop.named(u"import-send"_s)->property("ready").toBool());
}


/// « Précédent » over the transfers is the way back to the checking step whether or not a
/// line has gone, and it gives nothing up: the line is still in the list, still sending,
/// and « Suivant » over the frame — drawn read-only, the line being let go — leads back to
/// the transfers where the send went on. It used to turn into « Déposer autre chose »
/// and empty the list.
void CrossesTheSeam::going_back_from_the_transfers_keeps_the_line_and_next_comes_back_to_the_send()
{
    ADroppedFolder drop;
    drop.transfers = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.tally->launched() > 0);
    QTRY_VERIFY(drop.tally->started());
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::previous());
    const quint64 token = drop.imports->cards().at(0).token;

    QVERIFY(drop.clicked(u"import-back"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("verifying"));
    // Nothing was given up on the way: the line is there and the send was not stopped.
    QCOMPARE(drop.imports->count(), 1);
    QCOMPARE(drop.imports->cards().at(0).token, token);
    QVERIFY(drop.tally->launched() > 0);
    QVERIFY(!Carrier::correctable(drop.imports->cards().at(0)));
    QCOMPARE(drop.heardTimes("DELETE "), 0);
    // The frame knows the line without letting it be corrected, and « Suivant » is on.
    QQuickItem *next = nullptr;
    QTRY_VERIFY((next = drop.named(u"review-import"_s)) && next->isVisible()
                && next->property("ready").toBool());
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-import-text"_s), Words::next());

    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QCOMPARE(drop.imports->count(), 1);
    QTRY_VERIFY(drop.named(u"import-recap-line-Koro Quest-go"_s)->isVisible());
    QVERIFY(drop.tally->launched() > 0);
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::previous());
    QCOMPARE(drop.heardTimes("DELETE "), 0);
}


/// The third step is one list and a total, before and after a line goes: the cards of the
/// queue are gone from it, and with them the ticks nobody could tell the use of.
void CrossesTheSeam::the_third_step_says_what_is_about_to_travel_in_one_list_before_and_after_it_goes()
{
    ADroppedFolder drop;
    drop.transfers = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));

    QTRY_VERIFY(drop.named(u"import-recap"_s)->isVisible());
    QVERIFY(!itemNamed(drop.window->contentItem(), u"import-rows"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-recap-title"_s),
             Words::recapTitle(drop.tally->toSendFiles()));
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-recap-about"_s),
             Words::recapAbout(drop.tally->toSendBytes(), drop.imports->count()));

    // The lines add up to the total above them: the same sum, asked of each card.
    const auto roles = drop.imports->roleNames();
    const int volumes = roles.key("volumes");
    const int bytes = roles.key("bytes");
    int files = 0;
    qint64 weight = 0;
    for (int row = 0; row < drop.imports->rowCount(); ++row) {
        files += drop.imports->data(drop.imports->index(row), volumes).toInt();
        weight += drop.imports->data(drop.imports->index(row), bytes).toLongLong();
    }
    QCOMPARE(files, drop.tally->toSendFiles());
    QCOMPARE(weight, drop.tally->toSendBytes());

    // The bar's room is kept from the start, the bar unseen in it: appearing, it pushed
    // the banner taller and everything under it down, a jump as the first bytes went.
    QQuickItem *bar = drop.named(u"import-recap-bar"_s);
    QVERIFY(bar);
    QVERIFY2(bar->isVisible(), "the bar takes no room until it shows");
    QCOMPARE(bar->opacity(), 0.0);
    QVERIFY(drop.importNow());
    QTRY_VERIFY(drop.tally->launched() > 0);
    QVERIFY(drop.named(u"import-recap"_s)->isVisible());
    QTRY_VERIFY(textNamed(drop.window->contentItem(), u"import-recap-title"_s)
                    .startsWith(u"Envoi"_s));
}


/// Every file is up and the server is still re-reading, fingerprinting and filing: several
/// silent seconds on which the banner kept saying « Envoi en cours : 1 sur 1 », a count that
/// was over. It says « Finalisation… » and its bar stops measuring and sweeps, until the
/// server answers.
void CrossesTheSeam::the_banner_says_finalising_while_the_server_files_what_was_sent()
{
    ADroppedFolder drop;
    drop.answersTheSend = true;
    drop.pretend.holdBack = [](const QByteArray &request) {
        return request.startsWith("POST /import/") && request.contains("/commit");
    };
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QVERIFY(drop.importNow());

    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-recap-title"_s),
                 Words::finalisingTitle());
    QVERIFY(drop.tally->filing());
    QVERIFY(drop.named(u"import-recap-bar-sweep"_s)->isVisible());
    QVERIFY(!drop.named(u"import-recap-bar-fill"_s)->isVisible());

    drop.pretend.holdBack = nullptr;
    drop.pretend.release();
    QTRY_VERIFY(drop.tally->finished());
    QVERIFY(!drop.tally->filing());
    QVERIFY(textNamed(drop.window->contentItem(), u"import-recap-title"_s)
            != Words::finalisingTitle());
    QVERIFY(!drop.named(u"import-recap-bar-sweep"_s)->isVisible());
}


/// The three marks at the end of a line stand in slots of their own: the round button is
/// at one x whether the cross shows or not, « État » is centred over it, and the numbers
/// end where their headers do. Sending the line makes the cross appear, and nothing moves.
void CrossesTheSeam::the_round_button_does_not_move_when_the_cross_appears_and_the_cross_puts_the_line_back()
{
    ADroppedFolder drop;
    drop.transfers = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QQuickItem *root = drop.window->contentItem();

    QQuickItem *go = nullptr;
    QQuickItem *cross = nullptr;
    QTRY_VERIFY((go = drop.named(u"import-recap-line-Koro Quest-go"_s)) && go->isVisible());
    QVERIFY((cross = drop.named(u"import-recap-line-Koro Quest-cancel"_s)));
    QVERIFY(laidOut(drop.window));
    const auto leftOf = [root](QQuickItem *one) { return one->mapToItem(root, QPointF()).x(); };
    const qreal where = leftOf(go);
    QCOMPARE(go->property("kind").toString(), u"play"_s);
    QVERIFY(!cross->isVisible());

    // « État » is centred over the button, and the numbers end under their headers.
    QQuickItem *state = drop.named(u"import-recap-header-state"_s);
    QVERIFY(state);
    QVERIFY(qAbs(leftOf(state) + state->width() / 2 - (where + go->width() / 2)) <= 1.5);
    for (const auto &[header, cell] :
         {std::pair{u"import-recap-header-volumes"_s, u"import-recap-line-Koro Quest-count"_s},
          std::pair{u"import-recap-header-size"_s, u"import-recap-line-Koro Quest-size"_s}}) {
        QQuickItem *head = drop.named(header);
        QQuickItem *number = drop.named(cell);
        QVERIFY2(head && number, qPrintable(header));
        QVERIFY2(qAbs(leftOf(head) + head->width() - (leftOf(number) + number->width())) <= 1.5,
                 qPrintable(header));
    }

    clickOn(drop.window, go);
    QTRY_COMPARE(go->property("kind").toString(), u"pause"_s);
    QTRY_VERIFY(cross->isVisible());
    QVERIFY(laidOut(drop.window));
    QCOMPARE(leftOf(go), where);

    clickOn(drop.window, cross);
    QTRY_VERIFY2(drop.heardTimes("DELETE /import/") >= 1, drop.pretend.heard.constData());
    QTRY_COMPARE(drop.imports->cards().at(0).stage, Card::Stage::Ready);
    QTRY_COMPARE(go->property("kind").toString(), u"play"_s);
    QTRY_VERIFY(!cross->isVisible());
    QCOMPARE(drop.imports->count(), 1);
    QCOMPARE(leftOf(go), where);
    // Back to « Précédent »: nothing has gone.
    QCOMPARE(drop.named(u"import-back"_s)->property("label").toString(), Words::previous());
}


/// The checking box under the list: read-only, there when the first step chose it and gone
/// when it did not, and its sentence is the first thing a short window drops.
void CrossesTheSeam::the_third_step_recalls_the_check_and_drops_its_sentence_first()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));

    drop.window->resize(1400, 1000);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"import-recap-verify"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-recap-verify-check-label"_s),
             Words::verifyEachFile());
    QTRY_VERIFY(!textNamed(drop.window->contentItem(), u"import-recap-verify-check-aside"_s)
                     .isEmpty());

    drop.window->resize(800, 560);
    QVERIFY(laidOut(drop.window));
    QTRY_VERIFY(textNamed(drop.window->contentItem(), u"import-recap-verify-check-aside"_s)
                    .isEmpty());
    QVERIFY(shownNamed(drop.window->contentItem(), u"import-recap-verify"_s));

    drop.imports->setVerifying(false);
    QTRY_VERIFY(hiddenNamed(drop.window->contentItem(), u"import-recap-verify"_s));
}


/// « Précédent » over the frame goes back to the cards and loses nothing dropped; over the
/// transfers not yet sent it goes back to the frame, and from there to the cards again.
void CrossesTheSeam::previous_walks_back_one_step_at_a_time_and_loses_nothing()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));

    QVERIFY(drop.clicked(u"import-back"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("verifying"));
    QVERIFY(drop.clicked(u"review-back"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("proposing"));
    QCOMPARE(drop.imports->count(), 1);
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-steps-on"_s),
             Words::importStep(1));
    QTRY_VERIFY(drop.named(u"import-start"_s)->isVisible());
}


/// A window shut over the first step while the reading finishes reopens on the first step:
/// it used to reopen on the transfers as soon as nothing was read or asked any more, for a
/// reader who had sent nothing.
void CrossesTheSeam::a_reading_that_ends_while_the_window_is_shut_reopens_on_the_same_step()
{
    ADroppedFolder drop;
    drop.slow = 2;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QCOMPARE(drop.phase(), drop.phaseNamed("proposing"));
    QVERIFY(drop.imports->foldersToRead() > 0);
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "close"));
    QTRY_VERIFY(!drop.dialog->property("visible").toBool());

    QTRY_COMPARE_WITH_TIMEOUT(drop.imports->foldersToRead(), 0, 60000);
    QTRY_COMPARE_WITH_TIMEOUT(drop.tally->reading(), 0, 60000);
    QCOMPARE(drop.tally->launched(), 0);

    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "show"));
    QTRY_VERIFY(drop.dialog->property("opened").toBool());
    QCOMPARE(drop.phase(), drop.phaseNamed("proposing"));
    QCOMPARE(textNamed(drop.window->contentItem(), u"import-steps-on"_s),
             Words::importStep(1));
}


/// Left on the third step before « Importer », the window reopens there; left on the frame,
/// it reopens on the frame.
void CrossesTheSeam::the_window_reopens_on_the_step_it_was_left_on()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "close"));
    QTRY_VERIFY(!drop.dialog->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "show"));
    QTRY_VERIFY(drop.dialog->property("opened").toBool());
    QCOMPARE(drop.phase(), drop.phaseNamed("verifying"));

    QVERIFY(drop.clicked(u"review-import"_s));
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "close"));
    QTRY_VERIFY(!drop.dialog->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(drop.dialog, "show"));
    QTRY_VERIFY(drop.dialog->property("opened").toBool());
    QCOMPARE(drop.phase(), drop.phaseNamed("watching"));
}


/// « Importer » over a series the library holds elsewhere does not go on to the
/// transfers: the card now waits for its tick, and the window goes back to the cards
/// where that tick is asked — it went on to watch a transfer that never began.
void CrossesTheSeam::importing_a_series_that_would_move_goes_back_to_its_question()
{
    ADroppedFolder drop;
    drop.extra = R"(,"moves":[{"workId":"w-1","matched":"IDENTITY","name":"Blue Period",)"
                 R"("from":"/srv/leaf/library/Mangas/Blue Period","at":""}])";
    drop.directed = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QVERIFY(drop.framed());
    QQuickItem *go = drop.named(u"review-import"_s);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QTRY_COMPARE(drop.imports->deciding(), 1);
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("proposing"));
}


/// « Suivant » beside a series that a duplicate number holds back does not leave the
/// checking step: it shows that series, field and all, and nothing moves. It used to send
/// the others on and the window back to the cards, to a series « À vérifier » that its
/// reader then had to find again.
void CrossesTheSeam::going_on_beside_a_series_held_back_shows_that_series_and_stays_on_the_step()
{
    ADroppedFolder drop;
    drop.alsoDoubled = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);
    QTRY_COMPARE(drop.tally->blocked(), 1);
    // Looking at the whole drop, which is not the series held back.
    review->view()->select(u"all"_s);
    const QString held = QString::number(drop.imports->cards().at(1).token) + u'/';
    QVERIFY(!review->sheet().value(u"id"_s).toString().startsWith(held));

    QQuickItem *go = drop.named(u"review-import"_s);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QTRY_VERIFY2(review->sheet().value(u"id"_s).toString().startsWith(held),
                 qPrintable(review->sheet().value(u"id"_s).toString()));
    QCOMPARE(drop.phase(), drop.phaseNamed("verifying"));
    // Nothing was prepared, let go or sent on the way.
    QCOMPARE(drop.tally->launched(), 0);
    QCOMPARE(drop.imports->cards().at(0).stage, Card::Stage::Ready);
    QCOMPARE(drop.heardTimes("PUT /import/"), 0);
}


/// Twenty heavy folders dropped behind a series to check: « Suivant » is offered as
/// soon as that one has stopped, and the frame opened then takes the others in as they
/// are read. The button waited for the whole walk, and at fifty series a reader sat in
/// front of a list that was ready to be looked at.
void CrossesTheSeam::the_frame_opens_while_the_drop_is_still_read()
{
    ADroppedFolder drop;
    drop.slow = 20;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QQuickItem *start = drop.named(u"import-start"_s);
    QVERIFY(start);
    QVERIFY(drop.imports->foldersToRead() > 0);
    QVERIFY(start->property("ready").toBool());

    QVERIFY(drop.framed());
    QVERIFY(drop.imports->foldersToRead() > 0);
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);
    const qsizetype nodes = review->rail().size();
    QTRY_COMPARE_WITH_TIMEOUT(drop.imports->foldersToRead(), 0, 60000);
    QTRY_VERIFY(review->rail().size() > nodes);
}


/// Fifty series are crossed with Tab in a bounded number of presses, each stop in the
/// order the frame is read: the tree and the list are one stop each, walked with the
/// arrows. A stop per line was a hundred presses between the filters and « Importer ».
void CrossesTheSeam::fifty_series_are_crossed_with_the_keys_in_a_bounded_number_of_presses()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    // The whole drop chosen in the tree: a list of series, each with its box.
    drop.review()->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    keysInCharge(drop.window);
    QQuickItem *sheet = drop.named(u"review-sheet"_s);
    QVERIFY(sheet);
    QVERIFY(pressedUntil(drop.window, u"review-filter-0"_s, Qt::Key_Tab, Qt::NoModifier,
                         60));

    const QStringList zones{u"review-filter-"_s, u"review-node-"_s, u"role-chip-"_s,
                            u"review-next"_s,    u"review-tick-all"_s, u"review-line-"_s,
                            u"<sheet>"_s,        u"review-back"_s,  u"review-import"_s};
    const auto zoneOf = [&](QQuickItem *item) -> qsizetype {
        for (QQuickItem *at = item; at; at = at->parentItem()) {
            if (at == sheet)
                return zones.indexOf(u"<sheet>"_s);
        }
        const QString name = item ? item->objectName() : QString();
        return std::ranges::find_if(zones, [&name](const QString &one) {
                   return name.startsWith(one);
               }) - zones.begin();
    };
    QStringList walked;
    qsizetype reached = 0;
    int presses = 0;
    while (focusedName(drop.window) != u"review-import"_s && presses < 40) {
        walked << focusedName(drop.window);
        const qsizetype at = zoneOf(drop.window->activeFocusItem());
        QVERIFY2(at < zones.size() && at >= reached, qPrintable(walked.join(u" → "_s)));
        reached = at;
        QTest::keyClick(drop.window, Qt::Key_Tab);
        ++presses;
    }
    walked << focusedName(drop.window);
    QVERIFY2(presses <= 15, qPrintable(u"%1 presses: "_s.arg(presses)
                                       + walked.join(u" → "_s)));
    for (const QString &zone : {u"review-node-"_s, u"review-next"_s, u"review-tick-all"_s,
                                u"review-line-"_s}) {
        QVERIFY2(std::ranges::any_of(walked, [&zone](const QString &one) {
                     return one.startsWith(zone);
                 }),
                 qPrintable(walked.join(u" → "_s)));
    }

    // In the list, End reaches the last line and brings it in sight; Home the first.
    for (int press = 0; press < 40 && !focusedName(drop.window).startsWith(u"review-line-"_s);
         ++press)
        QTest::keyClick(drop.window, Qt::Key_Tab, Qt::ShiftModifier);
    QVERIFY(focusedName(drop.window).startsWith(u"review-line-"_s));
    const QVariantList rows = drop.review()->rows();
    qsizetype first = -1;
    qsizetype last = -1;
    for (qsizetype at = 0; at < rows.size(); ++at) {
        if (rows.at(at).toMap().value(u"header"_s).toBool())
            continue;
        if (first < 0)
            first = at;
        last = at;
    }
    QVERIFY(last > first);
    QTest::keyClick(drop.window, Qt::Key_End);
    QTRY_COMPARE(focusedName(drop.window), u"review-line-%1"_s.arg(last));
    QVERIFY(laidOut(drop.window));
    QQuickItem *line = drop.window->activeFocusItem();
    const QRectF drawn = line->mapRectToScene(QRectF(0, 0, line->width(), line->height()));
    QTRY_VERIFY2(drop.zone(u"review-list-flick"_s).contains(
                     line->mapRectToScene(QRectF(0, 0, line->width(), line->height()))),
                 qPrintable(u"the last line at %1, the list down to %2"_s
                                .arg(drawn.bottom())
                                .arg(drop.zone(u"review-list-flick"_s).bottom())));
    QTest::keyClick(drop.window, Qt::Key_Home);
    QTRY_COMPARE(focusedName(drop.window), u"review-line-%1"_s.arg(first));
}


/// A card read while the list is looked at adds a line, and every line is built again:
/// the list stays where it was scrolled, and the line that held the keys still holds them.
/// They fell on the window, and the next arrow went nowhere.
void CrossesTheSeam::the_list_keeps_its_place_when_a_series_is_read_meanwhile()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    drop.review()->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    keysInCharge(drop.window);
    for (int press = 0; press < 40 && !focusedName(drop.window).startsWith(u"review-line-"_s);
         ++press)
        QTest::keyClick(drop.window, Qt::Key_Tab);
    QVERIFY(focusedName(drop.window).startsWith(u"review-line-"_s));
    for (int press = 0; press < 15; ++press)
        QTest::keyClick(drop.window, Qt::Key_Down);
    QVERIFY(laidOut(drop.window));
    QQuickItem *flick = drop.named(u"review-list-flick"_s);
    QVERIFY(flick);
    const qreal scrolled = flick->property("contentY").toReal();
    QVERIFY2(scrolled > 0, "fifteen lines down, the list had not moved");
    const qreal tall = drop.window->activeFocusItem()->height();
    const auto heldId = [&drop] {
        QQuickItem *held = drop.window->activeFocusItem();
        return held && held->objectName().startsWith(u"review-line-"_s)
            ? held->property("row").toMap().value(u"id"_s).toString() : QString();
    };
    const QString held = heldId();
    QVERIFY(!held.isEmpty());

    const qsizetype before = drop.review()->rows().size();
    const QString late = drop.library.filePath(u"Zz Tardive"_s);
    QVERIFY(ADroppedFolder::aComicInfoSeries(late, u"Zz Tardive"_s, 1));
    drop.offers->offer({late});
    QTRY_VERIFY_WITH_TIMEOUT(drop.review()->rows().size() > before, 20000);
    QVERIFY(laidOut(drop.window));
    QTRY_COMPARE(heldId(), held);
    QVERIFY2(qAbs(flick->property("contentY").toReal() - scrolled) <= tall,
             qPrintable(u"scrolled at %1, now at %2"_s.arg(scrolled)
                            .arg(flick->property("contentY").toReal())));
    // And the next arrow moves from there.
    QTest::keyClick(drop.window, Qt::Key_Down);
    QTRY_VERIFY(!heldId().isEmpty() && heldId() != held);
}


/// « Tout » under « À revoir » ticks the twenty ComicInfo series, one direction chosen in the
/// panel that takes the sheet's place and « Appliquer aux 20 » write it in each, and
/// « Importer » announces each again carrying it — twenty sheets, one press.
void CrossesTheSeam::ticking_all_then_applying_a_direction_reaches_each_announcement()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    QQuickItem *toReview = drop.named(u"review-filter-1"_s);
    QVERIFY(toReview);
    clickOn(drop.window, toReview);
    QTRY_COMPARE(review->view()->filter(), int(Review::Filter::ToReview));
    QVERIFY(laidOut(drop.window));

    QQuickItem *all = drop.named(u"review-tick-all"_s);
    QVERIFY(all && all->isVisible());
    clickOn(drop.window, all);
    QTRY_COMPARE(review->ticks()->ticked(), 20);
    QCOMPARE(all->property("checked").toBool(), true);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-grouped"_s));
    QVERIFY(!shownNamed(drop.window->contentItem(), u"review-sheet"_s));
    // Said to a screen reader too, with the number ticked.
    QAccessibleInterface *spoken = QAccessible::queryAccessibleInterface(all);
    QVERIFY(spoken);
    QCOMPARE(spoken->text(QAccessible::Description), Words::tickedCount(20));
    QVERIFY(laidOut(drop.window));

    const QVariantList fields = review->ticks()->grouped().value(u"fields"_s).toList();
    const auto direction = std::ranges::find_if(fields, [](const QVariant &one) {
        return one.toMap().value(u"key"_s).toString() == u"readingDirection"_s;
    });
    QVERIFY(direction != fields.end());
    const QVariantList choices = direction->toMap().value(u"choices"_s).toList();
    const qsizetype rightToLeft = std::ranges::find_if(choices, [](const QVariant &one) {
                                      return one.toMap().value(u"value"_s).toString()
                                             == u"RIGHT_TO_LEFT"_s;
                                  }) - choices.begin();
    QVERIFY(rightToLeft < choices.size());
    const QString select = u"review-grouped-readingDirection"_s;
    QQuickItem *field = fieldOf(drop.named(select));
    QVERIFY(field);
    clickOn(drop.window, field);
    QQuickItem *option = nullptr;
    QTRY_VERIFY((option = drop.named(select + u'-' + QString::number(rightToLeft)))
                && option->isVisible());
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, option);
    QQuickItem *apply = drop.named(u"review-apply"_s);
    QVERIFY(apply);
    QTRY_VERIFY(apply->property("ready").toBool());
    QCOMPARE(apply->property("label").toString(), review->ticks()->grouped().value(u"applyLabel"_s));
    clickOn(drop.window, apply);
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-grouped-outcome"_s),
                 Words::groupedOutcome(20, 0, 0));

    // Each sheet says it, as its own direction.
    int said = 0;
    for (const Card &card : drop.imports->cards()) {
        const auto sheet = std::ranges::find(card.road.sheets, QString(), &Facts::Sheet::at);
        if (sheet == card.road.sheets.cend())
            continue;
        const auto one = std::ranges::find(sheet->fields, u"readingDirection"_s,
                                           &Facts::Field::key);
        if (one != sheet->fields.cend() && one->edited) {
            QCOMPARE(one->value.toString(), u"RIGHT_TO_LEFT"_s);
            ++said;
        }
    }
    QCOMPARE(said, 20);

    drop.pretend.heard.clear();
    QQuickItem *go = drop.named(u"review-import"_s);
    QVERIFY(go);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QVERIFY(drop.importNow());
    QTRY_VERIFY_WITH_TIMEOUT(drop.heardTimes("POST /import ") >= 20, 30000);
    int carried = 0;
    const QByteArray line = "POST /import ";
    for (qsizetype at = drop.pretend.heard.indexOf(line); at >= 0;
         at = drop.pretend.heard.indexOf(line, at + 1)) {
        const QJsonArray sidecars = bodySent(drop.pretend.heard.mid(at), line)
                                        .value(u"sidecars"_s)
                                        .toArray();
        for (const QJsonValue &one : sidecars) {
            if (one.toObject().value(u"path"_s).toString() != u"work.json"_s)
                continue;
            const QJsonObject work =
                QJsonDocument::fromJson(one.toObject().value(u"json"_s).toString().toUtf8())
                    .object();
            if (work.value(u"readingDirection"_s).toString() == u"RIGHT_TO_LEFT"_s)
                ++carried;
        }
    }
    QVERIFY2(carried == 20, qPrintable(u"%1 work.json carry it"_s.arg(carried)));
}


/// A volume's chapters are one line of its sheet, their name and the button that opens
/// their window, as the drawing has them: a list bounded beside the name showed eight of
/// them with their titles cut, and put the button under it, out of sight.
void CrossesTheSeam::the_chapters_of_a_volume_are_a_button_beside_their_name()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QVariantList rows = review->rows();
    const auto volume = std::ranges::find_if(rows, [](const QVariant &one) {
        return !one.toMap().value(u"header"_s).toBool();
    });
    QVERIFY(volume != rows.end());
    review->view()->select(volume->toMap().value(u"id"_s).toString());
    QVERIFY(laidOut(drop.window));

    QQuickItem *button = nullptr;
    QQuickItem *name = nullptr;
    QTRY_VERIFY((button = drop.named(u"review-chapters-edit"_s)) && button->isVisible());
    QVERIFY((name = drop.named(u"review-label-chapters"_s)) && name->isVisible());
    QVERIFY(!shownNamed(drop.window->contentItem(), u"review-field-chapters"_s));
    const qreal buttonMiddle = button->mapToScene(QPointF(0, button->height() / 2)).y();
    const qreal nameMiddle = name->mapToScene(QPointF(0, name->height() / 2)).y();
    QVERIFY2(qAbs(buttonMiddle - nameMiddle) <= 2,
             qPrintable(u"name %1, button %2"_s.arg(nameMiddle).arg(buttonMiddle)));
}


/// The chapters window of the drawing: its count over the list, the number of each line
/// following its order — « + Chapitre » the next one, « Numéroter à partir de » all of
/// them again — the ✕ taking a line away, and « Garder les chapitres » writing what is left.
void CrossesTheSeam::the_chapters_window_numbers_its_lines_and_keeps_them()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QVariantList rows = review->rows();
    const auto volume = std::ranges::find_if(rows, [](const QVariant &one) {
        return !one.toMap().value(u"header"_s).toBool();
    });
    QVERIFY(volume != rows.end());
    review->view()->select(volume->toMap().value(u"id"_s).toString());
    QVERIFY(laidOut(drop.window));
    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = drop.named(u"review-chapters-edit"_s)) && button->isVisible());
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, button);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-chapters-surface"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-chapters-count"_s),
             Words::chaptersCount(0, review->sheet().value(u"chaptersPages"_s).toInt()));

    QQuickItem *add = drop.named(u"review-chapter-add"_s);
    QVERIFY(add && add->isVisible());
    for (int line = 0; line < 3; ++line) {
        clickOn(drop.window, add);
        QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-chapter-number-%1"_s.arg(line)));
        QCOMPARE(textNamed(drop.window->contentItem(), u"review-chapter-number-%1"_s.arg(line)),
                 QString::number(line + 1));
    }
    QQuickItem *from = drop.named(u"review-chapters-from"_s);
    QVERIFY(from && from->isVisible());
    clickOn(drop.window, from);
    QTRY_VERIFY(from->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    typeInto(drop.window, u"15"_s);
    clickOn(drop.window, drop.named(u"review-chapters-renumber"_s));
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-chapter-number-2"_s), u"17"_s);

    clickOn(drop.window, drop.named(u"review-chapter-remove-0"_s));
    QTRY_VERIFY(!shownNamed(drop.window->contentItem(), u"review-chapter-number-2"_s));
    // Taken away, a line leaves the others their numbers.
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-chapter-number-0"_s), u"16"_s);

    clickOn(drop.window, drop.named(u"review-chapters-keep"_s));
    QTRY_VERIFY(!shownNamed(drop.window->contentItem(), u"review-chapters-surface"_s));
    const QVariantList held = review->sheet().value(u"chaptersHeld"_s).toList();
    QCOMPARE(held.size(), 2);
    QCOMPARE(held.at(0).toMap().value(u"number"_s).toString(), u"16"_s);
    QCOMPARE(held.at(1).toMap().value(u"number"_s).toString(), u"17"_s);
}


/// A chapter is put in its place by the page it starts on, and not by a handle: typed a
/// page past the next line's, it goes after it once the box is left, and the numbers
/// follow the order.
void CrossesTheSeam::a_chapter_takes_the_place_its_first_page_says()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QVariantList rows = review->rows();
    const auto volume = std::ranges::find_if(rows, [](const QVariant &one) {
        return !one.toMap().value(u"header"_s).toBool();
    });
    QVERIFY(volume != rows.end());
    review->view()->select(volume->toMap().value(u"id"_s).toString());
    QVERIFY(laidOut(drop.window));
    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = drop.named(u"review-chapters-edit"_s)) && button->isVisible());
    clickOn(drop.window, button);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-chapters-surface"_s));
    QQuickItem *add = drop.named(u"review-chapter-add"_s);
    const auto typeIn = [&](const QString &name, const QString &text) {
        QQuickItem *box = drop.named(name);
        QVERIFY(box);
        clickOn(drop.window, box);
        QTRY_VERIFY(box->hasActiveFocus());
        typeInto(drop.window, text);
        QTest::keyClick(drop.window, Qt::Key_Tab);
    };
    const QStringList titles{u"Bulma"_s, u"Oolong"_s, u"Yamcha"_s};
    const QStringList pages{u"2"_s, u"34"_s, u"50"_s};
    for (int line = 0; line < 3; ++line) {
        clickOn(drop.window, add);
        QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-chapter-title-%1"_s.arg(line)));
        typeIn(u"review-chapter-title-%1"_s.arg(line), titles.at(line));
        typeIn(u"review-chapter-page-%1"_s.arg(line), pages.at(line));
    }
    QVERIFY(!drop.named(u"review-chapter-handle-0"_s));

    // Oolong now starts after Yamcha.
    QQuickItem *page = drop.named(u"review-chapter-page-1"_s);
    clickOn(drop.window, page);
    QTRY_VERIFY(page->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    typeInto(drop.window, u"60"_s);
    QTest::keyClick(drop.window, Qt::Key_Tab);
    QTRY_COMPARE(drop.named(u"review-chapter-title-1"_s)->property("text").toString(), u"Yamcha"_s);
    QCOMPARE(drop.named(u"review-chapter-title-2"_s)->property("text").toString(), u"Oolong"_s);
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-chapter-number-1"_s), u"2"_s);
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-chapter-number-2"_s), u"3"_s);

    clickOn(drop.window, drop.named(u"review-chapters-keep"_s));
    QTRY_VERIFY(!shownNamed(drop.window->contentItem(), u"review-chapters-surface"_s));
    const QVariantList held = review->sheet().value(u"chaptersHeld"_s).toList();
    QCOMPARE(held.size(), 3);
    QCOMPARE(held.at(1).toMap().value(u"title"_s).toString(), u"Yamcha"_s);
    QCOMPARE(held.at(2).toMap().value(u"title"_s).toString(), u"Oolong"_s);
    QCOMPARE(held.at(2).toMap().value(u"page"_s).toString(), u"60"_s);
    QCOMPARE(held.at(2).toMap().value(u"number"_s).toString(), u"3"_s);
}


/// The chapter label of a series says, in grey under its box, how a form is written: a
/// form typed « Level » was every chapter called « Level », and nothing said why.
void CrossesTheSeam::the_chapter_label_says_how_a_form_is_written()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-note-chapterLabel"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-note-chapterLabel"_s),
             Words::chapterLabelHint());
}


/// The series' arcs button opens their window, from the keys too: a pill nobody gave a
/// height to drew its word and let a click fall through, nought pixels tall, and no key
/// reached it.
void CrossesTheSeam::the_arcs_button_has_a_height_and_opens_their_window()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    QQuickItem *button = nullptr;
    QTRY_VERIFY((button = drop.named(u"review-arcs-edit"_s)) && button->isVisible());
    QVERIFY(laidOut(drop.window));
    QVERIFY(button->height() > 0);
    // Under the fold of the sheet: reached by the keys, as anyone without a mouse would.
    button->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(button->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-arcs-surface"_s));
}


/// The box of a series sits in the middle of its line's height: it sat on the line of the
/// detail under the name, half a line below the middle of the band it ticks.
void CrossesTheSeam::the_box_of_a_series_is_centred_on_its_line()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    const QVariantList rows = review->rows();
    const qsizetype first = std::ranges::find_if(rows, [](const QVariant &one) {
                                return one.toMap().value(u"checkable"_s).toBool();
                            }) - rows.begin();
    QVERIFY(first < rows.size());
    QQuickItem *line = drop.named(u"review-line-%1"_s.arg(first));
    QQuickItem *mark = drop.named(u"review-tick-%1-mark"_s.arg(first));
    QVERIFY(line && mark && mark->isVisible());
    const qreal lineMiddle = line->mapToScene(QPointF(0, line->height() / 2)).y();
    const qreal markMiddle = mark->mapToScene(QPointF(0, mark->height() / 2)).y();
    QVERIFY2(qAbs(lineMiddle - markMiddle) <= 1,
             qPrintable(u"line %1, box %2"_s.arg(lineMiddle).arg(markMiddle)));
}


/// A click on a line, while series are ticked, puts its sheet back in the panel's place —
/// the ticks stay, for the panel to come back with the next one.
void CrossesTheSeam::a_click_on_a_ticked_line_brings_its_sheet_back()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    const QVariantList rows = review->rows();
    const qsizetype first = std::ranges::find_if(rows, [](const QVariant &one) {
                                return one.toMap().value(u"checkable"_s).toBool();
                            }) - rows.begin();
    QVERIFY(first < rows.size());
    const QString name = rows.at(first).toMap().value(u"name"_s).toString();
    QQuickItem *box = drop.named(u"review-tick-%1"_s.arg(first));
    QVERIFY(box && box->isVisible());
    clickOn(drop.window, box);
    QTRY_COMPARE(review->ticks()->ticked(), 1);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-grouped"_s));
    QVERIFY(!shownNamed(drop.window->contentItem(), u"review-sheet"_s));

    QQuickItem *words = drop.named(u"review-line-%1-name"_s.arg(first));
    QVERIFY(words);
    clickOn(drop.window, words);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-sheet"_s));
    QVERIFY(!shownNamed(drop.window->contentItem(), u"review-grouped"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-sheet-title"_s), name);
    QCOMPARE(review->ticks()->ticked(), 1);
}


/// Space ticks the line that holds the keys, and Maj with an arrow ticks every line it
/// passes from where the run began — which is where the keys came back into the list, not
/// where the last run ended: kept from before, Maj and Up ticked nothing new.
void CrossesTheSeam::space_and_maj_with_an_arrow_tick_from_the_keys()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    keysInCharge(drop.window);
    for (int press = 0; press < 40 && !focusedName(drop.window).startsWith(u"review-line-"_s);
         ++press)
        QTest::keyClick(drop.window, Qt::Key_Tab);
    const QString first = focusedName(drop.window);
    QVERIFY(first.startsWith(u"review-line-"_s));
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_COMPARE(review->ticks()->ticked(), 1);
    QTest::keyClick(drop.window, Qt::Key_Down);
    QTest::keyClick(drop.window, Qt::Key_Down, Qt::ShiftModifier);
    QTest::keyClick(drop.window, Qt::Key_Down, Qt::ShiftModifier);
    QTRY_COMPARE(review->ticks()->ticked(), 4);
    const QString last = focusedName(drop.window);

    // Out of the list and back: the keys come back on the line they left.
    QTest::keyClick(drop.window, Qt::Key_Tab);
    QVERIFY(focusedName(drop.window) != last);
    QTest::keyClick(drop.window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_COMPARE(focusedName(drop.window), last);
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_COMPARE(review->ticks()->ticked(), 3);
    QTest::keyClick(drop.window, Qt::Key_Up, Qt::ShiftModifier);
    QTRY_COMPARE(review->ticks()->ticked(), 4);
    QVERIFY(drop.window->activeFocusItem()->property("row").toMap()
                .value(u"checked"_s).toBool());
}


/// « Revoir la suivante » under the tree goes from one series to review to the next, one
/// press each: at twenty of them, finding the next by eye in a tree of fifty was the work.
void CrossesTheSeam::the_next_one_to_review_is_one_press_away()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    QQuickItem *next = drop.named(u"review-next"_s);
    QVERIFY(next && next->isVisible());
    QVERIFY(next->isEnabled());
    QCOMPARE(next->property("label").toString(), Words::reviewNext());
    QStringList seen{textNamed(drop.window->contentItem(), u"review-sheet-title"_s)};
    for (int press = 0; press < 2; ++press) {
        clickOn(drop.window, next);
        QTRY_VERIFY(!seen.contains(
            textNamed(drop.window->contentItem(), u"review-sheet-title"_s)));
        seen << textNamed(drop.window->contentItem(), u"review-sheet-title"_s);
    }
    QCOMPARE(seen.size(), 3);
}


/// Ctrl+F puts the keys in the search, and « mon » leaves the three series it names in the
/// list and in the counters — the tree keeps every node: it says where things are, and a
/// search that emptied it would leave nothing to stand on.
void CrossesTheSeam::typing_in_the_search_narrows_the_list()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Fifty));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));
    const qsizetype nodes = review->rail().size();
    const auto lines = [review] {
        QStringList names;
        for (const QVariant &one : review->rows()) {
            if (!one.toMap().value(u"header"_s).toBool())
                names << one.toMap().value(u"name"_s).toString();
        }
        return names;
    };
    // The three universes and the twenty-seven series on their own.
    QCOMPARE(lines().size(), 30);
    QQuickItem *search = drop.named(u"review-search"_s);
    QVERIFY(search);
    QCOMPARE(search->property("placeholderText").toString(),
             Words::searchTheDrop());

    QTest::keyClick(drop.window, Qt::Key_F, Qt::ControlModifier);
    QTRY_COMPARE(focusedName(drop.window), u"review-search"_s);
    typeInto(drop.window, u"mon"_s);
    QTRY_COMPARE(lines().size(), 3);
    QStringList found = lines();
    found.sort();
    QCOMPARE(found, (QStringList{u"Demon Slayer"_s, u"Mon voisin"_s, u"Monster"_s}));
    QTRY_COMPARE(drop.named(u"review-filter-0"_s)->property("tally").toInt(), 3);
    QCOMPARE(drop.named(u"review-filter-1"_s)->property("tally").toInt(), 3);
    QCOMPARE(drop.named(u"review-filter-2"_s)->property("tally").toInt(), 0);
    QCOMPARE(review->rail().size(), nodes);
}


/// A series refused before it was read is taken out of the frame by its sheet's
/// « Retirer »: nothing on that sheet can be corrected, and left there it would wait in
/// the queue for ever.
void CrossesTheSeam::a_failed_series_can_be_removed_from_the_frame()
{
    ADroppedFolder drop;
    drop.alsoMisnested = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QVERIFY(drop.framed());
    drop.review()->view()->select(drop.nodeId(u"Monde"_s));
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-sheet-title"_s),
                 u"Monde"_s);
    QQuickItem *remove = drop.named(u"review-remove"_s);
    QVERIFY(remove);
    QTRY_VERIFY(remove->isVisible());
    QCOMPARE(remove->property("alarming").toBool(), true);
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, remove);
    QTRY_COMPARE(drop.imports->rowCount({}), 1);
    QVERIFY(drop.nodeId(u"Monde"_s).isEmpty());
    QTRY_VERIFY(textNamed(drop.window->contentItem(), u"review-sheet-title"_s)
                != u"Monde"_s);
    QVERIFY(shownNamed(drop.window->contentItem(), u"review-sheet"_s));
}


/// The list is built once per change of the frame, and not once per line reading it —
/// two readings a line, and a list of a thousand lines rebuilt two thousand times — and
/// not at all while the frame is shut.
void CrossesTheSeam::the_frame_builds_its_list_once_per_change_and_not_while_shut()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);
    QVERIFY(drop.framed());
    review->view()->select(u"all"_s);
    QVERIFY(laidOut(drop.window));

    qint64 before = Review::cost().rows;
    review->view()->toggleIdentical();
    QCoreApplication::processEvents();
    QCOMPARE(Review::cost().rows - before, 1);

    QQuickItem *back = drop.named(u"review-back"_s);
    QVERIFY(back);
    clickOn(drop.window, back);
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("proposing"));
    QCoreApplication::processEvents();
    before = Review::cost().rows;
    review->view()->toggleIdentical();
    QCoreApplication::processEvents();
    QCOMPARE(Review::cost().rows - before, 0);
}


/// What is being typed in a field survives the frame changing under it — a countdown
/// each second, another folder read, a chunk landing: each one wiped the box back to the
/// value it held.
void CrossesTheSeam::what_is_being_typed_survives_a_change_of_the_frame()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    QVERIFY(review);
    QVERIFY(drop.framed());
    QQuickItem *title = drop.named(u"review-field-title"_s);
    QVERIFY(title);
    clickOn(drop.window, title);
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    typeInto(drop.window, u"Ao"_s);
    QCOMPARE(title->property("text").toString(), u"Ao"_s);

    review->view()->toggleIdentical();
    QCoreApplication::processEvents();
    QCOMPARE(title->property("text").toString(), u"Ao"_s);
    QVERIFY(title->hasActiveFocus());

    // Left, it is the value again — the one it was corrected to.
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(textOn(drop.review(), u"title"_s), u"Ao"_s);
    QCOMPARE(drop.named(u"review-field-title"_s)->property("text").toString(), u"Ao"_s);
}


/// Everything dropped already in the library: the cards' button goes on to the frame, which
/// says it is all identical, and the frame's button is the one that closes — closing from
/// the cards hid the frame from whoever dropped a folder to see what the library held.
void CrossesTheSeam::a_drop_the_library_holds_goes_on_to_the_frame_to_close_there()
{
    ADroppedFolder drop;
    drop.held = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QQuickItem *start = drop.named(u"import-start"_s);
    QVERIFY(start);
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-start-text"_s), Words::next());
    QTRY_VERIFY(start->property("ready").toBool());
    QVERIFY(drop.framed());
    QVERIFY(drop.dialog->property("opened").toBool());
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-import-text"_s),
                 Words::closeIt());
    clickOn(drop.window, drop.named(u"review-import"_s));
    QTRY_VERIFY(!drop.dialog->property("opened").toBool());
}


/// « Retour » goes back to the cards and gives nothing up: the card is there, and so is
/// what was typed on its sheet. It is not « Revenir en arrière », which drops them.
void CrossesTheSeam::going_back_from_the_frame_gives_nothing_up()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QVERIFY(drop.framed());
    QQuickItem *title = drop.named(u"review-field-title"_s);
    QVERIFY(title);
    clickOn(drop.window, title);
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(drop.window, Qt::Key_A, Qt::ControlModifier);
    typeInto(drop.window, u"Ao"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(textOn(drop.review(), u"title"_s), u"Ao"_s);

    QQuickItem *back = drop.named(u"review-back"_s);
    QVERIFY(back);
    clickOn(drop.window, back);
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("proposing"));
    QCOMPARE(drop.imports->rowCount({}), 1);
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"import-start-text"_s),
                 Words::next());
    QVERIFY(drop.framed());
    QCOMPARE(drop.named(u"review-field-title"_s)->property("text").toString(), u"Ao"_s);
}


/// At the smallest window, at the desktop's text size and half as large again, the tree,
/// the list and the sheet each keep a width and none stands over another.
void CrossesTheSeam::the_four_zones_stay_in_the_smallest_window()
{
    // Before the window, so that it outlives the engine that follows it.
    SomeText desktop(1.0);
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    auto *widths = drop.engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    QVERIFY(drop.framed());
    // The smallest the window goes: anything smaller is not a window this has to fit.
    QCOMPARE(drop.window->minimumSize(), QSize(800, 560));
    for (const qreal text : {1.0, 1.5}) {
        desktop.becomes(text);
        QTRY_COMPARE(widths->systemText(), text);
        drop.window->resize(800, 560);
        QTRY_COMPARE(widths->window(), 800);
        QVERIFY(laidOut(drop.window));
        const QRectF rail = drop.zone(u"review-rail"_s);
        const QRectF list = drop.zone(u"review-list"_s);
        const QRectF sheet = drop.zone(u"review-sheet"_s);
        const QString said = u"at %1: rail %2+%3, list %4+%5, sheet %6+%7"_s.arg(text)
                                 .arg(rail.x()).arg(rail.width()).arg(list.x())
                                 .arg(list.width()).arg(sheet.x()).arg(sheet.width());
        QVERIFY2(rail.width() > 0 && list.width() > 0 && sheet.width() > 0, qPrintable(said));
        QVERIFY2(rail.right() <= list.left() + 0.5 && list.right() <= sheet.left() + 0.5,
                 qPrintable(said));
        const QRectF box = drop.zone(u"import-review"_s);
        QVERIFY2(sheet.right() <= box.right() + 0.5, qPrintable(said));
        if (const QString cut = whatACutDialog(drop.window, drop.dialog,
                                               widths->space()->gutter());
            !cut.isEmpty())
            QFAIL(qPrintable(cut));
    }
}


/// A tag is a pill on the sheet: « + Étiquette », a word typed, Enter, and the universe's
/// list has a group for it; × on each, and the series is among those that carry none.
/// Given to `Review.edits.edit` as text, a tag typed there was refused and nothing said so.
void CrossesTheSeam::a_tag_is_added_and_removed_as_a_chip()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QString arran = u"Terres d’Arran"_s;
    const QString universe = drop.nodeId(u"Monde d’Aquilon"_s);
    const QString elfes = drop.nodeId(u"Elfes"_s);
    review->view()->select(elfes);

    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = drop.named(u"review-words-tags-field"_s)) && box->isVisible());
    QCOMPARE(box->property("placeholderText").toString(), Words::addWord(u"tags"_s));
    QVERIFY(shownNamed(drop.window->contentItem(), u"review-words-tags-chip-0"_s));
    // Given the keys first, so the sheet scrolls it into sight before the pointer goes.
    box->forceActiveFocus(Qt::TabFocusReason);
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, box);
    QTRY_VERIFY(box->hasActiveFocus());
    typeInto(drop.window, u"Elfique"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(wordsOn(review, u"tags"_s), (QStringList{arran, u"Elfique"_s}));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-words-tags-chip-1"_s));

    for (const qsizetype left : {1, 0}) {
        QQuickItem *cross = nullptr;
        QTRY_VERIFY((cross = drop.named(u"review-words-tags-chip-0-remove"_s))
                    && cross->isVisible());
        QVERIFY(laidOut(drop.window));
        clickOn(drop.window, cross);
        QTRY_COMPARE(wordsOn(review, u"tags"_s).size(), left);
    }
}


/// A series shows whom its volumes credit, computed and read-only, folded to three names;
/// a drawer given to the volume that had none is counted by the series at once, with no
/// other gesture than going back to it.
void CrossesTheSeam::the_series_credits_are_shown_computed_and_follow_a_volume_s_correction()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Credited));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QString series = drop.nodeId(u"Elfes"_s);
    const QString third =
        QString::number(drop.imports->cards().at(0).token) + u"/Tome 3.cbz"_s;
    review->view()->select(series);

    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-credits"_s));
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-credits-people"_s),
             u"Auteur A, Auteur B, Auteur C et 9 autres"_s);
    // Whom, and not how it was reached: no « Calculé », no sentence under it.
    QVERIFY(!drop.named(u"review-credits-computed-chip"_s));
    QVERIFY(!drop.named(u"review-credits-note"_s));
    // Unfolded, every one of them.
    QQuickItem *unfold = drop.named(u"review-credits-unfold"_s);
    QVERIFY(unfold && unfold->isVisible());
    QVERIFY(QMetaObject::invokeMethod(unfold, "triggered"));
    QTRY_VERIFY(textNamed(drop.window->contentItem(), u"review-credits-people"_s)
                    .endsWith(u"Auteur L"_s));
    QVERIFY(textNamed(drop.window->contentItem(), u"review-footer-text"_s)
                .endsWith(Words::creditsFooter(12)));

    review->view()->select(third);
    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = drop.named(u"review-words-artists-field"_s)) && box->isVisible());
    box->forceActiveFocus(Qt::TabFocusReason);
    // One letter from « Auteur B », and still the one typed: Enter took the nearest word.
    typeInto(drop.window, u"Auteur M"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(wordsOn(review, u"artists"_s), QStringList{u"Auteur M"_s});

    review->view()->select(series);
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-footer-text"_s),
                 Words::creditsFooter(13));
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-credits-people"_s),
                 u"Auteur A, Auteur B, Auteur C et 10 autres"_s);
}


/// The series' writer is a field among the others, just above its drawer: drawn apart, in
/// the block of whom the volumes credit, « Scénario » sat under « Étiquettes », away from
/// « Dessin ». And nothing « goes back to the computed »: the button emptied the field, which
/// on a series whose volumes name no writer left all of them without one — the × of a name
/// already takes it away.
void CrossesTheSeam::the_series_writer_sits_above_its_drawer()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Credited));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    review->view()->select(drop.nodeId(u"Elfes"_s));
    QQuickItem *root = drop.window->contentItem();
    QTRY_VERIFY(shownNamed(root, u"review-credits"_s));
    QVERIFY(!drop.named(u"review-credits-back"_s));
    // Drawn once: among the fields, and no more in the block of the computed credits.
    QTRY_COMPARE(itemsNamed(root, u"review-label-authors"_s).size(), 1);

    QQuickItem *writer = drop.named(u"review-label-authors"_s);
    QQuickItem *drawer = drop.named(u"review-label-artists"_s);
    QQuickItem *credits = drop.named(u"review-credits"_s);
    QVERIFY(writer && drawer && credits);
    QVERIFY(laidOut(drop.window));
    const qreal writerAt = writer->mapToScene({0, 0}).y();
    const qreal drawerAt = drawer->mapToScene({0, 0}).y();
    QVERIFY2(writerAt < drawerAt, "Scénario is drawn below Dessin");
    QVERIFY2(drawerAt < credits->mapToScene({0, 0}).y(),
             "the writer is still drawn in the block of the computed credits");
    // Nothing drawn between them: the line just under the writer's is the drawer's.
    const QList<QQuickItem *> labels = labelsUnder(root);
    for (QQuickItem *one : labels) {
        const qreal at = one->mapToScene({0, 0}).y();
        QVERIFY2(at <= writerAt || at >= drawerAt,
                 qPrintable(one->objectName() + u" sits between Scénario and Dessin"_s));
    }
    QVERIFY(labels.size() > 2);
}


/// A list of one name keeps the box to type in on its line, as long as the box fits there
/// with what it says: « Akira Toriyama » sat alone, « Ajouter un nom » on a second row
/// under it, with all the room in the world beside him. Out of room, the box goes under.
void CrossesTheSeam::a_name_and_the_box_after_it_share_a_line_while_they_fit()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Credited));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QString series = drop.nodeId(u"Elfes"_s);
    // A window as wide as a desktop's, the sheet with it: the frame's smallest leaves
    // no room beside a name, and the box goes under, rightly.
    drop.window->resize(1600, 1000);
    review->view()->select(series);
    QVERIFY(review->edits()->editWords(series, u"authors"_s, {u"Akira Toriyama"_s}));
    QQuickItem *root = drop.window->contentItem();
    QQuickItem *chip = nullptr;
    QQuickItem *box = nullptr;
    QTRY_VERIFY((chip = drop.named(u"review-words-authors-chip-0"_s)) && chip->isVisible());
    QTRY_VERIFY((box = drop.named(u"review-words-authors-field"_s)) && box->isVisible());
    QVERIFY(laidOut(drop.window));
    QCOMPARE(box->mapToScene({0, 0}).y(), chip->mapToScene({0, 0}).y());
    QVERIFY(box->mapToScene({0, 0}).x() > chip->mapToScene({chip->width(), 0}).x());
    // And no further than the frame round them.
    QQuickItem *flow = box->parentItem();
    QVERIFY(box->x() + box->width() <= flow->width() + 0.5);

    // Names enough to fill the line: the box goes under them, the whole width.
    QVERIFY(review->edits()->editWords(series, u"authors"_s,
                              {u"Akira Toriyama"_s, u"Eiichirō Oda"_s, u"Rumiko Takahashi"_s,
                               u"Naoki Urasawa"_s, u"Hirohiko Araki"_s}));
    QTRY_VERIFY(itemsNamed(root, u"review-words-authors-chip-4"_s).size() == 1);
    QVERIFY(laidOut(drop.window));
    const QList<QQuickItem *> last = itemsNamed(root, u"review-words-authors-chip-4"_s);
    QQuickItem *end = last.first();
    QVERIFY2(box->y() > end->y() || box->x() > end->x() + end->width(),
             "the box sits over the last name");
    QVERIFY(box->x() + box->width() <= flow->width() + 0.5);
}


/// The list of a select is as wide as its longest word, chosen and so in bold, and never
/// narrower than the field: as wide as a column of « Compté en », « Chapitres » chosen
/// read « Chapitr… ». The field here is narrower still, the measure of the window the
/// test draws in being smaller than a desktop's.
void CrossesTheSeam::a_select_s_list_holds_its_longest_word_whole()
{
    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nimport Leaf\n"
                      "Item { width: 400; height: 400; z: 1000\n"
                      "    LeafSelect { objectName: \"unit\"; width: 80; name: \"Compté en\"\n"
                      "        captioned: false; chosen: 0\n"
                      "        options: [{ value: 0, label: \"Chapitres\" },\n"
                      "                  { value: 1, label: \"Tomes\" }] } }\n",
                      QUrl());
    std::unique_ptr<QQuickItem> holder(qobject_cast<QQuickItem *>(component.create()));
    QVERIFY2(holder, qPrintable(component.errorString()));
    holder->setParentItem(window->contentItem());
    QQuickItem *select = itemNamed(holder.get(), u"unit"_s);
    QVERIFY(select);
    QVERIFY(QMetaObject::invokeMethod(select, "open"));
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = itemNamed(window->contentItem(), u"unit-0"_s)) && row->isVisible());
    QVERIFY(laidOut(window));
    QList<QQuickItem *> texts;
    const std::function<void(QQuickItem *)> walk = [&](QQuickItem *at) {
        if (at->property("truncated").isValid())
            texts << at;
        for (QQuickItem *child : at->childItems())
            walk(child);
    };
    walk(row);
    QVERIFY(!texts.isEmpty());
    for (QQuickItem *text : texts)
        QVERIFY2(!text->property("truncated").toBool(),
                 qPrintable(text->property("text").toString() + u" is cut"_s));
}


/// A universe's sheet lists its reading orders, a line each, « Par défaut » on the one read
/// when none is chosen and « Sous-ensemble » on the one another holds — and no box of JSON
/// among its fields.
void CrossesTheSeam::the_universe_sheet_lists_its_orders()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    drop.review()->view()->select(drop.nodeId(u"Monde d’Aquilon"_s));
    QQuickItem *root = drop.window->contentItem();

    QTRY_VERIFY(shownNamed(root, u"review-orders"_s));
    QCOMPARE(textNamed(root, u"review-order-tout-aquilon-name"_s), u"Tout Aquilon"_s);
    QCOMPARE(textNamed(root, u"review-order-tout-aquilon-line"_s),
             u"5 séries · 5 étapes, dont 3 recopiées"_s);
    QVERIFY(shownNamed(root, u"review-order-tout-aquilon-badge"_s));
    QCOMPARE(textNamed(root, u"review-order-tout-aquilon-badge-text"_s),
             Words::defaultOrder());
    QCOMPARE(textNamed(root, u"review-order-terres-d-arran-badge-text"_s),
             Words::subsetOrder());
    QCOMPARE(textNamed(root, u"review-orders-note"_s),
             Words::ordersCopied(u"Terres d’Arran"_s, u"Tout Aquilon"_s));
    QCOMPARE(spokenName(drop.named(u"review-order-tout-aquilon"_s)),
             u"Tout Aquilon, 5 séries · 5 étapes, dont 3 recopiées, "_s + Words::defaultOrder());
    QVERIFY(!drop.named(u"review-field-orders"_s));
    QVERIFY(!drop.named(u"review-words-orders"_s));
}


/// Clicked on the universe's sheet, an order opens in the editor over the frame: its tabs
/// where the filters were, its steps in the middle, and the three steps it writes again of
/// « Terres d’Arran » offered as one inclusion, « Proposé », in their place.
void CrossesTheSeam::an_order_is_opened_from_the_universe_sheet_and_shows_its_proposal()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));
    QQuickItem *root = drop.window->contentItem();

    QVERIFY(shownNamed(root, u"order-tab-tout-aquilon"_s));
    QVERIFY(shownNamed(root, u"order-tab-terres-d-arran"_s));
    QVERIFY(hiddenNamed(root, u"review-filters"_s));
    QVERIFY(hiddenNamed(root, u"review-list"_s));
    QCOMPARE(textNamed(root, u"order-step-0-label"_s), u"Lanfeust de Troy"_s);
    QCOMPARE(textNamed(root, u"order-step-1-label"_s),
             Words::includeStep(u"Terres d’Arran"_s));
    QVERIFY(shownNamed(root, u"order-step-1-proposed"_s));
    QCOMPARE(textNamed(root, u"order-step-1-proposed-text"_s), Words::proposedStep());
    // What it reads is drawn under it, and not as steps of its own.
    QCOMPARE(textNamed(root, u"order-step-1-inherited-0"_s), u"Elfes"_s);
    QCOMPARE(textNamed(root, u"order-step-1-note"_s),
             Words::inheritedFrom(u"Terres d’Arran"_s));
    QCOMPARE(textNamed(root, u"review-footer-text"_s), Words::orderFooter(3, 5));
    QCOMPARE(textNamed(root, u"order-save-text"_s), Words::saveOrders(1));
    QCOMPARE(spokenName(drop.named(u"order-step-1"_s)),
             Words::includeStep(u"Terres d’Arran"_s) + u", "_s + Words::proposedStep());
}


/// « Enregistrer l’ordre » goes back to the frame, and « Importer » announces the universe
/// with the inclusion in the place of the three steps.
void CrossesTheSeam::saving_an_order_returns_to_the_frame_and_sends_the_include()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));

    clickOn(drop.window, drop.named(u"order-save"_s));
    QTRY_VERIFY(hiddenNamed(drop.window->contentItem(), u"order-editor"_s));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-sheet"_s));
    QVERIFY(drop.imports->cards().at(0).road.edited);

    drop.pretend.heard.clear();
    QQuickItem *go = drop.named(u"review-import"_s);
    QTRY_VERIFY(go && go->property("ready").toBool());
    clickOn(drop.window, go);
    QVERIFY(drop.importNow());
    QJsonArray orders;
    QTRY_VERIFY((orders = drop.announcedOrders()).size() == 2);
    QCOMPARE(orders.at(0).toObject().value(u"steps"_s).toArray().at(1).toObject(),
             (QJsonObject{{u"include"_s, u"terres-d-arran"_s}}));
    QCOMPARE(orders.at(0).toObject().value(u"steps"_s).toArray().size(), 3);
}


/// A step is dragged by its handle, and moved again from the keys: Ctrl+↓ on the line that
/// holds them, the keys going with it.
void CrossesTheSeam::a_step_is_moved_with_the_mouse_and_with_the_keys()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));
    QQuickItem *root = drop.window->contentItem();

    // The handle is the pointer's alone: a button that does nothing when pressed was a
    // stop a screen reader offered for nothing. The keys that move it are said on the line.
    QQuickItem *handle = drop.named(u"order-step-handle-2"_s);
    QVERIFY(handle);
    QAccessibleInterface *grip = QAccessible::queryAccessibleInterface(handle);
    QVERIFY(!grip || grip->role() != QAccessible::Button);
    QCOMPARE(QAccessible::queryAccessibleInterface(drop.named(u"order-step-2"_s))
                 ->text(QAccessible::Description),
             Words::stepKeys());
    // Its unit is drawn on the line in a tone of its own, edged: in the dark theme the
    // field and the line are the same colour, and the field was nowhere to be seen.
    auto *edge = fieldOf(drop.named(u"order-step-2-unit"_s))->property("border").value<QObject *>();
    QVERIFY(edge && edge->property("color").value<QColor>().alpha() > 0);

    // Carried by its handle to `sceneY`, and let go there.
    const auto carried = [&drop](int at, int sceneY) {
        QQuickItem *by = drop.named(u"order-step-handle-%1"_s.arg(at));
        QVERIFY(by);
        const QPoint from = by->mapToScene(QPointF(by->width() / 2, by->height() / 2))
                                .toPoint();
        QTest::mousePress(drop.window, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 10; ++step) {
            QTest::mouseMove(drop.window,
                             QPoint(from.x(), from.y() + (sceneY - from.y()) * step / 10),
                             20);
        }
        QTest::mouseRelease(drop.window, Qt::LeftButton, Qt::NoModifier,
                            QPoint(from.x(), sceneY));
    };
    const auto top = [&drop](int at) {
        return int(drop.named(u"order-step-%1"_s.arg(at))->mapToScene(QPointF(0, 0)).y());
    };
    const auto bottom = [&drop](int at) {
        QQuickItem *line = drop.named(u"order-step-%1"_s.arg(at));
        return int(line->mapToScene(QPointF(0, line->height())).y());
    };
    const auto labels = [root] {
        return QStringList{textNamed(root, u"order-step-0-label"_s),
                           textNamed(root, u"order-step-1-label"_s),
                           textNamed(root, u"order-step-2-label"_s)};
    };
    const QString arran = Words::includeStep(u"Terres d’Arran"_s);
    // Up, to the very top.
    carried(2, top(0) + 2);
    QTRY_COMPARE(labels(), (QStringList{u"Trolls de Troy"_s, u"Lanfeust de Troy"_s, arran}));
    // Down, past the last line.
    carried(0, bottom(2) - 2);
    QTRY_COMPARE(labels(), (QStringList{u"Lanfeust de Troy"_s, arran, u"Trolls de Troy"_s}));
    // Between two lines: under the first one's middle, over the second one's.
    carried(2, (bottom(0) + top(1)) / 2);
    QTRY_COMPARE(labels(), (QStringList{u"Lanfeust de Troy"_s, u"Trolls de Troy"_s, arran}));
    carried(1, top(0) + 2);
    QTRY_COMPARE(labels(), (QStringList{u"Trolls de Troy"_s, u"Lanfeust de Troy"_s, arran}));

    keysInCharge(drop.window);
    drop.named(u"order-step-0"_s)->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(drop.window, Qt::Key_Down, Qt::ControlModifier);
    QTRY_COMPARE(textNamed(root, u"order-step-1-label"_s), u"Trolls de Troy"_s);
    QTRY_COMPARE(focusedName(drop.window), u"order-step-1"_s);
    QVERIFY(ringed(drop.window->activeFocusItem()));
    QTest::keyClick(drop.window, Qt::Key_Up, Qt::ControlModifier);
    QTRY_COMPARE(textNamed(root, u"order-step-0-label"_s), u"Trolls de Troy"_s);
    QTRY_COMPARE(focusedName(drop.window), u"order-step-0"_s);
}


/// Within « Terres d’Arran », which « Tout Aquilon » now includes, « Tout Aquilon » is
/// offered greyed with the reason under it, and clicked, nothing is added.
void CrossesTheSeam::the_order_that_would_loop_is_greyed_and_cannot_be_picked()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));
    QQuickItem *root = drop.window->contentItem();
    clickOn(drop.window, drop.named(u"order-tab-terres-d-arran"_s));
    QTRY_COMPARE(textNamed(root, u"order-step-0-label"_s), u"Elfes"_s);
    OrderEditor *editor = drop.orderEditor();
    QCOMPARE(editor->steps().size(), 3);

    QQuickItem *add = drop.named(u"order-add-include"_s);
    QVERIFY(add);
    clickOn(drop.window, add);
    QQuickItem *greyed = nullptr;
    QTRY_VERIFY((greyed = drop.named(u"order-add-include-0"_s)) && greyed->isVisible());
    QVERIFY(laidOut(drop.window));
    QVERIFY(!greyed->property("possible").toBool());
    // Said unavailable, and not only in its description: a screen reader announces the
    // state, and reads a description only when asked. The keys pass over it, as over every
    // order here: none may be included, and they stay with the list.
    // Qt reports a disabled item as such from 6.5: `QAccessibleQuickItem::state()` of 6.4
    // never sets `disabled`, whatever the item, so there the row says it only in its
    // description, which is the reason it is greyed.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QVERIFY(QAccessible::queryAccessibleInterface(greyed)->state().disabled);
#endif
    QTest::qWait(50);
    QVERIFY(!greyed->hasActiveFocus());
    QVERIFY(!drop.named(u"order-add-include-1"_s)->hasActiveFocus());
    QTRY_VERIFY(shownNamed(root, u"order-add-include-0-reason"_s));
    QCOMPARE(textNamed(root, u"order-add-include-0-reason"_s),
             Words::includeWouldLoop(u"Terres d’Arran"_s, u"Tout Aquilon"_s));
    clickOn(drop.window, greyed);
    QTest::qWait(100);
    QCOMPARE(editor->steps().size(), 3);
    // Escape shuts the list, and only the list.
    auto *list = drop.window->findChild<QObject *>(u"order-add-include-list"_s);
    QVERIFY(list && list->property("opened").toBool());
    QTest::keyClick(drop.window, Qt::Key_Escape);
    QTRY_VERIFY(!list->property("opened").toBool());
    QVERIFY(shownNamed(root, u"order-editor"_s));
}


/// « Retour » leaves the editor with nothing written, the draft let go, and the keys back
/// on the order they opened it from.
void CrossesTheSeam::back_leaves_the_editor_and_writes_nothing()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));
    keysInCharge(drop.window);
    drop.named(u"order-step-0"_s)->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(drop.window, Qt::Key_Down, Qt::ControlModifier);
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"order-step-1-label"_s),
                 u"Lanfeust de Troy"_s);

    clickOn(drop.window, drop.named(u"order-back"_s));
    QTRY_VERIFY(hiddenNamed(drop.window->contentItem(), u"order-editor"_s));
    QVERIFY(!drop.orderEditor()->open());
    QVERIFY(!drop.imports->cards().at(0).road.edited);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-filters"_s));
    QTRY_COMPARE(focusedName(drop.window), u"review-order-tout-aquilon"_s);
}


/// An edition once chosen can be let go with « Aucune », and a range of volumes counted in
/// one becomes a range of chapters without it: the line sent its edition along with the
/// new unit, a range of chapters naming an edition was refused, and nothing moved.
void CrossesTheSeam::an_edition_once_chosen_can_be_let_go_and_chapters_name_none()
{
    ADroppedFolder drop;
    drop.editions = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"tout-aquilon"_s));
    QQuickItem *root = drop.window->contentItem();
    OrderEditor *editor = drop.orderEditor();
    editor->addWork(u"Gnomes de Troy"_s);
    QVERIFY(editor->setRange(3, u"VOLUME"_s, u"Intégrale"_s, u"1"_s, u"1"_s));
    const auto line = [editor] { return editor->steps().value(3).toMap(); };

    QQuickItem *edition = nullptr;
    QTRY_VERIFY((edition = drop.named(u"order-sheet-edition"_s)) && edition->isVisible());
    QCOMPARE(textNamed(root, u"order-sheet-edition-text"_s), u"Intégrale"_s);
    const auto picked = [&drop](const QString &select, int value) {
        QQuickItem *field = fieldOf(drop.named(select));
        QVERIFY(field);
        // Drawn where it now stands: the sheet has just been redrawn for the step.
        QVERIFY(laidOut(drop.window));
        clickOn(drop.window, field);
        QQuickItem *option = nullptr;
        QTRY_VERIFY((option = drop.named(select + u"-"_s + QString::number(value)))
                    && option->isVisible());
        QVERIFY(laidOut(drop.window));
        clickOn(drop.window, option);
    };
    picked(u"order-sheet-edition"_s, 0);
    QTRY_COMPARE(line().value(u"edition"_s).toString(), QString());
    QCOMPARE(textNamed(root, u"order-sheet-edition-text"_s), Words::noEdition());
    QCOMPARE(line().value(u"doubt"_s).toString(),
             Words::rangeNeedsEdition(u"Gnomes de Troy"_s));

    picked(u"order-sheet-edition"_s, 2);
    QTRY_COMPARE(line().value(u"edition"_s).toString(), u"Originale"_s);
    picked(u"order-step-3-unit"_s, 2);
    QTRY_COMPARE(line().value(u"unit"_s).toString(), u"CHAPTER"_s);
    QCOMPARE(line().value(u"edition"_s).toString(), QString());
    QCOMPARE(line().value(u"doubt"_s).toString(), QString());
}


/// An inclusion the announcement would refuse is said on its step, and the order cannot
/// be saved while it stands: saved, the whole card would be a 400 before its first byte.
void CrossesTheSeam::a_refused_inclusion_is_said_on_its_step_and_holds_the_save()
{
    ADroppedFolder drop;
    drop.refusing = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    QVERIFY(drop.orderOpened(u"hors-serie"_s));
    QQuickItem *root = drop.window->contentItem();

    // By its name, as the loop is said: the id is the file's, and nobody reads it here.
    QTRY_COMPARE(textNamed(root, u"order-step-0-doubt"_s),
                 Words::orderRefused(u"Hors-série"_s, 1, Orders::Refusal::NamesNothing,
                                     u"nulle-part"_s));
    // « Ordre inclus » names none it can read, and says what to do rather than nothing.
    QTRY_COMPARE(textNamed(root, u"order-target-text"_s), Words::chooseIncludedOrder());
    QQuickItem *save = drop.named(u"order-save"_s);
    QVERIFY(!save->property("ready").toBool());
    clickOn(drop.window, save);
    QTest::qWait(100);
    QVERIFY(shownNamed(root, u"order-editor"_s));

    // « Hors-série » may not include itself, the last order offered: End stops on the one
    // before it, and the keys never rest on what cannot be taken.
    keysInCharge(drop.window);
    clickOn(drop.window, fieldOf(drop.named(u"order-add-include"_s)));
    QTRY_COMPARE(focusedName(drop.window), u"order-add-include-0"_s);
    QTest::keyClick(drop.window, Qt::Key_End);
    QTRY_COMPARE(focusedName(drop.window), u"order-add-include-1"_s);
    QTest::keyClick(drop.window, Qt::Key_Down);
    QCOMPARE(focusedName(drop.window), u"order-add-include-1"_s);
    QTest::keyClick(drop.window, Qt::Key_Escape);
    QTRY_COMPARE(holderName(drop.window), u"order-add-include"_s);

    drop.named(u"order-step-0"_s)->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(drop.window, Qt::Key_Delete);
    QTRY_VERIFY(save->property("ready").toBool());
    QCOMPARE(drop.orderEditor()->steps().size(), 0);
    // The last line gone, the keys go to the way to add one, and not to nothing.
    QTRY_COMPARE(holderName(drop.window), u"order-add-work"_s);
}


/// The editor is walked with the keys alone: opened with Enter on its order, then Tab
/// through the tabs, the orders of the rail, the steps, the ways to add one and the way
/// out, each stop ringed; and Escape is « Retour », the keys back where they were.
void CrossesTheSeam::the_editor_is_walked_with_the_keys_alone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    drop.review()->view()->select(drop.nodeId(u"Monde d’Aquilon"_s));
    QQuickItem *opener = nullptr;
    QTRY_VERIFY((opener = drop.named(u"review-order-tout-aquilon"_s)) && opener->isVisible());
    keysInCharge(drop.window);
    opener->forceActiveFocus(Qt::TabFocusReason);
    QVERIFY(ringed(opener));
    QCOMPARE(spokenName(opener).section(u", "_s, 0, 0), u"Tout Aquilon"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"order-editor"_s));
    QTRY_COMPARE(focusedName(drop.window), u"order-tab-tout-aquilon"_s);

    // In the order the editor is read: what is chosen, then what it holds, then the way out.
    const QStringList zones{u"order-tab-"_s,        u"order-rail-"_s,
                            u"order-step-"_s,       u"order-add-work"_s,
                            u"order-add-include"_s, u"order-target"_s,
                            u"order-sheet-"_s,      u"order-back"_s,
                            u"order-save"_s};
    OrderEditor *editor = drop.orderEditor();
    const QVariantMap looked = editor->step();
    QStringList walked;
    int reached = 0;
    for (int press = 0; press < 80 && holderName(drop.window) != u"order-save"_s; ++press) {
        const QString here = holderName(drop.window);
        walked << here;
        const auto zone = std::ranges::find_if(zones, [&here](const QString &one) {
            return here.startsWith(one);
        });
        QVERIFY2(zone != zones.end(), qPrintable(walked.join(u" → "_s)));
        const int at = int(zone - zones.begin());
        QVERIFY2(at >= reached, qPrintable(walked.join(u" → "_s)));
        reached = at;
        // A box to type in draws its own edge in accent; every other stop wears the ring.
        if (!here.endsWith(u"-from"_s) && !here.endsWith(u"-to"_s))
            QVERIFY2(ringed(drop.window->activeFocusItem()), qPrintable(here));
        QTest::keyClick(drop.window, Qt::Key_Tab);
    }
    walked << holderName(drop.window);
    // Passing through the lines shows none of them on the sheet: only Enter or a click do.
    QCOMPARE(editor->step(), looked);
    for (const QString &zone : {u"order-tab-"_s, u"order-rail-"_s, u"order-step-"_s,
                                u"order-add-work"_s, u"order-add-include"_s,
                                u"order-target"_s, u"order-sheet-"_s, u"order-save"_s}) {
        QVERIFY2(std::ranges::any_of(walked, [&zone](const QString &one) {
                     return one.startsWith(zone);
                 }),
                 qPrintable(walked.join(u" → "_s)));
    }

    QTest::keyClick(drop.window, Qt::Key_Escape);
    QTRY_VERIFY(hiddenNamed(drop.window->contentItem(), u"order-editor"_s));
    QVERIFY(drop.dialog->property("opened").toBool());
    QTRY_COMPARE(focusedName(drop.window), u"review-order-tout-aquilon"_s);
    QVERIFY(!drop.imports->cards().at(0).road.edited);
}


/// Enter keeps the word typed: « Auteur M » one letter from « Auteur B », « Morvan » inside
/// the more used « Jean-David Morvan », « Tarquin » before a comma, none of them the name
/// Enter wrote into the archive when it took the first suggestion. The same word in other
/// letters is still the vocabulary's spelling.
void CrossesTheSeam::the_word_typed_is_the_word_kept_unless_a_suggestion_is_chosen()
{
    ATokenField tokens;
    QVERIFY(tokens.open({u"Jean-David Morvan"_s, u"Auteur B"_s, u"Morvan"_s, u"Tarquini"_s}));

    tokens.enter(u"Auteur M"_s);
    QTRY_COMPARE(tokens.words(), QStringList{u"Auteur M"_s});
    tokens.enter(u"Morvan"_s);
    QTRY_COMPARE(tokens.words(), (QStringList{u"Auteur M"_s, u"Morvan"_s}));
    typeInto(tokens.window, u"Tarquin,"_s);
    QTRY_COMPARE(tokens.words(), (QStringList{u"Auteur M"_s, u"Morvan"_s, u"Tarquin"_s}));
    tokens.enter(u"jean david MORVAN"_s);
    QTRY_COMPARE(tokens.words(), (QStringList{u"Auteur M"_s, u"Morvan"_s, u"Tarquin"_s,
                                              u"Jean-David Morvan"_s}));
}


/// A suggestion is reached with ↓ and ↑, shown chosen, said where the keys are, and taken
/// by Enter: offered rows the keys could not reach left Enter to guess which was meant.
void CrossesTheSeam::a_suggestion_is_chosen_with_the_arrows_and_taken_with_enter()
{
    ATokenField tokens;
    QVERIFY(tokens.open({u"Horreur"_s, u"Magie"_s}));
    QQuickItem *box = tokens.named(u"tokens-field"_s);
    typeInto(tokens.window, u"horeur"_s);
    QQuickItem *near = nullptr;
    QTRY_VERIFY((near = tokens.named(u"tokens-suggestion-0"_s)) && near->isVisible());
    QQuickItem *creation = tokens.named(u"tokens-suggestion-1"_s);
    QVERIFY(creation);
    QCOMPARE(spokenName(near), u"Horreur"_s);
    QCOMPARE(spokenName(creation), u"Créer « horeur »"_s);
    QVERIFY(!near->property("chosen").toBool());

    QTest::keyClick(tokens.window, Qt::Key_Down);
    QTRY_VERIFY(near->property("chosen").toBool());
    QAccessibleInterface *spoken = QAccessible::queryAccessibleInterface(box);
    QVERIFY(spoken);
    QCOMPARE(spoken->text(QAccessible::Description), u"Horreur"_s);
    QTest::keyClick(tokens.window, Qt::Key_Down);
    QTRY_VERIFY(creation->property("chosen").toBool());
    QVERIFY(!near->property("chosen").toBool());
    QTest::keyClick(tokens.window, Qt::Key_Up);
    QTRY_VERIFY(near->property("chosen").toBool());
    QCOMPARE(tokens.window->activeFocusItem(), box);

    QTest::keyClick(tokens.window, Qt::Key_Return);
    QTRY_COMPARE(tokens.words(), QStringList{u"Horreur"_s});
    // Chosen for what was typed, not for what is typed next.
    typeInto(tokens.window, u"mag"_s);
    QTRY_VERIFY(tokens.named(u"tokens-suggestion-0"_s)
                && !tokens.named(u"tokens-suggestion-0"_s)->property("chosen").toBool());
}


/// A word already held is not held twice: « arleston » beside « Arleston » is her again,
/// and was a second pill, then a second author.
void CrossesTheSeam::a_word_already_held_is_not_held_twice()
{
    ATokenField tokens;
    QVERIFY(tokens.open({u"Arleston"_s}, {u"Arleston"_s}));
    tokens.enter(u"arleston"_s);
    QTRY_COMPARE(tokens.named(u"tokens-field"_s)->property("text").toString(), QString());
    QCOMPARE(tokens.words(), QStringList{u"Arleston"_s});
}


/// Read only, a list still says its words aloud: its × were what named them, and with them
/// gone the words were drawn and never said.
void CrossesTheSeam::a_read_only_list_still_says_its_words()
{
    ATokenField tokens;
    QVERIFY(tokens.open({}, {u"Arleston"_s, u"Tarquin"_s}, true));
    QQuickItem *chip = nullptr;
    QTRY_VERIFY((chip = tokens.named(u"tokens-chip-1"_s)) && chip->isVisible());
    QVERIFY(!tokens.named(u"tokens-chip-1-remove"_s)->isVisible());
    QCOMPARE(spokenName(chip), u"Tarquin"_s);
}


/// The pills are reached and removed with the keys alone: ← from the empty box goes to
/// the last word's ×, → back, Space removes it and hands the keys to the box, Enter adds,
/// Backspace takes the last one back — and each × says aloud the field and the word.
void CrossesTheSeam::a_chip_is_reached_and_removed_with_the_keys_alone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Tagged));
    QVERIFY(drop.framed());
    Review *review = drop.review();
    const QString arran = u"Terres d’Arran"_s;
    review->view()->select(drop.nodeId(u"Elfes"_s));
    keysInCharge(drop.window);
    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = drop.named(u"review-words-tags-field"_s)) && box->isVisible());
    box->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(box->hasActiveFocus());
    QCOMPARE(spokenName(box), Words::fieldLabel(u"tags"_s, Manifest::Level::Work));

    QTest::keyClick(drop.window, Qt::Key_Left);
    QTRY_COMPARE(focusedName(drop.window), u"review-words-tags-chip-0-remove"_s);
    QVERIFY(ringed(drop.window->activeFocusItem()));
    QCOMPARE(spokenName(drop.window->activeFocusItem()),
             Words::removeWordFrom(Words::fieldLabel(u"tags"_s, Manifest::Level::Work),
                                   arran));
    QTest::keyClick(drop.window, Qt::Key_Right);
    QTRY_COMPARE(focusedName(drop.window), u"review-words-tags-field"_s);

    typeInto(drop.window, u"Elfique"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(wordsOn(review, u"tags"_s), (QStringList{arran, u"Elfique"_s}));
    QCOMPARE(focusedName(drop.window), u"review-words-tags-field"_s);
    QTest::keyClick(drop.window, Qt::Key_Backspace);
    QTRY_COMPARE(wordsOn(review, u"tags"_s), QStringList{arran});

    // Shift+Tab reaches the × too, as Tab reaches whatever comes before a box.
    QTest::keyClick(drop.window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_COMPARE(focusedName(drop.window), u"review-words-tags-chip-0-remove"_s);
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_COMPARE(wordsOn(review, u"tags"_s), QStringList());
    QTRY_COMPARE(focusedName(drop.window), u"review-words-tags-field"_s);
}


/// The frame is walked with Tab alone, in the order it is read: the filters, the tree and
/// the button under it, « Tout », the list, the sheet's fields, the way out — and each
/// stop ringed as it is reached.
void CrossesTheSeam::the_frame_is_walked_with_the_keys_alone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::ComicInfo));
    QVERIFY(drop.framed());
    keysInCharge(drop.window);
    QTRY_COMPARE(focusedName(drop.window), u"review-filter-0"_s);

    // A series' chip is no stop where its role cannot be changed, and a series' list of
    // volumes has nothing to tick: neither is required.
    const QStringList zones{u"review-filter-"_s, u"review-node-"_s, u"role-chip-"_s,
                            u"review-next"_s, u"review-tick-all"_s, u"review-line-"_s,
                            u"review-cover-"_s, u"review-field-"_s, u"review-arcs-edit"_s, u"review-back"_s,
                            u"review-import"_s};
    QStringList walked;
    int reached = 0;
    for (int press = 0; press < 40 && focusedName(drop.window) != u"review-import"_s;
         ++press) {
        const QString here = focusedName(drop.window);
        walked << here;
        // A list field is a field of the sheet, drawn as words.
        const QString as = here.startsWith(u"review-words-"_s)
            ? u"review-field-"_s + here.mid(13) : here;
        const auto zone = std::ranges::find_if(zones, [&as](const QString &one) {
            return as.startsWith(one);
        });
        QVERIFY2(zone != zones.end(), qPrintable(walked.join(u" → "_s)));
        const int at = int(zone - zones.begin());
        QVERIFY2(at >= reached, qPrintable(walked.join(u" → "_s)));
        reached = at;
        // A field draws its own edge in accent; every other stop wears the ring.
        if (!as.startsWith(u"review-field-"_s) || here.endsWith(u"-remove"_s))
            QVERIFY2(ringed(drop.window->activeFocusItem()), qPrintable(here));
        QTest::keyClick(drop.window, Qt::Key_Tab);
    }
    walked << focusedName(drop.window);
    for (const QString &zone : zones) {
        if (zone == u"role-chip-"_s || zone == u"review-tick-all"_s)
            continue;
        QVERIFY2(std::ranges::any_of(walked, [&zone](const QString &one) {
                     return one.startsWith(zone);
                 }),
                 qPrintable(walked.join(u" → "_s)));
    }
    // And a node of the tree folds from the keys as from a click — the tree is one stop,
    // and Home takes the keys to its first line.
    for (int press = 0; press < 40 && !focusedName(drop.window).startsWith(u"review-node-"_s);
         ++press)
        QTest::keyClick(drop.window, Qt::Key_Tab, Qt::ShiftModifier);
    QTest::keyClick(drop.window, Qt::Key_Home);
    QTRY_COMPARE(focusedName(drop.window), u"review-node-0"_s);
    auto *review = drop.engine.singletonInstance<Review *>(qmlTypeId("Leaf", 1, 0, "Review"));
    const qsizetype nodes = review->rail().size();
    QTest::keyClick(drop.window, Qt::Key_Left);
    QTRY_COMPARE(review->rail().size(), 1);
    QCOMPARE(focusedName(drop.window), u"review-node-0"_s);
    QTest::keyClick(drop.window, Qt::Key_Right);
    QTRY_COMPARE(review->rail().size(), nodes);
}


/// A shelf of folders that say nothing is read by their shape, each folder's role drawn at
/// the end of its line, and once the folder of scans is given the title its name does not
/// give, « Suivant » then « Importer » confirm the three readings and send: nothing travels
/// before the second — the files wait for the press, the announcements alone went.
void CrossesTheSeam::folders_without_information_are_read_by_their_shape_and_confirmed_once_titled()
{
    ADroppedFolder drop;
    drop.transfers = true;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Shelf));
    QVERIFY(drop.framed());

    for (const auto &[name, role] : {std::pair{u"BD"_s, Shape::Role::Shelf},
                                     std::pair{u"Terres d'Arran"_s, Shape::Role::Universe},
                                     std::pair{u"Dragon Ball"_s, Shape::Role::Work},
                                     std::pair{u"Vrac"_s, Shape::Role::Work}})
        QCOMPARE(drop.roleSaid(name), Words::role(role));
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-import-text"_s), Words::next());
    QCOMPARE(drop.heardTimes("POST /import "), 3);

    drop.review()->view()->select(drop.nodeId(u"Vrac"_s));
    QQuickItem *title = nullptr;
    QTRY_VERIFY((title = drop.named(u"review-field-title"_s)) && title->isVisible());
    QVERIFY(laidOut(drop.window));
    // The sheet's cover block sits above the fields, so in this window the title lies on the
    // fold: a hand scrolls to it before it clicks, and the click is no more a click on what
    // the foot of the sheet covers.
    for (QQuickItem *up = title->parentItem(); up; up = up->parentItem()) {
        if (!up->property("contentY").isValid() || !up->property("contentHeight").isValid())
            continue;
        const qreal over = title->mapToItem(up, QPointF(0, title->height())).y() - up->height();
        if (over > 0)
            up->setProperty("contentY", up->property("contentY").toReal() + over + 40);
        break;
    }
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, title);
    QTRY_VERIFY(title->hasActiveFocus());
    typeInto(drop.window, u"Scans divers"_s);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(textOn(drop.review(), u"title"_s), u"Scans divers"_s);
    QVERIFY2(!drop.pretend.heard.contains("PUT /import/"), drop.pretend.heard.constData());

    QQuickItem *go = drop.named(u"review-import"_s);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QTRY_COMPARE(drop.phase(), drop.phaseNamed("watching"));
    QVERIFY(drop.importNow());
    // Every card's files go, each into its own session: the two whose reading was
    // confirmed as they were announced, and the folder of scans announced again with the
    // title typed on it — one DELETE, a fourth POST, and its new session.
    QTRY_COMPARE_WITH_TIMEOUT(drop.sessionsSentTo().size(), 3, 20000);
    QCOMPARE(drop.heardTimes("POST /import "), 4);
    QCOMPARE(drop.heardTimes("DELETE /import/"), 1);
    QVERIFY2(drop.sessionsSentTo().contains("imp_4"), drop.pretend.heard.constData());
    for (int row = 0; row < 3; ++row)
        QVERIFY(drop.imports->data(drop.imports->index(row), int(Imports::Role::Stage_)).toInt()
                != int(Imports::Stage::Reviewing));
}


/// The role menu opened on the last line of the tree is drawn whole, past the tree's own
/// edge: the tree clips at 210 and the menu's reasons ask for 290, so a menu kept inside
/// the column would lose the end of every one — at the smallest window, and at a text half
/// as large again.
void CrossesTheSeam::the_role_menu_is_drawn_whole_beyond_the_rail()
{
    SomeText desktop(1.0);
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Shelf));
    auto *widths = drop.engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    widths->follow(&desktop);
    QVERIFY(drop.framed());
    for (const qreal text : {1.0, 1.5}) {
        desktop.becomes(text);
        QTRY_COMPARE(widths->systemText(), text);
        drop.window->resize(800, 560);
        QTRY_COMPARE(widths->window(), 800);
        QVERIFY(laidOut(drop.window));

        const QVariantList nodes = drop.review()->rail();
        const QString last = nodes.constLast().toMap().value(u"name"_s).toString();
        QQuickItem *chip = drop.chipOf(last);
        QVERIFY2(chip && chip->isVisible(), qPrintable(last));
        clickOn(drop.window, chip);
        QObject *menu = drop.roleMenu();
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(laidOut(drop.window));

        if (const QString cut = whatACutDialog(drop.window, menu, widths->space()->gutter());
            !cut.isEmpty())
            QFAIL(qPrintable(u"at %1: "_s.arg(text) + cut));
        auto *box = menu->property("contentItem").value<QQuickItem *>()->parentItem();
        const QRectF drawn = box->mapRectToScene(QRectF(0, 0, box->width(), box->height()));
        QVERIFY2(drawn.right() > drop.zone(u"review-rail"_s).right(),
                 qPrintable(u"at %1: the menu ends at %2, the tree at %3"_s.arg(text)
                                .arg(drawn.right())
                                .arg(drop.zone(u"review-rail"_s).right())));
        QList<QQuickItem *> walk{box};
        while (!walk.isEmpty()) {
            QQuickItem *one = walk.takeLast();
            walk.append(one->childItems());
            if (one->inherits("QQuickText") && one->isVisible())
                QVERIFY2(!one->property("truncated").toBool(),
                         qPrintable(one->property("text").toString()));
        }
        QTest::keyClick(drop.window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
    }
}


/// The tree of what is imported is a chevron, a name and a count, as the frame drew it:
/// a level's icon before each name took the room the name needed, and « Dragon Ball »
/// read « Dragon … » in a column a third of the window wide.
void CrossesTheSeam::the_imported_tree_draws_no_level_icon()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    QVERIFY(drop.framed());
    const QVariantList nodes = drop.review()->rail();
    QVERIFY(!nodes.isEmpty());
    for (qsizetype at = 0; at < nodes.size(); ++at) {
        QQuickItem *line = drop.named(u"review-node-%1"_s.arg(at));
        QVERIFY2(line, qPrintable(QString::number(at)));
        QList<QQuickItem *> walk = line->childItems();
        while (!walk.isEmpty()) {
            QQuickItem *one = walk.takeLast();
            walk.append(one->childItems());
            QVERIFY2(!(QString::fromUtf8(one->metaObject()->className()).startsWith(u"LevelMark")
                       && one->isVisible()),
                     qPrintable(nodes.at(at).toMap().value(u"name"_s).toString()));
        }
    }
}


/// A level steps ten in the tree, and the tree is 250 wide where the window has the room:
/// fourteen a step in a column of 210 left « Édition ori… » and « Perfect Ed… » of the
/// two editions of Dragon Ball, three levels down.
void CrossesTheSeam::the_imported_tree_steps_ten_a_level_in_a_column_of_250()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Complete));
    auto *widths = drop.engine.singletonInstance<Widths *>(qmlTypeId("Leaf", 1, 0, "Widths"));
    QVERIFY(widths);
    drop.window->resize(1400, 860);
    QVERIFY(drop.framed());
    QTRY_COMPARE(drop.zone(u"review-rail"_s).width(), qreal(widths->scale()->column(250)));

    const QVariantList nodes = drop.review()->rail();
    std::optional<qreal> top, below;
    for (qsizetype at = 0; at < nodes.size(); ++at) {
        const int depth = nodes.at(at).toMap().value(u"depth"_s).toInt();
        const qreal x = drop.zone(u"review-node-%1-name"_s.arg(at)).left();
        if (depth == 0 && !top)
            top = x;
        if (depth == 1 && !below)
            below = x;
    }
    QVERIFY(top && below);
    QCOMPARE(*below - *top, qreal(widths->scale()->size(10)));
}


/// A role greyed in the menu says why where it stands, and a click on it changes
/// nothing: « Univers » on a folder of scans with no subfolder would be a universe of
/// nothing.
void CrossesTheSeam::a_greyed_role_says_why_and_cannot_be_chosen()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Shelf));
    QVERIFY(drop.framed());
    QQuickItem *chip = drop.chipOf(u"Vrac"_s);
    QVERIFY(chip);
    clickOn(drop.window, chip);
    QObject *menu = drop.roleMenu();
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());
    QVERIFY(laidOut(drop.window));

    // While the menu is open, the box under the tree says what its greyed lines are.
    QCOMPARE(textNamed(drop.window->contentItem(), u"review-rail-note"_s),
             Words::greyedRolesHint());
    const QString name = u"role-option-%1"_s.arg(int(Shape::Role::Universe));
    QQuickItem *universe = drop.named(name);
    QVERIFY(universe);
    QVERIFY(!universe->isEnabled());
    QVERIFY(shownNamed(universe, name + u"-detail"_s));
    QCOMPARE(textNamed(universe, name + u"-detail"_s), Words::impossibleNoSubfolder());
    clickOn(drop.window, universe);
    QVERIFY(laidOut(drop.window));
    QCOMPARE(drop.roleSaid(u"Vrac"_s), Words::role(Shape::Role::Work));
    QCOMPARE(drop.imports->rowCount({}), 3);
}


/// The other reading of a folder is one click on its sheet, and the tree follows at once:
/// Perfect and Original become series of a universe, no longer two editions of one.
void CrossesTheSeam::switching_reading_redraws_the_tree()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Shelf));
    QVERIFY(drop.framed());
    drop.review()->view()->select(drop.nodeId(u"Dragon Ball"_s));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-readings"_s));
    QCOMPARE(drop.roleSaid(u"Perfect"_s), Words::role(Shape::Role::Edition));
    QQuickItem *other = drop.named(u"review-reading-1"_s);
    QVERIFY(other && other->isVisible());
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, other);
    QTRY_COMPARE(drop.roleSaid(u"Perfect"_s), Words::role(Shape::Role::Work));
    QCOMPARE(drop.roleSaid(u"Original"_s), Words::role(Shape::Role::Work));
    QCOMPARE(drop.roleSaid(u"Dragon Ball"_s), Words::role(Shape::Role::Universe));
}


/// An edition draws the direction its series says and the status it says itself in the
/// boxes that offer them: both read « Non renseigné » beside a mark that said them.
void CrossesTheSeam::an_edition_draws_the_direction_and_the_status_it_holds()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Edited));
    QVERIFY(drop.framed());
    // A volume's sheet first, as a reader who clicked a line before the edition's node:
    // the boxes are drawn again for another sheet and must not keep the first one's words.
    bool volumeSelected = false;
    for (const Facts::Sheet &sheet : drop.imports->cards().at(0).road.sheets) {
        if (sheet.level == Manifest::Level::Volume) {
            drop.review()->view()->select(QString::number(drop.imports->cards().at(0).token) + u'/'
                                  + sheet.at);
            volumeSelected = true;
            break;
        }
    }
    // A drop without a volume sheet would run the rest of the test on the wrong premise.
    QVERIFY(volumeSelected);
    QTest::qWait(200);
    drop.review()->view()->select(drop.nodeId(u"Ed"_s));
    for (const QString &key : {u"readingDirection"_s, u"status"_s}) {
        const auto drawn = [&] {
            QString text;
            if (QQuickItem *box = drop.named(u"review-field-"_s + key)) {
                for (QQuickItem *child : box->childItems()) {
                    if (child->property("empty").isValid())
                        text = child->property("text").toString();
                }
            }
            return text;
        };
        QTRY_VERIFY2(!drawn().isEmpty() && drawn() != Words::notFilledIn(),
                     qPrintable(key + u" draws "_s + drawn()));
    }
}


/// A reading chosen from the keys keeps them in the frame: the lone card turned a shelf
/// emptied the queue for an instant, which sent the dialog back to the drop zone, and the
/// sheet drawn again has no reading left to hold them — the tree's chosen line takes them.
void CrossesTheSeam::a_reading_chosen_from_the_keys_keeps_them()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Arrivage));
    QVERIFY(drop.framed());
    keysInCharge(drop.window);
    drop.review()->view()->select(drop.nodeId(u"Arrivage"_s));
    QTRY_VERIFY(shownNamed(drop.window->contentItem(), u"review-readings"_s));
    QVERIFY(pressedUntil(drop.window, u"review-reading-1"_s, Qt::Key_Tab, Qt::NoModifier,
                         60));

    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_COMPARE(drop.imports->rowCount({}), 2);
    QCOMPARE(drop.phase(), drop.phaseNamed("verifying"));
    QTRY_VERIFY2(focusedName(drop.window).startsWith(u"review-node-"_s),
                 qPrintable(focusedName(drop.window)));
    QVERIFY(drop.window->activeFocusItem()->property("selected").toBool());
}


/// An archive at a universe's root that says nothing is said unread, in the alert's ink,
/// and is not announced: sent, it would sit on the library's disk read by nobody. Said a
/// book from its sheet, it travels with the `oneshot.json` that makes it one.
void CrossesTheSeam::an_archive_at_a_universe_root_is_said_unread_before_anything_is_sent()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Universe));
    auto *theme = drop.engine.singletonInstance<Theme *>(qmlTypeId("Leaf", 1, 0, "Theme"));
    QVERIFY(theme);
    QVERIFY(drop.framed());
    QCOMPARE(drop.roleSaid(u"scan_final.cbz"_s), Words::role(Shape::Role::Unread));
    const QJsonObject first = bodySent(drop.pretend.heard, "POST /import ");
    QVERIFY2(!first.isEmpty(), drop.pretend.heard.constData());
    for (const QJsonValue &one : first.value(u"files"_s).toArray())
        QVERIFY(one.toObject().value(u"path"_s).toString() != u"scan_final.cbz"_s);

    drop.review()->view()->select(drop.nodeId(u"scan_final.cbz"_s));
    QTRY_COMPARE(textNamed(drop.window->contentItem(), u"review-sheet-note-0-text"_s),
                 Words::unreadAtTheRoot());
    QCOMPARE(drop.named(u"review-sheet-note-0-text"_s)->property("color").value<QColor>(),
             theme->alert());
    // Its line in the tree is written in the alert's ink, as its chip; its line in the list
    // says in the same ink that it will not be read.
    const QVariantList nodes = drop.review()->rail();
    const qsizetype node = std::ranges::find_if(nodes, [](const QVariant &one) {
                               return one.toMap().value(u"name"_s).toString()
                                      == u"scan_final.cbz"_s;
                           }) - nodes.begin();
    QQuickItem *name = drop.named(u"review-node-%1-name"_s.arg(node));
    QVERIFY(name);
    QCOMPARE(name->property("color").value<QColor>(), theme->alert());
    drop.review()->view()->select(drop.nodeId(u"Monde d’Aquilon"_s));
    drop.review()->view()->select(drop.nodeId(u"scan_final.cbz"_s));
    const QVariantList rows = drop.review()->rows();
    const qsizetype row = std::ranges::find_if(rows, [](const QVariant &one) {
                              return one.toMap().value(u"name"_s).toString()
                                     == u"scan_final.cbz"_s;
                          }) - rows.begin();
    QQuickItem *said = nullptr;
    QTRY_VERIFY((said = drop.named(u"review-line-%1-detail"_s.arg(row))) != nullptr);
    QCOMPARE(said->property("text").toString(), Words::noRoleNotRead());
    QCOMPARE(said->property("color").value<QColor>(), theme->alert());

    QVERIFY(shownNamed(drop.window->contentItem(), u"review-place"_s));
    // Filing it in a series is greyed, and says why: it would mean moving the file.
    QQuickItem *filed = drop.named(u"review-place-1"_s);
    QVERIFY(filed && !filed->property("possible").toBool());
    QCOMPARE(textNamed(filed, u"review-place-1-detail"_s), Words::impossibleFilingMoves());
    QQuickItem *book = drop.named(u"review-place-0"_s);
    QVERIFY(book && book->isVisible());
    QCOMPARE(textNamed(book, u"review-place-0-label"_s), Words::declareABook());
    QVERIFY(laidOut(drop.window));
    clickOn(drop.window, book);
    QTRY_COMPARE(drop.roleSaid(u"scan_final"_s), Words::role(Shape::Role::Book));
    // A book nobody wrote, drew or oriented waits on all three.
    const QString scan = drop.nodeId(u"scan_final"_s);
    QVERIFY(drop.review()->edits()->editWords(scan, u"authors"_s, {u"Toriyama"_s}));
    QVERIFY(drop.review()->edits()->editWords(scan, u"artists"_s, {u"Toriyama"_s}));
    QVERIFY(drop.review()->edits()->edit(scan, u"readingDirection"_s, u"RIGHT_TO_LEFT"_s));

    drop.pretend.heard.clear();
    QQuickItem *go = drop.named(u"review-import"_s);
    QTRY_VERIFY(go->property("ready").toBool());
    clickOn(drop.window, go);
    QVERIFY(drop.importNow());
    QTRY_VERIFY2(drop.pretend.heard.contains("POST /import "), drop.pretend.heard.constData());
    QJsonObject rewrite;
    for (const QJsonValue &one :
         bodySent(drop.pretend.heard, "POST /import ").value(u"files"_s).toArray()) {
        if (one.toObject().value(u"path"_s).toString() == u"scan_final.cbz"_s)
            rewrite = one.toObject().value(u"rewrite"_s).toObject();
    }
    QVERIFY2(rewrite.value(u"oneShotJson"_s).isString(), drop.pretend.heard.constData());
}


/// The role menu is walked with the keys alone: Tab reaches the chip, Space opens its
/// menu, the arrows move in it, Escape shuts it and gives the keys back to the chip, and
/// Enter chooses — the chip it was opened from holds the keys again once the tree is
/// read anew.
void CrossesTheSeam::the_role_menu_is_walked_with_the_keys_alone()
{
    ADroppedFolder drop;
    QVERIFY(drop.drop(ADroppedFolder::Kind::Shelf));
    QVERIFY(drop.framed());
    keysInCharge(drop.window);
    const QString chip = u"role-chip-"_s + drop.nodeId(u"Terres d'Arran"_s);
    // The tree is one stop: Tab enters it, the arrows reach the line, Tab its chip.
    const QVariantList nodes = drop.review()->rail();
    const qsizetype node = std::ranges::find_if(nodes, [](const QVariant &one) {
                               return one.toMap().value(u"name"_s).toString()
                                      == u"Terres d'Arran"_s;
                           }) - nodes.begin();
    for (int press = 0; press < 40 && !focusedName(drop.window).startsWith(u"review-node-"_s);
         ++press)
        QTest::keyClick(drop.window, Qt::Key_Tab);
    QTest::keyClick(drop.window, Qt::Key_Home);
    QVERIFY(pressedUntil(drop.window, u"review-node-%1"_s.arg(node), Qt::Key_Down,
                         Qt::NoModifier, 40));
    QTest::keyClick(drop.window, Qt::Key_Tab);
    QTRY_COMPARE(focusedName(drop.window), chip);
    QVERIFY(ringed(drop.window->activeFocusItem()));

    QObject *menu = drop.roleMenu();
    QVERIFY(menu);
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTest::keyClick(drop.window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_COMPARE(focusedName(drop.window), chip);
    QVERIFY(ringed(drop.window->activeFocusItem()));

    // What can be chosen there, in the menu's order: a series of two editions, the
    // universe it was read as, and a shelf.
    QStringList possible;
    for (const QVariant &one : drop.review()->edits()->roleOptions(drop.nodeId(u"Terres d'Arran"_s))) {
        if (one.toMap().value(u"possible"_s).toBool())
            possible << u"role-option-%1"_s.arg(one.toMap().value(u"role"_s).toInt());
    }
    const QString work = u"role-option-%1"_s.arg(int(Shape::Role::Work));
    const QString universe = u"role-option-%1"_s.arg(int(Shape::Role::Universe));
    const QString shelf = u"role-option-%1"_s.arg(int(Shape::Role::Shelf));
    QCOMPARE(possible, (QStringList{work, universe, shelf}));

    // Opened on the role in force, the arrows move from there, and over nothing greyed.
    QTest::keyClick(drop.window, Qt::Key_Space);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTRY_COMPARE(focusedName(drop.window), universe);
    QTest::keyClick(drop.window, Qt::Key_Down);
    QCOMPARE(focusedName(drop.window), shelf);
    QTest::keyClick(drop.window, Qt::Key_Down);
    QCOMPARE(focusedName(drop.window), shelf);
    QTest::keyClick(drop.window, Qt::Key_Up);
    QTest::keyClick(drop.window, Qt::Key_Up);
    QCOMPARE(focusedName(drop.window), work);
    const int wanted = int(Shape::Role::Work);
    QTest::keyClick(drop.window, Qt::Key_Return);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_COMPARE(drop.roleSaid(u"Terres d'Arran"_s), Words::role(Shape::Role(wanted)));
    QTRY_COMPARE(focusedName(drop.window), u"role-chip-"_s + drop.nodeId(u"Terres d'Arran"_s));
    QVERIFY(ringed(drop.window->activeFocusItem()));
}


/// A line of the series page opens the book where reading stopped, over the whole
/// window: the application's bar goes, because a reader at rest sees nothing but pages.
void CrossesTheSeam::a_volume_clicked_on_the_series_page_opens_the_reader_at_its_page()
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
    auto *reader = engine.singletonInstance<Reader *>(qmlTypeId("Leaf", 1, 0, "Reader"));
    QVERIFY(navigation && reader);

    QVERIFY(navigation->open(Navigation::Destination::Series, {{u"series"_s, u"s1"_s}}));
    auto *volumes = engine.singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    QTRY_VERIFY(volumes->count() == 1 && !volumes->loading());
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = itemNamed(window->contentItem(), u"volume-e12"_s))
                && row->isVisible() && row->width() > 0);
    // A frame drawn since the rows appeared: a row exists a turn before the column that
    // holds it has laid it out, and a click aimed at its first position fell on bare paper.
    QVERIFY(aFrameDrawn(window));
    const QPoint clicked =
        row->mapToScene(QPointF(row->width() / 2.0, row->height() / 2.0)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, clicked);

    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Reader);
    QCOMPARE(navigation->parameters().value(u"entry"_s).toString(), u"e12"_s);
    QQuickItem *view = nullptr;
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    // Heard from the moment the view is made: the bars it opens with are sent away by this
    // timer, and what the test checks is that it did so, not that a page arrived within
    // its three seconds — under a loaded suite the page once took longer, and the bars
    // were already gone when they were looked for.
    QObject *welcome = view->findChild<QObject *>(u"reader-welcome"_s);
    QVERIFY(welcome);
    QSignalSpy welcomed(welcome, SIGNAL(triggered()));
    QTRY_VERIFY(!reader->loading() && reader->pageCount() == 190);
    // Page 46 is on screen, alone or in its pair.
    QVERIFY2(reader->firstPage() == 46 || reader->secondPage() == 46,
             qPrintable(u"first %1, second %2"_s.arg(reader->firstPage())
                            .arg(reader->secondPage())));
    QQuickItem *page = nullptr;
    QTRY_VERIFY((page = itemNamed(view, u"reader-page-46"_s)) && page->isVisible()
                && page->width() > 0);
    // The whole window is the reader's.
    QCOMPARE(view->height(), qreal(window->height()));
    QVERIFY(!window->findChild<QQuickItem *>(u"app-bar"_s)->isVisible());
    // A volume opens with its bars up, and after three seconds without input there is
    // nothing but the pages (the test of 22/10/2026 found a bare page, and nothing
    // saying the commands were a click away).
    QQuickItem *bar = itemNamed(view, u"reader-bar"_s);
    QQuickItem *dock = itemNamed(view, u"reader-dock"_s);
    QVERIFY(bar && dock);
    QCOMPARE(welcome->property("interval").toInt(), 3000);
    // Up while the welcome holds them, if it still does; whether it does depends on how long
    // the page took, which is not what is under test.
    if (welcomed.count() == 0) {
        QVERIFY(view->property("barsShown").toBool());
        QTRY_VERIFY((bar->isVisible() && dock->isVisible()) || welcomed.count() > 0);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!bar->isVisible() && !dock->isVisible(), 8000);
    // Sent away by the welcome, which only runs for bars a volume opened with.
    QCOMPARE(welcomed.count(), 1);
    // The image is asked at the width the list was asked at.
    QTRY_VERIFY(pretend.heard.contains(
        "GET /entries/e12/pages/46?width=" + QByteArray::number(reader->askedWidth())));
}


/// In a manga the page read next lies to the left, so the left third goes forward —
/// the physical side, not the word « next ».
void CrossesTheSeam::in_a_manga_the_left_third_turns_forward()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    QString direction = u"RIGHT_TO_LEFT"_s;
    pretend.answerFor = [&direction](const QByteArray &request) {
        return aBookAnswers(request, direction);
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

    const int before = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_COMPARE(reader->display(), before + 1);
    // What lies ahead of the new screen is fetched before it is needed — each turn, and
    // not only once: the list is asked of `Reader` again whenever the screen changes.
    const QStringList ahead = reader->ahead(reader->askedWidth());
    QVERIFY(!ahead.isEmpty());
    for (const QString &one : ahead) {
        const QByteArray path = QUrl(one).path(QUrl::FullyEncoded).toUtf8() + "?width="
                                + QByteArray::number(reader->askedWidth());
        QTRY_VERIFY2(pretend.heard.contains("GET " + path), path.constData());
    }
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.90));
    QTRY_COMPARE(reader->display(), before);
    // And the arrow on the same side as the third.
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::keyClick(window, Qt::Key_Left);
    QTRY_COMPARE(reader->display(), before + 1);
    // The wheel goes down to go on, whatever the side.
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_COMPARE(reader->display(), before + 2);

    // Left to right, the same third goes back.
    direction = u"LEFT_TO_RIGHT"_s;
    auto *navigation =
        engine.singletonInstance<Navigation *>(qmlTypeId("Leaf", 1, 0, "Navigation"));
    navigation->back();
    QTRY_COMPARE(navigation->destination(), Navigation::Destination::Series);
    navigation->open(Navigation::Destination::Reader,
                     {{u"series"_s, u"s1"_s}, {u"entry"_s, u"e12"_s}});
    QTRY_VERIFY((view = itemNamed(window->contentItem(), u"reader-view"_s)));
    QTRY_VERIFY(!reader->loading() && reader->direction() == int(Reader::Direction::LeftToRight));
    const int then = reader->display();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTRY_COMPARE(reader->display(), then - 1);
}


/// A webtoon is one strip: the side thirds turn nothing, the wheel and the space bar move
/// it, and the page it records is the one that crosses the middle — never a pair.
void CrossesTheSeam::a_webtoon_scrolls_and_never_pairs_pages()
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
    QVERIFY(reader->webtoon());
    QQuickItem *strip = nullptr;
    QTRY_VERIFY((strip = itemNamed(view, u"reader-strip"_s)) && strip->isVisible());
    QObject *glide = stripGlide(strip);
    QVERIFY2(glide, "no object named strip-glide under the strip: the wait would be empty");
    // The recorded page opens at the top of the view, one page and never two.
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 46);
    QCOMPARE(reader->firstPage(), 46);
    QCOMPARE(reader->secondPage(), -1);
    // No page lies to one side of the first: the pages run edge to edge, and the strip
    // is as wide as the window.
    QCOMPARE(strip->width(), view->width());
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    QVERIFY(atRest(view));
    // The thirds turn nothing in a strip.
    const qreal top = strip->property("contentY").toReal();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.10));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.90));
    QTest::qWait(100);
    QCOMPARE(reader->firstPage(), 46);
    QCOMPARE(strip->property("contentY").toReal(), top);
    QVERIFY(!view->property("barsShown").toBool());

    // The wheel moves it, and the page recorded follows what crosses the middle.
    wheel(window, across(view, 0.5), QPoint(0, -120));
    QTRY_VERIFY(strip->property("contentY").toReal() > top);
    QTRY_VERIFY(!strip->property("moving").toBool());
    const qreal wheeled = strip->property("contentY").toReal();
    QTRY_COMPARE(reader->firstPage(),
                 stripPageAt(strip, wheeled + strip->height() / 2));
    QCOMPARE(reader->secondPage(), -1);

    // The space bar moves it by most of a screen, and Shift+Space back by the same.
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(strip->property("contentY").toReal() > wheeled + strip->height() * 0.8);
    QTRY_VERIFY(!glide->property("running").toBool());
    const qreal paged = strip->property("contentY").toReal();
    QVERIFY(paged < wheeled + strip->height());
    QTest::keyClick(window, Qt::Key_Space, Qt::ShiftModifier);
    QTRY_VERIFY(strip->property("contentY").toReal() < paged - strip->height() * 0.8);
    QTRY_VERIFY(!glide->property("running").toBool());
    QTRY_COMPARE(reader->firstPage(),
                 stripPageAt(strip, strip->property("contentY").toReal()
                                        + strip->height() / 2));

    // The middle still calls the bars.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, across(view, 0.5));
    QTRY_VERIFY(view->property("barsShown").toBool());

    // And the scrub still goes where it is told: the strip follows the page it is sent
    // to, and does not send it back.
    reader->goToPage(120);
    QTRY_COMPARE(stripPageAt(strip, strip->property("contentY").toReal() + 1), 120);
    QTRY_VERIFY(!strip->property("moving").toBool());
    QCOMPARE(reader->firstPage(), 120);
}


/// The bottom of the strip is the last page shown, even when that page is a sliver that
/// never crosses the middle: the volume is finished the moment its end is reached.
void CrossesTheSeam::reaching_the_bottom_of_a_webtoon_says_it_is_finished()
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
    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(strip->property("atYEnd").toBool());
    QTRY_COMPARE(reader->firstPage(), 189);
    QTRY_VERIFY2(pretend.heard.contains("\"finished\":true"), pretend.heard.constData());
}


/// Long names are elided where a line has no room for more, and wrapped where there is
/// room below, and never cut: seen on 22/10/2026 with a long series
/// and a long chapter, on a small window and on a large one.
void CrossesTheSeam::long_names_are_elided_or_wrapped_never_cut()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.seriesName = u"Les Chroniques de la Lune Noire et de tout ce qui s’ensuivit "
                        u"au royaume de Lhynn quand l’Empereur Haghendorf revint d’exil, "
                        u"édition intégrale revue, corrigée et augmentée de ses annexes"_s;
    extras.volume = QJsonObject{
        {u"title"_s, u"Le temps des examens, des adieux et des retrouvailles au bord de "
                     u"la mer, quand tout le monde est parti"_s}};
    extras.chapters = QJsonArray{
        QJsonObject{{u"id"_s, u"c98"_s}, {u"label"_s, u"Chap.098"_s}, {u"number"_s, 98},
                    {u"title"_s, u"Où l’on apprend enfin pourquoi la classe entière avait "
                                 u"décidé de se taire pendant trois semaines, et ce que "
                                 u"le professeur fit de ce silence le jour de l’examen "
                                 u"blanc, sous la pluie, devant le lycée tout entier"_s},
                    {u"kind"_s, u"CHAPTER"_s}, {u"entryId"_s, u"e12"_s},
                    {u"startPage"_s, 0}},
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
    QTRY_VERIFY(reader->chapters().size() == 1);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QQuickItem *title = itemNamed(view, u"reader-title"_s);
    QQuickItem *where = itemNamed(view, u"reader-where"_s);
    QQuickItem *head = itemNamed(view, u"reader-volume-head"_s);
    QQuickItem *series = itemNamed(view, u"reader-volume-series"_s);
    QQuickItem *chapter = itemNamed(view, u"reader-volume-chapter-0-text"_s);
    QQuickItem *row = itemNamed(view, u"reader-volume-chapter-0"_s);
    QVERIFY(panel && title && where && head && series && chapter && row);
    QTRY_COMPARE(title->property("text").toString(), extras.seriesName);

    for (const AWindow &at : {AWindow{900, 600}, AWindow{1920, 1200}}) {
        QVERIFY(laidOutFor(view, at));
        const QString said = u"%1 × %2"_s.arg(at.width).arg(at.height);
        const QRectF drawn = panel->mapRectToScene(panel->boundingRect());
        // One line each, elided when it does not fit — which on the small window none of
        // them does: the bar's two lines and the card's title.
        for (QQuickItem *line : {title, where, head}) {
            const QString which = said + u": "_s + line->objectName();
            QTRY_VERIFY2(line->property("truncated").toBool()
                             || line->implicitWidth() <= line->width(),
                         qPrintable(which));
            if (at.width == 900)
                QVERIFY2(line->property("truncated").toBool(), qPrintable(which));
            QVERIFY2(placed(line).right() <= at.width, qPrintable(which));
        }
        // Wrapped where there is room below, inside the card and inside its row.
        QTRY_VERIFY2(series->property("lineCount").toInt() > 1, qPrintable(said));
        QVERIFY2(chapter->property("lineCount").toInt() > 1, qPrintable(said));
        QVERIFY2(placed(series).right() <= drawn.right() + 0.5, qPrintable(said));
        QVERIFY2(placed(chapter).right() <= drawn.right() + 0.5, qPrintable(said));
        QVERIFY2(row->height() >= chapter->height(), qPrintable(said));
    }
}


/// A chapter of the volume's panel is reached by Tab and opened by Enter, as it is by a
/// click: it was a place for the hand alone.
void CrossesTheSeam::a_chapter_of_the_panel_is_reached_and_opened_from_the_keyboard()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    BookExtras extras;
    extras.chapters = QJsonArray{
        QJsonObject{{u"id"_s, u"c1"_s}, {u"label"_s, u"Chap.001"_s}, {u"number"_s, 1},
                    {u"title"_s, u"Le début"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 0}},
        QJsonObject{{u"id"_s, u"c2"_s}, {u"label"_s, u"Chap.002"_s}, {u"number"_s, 2},
                    {u"title"_s, u"La suite"_s}, {u"kind"_s, u"CHAPTER"_s},
                    {u"entryId"_s, u"e12"_s}, {u"startPage"_s, 120}},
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
    QTRY_VERIFY(reader->chapters().size() == 2);
    view->setProperty("volumeOpen", true);
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    QQuickItem *close = itemNamed(panel, u"reader-volume-close"_s);
    QVERIFY(close);
    close->forceActiveFocus(Qt::TabFocusReason);
    QVERIFY(pressUntil(window, Qt::Key_Tab, u"reader-volume-chapter-1"_s, 20));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(reader->firstPage() == 120 || reader->secondPage() == 120);
}


/// The end card follows the window as the dock does; see `aCardThatDoesNotFollow`.
void CrossesTheSeam::the_end_card_follows_the_window_as_the_dock_does()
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

    QString wrong = aCardThatDoesNotFollow(view, u"reader-end-card"_s, u"reader-end-done"_s,
                                           380, 13, Scale::bodyFor, 1, 32);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    wrong = aCardThatDoesNotFollow(view, u"reader-end-card"_s, u"reader-end-title"_s, 380,
                                   26, Scale::titleFor, 1, 32);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}


/// Past the last page the book is not cut off: a card says what was finished and offers
/// what follows, over the last page, which stays there under a veil.
void CrossesTheSeam::past_the_last_page_a_card_offers_the_next_volume()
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
    QQuickItem *panel = itemNamed(view, u"reader-volume"_s);
    QVERIFY(panel);
    QQuickItem *settings = itemNamed(view, u"reader-settings"_s);
    QVERIFY(settings);
    QQuickItem *hidden = itemNamed(view, u"reader-end"_s);
    QVERIFY(hidden);
    QVERIFY(!hidden->isVisible());
    // A panel left open is shut by the card: one thing at a time beside the pages.
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTest::keyClick(window, Qt::Key_I);
    QTRY_VERIFY(panel->isVisible());

    QQuickItem *card = raiseTheEndCard(window, view, reader);
    QVERIFY(card);
    QTRY_VERIFY(!panel->isVisible());
    QVERIFY(!settings->isVisible());
    QCOMPARE(textNamed(card, u"reader-end-done"_s), u"Tome 12 terminé"_s);
    QTRY_COMPARE(textNamed(card, u"reader-end-title"_s), u"Tome 13"_s);
    QCOMPARE(itemNamed(card, u"reader-end-go"_s)->property("label").toString(),
             u"Lire le tome 13"_s);
    QVERIFY(itemNamed(card, u"reader-end-back"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-stay"_s)->isVisible());
    // The cover was fetched ahead three pages from the end, and the card draws that one:
    // asked once. Fetched with another fill than the card's, it was asked twice.
    QTRY_VERIFY(pretend.heard.contains("GET /entries/e13/cover "));
    QVERIFY(aFrameDrawn(window));
    QCOMPARE(pretend.heard.count("GET /entries/e13/cover "), 1);
    QVERIFY(itemNamed(card, u"reader-end-title"_s)->isVisible());
    QVERIFY(itemNamed(card, u"reader-end-go"_s)->isVisible());
    // Centred on the pages, and still the last page behind it.
    QQuickItem *face = itemNamed(card, u"reader-end-card"_s);
    QVERIFY(face);
    QVERIFY(qAbs(face->mapToScene(QPointF(face->width() / 2, 0)).x() - view->width() / 2)
            <= 2);
    QVERIFY(qAbs(face->mapToScene(QPointF(0, face->height() / 2)).y() - view->height() / 2)
            <= 2);
    QCOMPARE(reader->firstPage(), 189);

    // « Rester sur cette page » closes it and keeps the page.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(card, u"reader-end-stay"_s)));
    QTRY_VERIFY(!card->isVisible());
    QVERIFY(!reader->atTheEnd());
    QCOMPARE(reader->firstPage(), 189);

    // The button opens what follows.
    QVERIFY(raiseTheEndCard(window, view, reader));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      centreOf(itemNamed(card, u"reader-end-go"_s)));
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
}


/// A turn forward is what the button is: the same Space that brought the card opens
/// the volume.
void CrossesTheSeam::turning_again_opens_it()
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
    // The way on arrives a moment after the card does.
    QTRY_VERIFY(!reader->next().isEmpty());

    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(reader->entryId(), u"e13"_s);
    QVERIFY(!reader->atTheEnd());
}
