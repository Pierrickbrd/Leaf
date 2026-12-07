// Whether the application learns of a later release, and reads only what it should of it.
//
// Against a server of forty lines standing in for GitHub: what is checked is how the address
// of the latest release is read, never GitHub itself, which a test has no business calling.

#include "Pretend.h"
#include "Updates.h"
#include "Words.h"

#include <QCoreApplication>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

class HearsOfUpdates : public QObject
{
    Q_OBJECT

private:
    /// One `Updates`, asked of `pretend` answering `answer`, given time to hear back.
    static QString noticeHeard(const QByteArray &answer)
    {
        Pretend pretend;
        if (!pretend.listen(QHostAddress::LocalHost))
            return u"no listener"_s;
        pretend.answer = answer;
        qputenv("LEAF_UPDATE_URL",
                "http://127.0.0.1:" + QByteArray::number(pretend.serverPort())
                    + "/releases/latest");
        Updates updates;
        QSignalSpy changed(&updates, &Updates::changed);
        updates.ask();
        changed.wait(1000);
        return updates.notice();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationVersion(u"1.0.0"_s);
        qunsetenv("LEAF_UPDATE_CHECK");
    }

    /// The address of a listener that has gone must not outlive the test that made it: the
    /// next `Updates` in this process would ask a dead port, or a new one on the same number.
    void cleanup() { qunsetenv("LEAF_UPDATE_URL"); }

    void a_later_release_is_one_whose_numbers_are_larger()
    {
        QVERIFY(Updates::newerThan(u"1.0.10"_s, u"1.0.9"_s));
        QVERIFY(Updates::newerThan(u"v2.0.0"_s, u"1.9.9"_s));
        QVERIFY(!Updates::newerThan(u"1.0.0"_s, u"1.0.0"_s));
        QVERIFY(!Updates::newerThan(u"0.9.0"_s, u"1.0.0"_s));
        // What cannot be read is never offered.
        QVERIFY(!Updates::newerThan(u"1.1"_s, u"1.0.0"_s));
        QVERIFY(!Updates::newerThan(u"1.1.0-rc1"_s, u"1.0.0"_s));
    }

    void the_version_is_the_last_part_of_the_release_address()
    {
        QCOMPARE(Updates::versionOf(u"https://github.com/o/Leaf/releases/tag/v1.2.3"_s),
                 std::optional<QString>(u"1.2.3"_s));
        // No release yet: GitHub sends to the list of releases, which names none.
        QCOMPARE(Updates::versionOf(u"https://github.com/o/Leaf/releases"_s), std::nullopt);
    }

    /// The installer is run only if the release's own list names it with this digest: a line
    /// for another file, or one that merely ends like it, is not its digest.
    void the_digest_is_the_one_the_list_gives_this_file()
    {
        const QByteArray mine(64, 'a');
        const QByteArray other(64, 'b');
        const QByteArray sums = other + "  Old-Leaf-1.1.0-windows-x64.exe\n" + mine
                                + " *Leaf-1.1.0-windows-x64.exe\n";
        QCOMPARE(Updates::digestFor(sums, u"Leaf-1.1.0-windows-x64.exe"_s), mine);
        QVERIFY(Updates::digestFor(sums, u"Leaf-1.2.0-windows-x64.exe"_s).isEmpty());
        QVERIFY(Updates::digestFor("nothing  Leaf-1.1.0-windows-x64.exe\n",
                                   u"Leaf-1.1.0-windows-x64.exe"_s)
                    .isEmpty());
    }

    void only_a_plain_no_turns_the_check_off()
    {
        QVERIFY(Updates::wanted(QString()));
        QVERIFY(Updates::wanted(u"on"_s));
        for (const auto &off : {u"off"_s, u"OFF"_s, u"0"_s, u"false"_s, u"no"_s})
            QVERIFY2(!Updates::wanted(off), qPrintable(off));
    }

    /// Behind is a minor release or more: a fix on one side asks nothing of the other.
    void a_server_is_behind_from_one_minor_release_and_not_before()
    {
        QVERIFY(Updates::behind(u"1.0.2"_s, u"1.1.0"_s));
        QVERIFY(Updates::behind(u"1.9.9"_s, u"2.0.0"_s));
        QVERIFY(!Updates::behind(u"1.1.0"_s, u"1.1.0"_s));
        QVERIFY(!Updates::behind(u"1.1.0"_s, u"1.1.3"_s));
        QVERIFY(!Updates::behind(u"1.2.0"_s, u"1.1.0"_s));
        // Said nothing, or not a release: never behind.
        QVERIFY(!Updates::behind(QString(), u"1.1.0"_s));
        QVERIFY(!Updates::behind(u"1.0"_s, u"1.1.0"_s));
        QVERIFY(!Updates::behind(u"1.0.2-rc1"_s, u"1.1.0"_s));
    }

    void the_switch_is_on_until_it_is_turned_off_and_asking_waits_for_it()
    {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        pretend.answer = "HTTP/1.1 302 Found\r\nLocation: https://example.org/o/Leaf/"
                         "releases/tag/v99.0.0\r\nContent-Length: 0\r\n\r\n";
        qputenv("LEAF_UPDATE_URL", "http://127.0.0.1:" + QByteArray::number(pretend.serverPort()));
        Updates updates;
        QVERIFY(updates.checking());
        QSignalSpy found(&updates, &Updates::found);

        updates.setChecking(false);
        updates.ask();
        QTest::qWait(150);
        QVERIFY2(pretend.heard.isEmpty(), pretend.heard.constData());
        QVERIFY(updates.notice().isEmpty());

        // Turned on, it asks at once, and says what it heard — once.
        updates.setChecking(true);
        QTRY_VERIFY_WITH_TIMEOUT(!updates.notice().isEmpty(), 2000);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().first().toString(), u"99.0.0"_s);

        // Turned off again: what was said of a later release is taken back.
        updates.setChecking(false);
        QVERIFY(updates.notice().isEmpty());
    }

    void a_redirect_to_a_later_tag_is_said()
    {
        QCOMPARE(noticeHeard("HTTP/1.1 302 Found\r\nLocation: https://example.org/o/Leaf/"
                             "releases/tag/v99.0.0\r\nContent-Length: 0\r\n\r\n"),
                 Words::updateAvailable(u"99.0.0"_s));
    }

    /// The release this is, an older one, or no redirect at all: nothing to say.
    void nothing_later_says_nothing()
    {
        QCOMPARE(noticeHeard("HTTP/1.1 302 Found\r\nLocation: https://example.org/o/Leaf/"
                             "releases/tag/v1.0.0\r\nContent-Length: 0\r\n\r\n"),
                 QString());
        QCOMPARE(noticeHeard("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n"), QString());
    }

    /// Switched off while the answer was on its way: it is not said, nor taken for news.
    void an_answer_that_lands_after_the_switch_was_turned_off_says_nothing()
    {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        pretend.answer = "HTTP/1.1 302 Found\r\nLocation: https://example.org/o/Leaf/"
                         "releases/tag/v99.0.0\r\nContent-Length: 0\r\n\r\n";
        qputenv("LEAF_UPDATE_URL", "http://127.0.0.1:" + QByteArray::number(pretend.serverPort()));
        Updates updates;
        QSignalSpy found(&updates, &Updates::found);
        updates.ask();
        updates.setChecking(false);
        QTest::qWait(300);
        QCOMPARE(found.size(), 0);
        QVERIFY(updates.notice().isEmpty());
    }

    /// The switch is kept in the preferences file, so that a run that turned it off is still off
    /// at the next: written by the one that is told to keep, read by the one that follows.
    void the_switch_is_kept_for_the_next_run_when_it_is_told_to_keep()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home.path());
        {
            Updates first(nullptr, true);
            QVERIFY(first.checking());
            first.setChecking(false);
        }
        {
            Updates second(nullptr, true);
            QVERIFY(!second.checking());
            second.setChecking(true);
        }
        std::unique_ptr<Updates> made(Updates::create(nullptr, nullptr));
        QVERIFY(made);
        QVERIFY(made->checking());
        // Not told to keep, it leaves the file as it is.
        Updates loose;
        loose.setChecking(false);
        Updates again(nullptr, true);
        QVERIFY(again.checking());
    }

    void switched_off_it_asks_nothing()
    {
        Pretend pretend;
        QVERIFY(pretend.listen(QHostAddress::LocalHost));
        qputenv("LEAF_UPDATE_URL", "http://127.0.0.1:" + QByteArray::number(pretend.serverPort()));
        qputenv("LEAF_UPDATE_CHECK", "off");
        Updates updates;
        updates.ask();
        QTest::qWait(200);
        qunsetenv("LEAF_UPDATE_CHECK");
        QVERIFY2(pretend.heard.isEmpty(), pretend.heard.constData());
    }

    /// An installer is run as it comes, and its list of checksums with it: fetched over plain
    /// http from another machine, both are whatever the network says. https, or the loopback.
    void an_installer_is_fetched_over_https_or_from_this_machine_only()
    {
        QVERIFY(Updates::mayInstallFrom(QUrl(u"https://github.com/leaf/leaf/releases/tag/v1.2.0"_s)));
        QVERIFY(Updates::mayInstallFrom(QUrl(u"http://127.0.0.1:8081/releases/tag/v1.2.0"_s)));
        QVERIFY(!Updates::mayInstallFrom(QUrl(u"http://example.org/releases/tag/v1.2.0"_s)));
        QVERIFY(!Updates::mayInstallFrom(QUrl()));
    }
};

QTEST_GUILESS_MAIN(HearsOfUpdates)
#include "hears_of_updates.moc"
