// The single offer above the shelf, against a real HTTP boundary and no window.

#include "Pretend.h"
#include "Settles.h"
#include "Resume.h"
#include "Server.h"
#include "Settings.h"
#include "Words.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QJsonObject anOffer(const QString &reason = u"IN_PROGRESS"_s,
                    const QJsonValue &progress = QJsonObject{
                        {u"page"_s, 47},
                        {u"pageCount"_s, 190},
                        {u"chapter"_s, QJsonObject{{u"label"_s, u"Chapitre 98"_s}}},
                    },
                    double number = 12.0)
{
    return {
        {u"seriesId"_s, u"ac"_s},
        {u"seriesName"_s, u"Assassination Classroom"_s},
        {u"reason"_s, reason},
        {u"entry"_s,
         QJsonObject{
             {u"id"_s, u"volume-12"_s},
             {u"type"_s, u"VOLUME"_s},
             {u"number"_s, number},
             {u"pageCount"_s, 190},
         }},
        {u"progress"_s, progress},
    };
}

QByteArray offers(const QJsonArray &rows)
{
    return QJsonDocument(rows).toJson(QJsonDocument::Compact);
}

} // namespace

class HoldsTheResume : public QObject
{
    Q_OBJECT

    Pretend *m_pretend = nullptr;
    Settings *m_settings = nullptr;
    Server *m_server = nullptr;
    Resume *m_resume = nullptr;

    [[nodiscard]] bool settle()
    {
        return settleWhileLoading(m_resume);
    }

private slots:
    void a_non_object_offer_is_refused()
    {
        m_pretend->answers(200, offers({42}));
        m_resume->reload();
        QVERIFY(settle());
        QCOMPARE(m_resume->trouble(), u"upNext[0]: expected an object"_s);
        QVERIFY(m_resume->entryId().isEmpty());
    }

    void init()
    {
        QStandardPaths::setTestModeEnabled(true);
        qunsetenv("LEAF_ADDRESS");
        qunsetenv("LEAF_KEY");
        m_pretend = new Pretend;
        QVERIFY(m_pretend->listen(QHostAddress::LocalHost));
        m_settings = new Settings;
        QSignalSpy loaded(m_settings, &Settings::changed);
        QVERIFY(loaded.wait(5000));
        m_settings->setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        m_settings->setKey(QStringLiteral("8f3a92c1d4e5b6a7"));
        m_server = new Server(m_settings);
        m_resume = new Resume(m_server);
        m_pretend->answers(200, offers({}));
    }

    void cleanup()
    {
        delete m_resume;
        delete m_server;
        delete m_settings;
        delete m_pretend;
    }

    /// A series read on the phone left the computer's band on yesterday's book until something of
    /// its own moved it: the band is asked again while the window is in front, and not otherwise.
    void the_band_is_asked_again_by_itself_while_watched_and_not_otherwise()
    {
        m_resume->setWatchEvery(40);
        QTest::qWait(150);
        QVERIFY2(m_pretend->heard.isEmpty(), "not watched: nothing is asked");

        m_resume->setWatching(true);
        QVERIFY(m_resume->watching());
        QTRY_VERIFY_WITH_TIMEOUT(m_pretend->heard.size() >= 3, 3000);

        m_pretend->answers(200, offers({anOffer()}));
        QTRY_VERIFY_WITH_TIMEOUT(m_resume->available(), 3000);
        QCOMPARE(m_resume->seriesId(), u"ac"_s);

        m_resume->setWatching(false);
        QTest::qWait(100);
        const qsizetype asked = m_pretend->heard.size();
        QTest::qWait(200);
        QCOMPARE(m_pretend->heard.size(), asked);
    }

    void a_new_resume_holds_nothing_and_asks_for_nothing()
    {
        QVERIFY(!m_resume->available());
        QVERIFY(!m_resume->loading());
        QVERIFY(m_pretend->heard.isEmpty());
    }

    void the_first_offer_fills_the_band_and_words_it()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_pretend->heard.contains("GET /next?limit=1 "));
        QVERIFY(m_resume->available());
        QVERIFY(!m_resume->loading());
        QVERIFY(m_resume->trouble().isEmpty());
        QCOMPARE(m_resume->seriesId(), u"ac"_s);
        QCOMPARE(m_resume->seriesName(), u"Assassination Classroom"_s);
        QCOMPARE(m_resume->entryId(), u"volume-12"_s);
        QCOMPARE(m_resume->where(), u"Tome 12 · Page 48/190 · Chapitre 98"_s);
        QCOMPARE(m_resume->action(), u"Reprendre"_s);
        QVERIFY(m_resume->hasProgress());
        QVERIFY(qAbs(m_resume->progress() - (47.0 / 190.0)) < 0.0001);
        // The entry's cover, not the series' — a series' is its first volume's, and a
        // band offering tome 12 that showed tome 1 would be the one picture that lies.
        QVERIFY(m_resume->cover().endsWith(u"/entries/volume-12/cover"_s));
    }

    /// The server records the page by its index, from nought; the reader shows it from one.
    /// The test of 22/10/2026 closed the reader on « 48 / 190 » and found « Page 47/190 » on
    /// the band: one page, two numbers.
    void the_band_counts_the_page_from_one_as_the_reader_does()
    {
        m_pretend->answers(200, offers({anOffer(u"IN_PROGRESS"_s,
                                                QJsonObject{{u"page"_s, 0},
                                                            {u"pageCount"_s, 190}})}));
        m_resume->reload();
        QVERIFY(settle());
        QCOMPARE(m_resume->where(), u"Tome 12 · Page 1/190"_s);
        QCOMPARE(m_resume->whereShort(), u"T12 · Page 1/190"_s);
    }

    /// The same offer, for a band that has lost the width for the long line.
    void a_band_at_half_a_screen_gets_a_shorter_line()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        QCOMPARE(m_resume->whereShort(), u"T12 · Page 48/190"_s);
    }

    void the_next_unread_entry_has_no_made_up_progress()
    {
        m_pretend->answers(200, offers({anOffer(u"NEXT_UP"_s, QJsonValue::Null, 13)}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_resume->available());
        QCOMPARE(m_resume->where(), u"Tome 13 · Pas commencé"_s);
        QCOMPARE(m_resume->action(), u"Continuer"_s);
        QVERIFY(!m_resume->hasProgress());
        QCOMPARE(m_resume->progress(), 0.0);
    }

    /// The next volume of a series can carry a progress row at page 0 — opened, never read — and the
    /// band said « Page 1/5 » of a book nobody had started (test of 06/12/2026, Aube 2).
    void a_volume_not_started_says_so_and_not_page_one()
    {
        m_pretend->answers(200, offers({anOffer(u"NEXT_UP"_s,
                                                QJsonObject{{u"page"_s, 0}, {u"pageCount"_s, 5}}, 2)}));
        m_resume->reload();
        QVERIFY(settle());
        QCOMPARE(m_resume->where(), u"Tome 2 · Pas commencé"_s);
        QCOMPARE(m_resume->whereShort(), u"T2 · Pas commencé"_s);
        QVERIFY(!m_resume->hasProgress());
    }

    /// A webtoon is read without pages: whether begun or not, the band names none and draws no bar.
    void a_webtoon_band_never_says_a_page()
    {
        QJsonObject begun = anOffer();
        begun.insert(u"seriesMedium"_s, u"webtoon"_s);
        QJsonObject waiting = anOffer(u"NEXT_UP"_s, QJsonValue::Null, 13);
        waiting.insert(u"seriesMedium"_s, u"webtoon"_s);

        m_pretend->answers(200, offers({begun}));
        m_resume->reload();
        QVERIFY(settle());
        // Page 47 of 190 recorded: a quarter through, said in per cent and never as a page.
        QCOMPARE(m_resume->where(), u"Tome 12 · "_s + Words::percentRead(47.0 / 190.0) + u" · Chapitre 98"_s);
        QCOMPARE(m_resume->whereShort(), u"T12 · "_s + Words::percentRead(47.0 / 190.0));
        QVERIFY(!m_resume->hasProgress());

        m_pretend->answers(200, offers({waiting}));
        m_resume->reload();
        QVERIFY(settle());
        QCOMPARE(m_resume->where(), u"Tome 13 · Pas commencé"_s);
    }

    void an_empty_answer_removes_the_band_without_calling_it_an_error()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_resume->available());

        m_pretend->answers(200, offers({}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(!m_resume->available());
        QVERIFY(m_resume->trouble().isEmpty());
        QVERIFY(m_resume->seriesName().isEmpty());
        QVERIFY(m_resume->cover().isEmpty());
    }

    /// Asking is not emptying. The card was cleared at the moment the question went out, so
    /// the band went to nothing and its height with it, and everything under it jumped up and
    /// came back down when the answer landed — on every volume marked read, for an answer
    /// that says what it said before. `Series::reload` and `Entries::reload` both say of
    /// themselves that they keep what is on screen; this one did not, and was the only one.
    void asking_again_keeps_the_band_until_there_is_something_to_replace_it()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_resume->available());
        const QString held = m_resume->seriesName();

        m_resume->reload();
        QVERIFY2(m_resume->available(), "the band went out while the question was in flight");
        QCOMPARE(m_resume->seriesName(), held);
        QVERIFY(m_resume->loading());
        QVERIFY(settle());
        QVERIFY(m_resume->available());
    }

    /// And a refusal is not an answer either. What is drawn is what the server last said, and
    /// a question nobody could answer is no reason to take the offer away.
    void a_server_that_says_no_keeps_what_it_last_said_and_says_why()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        const QString held = m_resume->seriesName();

        m_pretend->answers(500, "{}");
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_resume->available());
        QCOMPARE(m_resume->seriesName(), held);
        QVERIFY(!m_resume->loading());
        QVERIFY(!m_resume->trouble().isEmpty());
    }

    /// Another profile reads: the card was listed for the one before, and a refusal would have
    /// kept it for good — the next profile shown a book it was never offered.
    void a_profile_left_takes_its_card_with_it_even_when_the_next_answer_is_a_refusal()
    {
        m_pretend->answers(200, offers({anOffer()}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(m_resume->available());

        m_resume->forget();
        QVERIFY(!m_resume->available());
        m_pretend->answers(403, "{}");
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(!m_resume->available());
    }

    void a_server_that_says_no_from_the_start_offers_nothing_and_says_why()
    {
        m_pretend->answers(500, "{}");
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(!m_resume->available());
        QVERIFY(!m_resume->loading());
        QVERIFY(!m_resume->trouble().isEmpty());
    }

    void a_non_array_answer_is_refused()
    {
        m_pretend->answers(200, "{}");
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(!m_resume->available());
        QVERIFY(m_resume->trouble().contains(u"array"_s));
    }

    void a_broken_first_offer_is_refused()
    {
        m_pretend->answers(200, offers({QJsonObject{{u"seriesName"_s, u"Sans identifiant"_s}}}));
        m_resume->reload();
        QVERIFY(settle());
        QVERIFY(!m_resume->available());
        QVERIFY(!m_resume->trouble().isEmpty());
    }

    void no_server_is_an_explanation_instead_of_a_crash()
    {
        Resume nowhere(nullptr);
        nowhere.reload();

        QVERIFY(!nowhere.available());
        QVERIFY(!nowhere.loading());
        QVERIFY(!nowhere.trouble().isEmpty());
        QVERIFY(nowhere.action().isEmpty());
    }
};

QTEST_GUILESS_MAIN(HoldsTheResume)
#include "holds_the_resume.moc"
