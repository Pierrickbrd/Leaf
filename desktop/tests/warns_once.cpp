// What warns, and the restraint that makes it worth reading.

#include "Notifier.h"
#include "Preferences.h"
#include "Toasts.h"
#include "Warnings.h"
#include "Words.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;

class WarnsOnce : public QObject
{
    Q_OBJECT

    Preferences *m_preferences = nullptr;
    Toasts *m_bubbles = nullptr;
    Warnings *m_said = nullptr;
    bool m_awake = false;

    QString at(int row, const char *role) const
    {
        const QHash<int, QByteArray> named = m_bubbles->roleNames();
        for (auto it = named.constBegin(); it != named.constEnd(); ++it) {
            if (it.value() == role)
                return m_bubbles->data(m_bubbles->index(row, 0), it.key()).toString();
        }
        return {};
    }

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void init()
    {
        // A fresh install for each of these. `Preferences` writes a real file, so a test that
        // turns a family off turns it off for every test that runs after it — which is how
        // « a scan warns » failed in a run where nothing about scans had changed.
        QSettings(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                  u"preferences"_s).clear();
        m_preferences = new Preferences;
        m_awake = false;
        // Sixty milliseconds where the application leaves a bubble up for ten seconds: the
        // lifetime is given rather than fixed, so this settles what it does and not how long
        // a test is willing to sit there.
        m_bubbles = new Toasts(m_preferences, [this] { return m_awake; }, 60);
        m_said = new Warnings(m_bubbles);
    }

    void cleanup()
    {
        delete m_said;
        delete m_bubbles;
        delete m_preferences;
    }

    /// Two lines and at most one thing to do about it.
    void an_import_that_landed_says_what_the_work_said()
    {
        QSignalSpy moved(m_bubbles, &Toasts::changed);
        m_said->importSettled(true, u"Elfes"_s, u"29 tomes envoyés · 1 encore à venir"_s);

        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), u"Elfes"_s);
        QCOMPARE(at(0, "detail"), u"29 tomes envoyés · 1 encore à venir"_s);
        QCOMPARE(at(0, "label"), u"Voir"_s);
        QVERIFY(moved.size() >= 1);
    }

    void an_import_that_failed_names_it_and_offers_to_try_again()
    {
        m_said->importSettled(false, u"Tome 7 d’Elfes"_s, u"le serveur a répondu 500"_s);

        QCOMPARE(at(0, "headline"), u"Tome 7 d’Elfes n’a pas pu être envoyé"_s);
        QCOMPARE(at(0, "label"), u"Réessayer"_s);
    }

    /// Every bubble goes by itself, a failure as well as a success, and none goes while the
    /// pointer is on it. A failure used to stay until it was clicked; tried by hand on
    /// 22/10/2026, a refusal long out of date still covered the page being read.
    void every_bubble_goes_by_itself_but_not_while_it_is_being_read()
    {
        m_said->scanFinished(u"21 séries"_s);
        m_said->scanFailed(u"le disque ne répond pas"_s);
        QCOMPARE(m_bubbles->count(), 2);
        m_bubbles->hold(1, true);

        QTRY_COMPARE_WITH_TIMEOUT(m_bubbles->count(), 1, 3000);
        // The one still there is the one under the pointer, and it stays there.
        QCOMPARE(at(0, "headline"), Words::scanStopped());
        QTest::qWait(200);
        QCOMPARE(m_bubbles->count(), 1);

        // The pointer gone, its time goes on, and so does it.
        m_bubbles->hold(0, false);
        QTRY_COMPARE_WITH_TIMEOUT(m_bubbles->count(), 0, 3000);
    }

    /// One duration, the same for both tones: ten seconds.
    void a_bubble_is_left_up_ten_seconds()
    {
        QCOMPARE(Toasts::Lifetime, 10000);
    }

    /// Three at a time, and past that a count. Forty volumes that fail do not make forty
    /// bubbles.
    void past_three_the_rest_are_a_count()
    {
        for (int i = 0; i < 6; ++i)
            m_said->scanFailed(u"raison %1"_s.arg(i));

        QCOMPARE(m_bubbles->count(), 3);
        QCOMPARE(m_bubbles->more(), 3);
        QCOMPARE(m_bubbles->moreLabel(), u"3 autres"_s);

        // The cross takes one away, and the one waiting behind takes its place.
        m_bubbles->dismiss(0);
        QCOMPARE(m_bubbles->count(), 3);
        QCOMPARE(m_bubbles->more(), 2);
        QCOMPARE(at(0, "detail"), u"raison 1"_s);
    }

    /// Two on a short window, the third waiting with the rest: at 800 × 560 three bubbles and
    /// their count covered the right half of the shelf (23/10/2026).
    void a_short_window_draws_two_and_counts_the_rest()
    {
        for (int i = 0; i < 4; ++i)
            m_said->scanFailed(u"raison %1"_s.arg(i));

        QSignalSpy reset(m_bubbles, &QAbstractItemModel::modelReset);
        m_bubbles->setCramped(true);
        QCOMPARE(reset.count(), 1);
        QCOMPARE(m_bubbles->count(), 2);
        QCOMPARE(m_bubbles->more(), 2);
        QCOMPARE(m_bubbles->moreLabel(), u"2 autres"_s);

        // The one waiting behind takes the place of one taken away, within the two.
        m_bubbles->dismiss(0);
        QCOMPARE(m_bubbles->count(), 2);
        QCOMPARE(m_bubbles->more(), 1);
        QCOMPARE(at(1, "detail"), u"raison 2"_s);

        m_bubbles->setCramped(false);
        QCOMPARE(m_bubbles->count(), 3);
        QCOMPARE(m_bubbles->more(), 0);
    }

    void the_one_thing_it_offers_is_done_and_the_bubble_goes()
    {
        m_said->copySaved(u"/home/quelqu’un/Tome 5.cbz"_s);
        QCOMPARE(at(0, "headline"), Words::copyKept());
        // The file's own name, not the path it was written to: the client shows what was
        // chosen and not where it lives.
        QCOMPARE(at(0, "detail"), u"Tome 5.cbz"_s);

        QSignalSpy done(m_bubbles, &Toasts::acted);
        m_bubbles->act(0);
        QCOMPARE(done.size(), 1);
        QCOMPARE(done.first().at(0).value<Toasts::Offer>(), Toasts::Offer::OpenFolder);
        QCOMPARE(done.first().at(1).toString(), u"/home/quelqu’un/Tome 5.cbz"_s);
        QCOMPARE(m_bubbles->count(), 0);
    }

    /// A bubble with nothing to propose has no button, and pressing where one would be does
    /// nothing but close it — the cross is the way out, not an action of its own.
    void a_bubble_with_nothing_to_offer_announces_nothing_when_it_closes()
    {
        m_said->scanFinished(u"21 séries"_s);
        QVERIFY(at(0, "label").isEmpty());

        QSignalSpy done(m_bubbles, &Toasts::acted);
        m_bubbles->act(0);
        QCOMPARE(done.size(), 0);
        QCOMPARE(m_bubbles->count(), 0);
    }

    /// Silent in the settings is silent here: the bubble is not raised at all rather than
    /// raised and hidden.
    void a_family_switched_off_raises_nothing()
    {
        m_preferences->showBubble(Preferences::Warns::Scans, false);
        m_said->scanFinished(u"21 séries"_s);
        QCOMPARE(m_bubbles->count(), 0);

        // And a failure is not a scan: turning that line off does not silence the other.
        m_said->scanFailed(u"le disque ne répond pas"_s);
        QCOMPARE(m_bubbles->count(), 1);
    }

    /// The desktop is the same event escalated, and only when the window is not active:
    /// getting both for one fact is the surest way to have notifications switched off.
    void the_desktop_is_reached_only_when_the_window_is_not()
    {
        QSignalSpy reached(m_bubbles, &Toasts::escalated);
        m_awake = true;
        m_said->scanFinished(u"21 séries"_s);
        QCOMPARE(reached.size(), 0);

        m_awake = false;
        m_said->scanFinished(u"21 séries"_s);
        QCOMPARE(reached.size(), 1);
        QCOMPARE(reached.first().at(0).toString(), Words::scanEnded());

        // And the reader who wants the system's notification and nothing else gets exactly
        // that: the desktop without the bubble is a sensible thing to ask for.
        m_preferences->showBubble(Preferences::Warns::Scans, false);
        const int drawn = m_bubbles->count();
        m_said->scanFinished(u"21 séries"_s);
        QCOMPARE(reached.size(), 2);
        QCOMPARE(m_bubbles->count(), drawn);
    }

    /// A switch left on while another profile read must not speak for a profile it does not
    /// concern: neither the bubble nor the desktop, while a failure still does.
    void a_family_that_does_not_concern_the_profile_neither_bubbles_nor_reaches_the_desktop()
    {
        m_awake = false;
        m_preferences->concern(false, false, false);
        QSignalSpy reached(m_bubbles, &Toasts::escalated);

        m_said->scanFinished(u"21 séries"_s);
        m_said->copySaved(u"/tmp/Tome 5.cbz"_s);
        QCOMPARE(m_bubbles->count(), 0);
        QCOMPARE(reached.size(), 0);

        m_said->scanFailed(u"le disque ne répond pas"_s);
        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(reached.size(), 1);
    }

    void a_family_that_may_not_escalate_stays_in_the_window()
    {
        m_preferences->reachTheDesktop(Preferences::Warns::Downloads, false);
        QSignalSpy reached(m_bubbles, &Toasts::escalated);
        m_said->copySaved(u"/tmp/Tome 5.cbz"_s);

        QCOMPARE(reached.size(), 0);
        QCOMPARE(m_bubbles->count(), 1);
    }

    /// The ISBN copied from the volume's panel answers the click that copied it, whatever the
    /// families say, and never on the desktop: the click was made in this window.
    void a_copied_isbn_is_said_in_the_window_and_only_there()
    {
        using enum Preferences::Warns;
        for (const auto family : {Imports, Scans, Downloads, Failures}) {
            m_preferences->showBubble(family, false);
            m_preferences->reachTheDesktop(family, true);
        }
        QSignalSpy reached(m_bubbles, &Toasts::escalated);
        m_said->isbnCopied(u"9782505065333"_s);

        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), u"ISBN copié"_s);
        QCOMPARE(at(0, "detail"), u"9782505065333"_s);
        QVERIFY(at(0, "label").isEmpty());
        QCOMPARE(reached.size(), 0);
    }

    /// Qt without its WebP plugin draws no cover and no page, each failing on its own
    /// (22/10/2026). The startup names the package once — and says nothing when it is there.
    void a_qt_that_cannot_read_webp_names_the_package_once()
    {
        m_said->readsImages({"gif", "ico", "jpeg", "jpg", "png", "svg", "webp"});
        QCOMPARE(m_bubbles->count(), 0);

        m_said->readsImages({"gif", "ico", "jpeg", "jpg", "png", "svg"});
        m_said->readsImages({"gif", "ico", "jpeg", "jpg", "png", "svg"});
        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), u"Il manque le module d’images WebP de Qt"_s);
        QCOMPARE(at(0, "detail"),
                 u"Installez qt6-image-formats-plugins pour voir les couvertures et les pages."_s);
        QVERIFY(at(0, "label").isEmpty());
    }

    /// A refusal with nothing said about it is still a refusal: the headline carries the
    /// news, and silence about a failure is the one thing this object exists to prevent.
    /// What is not said at all is not drawn at all.
    void it_says_nothing_about_nothing()
    {
        m_said->commandRefused(QString());
        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), Words::commandRefused());
        QVERIFY(at(0, "detail").isEmpty());
        m_bubbles->dismiss(0);

        m_bubbles->say(Preferences::Warns::Failures, Toasts::Tone::Failed, QString(),
                       u"quelque chose"_s);
        QCOMPARE(m_bubbles->count(), 0);

        m_bubbles->dismiss(0);
        m_bubbles->dismiss(-1);
        m_bubbles->act(7);
        QCOMPARE(m_bubbles->count(), 0);
        QVERIFY(m_bubbles->moreLabel().isEmpty());

        // A row that is not there, and a role a view asks about by habit: both are ordinary
        // questions with an empty answer, not cases that should never happen.
        QVERIFY(!m_bubbles->data(m_bubbles->index(0, 0), Qt::DisplayRole).isValid());
        m_said->scanFailed(u"une raison"_s);
        QVERIFY(!m_bubbles->data(m_bubbles->index(0, 0), Qt::DisplayRole).isValid());
        QVERIFY(!m_bubbles->data(m_bubbles->index(4, 0),
                                 qToUnderlying(Toasts::Role::Headline)).isValid());
    }

    /// The eight arguments the specification asks for, in its order.
    ///
    /// This test used to build a `Notifier` on the real session bus and call `show`. It
    /// passed, every time — and put « Scan terminé · 21 séries » on the desktop of whoever
    /// ran `ctest`. Nine of them arrived in forty minutes while this branch was being built,
    /// and they read as the server scanning on its own: the only thing that looked wrong was
    /// the one thing that was not. What reaches a daemon is not a fact a test may settle on
    /// somebody's desktop; the composition is, and it is the half that can be wrong.
    void the_desktop_half_composes_the_call_the_specification_asks_for()
    {
        const QDBusMessage call = Notifier::announcement(u"Scan terminé"_s, u"21 séries"_s);
        QCOMPARE(call.service(), u"org.freedesktop.Notifications"_s);
        QCOMPARE(call.path(), u"/org/freedesktop/Notifications"_s);
        QCOMPARE(call.member(), u"Notify"_s);

        const QVariantList said = call.arguments();
        QCOMPARE(said.size(), 8);
        QCOMPARE(said.at(0).toString(), u"Leaf"_s);
        // Nought, never one of ours: a bubble that replaced the last would lose what it said.
        QCOMPARE(said.at(1).toUInt(), 0U);
        QCOMPARE(said.at(3).toString(), u"Scan terminé"_s);
        QCOMPARE(said.at(4).toString(), u"21 séries"_s);
        // The daemon's own default. It knows what its reader asked for, and this does not.
        QCOMPARE(said.at(7).toInt(), -1);
    }

    /// A body may be read as markup by the daemon, and it can hold a folder's name: a series
    /// called `<b>x</b>` is shown as that, and a link in it is not one.
    void a_name_in_the_body_is_not_markup_to_the_daemon()
    {
        const QDBusMessage call =
            Notifier::announcement(u"Scan terminé"_s, u"<b>Tome</b> & <a href=\"x\">y</a>"_s);
        QCOMPARE(call.arguments().at(4).toString(),
                 u"&lt;b&gt;Tome&lt;/b&gt; &amp; &lt;a href=&quot;x&quot;&gt;y&lt;/a&gt;"_s);
    }

    /// A daemon that does not read markup shows what is escaped for it as written: « Tom &amp;
    /// Jerry ». Told so by the daemon, the body goes as it is.
    void a_body_goes_unescaped_to_a_daemon_that_reads_no_markup()
    {
        const QDBusMessage call = Notifier::announcement(u"Scan terminé"_s, u"Tom & Jerry"_s, false);
        QCOMPARE(call.arguments().at(4).toString(), u"Tom & Jerry"_s);
    }

    /// And silent rather than noisy when there is nowhere to speak: a machine with no
    /// notification daemon is a machine that hears nothing, not a machine that breaks.
    void the_desktop_half_is_a_courtesy_and_never_a_failure()
    {
        Notifier bus(QDBusConnection(u"leaf-tests-speak-to-nobody"_s));
        QVERIFY(!bus.reachable());

        // Neither of these may do anything at all, and neither may go wrong.
        bus.show(u"Scan terminé"_s, u"21 séries"_s);
        bus.show(QString(), u"sans titre, donc rien"_s);
        // Still not reachable afterwards: neither call opened a connection by the way.
        QVERIFY(!bus.reachable());
    }

    /// A later release of the application, and a server that is behind it, are each said once to
    /// the reader, with the words of that release and not of another.
    /// An export that landed offers its folder, one that stopped says why, and a library that
    /// closed under the reader's hands offers to be opened again — under « Failures », which
    /// silencing the imports does not silence.
    void an_export_a_lock_and_the_failure_of_an_export_are_said_in_the_window()
    {
        m_said->exported(u"Dune"_s, u"/tmp/Dune"_s, {});
        QCOMPARE(at(0, "headline"), Words::exportDone());
        QCOMPARE(at(0, "detail"), u"Dune"_s);
        QVERIFY(!at(0, "label").isEmpty());

        m_said->exportFailed(u"disque plein"_s);
        QCOMPARE(at(1, "headline"), Words::exportStopped());
        QCOMPARE(at(1, "detail"), u"disque plein"_s);

        m_preferences->showBubble(Preferences::Warns::Imports, false);
        m_said->personalLocked();
        QCOMPARE(at(2, "headline"), Words::personalLockedIdle());
        QCOMPARE(at(2, "label"), Words::reopen());
    }

    void a_later_release_and_a_server_behind_are_told()
    {
        m_said->updateFound(u"99.0.0"_s);
        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), Words::updateAvailable(u"99.0.0"_s));

        m_said->serverBehind(u"1.0.0"_s);
        QCOMPARE(m_bubbles->count(), 2);
        QCOMPARE(at(1, "headline"), Words::serverBehind());
    }

    void with_no_preferences_everything_warns()
    {
        Toasts loud(nullptr, [] { return true; }, 60);
        Warnings(&loud).scanFinished(u"21 séries"_s);

        QCOMPARE(loud.count(), 1);
        QCOMPARE(loud.corner(), std::to_underlying(Preferences::Corner::BottomRight));
    }

    /// What was said is kept after the bubble is gone — newest first, twenty at most — and
    /// kept for a family the reader has silenced too: it still happened.
    void what_was_said_is_kept_after_the_bubble_is_gone()
    {
        QSignalSpy told(m_bubbles, &Toasts::historyChanged);
        QVERIFY(m_bubbles->history().isEmpty());
        m_said->scanFinished(u"21 séries"_s);
        m_said->scanFailed(u"le disque ne répond pas"_s);
        QCOMPARE(told.size(), 2);

        QVariantList kept = m_bubbles->history();
        QCOMPARE(kept.size(), 2);
        QCOMPARE(kept.at(0).toMap().value(u"headline"_s).toString(), Words::scanStopped());
        QVERIFY(kept.at(0).toMap().value(u"failed"_s).toBool());
        QVERIFY(!kept.at(1).toMap().value(u"failed"_s).toBool());
        QVERIFY(!kept.at(0).toMap().value(u"when"_s).toString().isEmpty());

        QTRY_COMPARE_WITH_TIMEOUT(m_bubbles->count(), 0, 3000);
        QCOMPARE(m_bubbles->history().size(), 2);

        for (int i = 0; i < 30; ++i)
            m_said->scanFailed(u"raison %1"_s.arg(i));
        QCOMPARE(m_bubbles->history().size(), Toasts::Remembered);
    }

    /// `corner` answers from the preferences and says `changed`: the stack read it only when
    /// the next bubble came, so a reader who moved the corner saw nothing move.
    void moving_the_corner_tells_the_stack_at_once()
    {
        QSignalSpy changed(m_bubbles, &Toasts::changed);
        m_preferences->putBubbles(Preferences::Corner::TopLeft);

        QVERIFY(changed.count() >= 1);
        QCOMPARE(m_bubbles->corner(), std::to_underlying(Preferences::Corner::TopLeft));
    }

    /// The fourth of a burst is a count behind the three drawn, and its time began when it
    /// was raised: it ran out in the queue and took its place already gone, never read.
    void a_bubble_waiting_behind_the_others_is_given_its_time_when_it_is_drawn()
    {
        for (int i = 0; i < 4; ++i) {
            m_bubbles->say(Preferences::Warns::Failures, Toasts::Tone::Failed,
                           u"bulle %1"_s.arg(i), QString(), Toasts::Offer::Nothing);
        }
        QCOMPARE(m_bubbles->count(), Toasts::AtOnce);
        QCOMPARE(m_bubbles->more(), 1);

        // The three drawn run out; the fourth, which the sweep that took them did not touch,
        // is drawn in their place with its own time.
        QTRY_COMPARE_WITH_TIMEOUT(m_bubbles->more(), 0, 3000);
        QCOMPARE(m_bubbles->count(), 1);
        QCOMPARE(at(0, "headline"), u"bulle 3"_s);
    }

    /// Another profile sitting down must not read what the last one was told.
    void the_history_is_forgotten_when_the_profile_changes()
    {
        m_said->scanFailed(u"le disque ne répond pas"_s);
        QVERIFY(!m_bubbles->history().isEmpty());
        m_bubbles->forget();
        QVERIFY(m_bubbles->history().isEmpty());
        QCOMPARE(m_bubbles->count(), 0);
    }
};

QTEST_MAIN(WarnsOnce)
#include "warns_once.moc"
