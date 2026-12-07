// What the client sends, and what it makes of what comes back.
//
// Against a server of forty lines rather than the real one: what is being checked is the
// client's own behaviour — that the key rides on every request, and that each way a request
// can fail becomes a sentence rather than a number.

#include "Pretend.h"
#include "Server.h"
#include "Settings.h"
#include "Words.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QQmlEngine>
#include <QtGlobal>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrlQuery>

class TalksToTheServer : public QObject
{
    Q_OBJECT

private:
    Pretend *m_pretend = nullptr;
    Settings *m_settings = nullptr;
    Server *m_server = nullptr;

    Server::Answer ask(const QString &path = QStringLiteral("/health"),
                       const QUrlQuery &query = {})
    {
        Server::Answer got;
        bool done = false;
        m_server->get(path, query, this, [&](const Server::Answer &answer) {
            got = answer;
            done = true;
        });
        // An answer that never came reads as status 0, which every caller rejects.
        if (!QTest::qWaitFor([&] { return done; }, 2100))
            return got;
        return got;
    }

private slots:
    void init()
    {
        QStandardPaths::setTestModeEnabled(true);
        // Cleared before any `Settings` is built. `load()` reads the environment first and,
        // finding either of these, sets `loaded` on the spot and never asks the keyring at
        // all — so on the machine the README tells people to run on, the test below asserting
        // the keyring cannot have answered yet failed outright, and every other test here
        // quietly exercised a branch it was not written for. The same reason `init` forces
        // test mode on `QStandardPaths`: what a run happens to have around must not decide
        // what is being tested.
        qunsetenv("LEAF_ADDRESS");
        qunsetenv("LEAF_KEY");
        m_pretend = new Pretend;
        QVERIFY(m_pretend->listen(QHostAddress::LocalHost));
        m_settings = new Settings;
        // Wait for the keyring before anything else touches it. The application does the
        // same — `loaded` exists for exactly this.
        QSignalSpy loaded(m_settings, &Settings::changed);
        QVERIFY(loaded.wait(5000));
        m_settings->setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        m_settings->setKey(QStringLiteral("8f3a92c1d4e5b6a7"));
        m_server = new Server(m_settings);
        m_pretend->answers(200, "{}");
    }

    void cleanup()
    {
        delete m_server;
        delete m_settings;
        delete m_pretend;
    }

    void the_key_rides_on_every_request()
    {
        const auto got = ask(QStringLiteral("/series"));
        QVERIFY2(got.went(), qPrintable(got.trouble));
        QVERIFY2(m_pretend->heard.contains("X-Leaf-Key: 8f3a92c1d4e5b6a7"),
                 m_pretend->heard.constData());
        QVERIFY2(m_pretend->heard.startsWith("GET /series "), m_pretend->heard.constData());
    }

    void a_server_factory_without_settings_refuses_to_build_a_client()
    {
        // This executable deliberately has no registered Leaf module: the same state as a
        // registration rename or ordering regression in the application.
        QQmlEngine engine;
        QTest::ignoreMessage(
            QtWarningMsg,
            "error resolving the Settings singleton — nothing can be asked of the server");

        QVERIFY(!Server::create(&engine, nullptr));
    }

    /// A search term is the one thing a person types, so it is the one place every byte
    /// question meets at once: a letter Latin-1 has no room for, a curly apostrophe, an
    /// ampersand that cuts a query in half, and a space.
    void a_search_term_reaches_the_server_byte_for_byte()
    {
        const QString typed = QString::fromUtf8("Haikyū !! & l\u2019été");
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("q"), typed);

        const auto got = ask(QStringLiteral("/search"), query);
        QVERIFY2(got.went(), qPrintable(got.trouble));

        // Read back off the wire the way the server will read it, rather than by eye.
        const QByteArray line = m_pretend->heard.split(' ').value(1);
        const QUrl asSent = QUrl::fromEncoded(line);
        QCOMPARE(asSent.path(), QStringLiteral("/search"));
        QCOMPARE(QUrlQuery(asSent).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
                 typed);

        // And the bytes on the wire are UTF-8 percent-encoding, not Latin-1's.
        QVERIFY2(line.contains("Haiky%C5%AB"), line.constData());
        QVERIFY2(line.contains("%26"), line.constData());
    }

    /// The shape that cannot be encoded correctly is refused rather than sent broken.
    void a_query_spliced_into_the_path_is_refused()
    {
        const auto got = ask(QStringLiteral("/search?q=Berserk"));
        QVERIFY(!got.went());
        QVERIFY2(got.trouble == Words::queryBelongsApart(),
                 qPrintable(got.trouble));
        QVERIFY2(m_pretend->heard.isEmpty(), m_pretend->heard.constData());
    }

    void what_comes_back_is_read_as_json()
    {
        m_pretend->answers(200, "{\"status\":\"ok\"}");
        const auto got = ask();
        QVERIFY2(got.went(), qPrintable(got.trouble));
        QCOMPARE(got.body.object().value(QStringLiteral("status")).toString(),
                 QStringLiteral("ok"));
    }

    void a_refused_key_says_what_the_server_said_about_it()
    {
        // The server knows which of the three reasons a 403 had, and its wording is better
        // than anything invented here.
        m_pretend->answers(403, "{\"error\":\"this key does not carry the import right\"}");
        const auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.status, 403);
        QVERIFY2(got.trouble.contains(QStringLiteral("import")), qPrintable(got.trouble));
    }

    void being_throttled_says_how_long_to_wait()
    {
        m_pretend->answers(429, {}, "Retry-After: 900\r\n");
        const auto got = ask();
        QVERIFY(!got.went());
        QVERIFY2(got.trouble.contains(QStringLiteral("900")), qPrintable(got.trouble));
    }

    /// A server of another API is not read by this client's contract, whatever it answered —
    /// a success or a refusal — and the sentence says which of the two to update. One that
    /// says its API, and says this one, is read as before.
    void a_server_of_another_api_is_refused_with_the_one_to_update()
    {
        m_pretend->answers(200, "{\"status\":\"ok\"}", "Leaf-Api: 2\r\n");
        auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.trouble, Words::otherApi(2, 1));

        m_pretend->answers(403, "{\"error\":\"unknown key\"}", "Leaf-Api: 0\r\n");
        got = ask();
        QCOMPARE(got.trouble, Words::otherApi(0, 1));
        QVERIFY(got.trouble != Words::otherApi(2, 1));

        m_pretend->answers(200, "{\"status\":\"ok\"}", "Leaf-Api: 1\r\n");
        got = ask();
        QVERIFY2(got.went(), qPrintable(got.trouble));
    }

    /// A server that redirects is not one of ours, and the key is on every request: followed
    /// to another address, it would be handed to whoever the answer named. The answer is the
    /// redirect itself, and nothing is sent anywhere else.
    void a_redirect_is_not_followed_with_the_key()
    {
        Pretend elsewhere;
        QVERIFY(elsewhere.listen(QHostAddress::LocalHost));
        elsewhere.answers(200, "{}");
        m_pretend->answer = "HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:"
                            + QByteArray::number(elsewhere.serverPort())
                            + "/health\r\nContent-Length: 0\r\n\r\n";
        const auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.status, 302);
        QTest::qWait(100);
        QVERIFY2(elsewhere.heard.isEmpty(), "the key went to the address the answer named");
    }

    /// A server that took the connection and never answers is a server that is not there, said
    /// after a while — not a request pending for ever under a screen that waits for it.
    void a_server_that_never_answers_is_given_up_on()
    {
        m_pretend->holdBack = [](const QByteArray &) { return true; };
        m_server->setPatience(200);
        const auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.status, 0);
        QVERIFY2(got.trouble.startsWith(Words::unreachable(QString()).trimmed()),
                 qPrintable(got.trouble));
    }

    /// The key is on every request: to an address that is not this machine, in plain http it
    /// would cross the network in clear. Refused before anything is sent, for an address
    /// written by hand as for one typed in the application.
    void plain_http_to_another_machine_sends_nothing()
    {
        m_settings->setAddress(QStringLiteral("http://192.168.1.50:8081"));
        const auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.status, 0);
        QCOMPARE(got.trouble, Words::httpsElsewhere());
    }

    void a_server_that_is_not_there_says_so_rather_than_nothing()
    {
        // A port that was free a moment ago, not the one a fixed number names: some machine
        // answers on any number chosen in advance.
        quint16 closed = 0;
        {
            QTcpServer taken;
            QVERIFY(taken.listen(QHostAddress::LocalHost));
            closed = taken.serverPort();
        }
        m_settings->setAddress(QStringLiteral("http://127.0.0.1:%1").arg(closed));
        const auto got = ask();
        QVERIFY(!got.went());
        QCOMPARE(got.status, 0);
        QVERIFY2(got.trouble.startsWith(Words::unreachable(QString()).trimmed()),
                 qPrintable(got.trouble));
    }

    void nonsense_in_place_of_json_is_not_taken_for_an_answer()
    {
        m_pretend->answers(200, "not json at all");
        const auto got = ask();
        QVERIFY(!got.went());
        QVERIFY2(got.trouble == Words::unreadableAnswer(), qPrintable(got.trouble));
    }

    void an_address_typed_by_hand_is_filed_down_rather_than_refused()
    {
        // Nobody should be corrected for typing what they mean.
        QCOMPARE(Server::tidy(QStringLiteral("  leaf.local:8081/  ")),
                 QStringLiteral("https://leaf.local:8081"));
        QCOMPARE(Server::tidy(QStringLiteral("http://leaf.local:8081///")),
                 QStringLiteral("http://leaf.local:8081"));
        // A key travels on every request, so a bare name gets https and not http.
        QVERIFY(Server::tidy(QStringLiteral("leaf.local")).startsWith(QStringLiteral("https://")));
        QCOMPARE(Server::tidy(QStringLiteral("   ")), QString());
    }

    /// A refused key stops the client, and the server's own counter is why.
    ///
    /// Ten wrong keys in five minutes and the address is shut out for a quarter of an hour —
    /// not just for this application, for everything answering from it. A client that
    /// retried a 403 would do that to itself in a second, and a generic "try again" is
    /// exactly how it would happen.
    void a_refused_key_stops_the_client_rather_than_being_retried()
    {
        m_pretend->answers(403, "{\"error\":\"unknown key\"}");
        const auto first = ask();
        QVERIFY(!first.went());
        QVERIFY(m_server->stopped());

        const QByteArray afterOne = m_pretend->heard;
        for (int i = 0; i < 10; ++i) {
            const auto again = ask();
            QVERIFY(!again.went());
            QVERIFY2(again.trouble.contains(Words::serverSaid(QStringLiteral("unknown key"))),
                     qPrintable(again.trouble));
        }
        QCOMPARE(m_pretend->heard, afterOne);
        QVERIFY2(m_pretend->heard.count("GET ") == 1, m_pretend->heard.constData());
    }

    /// A right this key lacks is the route's refusal, not the key's: the key still opens
    /// everything else, so the client goes on — a reader with a read-only key who presses a
    /// button for something else keeps the shelf.
    void a_route_refusing_a_right_leaves_the_client_working()
    {
        m_pretend->answers(403, "{\"error\":\"this key does not carry the import right\"}");
        QVERIFY(!ask().went());
        QVERIFY(!m_server->stopped());

        m_pretend->answers(200, "{}");
        QVERIFY(ask().went());
    }

    void a_key_that_changes_is_the_one_reason_to_try_again()
    {
        m_pretend->answers(403, "{\"error\":\"unknown key\"}");
        ask();
        QVERIFY(m_server->stopped());

        // Somebody edited the file, or the environment, and the application read it again.
        m_settings->setKey(QStringLiteral("1111111111111111"));
        QVERIFY(!m_server->stopped());
        m_pretend->answers(200, "{}");
        QVERIFY(ask().went());
    }

    void being_throttled_holds_off_until_it_is_allowed_again()
    {
        m_pretend->answers(429, {}, "Retry-After: 900\r\n");
        QVERIFY(!ask().went());

        const QByteArray afterOne = m_pretend->heard;
        const auto again = ask();
        QVERIFY(!again.went());
        QVERIFY2(again.trouble.endsWith(QStringLiteral("avant de redemander.")),
                 qPrintable(again.trouble));
        QCOMPARE(m_pretend->heard, afterOne);
    }

    void with_no_address_at_all_nothing_is_attempted()
    {
        m_settings->setAddress(QString());
        const auto got = ask();
        QVERIFY(!got.went());
        // The words come from Settings, which knows where the address is meant to go.
        QVERIFY2(got.trouble.contains(QStringLiteral("LEAF_ADDRESS")), qPrintable(got.trouble));
    }

    /// A keyring is a service, not a file, so there are a few milliseconds at startup where
    /// the settings are not open yet — and `missing()` deliberately says nothing during them,
    /// so that no screen shows a complaint about a key that is on its way.
    ///
    /// Both ways of answering during those milliseconds are wrong. Saying nothing is the
    /// shape of an answer that went: the caller reads a null document as a shelf and shows an
    /// empty library. Saying "Leaf is still looking" is final in the other direction —
    /// nothing re-issued the request, so a screen that asked in its constructor kept that
    /// sentence for the rest of the session, about a state that ended half a second later.
    ///
    /// So the request is held and sent when the settings open. Which they always do:
    /// `Settings` sets `loaded` and emits `changed` however the keyring went, refused
    /// included.
    void a_request_made_before_the_settings_are_open_waits_and_is_then_sent()
    {
        // Nothing is known yet: no address, and a keyring still being asked. This is the
        // state a screen constructed at startup asks in.
        Settings opening;
        QVERIFY2(!opening.loaded(), "the keyring cannot have answered yet");
        QVERIFY(opening.address().isEmpty());
        Server server(&opening);

        int answered = 0;
        Server::Answer got;
        server.get(QStringLiteral("/series"), this, [&](const Server::Answer &answer) {
            got = answer;
            ++answered;
        });
        // Not a document and not a sentence: both would be a decision taken on nothing.
        QCOMPARE(answered, 0);
        QVERIFY2(m_pretend->heard.isEmpty(), m_pretend->heard.constData());

        // And then the settings open, the way they do a few milliseconds into every run.
        opening.setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        opening.setKey(QStringLiteral("8f3a92c1d4e5b6a7"));

        for (int i = 0; i < 250 && answered == 0; ++i) {
            QTest::qWait(20);
        }
        QCOMPARE(answered, 1);
        QVERIFY2(got.went(), qPrintable(got.trouble));
        QVERIFY2(m_pretend->heard.startsWith("GET /series "), m_pretend->heard.constData());
    }

    /// And what was asked for is still what is sent, half a second later.
    ///
    /// A held request keeps its query as encoded text rather than as a `QUrlQuery`, which
    /// cannot be moved without throwing — see `Waiting::query`. Text is a form a query can be
    /// lost in: an ampersand handed back to the parser cuts it in half, and this is the one
    /// place where that would happen out of everyone's sight, because the request that was
    /// checked on the way in is not the object that goes out.
    void a_query_held_over_the_keyring_is_sent_exactly_as_it_was_given()
    {
        Settings opening;
        QVERIFY2(!opening.loaded(), "the keyring cannot have answered yet");
        Server server(&opening);

        const QString typed = QString::fromUtf8("Haikyū !! & l\u2019été");
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("q"), typed);
        query.addQueryItem(QStringLiteral("kind"), QStringLiteral("EDITION"));

        int answered = 0;
        server.get(QStringLiteral("/search"), query, this,
                   [&](const Server::Answer &) { ++answered; });
        QCOMPARE(answered, 0);

        opening.setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        opening.setKey(QStringLiteral("8f3a92c1d4e5b6a7"));
        for (int i = 0; i < 250 && answered == 0; ++i) {
            QTest::qWait(20);
        }
        QCOMPARE(answered, 1);

        const QByteArray line = m_pretend->heard.split(' ').value(1);
        const QUrlQuery sent{QUrl::fromEncoded(line)};
        QCOMPARE(sent.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded), typed);
        QCOMPARE(sent.queryItemValue(QStringLiteral("kind")), QStringLiteral("EDITION"));
        // Two parameters and not three: the ampersand stayed inside the term it was typed
        // in rather than starting one of its own.
        QCOMPARE(sent.queryItems().size(), 2);
    }

    /// And a screen that is gone by then is told nothing at all.
    ///
    /// Holding a request holds the `std::function` that answers it, and that function is a
    /// screen's `this`. A shelf built at startup, asked for, and closed before the keyring
    /// answered would have been written into half a second later. Nothing bound the held
    /// request to the life of whoever made it, because before there was a queue nothing had
    /// to: an unloaded client answered on the spot, and no request outlived the call.
    void a_request_whose_caller_is_gone_is_dropped_rather_than_answered()
    {
        Settings opening;
        QVERIFY2(!opening.loaded(), "the keyring cannot have answered yet");
        Server server(&opening);

        int answered = 0;
        auto *screen = new QObject;
        server.get(QStringLiteral("/series"), screen,
                   [&](const Server::Answer &) { ++answered; });
        delete screen;

        opening.setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(m_pretend->serverPort()));
        opening.setKey(QStringLiteral("8f3a92c1d4e5b6a7"));

        for (int i = 0; i < 25; ++i) {
            QTest::qWait(20);
        }
        QCOMPARE(answered, 0);
        // And nothing was sent on its behalf either: an answer nobody can be given is not
        // worth a request.
        QVERIFY2(m_pretend->heard.isEmpty(), m_pretend->heard.constData());
    }

    /// The queue has a ceiling, and reaching it is said rather than absorbed.
    ///
    /// A caller that retries on a timer while `loaded()` is false appends every time and
    /// nothing ever leaves — an unbounded list of requests, every one of them replayed at
    /// once the moment the keyring answers.
    void more_requests_than_can_be_held_are_refused_rather_than_kept()
    {
        Settings opening;
        QVERIFY2(!opening.loaded(), "the keyring cannot have answered yet");
        Server server(&opening);

        int answered = 0;
        QString trouble;
        // What is asserted is that a ceiling exists and that it speaks, not what it is: the
        // number is the client's own business and lives in one place.
        for (int i = 0; i < 500 && answered == 0; ++i) {
            server.get(QStringLiteral("/series"), this, [&](const Server::Answer &a) {
                ++answered;
                trouble = a.trouble;
            });
        }
        QCOMPARE(answered, 1);
        QVERIFY2(!trouble.isEmpty(), "a request that will not be held has to say so");
    }

    /// The verb the import's transfers ride on: octets, and the offset they start at.
    ///
    /// The range is what makes a transfer resumable, and it is inclusive at both ends — a
    /// last byte written as the sum rather than one before it would tell the server one
    /// byte more had arrived than did, every single time.
    void bytes_go_up_with_the_range_they_start_at()
    {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        pretend.answers(200, QByteArrayLiteral(R"({"path":"Tome 1.cbz","received":300})"));
        m_settings->setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(pretend.serverPort()));

        Server server(m_settings);
        Server::Answer got;
        server.put(QStringLiteral("/intake/rcv_1/file"), QByteArray(100, 'x'), 200, 300, nullptr,
                   [&](const Server::Answer &answer) { got = answer; });
        QTRY_VERIFY(got.status != 0);

        QVERIFY2(got.went(), qPrintable(got.trouble));
        QVERIFY2(pretend.heard.contains("PUT /intake/rcv_1/file"), pretend.heard.constData());
        QVERIFY2(pretend.heard.contains("Content-Range: bytes 200-299/300"),
                 pretend.heard.constData());
        // Part of a file is never JSON, and a server told otherwise would try to parse it.
        QVERIFY2(pretend.heard.contains("Content-Type: application/octet-stream"),
                 pretend.heard.constData());
        QVERIFY2(pretend.heard.contains("X-Leaf-Key"), pretend.heard.constData());
    }

    /// There is no such thing as a range of nothing, and the server reads its absence as
    /// "from zero". Sending `bytes 0--1/0` would be neither.
    void an_empty_body_carries_no_range_at_all()
    {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        pretend.answers(200, QByteArrayLiteral(R"({"path":"x","received":0})"));
        m_settings->setAddress(
            QStringLiteral("http://127.0.0.1:%1").arg(pretend.serverPort()));

        Server server(m_settings);
        Server::Answer got;
        server.put(QStringLiteral("/intake/rcv_2/file"), {}, 0, 0, nullptr,
                   [&](const Server::Answer &answer) { got = answer; });
        QTRY_VERIFY(got.status != 0);
        QVERIFY(!pretend.heard.contains("Content-Range"));
    }
};

QTEST_MAIN(TalksToTheServer)
#include "talks_to_the_server.moc"
