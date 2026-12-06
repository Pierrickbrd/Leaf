// The loop that waits for the server to say something moved, against a real HTTP boundary and
// no window.

#include "Changes.h"
#include "Pretend.h"
#include "Server.h"
#include "Settings.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

/// Where the server stands, as six numbers in the order the token joins them.
struct Standing {
    qint64 catalogue = 0;
    qint64 progress = 0;
    qint64 profiles = 0;
    qint64 devices = 0;
    qint64 libraries = 0;
    qint64 scan = 0;

    QString token() const
    {
        return u"%1.%2.%3.%4.%5.%6"_s.arg(catalogue).arg(progress).arg(profiles).arg(devices)
            .arg(libraries).arg(scan);
    }

    QByteArray body() const
    {
        return QJsonDocument(
                   QJsonObject{{u"token"_s, token()},
                               {u"counters"_s,
                                QJsonObject{{u"catalogue"_s, catalogue},
                                            {u"progress"_s, progress},
                                            {u"profiles"_s, profiles},
                                            {u"devices"_s, devices},
                                            {u"libraries"_s, libraries},
                                            {u"scan"_s, scan}}}})
            .toJson(QJsonDocument::Compact);
    }
};

QByteArray http(int status, const QByteArray &body, const QByteArray &extra = {})
{
    return "HTTP/1.1 " + QByteArray::number(status) + " .\r\n"
           "Content-Type: application/json\r\n" + extra
           + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

/// How many times the question was put, and the last of them as it was written.
qsizetype asked(const QByteArray &heard)
{
    return heard.count("GET /changes");
}

/// The `n`th question, counting from nought, as it was written.
QByteArray question(const QByteArray &heard, qsizetype n)
{
    qsizetype at = -1;
    for (qsizetype i = 0; i <= n; ++i) {
        at = heard.indexOf("GET /changes", at + 1);
        if (at < 0)
            return {};
    }
    return heard.mid(at, heard.indexOf("\r\n", at) - at);
}

QByteArray lastQuestion(const QByteArray &heard)
{
    const qsizetype at = heard.lastIndexOf("GET /changes");
    return at < 0 ? QByteArray() : heard.mid(at, heard.indexOf("\r\n", at) - at);
}

} // namespace

class HoldsTheChanges : public QObject
{
    Q_OBJECT

    Pretend *m_pretend = nullptr;
    Settings *m_settings = nullptr;
    Server *m_server = nullptr;
    Changes *m_changes = nullptr;
    Standing m_now;
    /// What the next questions are answered with, in place of where things stand.
    int m_refuse = 0;

    /// A server that holds a question whose `since` is where it stands, and answers any other at
    /// once — which is what the real one does, with the wait cut short for a test.
    void serve()
    {
        m_pretend->holdBack = [this](const QByteArray &request) {
            return m_refuse == 0
                && request.contains(("since=" + m_now.token().toUtf8()).constData());
        };
        m_pretend->answerFor = [this](const QByteArray &) {
            return m_refuse != 0 ? http(m_refuse, R"({"error":"nope"})") : http(200, m_now.body());
        };
    }

private slots:
    void init()
    {
        QStandardPaths::setTestModeEnabled(true);
        qunsetenv("LEAF_ADDRESS");
        qunsetenv("LEAF_KEY");
        m_now = {};
        m_refuse = 0;
        m_pretend = new Pretend;
        QVERIFY(m_pretend->listen(QHostAddress::LocalHost));
        m_settings = new Settings;
        QSignalSpy loaded(m_settings, &Settings::changed);
        QVERIFY(loaded.wait(5000));
        m_settings->setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        m_settings->setKey(QStringLiteral("8f3a92c1d4e5b6a7"));
        m_server = new Server(m_settings);
        m_changes = new Changes(m_server);
        m_changes->setHold(1);
        m_changes->setPauses(30, 120, 200);
        serve();
    }

    void cleanup()
    {
        delete m_changes;
        delete m_server;
        delete m_settings;
        delete m_pretend;
    }

    void a_new_loop_asks_nothing_until_it_is_told_to_listen()
    {
        QTest::qWait(100);
        QVERIFY(!m_changes->listening());
        QVERIFY(!m_changes->live());
        QCOMPARE(asked(m_pretend->heard), 0);
    }

    void the_first_question_has_no_token_and_the_second_carries_it_and_a_wait()
    {
        m_now.catalogue = 4;
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);

        const QByteArray first = m_pretend->heard.left(m_pretend->heard.indexOf("\r\n"));
        QVERIFY2(!first.contains("since="), first.constData());
        const QByteArray second = lastQuestion(m_pretend->heard);
        QVERIFY2(second.contains("since=4.0.0.0.0.0"), second.constData());
        QVERIFY2(second.contains("wait=1"), second.constData());
    }

    void the_first_answer_is_where_things_stand_and_announces_nothing()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        QSignalSpy progress(m_changes, &Changes::progressMoved);
        m_now.catalogue = 9;
        m_now.progress = 3;
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTest::qWait(100);
        QCOMPARE(catalogue.count(), 0);
        QCOMPARE(progress.count(), 0);
    }

    void a_counter_that_moved_announces_its_domain_and_only_that_one()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        QSignalSpy progress(m_changes, &Changes::progressMoved);
        QSignalSpy profiles(m_changes, &Changes::profilesMoved);
        QSignalSpy devices(m_changes, &Changes::devicesMoved);
        QSignalSpy libraries(m_changes, &Changes::librariesMoved);
        QSignalSpy scan(m_changes, &Changes::scanMoved);
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);

        m_now.progress = 1;
        m_pretend->release();
        QTRY_COMPARE_WITH_TIMEOUT(progress.count(), 1, 3000);
        QCOMPARE(catalogue.count(), 0);
        QCOMPARE(profiles.count(), 0);
        QCOMPARE(devices.count(), 0);
        QCOMPARE(libraries.count(), 0);
        QCOMPARE(scan.count(), 0);

        // And each of the others, the same way: one word per domain, nothing else with it.
        QTRY_VERIFY_WITH_TIMEOUT(lastQuestion(m_pretend->heard).contains("since=0.1.0.0.0.0"),
                                 3000);
        m_now.devices = 2;
        m_now.scan = 5;
        m_pretend->release();
        QTRY_COMPARE_WITH_TIMEOUT(devices.count(), 1, 3000);
        QCOMPARE(scan.count(), 1);
        QCOMPARE(progress.count(), 1);
        QCOMPARE(catalogue.count(), 0);
    }

    void a_server_that_started_over_announces_everything()
    {
        m_now = {7, 7, 7, 7, 7, 7};
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        QSignalSpy libraries(m_changes, &Changes::librariesMoved);
        QSignalSpy scan(m_changes, &Changes::scanMoved);
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);

        // One counter went down, so none of what was held is to be trusted: not even the ones
        // that happen to read what they read.
        m_now = {7, 7, 7, 7, 7, 0};
        m_pretend->release();
        QTRY_COMPARE_WITH_TIMEOUT(scan.count(), 1, 3000);
        QCOMPARE(catalogue.count(), 1);
        QCOMPARE(libraries.count(), 1);
    }

    void an_older_server_is_not_live_and_is_asked_again_much_later()
    {
        m_refuse = 404;
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 1, 3000);
        QVERIFY(!m_changes->live());

        // Updated meanwhile: the next question, after the long pause, is answered.
        m_refuse = 0;
        m_pretend->answers(200, m_now.body());
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
    }

    void a_failure_keeps_the_token_and_says_what_moved_when_the_server_is_back()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);

        m_refuse = 503;
        m_pretend->release();
        QTRY_VERIFY_WITH_TIMEOUT(!m_changes->live(), 3000);

        // Meanwhile something moved, and the question put on recovery still carries the old
        // token, which is how the server knows to answer at once.
        m_now.catalogue = 3;
        m_refuse = 0;
        QTRY_COMPARE_WITH_TIMEOUT(catalogue.count(), 1, 3000);
        QVERIFY(m_changes->live());
    }

    void a_broken_answer_is_not_a_change_and_is_not_asked_in_a_tight_loop()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        m_pretend->holdBack = nullptr;
        m_pretend->answerFor = [](const QByteArray &) {
            return http(200, R"({"token":"1.0.0.0.0.0"})");
        };
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 1, 3000);
        QVERIFY(!m_changes->live());
        QCOMPARE(catalogue.count(), 0);
        // Thirty milliseconds, then sixty, then a hundred and twenty: far fewer than a loop
        // with no pause would have made in the same half second.
        QTest::qWait(500);
        QVERIFY2(asked(m_pretend->heard) < 12, QByteArray::number(asked(m_pretend->heard)).constData());
    }

    void restarting_forgets_the_token_and_drops_what_was_still_on_the_wire()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        m_now.catalogue = 1;
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);
        const qsizetype before = asked(m_pretend->heard);

        // Another library is on screen: the counters held are the other's, and the question
        // put for it is still open when the new one goes out.
        m_now.catalogue = 2;
        m_changes->restart();
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) > before + 1, 3000);
        const QByteArray fresh = question(m_pretend->heard, before);
        QVERIFY2(!fresh.contains("since="), fresh.constData());
        QVERIFY2(question(m_pretend->heard, before + 1).contains("since=2.0.0.0.0.0"),
                 "the new loop holds what the new library said");

        // The old question comes back late with the old library's numbers, and says nothing: it
        // was asked for something that is no longer on screen.
        m_pretend->answerFor = [this](const QByteArray &request) {
            return request.contains("since=1.0.0.0.0.0") ? http(200, Standing{9}.body())
                                                          : http(200, m_now.body());
        };
        m_pretend->release();
        QTest::qWait(200);
        QCOMPARE(catalogue.count(), 0);
    }

    void asking_again_keeps_the_token_and_drops_the_question_it_replaces()
    {
        QSignalSpy catalogue(m_changes, &Changes::catalogueMoved);
        m_now.catalogue = 1;
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);
        const qsizetype before = asked(m_pretend->heard);

        // The window comes back to the front after a night: something moved, and the question
        // that was open is still waiting for a server that never heard it close.
        m_now.catalogue = 2;
        m_changes->again();
        QTRY_COMPARE_WITH_TIMEOUT(catalogue.count(), 1, 3000);
        QVERIFY2(question(m_pretend->heard, before).contains("since=1.0.0.0.0.0"),
                 question(m_pretend->heard, before).constData());

        // The old one is answered at last, and says what the new one already said.
        m_pretend->release();
        QTest::qWait(150);
        QCOMPARE(catalogue.count(), 1);
    }

    void asking_again_with_nothing_to_listen_to_asks_nothing()
    {
        m_changes->again();
        QTest::qWait(60);
        QCOMPARE(asked(m_pretend->heard), 0);
    }

    void turning_it_off_stops_the_questions_and_the_state()
    {
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_changes->live(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(asked(m_pretend->heard) >= 2, 3000);

        m_changes->setListening(false);
        QVERIFY(!m_changes->live());
        const qsizetype asking = asked(m_pretend->heard);
        m_pretend->release();
        QTest::qWait(250);
        QCOMPARE(asked(m_pretend->heard), asking);
    }

    /// A loop nobody asked to listen is asked nothing by the screens that restart it or ask it
    /// again — a window opening must not start a question the settings turned off.
    void a_loop_that_is_not_listening_asks_nothing_whoever_asks_it_to()
    {
        m_changes->restart();
        m_changes->again();
        QTest::qWait(100);
        QCOMPARE(asked(m_pretend->heard), 0);
        QVERIFY(!m_changes->live());
    }

    /// The key is the one thing no pause mends: once the server has refused it, the loop stops
    /// asking, and asking it again changes nothing.
    void a_server_that_refused_the_key_for_good_is_not_asked_again()
    {
        // As the server says it: a 403 whose error is the key itself, not a 401 for a missing one.
        m_refuse = 403;
        m_pretend->answerFor = [](const QByteArray &) {
            return http(403, R"({"error":"unknown key"})");
        };
        m_changes->setListening(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_server->stopped(), 3000);
        const qsizetype asking = asked(m_pretend->heard);
        m_changes->again();
        m_changes->restart();
        QTest::qWait(150);
        QCOMPARE(asked(m_pretend->heard), asking);
    }

    /// Without the server singleton there is nothing to listen to: the loop is made, says so
    /// once, and stays quiet.
    void the_singleton_is_made_without_a_server_and_says_so()
    {
        QQmlEngine engine;
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"error resolving the Server singleton"_s));
        std::unique_ptr<Changes> made(Changes::create(&engine, nullptr));
        QVERIFY(made);
        made->setListening(true);
        QVERIFY(!made->live());
    }

    void no_server_is_a_loop_that_stays_quiet()
    {
        Changes nowhere(nullptr);
        nowhere.setListening(true);
        QVERIFY(!nowhere.live());
    }
};

QTEST_GUILESS_MAIN(HoldsTheChanges)
#include "holds_the_changes.moc"
