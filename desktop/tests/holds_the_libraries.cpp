// What the client knows of which library it reads: the common one, sealed or not, and the
// personal one of the profile.
//
// Headless, against `Pretend`, like the profiles. Every answer is the shape
// `contract/openapi.yaml` gives it. What is asserted is what the server would see: which
// requests went, which header they carried, and which did not go at all.

#include "Api.h"
#include "Settles.h"
#include "Libraries.h"
#include "Pretend.h"
#include "Server.h"
#include "Settings.h"
#include "Words.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QJsonObject common(const QString &state = u"open"_s)
{
    return QJsonObject{{u"id"_s, u"common"_s}, {u"kind"_s, u"common"_s}, {u"state"_s, state}};
}

QJsonObject personal(const QString &state, const QString &color = {})
{
    QJsonObject one{{u"id"_s, u"personal:p1"_s}, {u"kind"_s, u"personal"_s},
                    {u"state"_s, state}};
    if (!color.isEmpty())
        one.insert(u"color"_s, color);
    return one;
}

QByteArray listed(const QJsonArray &all)
{
    return QJsonDocument(QJsonObject{{u"libraries"_s, all}}).toJson(QJsonDocument::Compact);
}

QByteArray reply(int status, const QByteArray &body, const QByteArray &extra = {})
{
    return "HTTP/1.1 " + QByteArray::number(status) + " .\r\nContent-Type: application/json\r\n"
           + extra + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

QByteArray error(const QString &said)
{
    return QJsonDocument(QJsonObject{{u"error"_s, said}}).toJson(QJsonDocument::Compact);
}

/// A key the way the server shows it: thirteen groups of four, the last symbol 0 or G.
const QString TheKey = u"7KM2-Q9X4-TW6Z-3DNC-F5JV-2L8B-Q4RG-TX9M-3KE7-HNP2-WCVD-6SZQ-F000"_s;

class HoldsTheLibraries : public QObject
{
    Q_OBJECT

    Pretend *m_pretend = nullptr;
    Settings *m_settings = nullptr;
    Server *m_server = nullptr;
    Libraries *m_libraries = nullptr;

    [[nodiscard]] bool settle(const std::function<bool()> &until)
    {
        return settleUntil(until);
    }

    /// How many times the server heard `line` (a verb and a path, as the request starts).
    int heard(const QByteArray &line) const { return int(m_pretend->heard.count(line)); }

    void answering(const std::function<QByteArray(const QByteArray &)> &how)
    {
        m_pretend->answerFor = how;
    }

    /// Enters the personal library with a server that lists it and opens it.
    void entered()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(u"locked"_s, u"prune"_s)}));
            if (request.startsWith("POST /libraries/personal/unlock "))
                return reply(204, {});
            return reply(200, QByteArray("{}"));
        });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_libraries->available(); }));
        m_libraries->enter(u"un mot de passe"_s);
        QVERIFY(settle([&] { return m_libraries->inPersonal(); }));
        QVERIFY(m_libraries->inPersonal());
    }

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void init()
    {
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
        m_libraries = new Libraries(m_server);
    }

    void cleanup()
    {
        delete m_libraries;
        delete m_server;
        delete m_settings;
        delete m_pretend;
    }

    void a_profile_that_may_not_have_a_personal_library_is_told_of_none()
    {
        answering([](const QByteArray &) { return reply(200, listed({common()})); });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_pretend->heard.contains("GET /libraries "); }));
        QTest::qWait(50);

        QCOMPARE(m_libraries->personalState(), u"none"_s);
        QVERIFY(!m_libraries->available());
        QCOMPARE(m_libraries->commonState(), u"open"_s);
    }

    void a_library_kept_for_a_profile_that_lost_the_right_is_not_offered()
    {
        answering([](const QByteArray &) {
            return reply(200, listed({common(), personal(u"suspended"_s, u"prune"_s)}));
        });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_libraries->personalState() == u"suspended"_s; }));
        QCOMPARE(m_libraries->personalState(), u"suspended"_s);
        QVERIFY(!m_libraries->available());
    }

    void an_absent_library_is_offered_to_be_made()
    {
        answering([](const QByteArray &) {
            return reply(200, listed({common(), personal(u"absent"_s)}));
        });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_libraries->available(); }));
        QCOMPARE(m_libraries->personalState(), u"absent"_s);
        QVERIFY(m_libraries->available());
    }

    /// The shelf asked, and a sealed library with no envelope for this device answered 423.
    /// The next ten questions must not each be a request that fails the same way: the index
    /// is not there, and nothing here reads it.
    void a_sealed_common_library_stops_every_read_after_its_first_423()
    {
        answering([](const QByteArray &) {
            return reply(423, error(u"the common library is sealed and closed"_s));
        });
        Server::Answer first;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { first = a; });
        QVERIFY(settle([&] { return first.status != 0; }));
        QCOMPARE(first.status, 423);
        QCOMPARE(m_libraries->commonState(), u"closed"_s);

        m_pretend->heard.clear();
        Server::Answer second;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { second = a; });
        QVERIFY(settle([&] { return second.status != 0; }));
        QCOMPARE(second.status, 423);
        QCOMPARE(second.trouble, Words::libraryClosed());
        QVERIFY(m_pretend->heard.isEmpty());
    }

    /// The profiles, the devices and the libraries themselves are answered by a sealed
    /// library throughout; the client must not hold them back behind the gate it keeps for
    /// the index, or the screen that explains could not ask who is reading.
    void what_a_sealed_library_answers_anyway_is_still_asked()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /series "))
                return reply(423, error(u"closed"_s));
            return reply(200, QByteArray("{}"));
        });
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        for (const QString &path : {u"/profiles"_s, u"/devices"_s, u"/libraries"_s, u"/health"_s,
                                    u"/link"_s}) {
            m_pretend->heard.clear();
            Server::Answer one;
            m_server->get(path, this, [&](const Server::Answer &a) { one = a; });
            QVERIFY(settle([&] { return one.status != 0; }));
            QVERIFY2(!m_pretend->heard.isEmpty(), qPrintable(path));
        }
    }

    void an_opening_says_so_polls_the_libraries_and_lets_the_shelf_through_when_it_is_over()
    {
        int polls = 0;
        answering([&polls](const QByteArray &request) {
            if (request.startsWith("GET /libraries ")) {
                ++polls;
                return reply(200, listed({common(polls < 2 ? u"opening"_s : u"open"_s)}));
            }
            return reply(503, error(u"opening"_s), "Retry-After: 1\r\n");
        });
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        QCOMPARE(shelf.status, 503);
        QCOMPARE(m_libraries->commonState(), u"opening"_s);

        QSignalSpy opened(m_libraries, &Libraries::commonOpened);
        QVERIFY(opened.wait(8000));
        QCOMPARE(m_libraries->commonState(), u"open"_s);
        QVERIFY(polls >= 2);

        // The gate is up again: a read goes to the server.
        m_pretend->heard.clear();
        Server::Answer again;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { again = a; });
        QVERIFY(settle([&] { return again.status != 0; }));
        QVERIFY(heard("GET /series ") == 1);
    }

    /// While it opens, the only thing asked is the list of libraries — never a route that
    /// reads, which the server would answer 503 as well and which `GET /scan` is.
    void an_opening_asks_nothing_that_reads()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(u"opening"_s)}));
            return reply(503, error(u"opening"_s), "Retry-After: 1\r\n");
        });
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        m_pretend->heard.clear();
        // The building is asked about again every two seconds: waited for until it has been,
        // and not for a fixed 2.6 s that a loaded machine could miss.
        QVERIFY(settle([&] { return heard("GET /libraries ") >= 1; }));
        QVERIFY(heard("GET /libraries ") >= 1);
        QCOMPARE(heard("GET /scan "), 0);
        QCOMPARE(heard("GET /series "), 0);
    }

    void the_recovery_key_typed_any_how_is_sent_as_the_server_shows_it()
    {
        QByteArray sent;
        answering([&sent](const QByteArray &request) {
            if (request.startsWith("POST /libraries/common/unlock ")) {
                sent = request;
                return reply(202, {});
            }
            return reply(200, listed({common(u"opening"_s)}));
        });
        m_libraries->unlockCommon(u" 7km2 q9x4-tw6z 3dnc-f5jv-2l8b-q4rg-tx9m-3ke7-hnp2-wcvd-6szq-f000 "_s);
        QVERIFY(settle([&] { return m_libraries->commonState() == u"opening"_s; }));
        // L read as 1, as the server reads it, and the case and the separators are the
        // client's to settle: what is sent is one spelling.
        QVERIFY(sent.contains(R"("recoveryKey":"7KM2-Q9X4-TW6Z-3DNC-F5JV-218B-Q4RG-TX9M-3KE7-HNP2-WCVD-6SZQ-F000")"));
        QCOMPARE(m_libraries->commonState(), u"opening"_s);
    }

    void a_text_that_is_not_a_key_is_refused_without_asking_the_server()
    {
        m_libraries->unlockCommon(u"pas une clé"_s);
        QTest::qWait(50);
        QVERIFY(m_libraries->refused());
        QCOMPARE(m_libraries->trouble(), Words::notARecoveryKey());
        QVERIFY(m_pretend->heard.isEmpty());
    }

    void a_wrong_key_leaves_the_field_in_error_and_free_to_try_again()
    {
        answering([](const QByteArray &) { return reply(401, error(u"not the key"_s)); });
        m_libraries->unlockCommon(TheKey);
        QVERIFY(settle([&] { return m_libraries->refused(); }));
        QVERIFY(m_libraries->refused());
        QCOMPARE(m_libraries->trouble(), Words::recoveryKeyRefused());
        QCOMPARE(m_libraries->waitSeconds(), 0);
        QCOMPARE(m_libraries->commonState(), u"open"_s);

        m_pretend->heard.clear();
        m_libraries->unlockCommon(TheKey);
        QVERIFY(settle([&] { return m_pretend->heard.contains("POST /libraries/common/unlock "); }));
        QVERIFY(m_pretend->heard.contains("POST /libraries/common/unlock "));
    }

    /// The brake of the guesses is per device and fifteen minutes. A client that kept
    /// sending, or that froze every other request for as long, would be worse than the lock.
    void the_brake_counts_down_sends_no_second_guess_and_leaves_the_rest_alone()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("POST /libraries/common/unlock "))
                return reply(429, error(u"too many"_s), "Retry-After: 3\r\n");
            return reply(200, QByteArray("{}"));
        });
        m_libraries->unlockCommon(TheKey);
        QVERIFY(settle([&] { return m_libraries->waitSeconds() > 0; }));
        QVERIFY(m_libraries->waitSeconds() >= 2);
        QVERIFY(!m_libraries->refused());

        m_pretend->heard.clear();
        m_libraries->unlockCommon(TheKey);
        QTest::qWait(100);
        QVERIFY(m_pretend->heard.isEmpty());

        Server::Answer other;
        m_server->get(u"/profiles"_s, this, [&](const Server::Answer &a) { other = a; });
        QVERIFY(settle([&] { return other.status != 0; }));
        QCOMPARE(other.status, 200);

        QVERIFY(settle([&] { return m_libraries->waitSeconds() == 0; }));
        QCOMPARE(m_libraries->waitSeconds(), 0);
        m_libraries->unlockCommon(TheKey);
        QVERIFY(settle([&] { return m_pretend->heard.contains("POST /libraries/common/unlock "); }));
        QVERIFY(m_pretend->heard.contains("POST /libraries/common/unlock "));
    }

    void entering_the_personal_library_names_it_on_every_request_and_wears_its_colour()
    {
        entered();
        QCOMPARE(m_libraries->accent(), u"prune"_s);

        m_pretend->heard.clear();
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        QVERIFY(m_pretend->heard.contains("X-Leaf-Library: personal:p1"));
        QCOMPARE(Server::activeLibrary(), u"personal:p1"_s);
    }

    void a_device_says_what_it_is_until_the_server_has_answered_and_not_after()
    {
        // Linked before the server knew the word: the first request carries it, the answer
        // says the server took it, and nothing after repeats it.
        answering([](const QByteArray &) { return reply(200, QByteArray("{}")); });
        QVERIFY(!m_settings->kindKept());
        Server::Answer first;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { first = a; });
        QVERIFY(settle([&] { return first.status != 0; }));
        QVERIFY(m_pretend->heard.contains("X-Leaf-Kind: desktop"));
        QVERIFY(m_settings->kindKept());

        m_pretend->heard.clear();
        Server::Answer second;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { second = a; });
        QVERIFY(settle([&] { return second.status != 0; }));
        QCOMPARE(second.status, 200);
        QVERIFY(!m_pretend->heard.toLower().contains("x-leaf-kind"));
    }

    void the_common_library_is_never_named()
    {
        answering([](const QByteArray &) { return reply(200, QByteArray("{}")); });
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        QVERIFY(!m_pretend->heard.toLower().contains("x-leaf-library"));
    }

    void a_wrong_password_stays_outside_and_says_so()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(u"locked"_s, u"prune"_s)}));
            return reply(401, error(u"not the password"_s));
        });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_libraries->available(); }));
        m_libraries->enter(u"faux"_s);
        QVERIFY(settle([&] { return m_libraries->refused(); }));
        QVERIFY(m_libraries->refused());
        QVERIFY(!m_libraries->inPersonal());
        QCOMPARE(m_libraries->trouble(), Words::wrongPassword());
        QVERIFY(Server::activeLibrary().isEmpty());
    }

    /// A library of sixty gigabytes took two minutes to open, longer than the client waits for an
    /// answer: it timed out on a library that opened behind it. The server now answers 202 as soon
    /// as the password is right, and the client is inside, behind a page, until the list says open.
    void an_unlock_answered_202_enters_behind_a_page_until_the_list_says_open()
    {
        auto building = std::make_shared<bool>(true);
        answering([building](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(*building ? u"opening"_s : u"open"_s,
                                                              u"prune"_s)}));
            if (request.startsWith("POST /libraries/personal/unlock "))
                return reply(202, {});
            return reply(200, QByteArray("{}"));
        });
        m_libraries->refresh();
        QVERIFY(settle([&] { return m_libraries->available(); }));
        QSignalSpy opened(m_libraries, &Libraries::personalOpened);
        m_libraries->enter(u"un mot de passe"_s);
        QVERIFY(settle([&] { return m_libraries->inPersonal(); }));
        QCOMPARE(m_libraries->personalState(), u"opening"_s);
        QCOMPARE(opened.size(), 0);

        *building = false;
        QVERIFY(opened.wait(6000));
        QCOMPARE(m_libraries->personalState(), u"open"_s);
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(opened.size(), 1);
    }

    /// The same library asked before the unlock came back, or by another device's turn: a 503 from
    /// the library on screen is the page too, and not an error to draw.
    void a_503_from_the_personal_library_puts_up_the_page_until_it_is_open()
    {
        entered();
        auto building = std::make_shared<bool>(true);
        answering([building](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(*building ? u"opening"_s : u"open"_s,
                                                              u"prune"_s)}));
            if (request.startsWith("GET /series "))
                return reply(503, error(u"the personal library is being opened"_s));
            return reply(200, QByteArray("{}"));
        });
        QSignalSpy opened(m_libraries, &Libraries::personalOpened);
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        QCOMPARE(m_libraries->personalState(), u"opening"_s);
        QVERIFY(m_libraries->inPersonal());

        *building = false;
        QVERIFY(opened.wait(6000));
        QCOMPARE(m_libraries->personalState(), u"open"_s);
    }

    void leaving_locks_the_library_and_stops_naming_it()
    {
        entered();
        QSignalSpy switched(m_libraries, &Libraries::switched);
        m_pretend->heard.clear();

        m_libraries->leave();
        QVERIFY(!m_libraries->inPersonal());
        QCOMPARE(switched.size(), 1);
        QVERIFY(m_libraries->accent().isEmpty());
        QVERIFY(Server::activeLibrary().isEmpty());
        QVERIFY(settle([&] { return m_pretend->heard.contains("POST /libraries/personal/lock "); }));
        QVERIFY(m_pretend->heard.contains("POST /libraries/personal/lock "));
        QCOMPARE(m_libraries->personalState(), u"locked"_s);
    }

    /// The window waits for this before it closes: a library left open on the server by an
    /// application that has gone is unlocked for thirty minutes with nobody in front of it.
    void leaving_says_so_once_the_server_has_answered_the_lock()
    {
        entered();
        QSignalSpy left(m_libraries, &Libraries::left);
        m_libraries->leave();
        QCOMPARE(left.size(), 0);
        QVERIFY(left.wait(5000));
        QVERIFY(m_pretend->heard.contains("POST /libraries/personal/lock "));
    }

    void leaving_changes_the_cover_stamp_so_no_picture_of_the_other_library_is_kept()
    {
        entered();
        const int before = m_server->coverStamp();
        m_libraries->leave();
        QVERIFY(m_server->coverStamp() > before);
    }

    void the_return_key_leaves_at_once_and_tells_the_windows_to_close()
    {
        entered();
        QSignalSpy closing(m_libraries, &Libraries::panicked);
        m_libraries->panic();
        QCOMPARE(closing.size(), 1);
        QVERIFY(!m_libraries->inPersonal());
    }

    void the_return_key_does_nothing_in_the_common_library()
    {
        QSignalSpy closing(m_libraries, &Libraries::panicked);
        m_libraries->panic();
        QCOMPARE(closing.size(), 0);
        QVERIFY(m_pretend->heard.isEmpty());
    }

    /// An upload orphaned, a toast naming a title of the other library: the reasons the
    /// switch is held while a file is on its way. The return key is the same switch.
    void a_held_switch_neither_leaves_nor_enters_nor_panics()
    {
        entered();
        m_libraries->setHeld(true);
        QSignalSpy closing(m_libraries, &Libraries::panicked);
        m_libraries->leave();
        m_libraries->panic();
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(closing.size(), 0);

        m_libraries->setHeld(false);
        m_libraries->leave();
        QVERIFY(!m_libraries->inPersonal());
        // The lock it sends on the way out is answered before the next thing is counted.
        QVERIFY(settle([&] { return m_pretend->heard.contains("POST /libraries/personal/lock "); }));
        m_libraries->setHeld(true);
        m_pretend->heard.clear();
        m_libraries->enter(u"un mot de passe"_s);
        QTest::qWait(50);
        QVERIFY(m_pretend->heard.isEmpty());
    }

    /// Thirty minutes without a request that names the library, and the server lets go of its
    /// key: the next request is a 423, and the client must be back in the common library.
    void a_423_on_the_personal_library_brings_the_client_back_to_the_common_one()
    {
        entered();
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /series "))
                return reply(423, error(u"the personal library is locked"_s));
            return reply(200, QByteArray("{}"));
        });
        QSignalSpy locked(m_libraries, &Libraries::lockedByServer);
        Server::Answer shelf;
        m_server->get(u"/series"_s, this, [&](const Server::Answer &a) { shelf = a; });
        QVERIFY(settle([&] { return shelf.status != 0; }));
        QCOMPARE(locked.size(), 1);
        QVERIFY(!m_libraries->inPersonal());
        QVERIFY(Server::activeLibrary().isEmpty());
        // The personal library being shut is not the common one being shut: the gate stays up.
        QCOMPARE(m_libraries->commonState(), u"open"_s);
    }

    /// A window left behind a locked screen for thirty minutes: nothing is asked of the shelf, so
    /// no 423 ever comes, and the library stayed on screen until the first scroll. The list
    /// says it is closed, and the client must go back without being touched.
    /// The server answers a request that names the personal library that it is still being built:
    /// the screen is told so, once, and only when it is that library that is on screen.
    void a_request_told_the_library_is_being_built_says_so_only_inside_it()
    {
        QSignalSpy changed(m_libraries, &Libraries::changed);
        emit m_server->personalOpening();
        QCOMPARE(changed.size(), 0);
        QVERIFY(m_libraries->personalState() != u"opening"_s);

        entered();
        changed.clear();
        emit m_server->personalOpening();
        QCOMPARE(m_libraries->personalState(), u"opening"_s);
        QCOMPARE(changed.size(), 1);
        // Said already: not said again.
        emit m_server->personalOpening();
        QCOMPARE(changed.size(), 1);
    }

    void a_library_closed_while_nobody_looked_sends_the_client_back_on_its_own()
    {
        entered();
        auto open = std::make_shared<bool>(true);
        answering([open](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(*open ? u"open"_s : u"locked"_s,
                                                              u"prune"_s)}));
            return reply(200, QByteArray("{}"));
        });
        QSignalSpy locked(m_libraries, &Libraries::lockedByServer);
        m_libraries->setWatchEvery(50);
        // Still open on the server: the watch changes nothing.
        QTest::qWait(200);
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(locked.size(), 0);

        *open = false;
        QVERIFY(settle([&] { return !m_libraries->inPersonal(); }));
        QCOMPARE(locked.size(), 1);
        QVERIFY(Server::activeLibrary().isEmpty());
        QCOMPARE(m_libraries->commonState(), u"open"_s);
    }

    /// The server says by itself when the list moves, so the half-minute question has nothing to
    /// learn and is not asked — until it stops saying.
    void the_watch_is_silent_while_the_server_says_by_itself_and_asks_again_when_it_stops()
    {
        entered();
        answering([](const QByteArray &request) {
            if (request.startsWith("GET /libraries "))
                return reply(200, listed({common(), personal(u"open"_s, u"prune"_s)}));
            return reply(200, QByteArray("{}"));
        });
        m_libraries->setWatchEvery(40);
        m_libraries->setTold(true);
        m_pretend->heard.clear();
        QTest::qWait(250);
        QCOMPARE(heard("GET /libraries "), 0);

        m_libraries->setTold(false);
        QVERIFY(settle([&] { return heard("GET /libraries ") >= 2; }));
        QVERIFY(heard("GET /libraries ") >= 2);
    }

    void a_sign_of_life_goes_at_most_once_a_minute_and_for_every_kind_of_action()
    {
        entered();
        m_libraries->setSignEvery(200);
        m_pretend->heard.clear();

        QTest::qWait(250);
        QKeyEvent key(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier);
        QCoreApplication::sendEvent(this, &key);
        QVERIFY(settle([&] { return heard("GET /series?size=1 ") == 1; }));
        QCOMPARE(heard("GET /series?size=1 "), 1);

        // Three more at once: the same minute, so nothing more is asked.
        for (int i = 0; i < 3; ++i)
            QCoreApplication::sendEvent(this, &key);
        QTest::qWait(60);
        QCOMPARE(heard("GET /series?size=1 "), 1);

        QTest::qWait(250);
        QCoreApplication::sendEvent(this, &key);
        QVERIFY(settle([&] { return heard("GET /series?size=1 ") == 2; }));
        QCOMPARE(heard("GET /series?size=1 "), 2);
    }

    void the_common_library_gets_no_sign_of_life()
    {
        m_libraries->setSignEvery(1);
        QKeyEvent key(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier);
        QCoreApplication::sendEvent(this, &key);
        QTest::qWait(60);
        QVERIFY(m_pretend->heard.isEmpty());
    }

    void a_made_library_shows_its_recovery_key_once_and_is_entered()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("POST /libraries/personal "))
                return reply(201, QJsonDocument(QJsonObject{{u"recoveryKey"_s, TheKey}})
                                      .toJson(QJsonDocument::Compact));
            return reply(200, listed({common(), personal(u"open"_s, u"ocre"_s)}));
        });
        QSignalSpy toShow(m_libraries, &Libraries::keyToShow);
        m_libraries->create(u"un mot de passe"_s, u"ocre"_s);
        QVERIFY(settle([&] { return m_libraries->inPersonal(); }));
        QCOMPARE(toShow.size(), 1);
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(m_libraries->accent(), u"ocre"_s);
        QCOMPARE(m_libraries->recoveryKey(), TheKey);

        m_libraries->keyKept();
        QVERIFY(m_libraries->recoveryKey().isEmpty());
    }

    /// The entering a made library asks for is spent on the list asked for it, and on no other:
    /// a list that did not come left it armed, and the next refresh — a scan, a lock — entered
    /// a library nobody had asked to enter at that moment.
    void a_list_that_did_not_come_does_not_leave_the_entering_armed()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("POST /libraries/personal "))
                return reply(201, QJsonDocument(QJsonObject{{u"recoveryKey"_s, TheKey}})
                                      .toJson(QJsonDocument::Compact));
            return reply(503, QByteArrayLiteral("{}"));
        });
        m_libraries->create(u"un mot de passe"_s, u"ocre"_s);
        QVERIFY(settle([&] { return !m_libraries->trouble().isEmpty(); }));
        QVERIFY(!m_libraries->inPersonal());

        answering([](const QByteArray &) {
            return reply(200, listed({common(), personal(u"open"_s, u"ocre"_s)}));
        });
        m_libraries->refresh();
        QTest::qWait(300);
        QVERIFY2(!m_libraries->inPersonal(), "a refresh entered a library nobody asked for");
    }

    void a_second_library_for_the_same_profile_is_refused_in_words()
    {
        answering([](const QByteArray &) { return reply(409, error(u"already"_s)); });
        m_libraries->create(u"un mot de passe"_s, u"ocre"_s);
        QVERIFY(settle([&] { return !m_libraries->trouble().isEmpty(); }));
        QCOMPARE(m_libraries->trouble(), Words::alreadyHasAPersonalLibrary());
        QVERIFY(!m_libraries->inPersonal());
    }

    void a_recovered_password_opens_the_library_and_shows_the_key_that_replaces_the_old()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("POST /libraries/personal/recover "))
                return reply(200, QJsonDocument(QJsonObject{{u"recoveryKey"_s, TheKey}})
                                      .toJson(QJsonDocument::Compact));
            return reply(200, listed({common(), personal(u"open"_s, u"ocre"_s)}));
        });
        m_libraries->recover(TheKey, u"un nouveau mot de passe"_s);
        QVERIFY(settle([&] { return m_libraries->inPersonal(); }));
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(m_libraries->recoveryKey(), TheKey);
    }

    void the_colour_chosen_is_kept_and_worn_at_once()
    {
        entered();
        answering([](const QByteArray &) { return reply(204, {}); });
        m_libraries->chooseColor(u"lavande"_s);
        QVERIFY(settle([&] { return m_libraries->personalColor() == u"lavande"_s; }));
        QCOMPARE(m_libraries->accent(), u"lavande"_s);
        QVERIFY(m_pretend->heard.contains("PUT /libraries/personal/color "));
    }

    void a_profile_that_lost_its_library_is_taken_out_of_it()
    {
        entered();
        answering([](const QByteArray &) { return reply(200, listed({common()})); });
        m_libraries->refresh();
        QVERIFY(settle([&] { return !m_libraries->inPersonal(); }));
        QVERIFY(!m_libraries->inPersonal());
    }

    void deleting_the_library_leaves_it_and_forgets_it()
    {
        entered();
        answering([](const QByteArray &request) {
            if (request.startsWith("DELETE /libraries/personal/p1 "))
                return reply(204, {});
            return reply(200, listed({common(), personal(u"absent"_s)}));
        });
        m_libraries->remove(u"p1"_s);
        QVERIFY(settle([&] { return !m_libraries->inPersonal(); }));
        QVERIFY(!m_libraries->inPersonal());
        QVERIFY(settle([&] { return m_libraries->personalState() == u"absent"_s; }));
        QCOMPARE(m_libraries->personalState(), u"absent"_s);
    }

    // ——— Ce que la liste ne dit pas encore, et ce qui échoue ——————————————————————

    /// With no server to ask there is nothing to wait for: the page says the library is not set
    /// up, at once, for everything that would have asked.
    void with_no_server_every_question_is_answered_by_the_page_that_says_so()
    {
        Libraries alone(nullptr);
        alone.create(u"un mot de passe"_s, u"ocre"_s);
        QCOMPARE(alone.trouble(), Words::notSetUp(Words::Asking::State));
        QVERIFY(!alone.busy());
        QVERIFY(!alone.inPersonal());
    }

    /// What the server says of the libraries to any request, and not only to the ones asked here,
    /// is said on the page: one that is being opened, one that was shut.
    void what_the_server_announces_of_the_libraries_changes_what_the_page_says()
    {
        QCOMPARE(m_libraries->commonState(), u"open"_s);
        emit m_server->commonShut();
        QCOMPARE(m_libraries->commonState(), u"closed"_s);
        answering([](const QByteArray &) { return reply(200, listed({common(u"opening"_s)})); });
        emit m_server->commonOpening();
        QCOMPARE(m_libraries->commonState(), u"opening"_s);

        // Outside the personal library the server's word about it concerns nobody.
        emit m_server->personalOpening();
        emit m_server->personalShut();
        QVERIFY(!m_libraries->inPersonal());

        entered();
        QSignalSpy shut(m_libraries, &Libraries::lockedByServer);
        emit m_server->personalOpening();
        QCOMPARE(m_libraries->personalState(), u"opening"_s);
        emit m_server->personalOpening();
        QCOMPARE(m_libraries->personalState(), u"opening"_s);
        emit m_server->personalShut();
        QVERIFY(!m_libraries->inPersonal());
        QCOMPARE(shut.size(), 1);
    }

    /// A 204 on the unlock does not say which library it was, and there is one per profile: with
    /// no list asked yet, the list is asked and the library entered when it has come.
    void an_unlock_before_any_list_enters_when_the_list_has_come()
    {
        answering([](const QByteArray &request) {
            if (request.startsWith("POST /libraries/personal/unlock "))
                return reply(204, {});
            return reply(200, listed({common(), personal(u"open"_s, u"ocre"_s)}));
        });
        m_libraries->enter(u"un mot de passe"_s);
        QVERIFY(settle([&] { return m_libraries->inPersonal(); }));
        QVERIFY(m_libraries->inPersonal());
        QCOMPARE(m_libraries->accent(), u"ocre"_s);
    }

    /// A library that could not be made says why the server said it, and an answer without the
    /// recovery key is refused by the field it lacks rather than shown with an empty key.
    void a_library_that_could_not_be_made_says_why_and_shows_no_empty_key()
    {
        answering([](const QByteArray &) { return reply(500, error(u"disk full"_s)); });
        m_libraries->create(u"un mot de passe"_s, u"ocre"_s);
        QVERIFY(settle([&] { return !m_libraries->trouble().isEmpty(); }));
        QVERIFY(!m_libraries->trouble().isEmpty());
        QVERIFY(m_libraries->recoveryKey().isEmpty());

        answering([](const QByteArray &) { return reply(201, QByteArray("{}")); });
        m_libraries->create(u"un mot de passe"_s, u"ocre"_s);
        QVERIFY(settle([&] { return m_libraries->trouble().contains(u"recoveryKey"_s); }));
        QVERIFY2(m_libraries->trouble().contains(u"recoveryKey"_s),
                 qPrintable(m_libraries->trouble()));
        QVERIFY(m_libraries->recoveryKey().isEmpty());
    }

    /// The same for a password recovered: an answer with no new key is not a success.
    void a_recovery_answered_without_its_new_key_is_refused()
    {
        answering([](const QByteArray &) { return reply(200, QByteArray("{}")); });
        m_libraries->recover(TheKey, u"un nouveau mot de passe"_s);
        QVERIFY(settle([&] { return !m_libraries->trouble().isEmpty(); }));
        QVERIFY2(m_libraries->trouble().contains(u"recoveryKey"_s),
                 qPrintable(m_libraries->trouble()));
        QVERIFY(!m_libraries->inPersonal());
    }

    /// A colour or a deletion the server refused leaves things as they were and says why; a
    /// password changed is told to the page, and a wrong one is the field's error.
    void a_change_the_server_refuses_leaves_what_was_and_says_why()
    {
        entered();
        answering([](const QByteArray &) { return reply(500, error(u"nope"_s)); });
        m_libraries->chooseColor(u"lavande"_s);
        QVERIFY(settle([&] { return !m_libraries->trouble().isEmpty(); }));
        QVERIFY(!m_libraries->trouble().isEmpty());
        QCOMPARE(m_libraries->personalColor(), u"prune"_s);

        m_libraries->remove(u"p1"_s);
        QVERIFY(settle([&] { return heard("DELETE /libraries/personal/p1 ") > 0; }));
        QVERIFY(m_libraries->inPersonal());

        answering([](const QByteArray &) { return reply(204, {}); });
        QSignalSpy changed(m_libraries, &Libraries::changed);
        m_libraries->changePassword(u"un mot de passe"_s, u"un autre"_s);
        QVERIFY(settle([&] { return heard("PUT /libraries/personal/password ") > 0; }));
        QVERIFY(changed.size() > 0);

        answering([](const QByteArray &) { return reply(401, error(u"wrong"_s)); });
        m_libraries->changePassword(u"mauvais"_s, u"un autre"_s);
        QVERIFY(settle([&] { return m_libraries->refused(); }));
        QVERIFY(m_libraries->refused());
        QCOMPARE(m_libraries->trouble(), Words::wrongPassword());
        m_libraries->forgetRefusal();
        QVERIFY(!m_libraries->refused());
    }
};

} // namespace

QTEST_MAIN(HoldsTheLibraries)
#include "holds_the_libraries.moc"
