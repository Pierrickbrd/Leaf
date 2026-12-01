// The one thing Leaf writes.
//
// `Settings` is read and never written — that rule is about the deployment, and it is why
// this is a second class rather than a field on that one. How the application looks on this
// machine is the reader's own business, it is written, and nothing else in the client
// writes anything. So the whole of that behaviour is here: what a fresh install answers,
// what a choice does to the file, and what a file written by another version means.

#include "Preferences.h"

#include <QUrl>

#include <QScopeGuard>
#include <QSettings>
#include <QSizeF>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;

class KeepsAPreference : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    /// Everything warns at the start, except the desktop for a download — a copy saved in
    /// two seconds wakes nobody. It is being pestered that makes somebody open that screen,
    /// not silence.
    void a_fresh_install_warns_about_everything_but_wakes_nobody_for_a_copy()
    {
        Preferences fresh;
        using enum Preferences::Warns;
        for (const Preferences::Warns which : {Imports, Scans, Downloads, Failures})
            QVERIFY(fresh.bubbles(which));
        QVERIFY(fresh.reachesTheDesktop(Imports));
        QVERIFY(fresh.reachesTheDesktop(Scans));
        QVERIFY(fresh.reachesTheDesktop(Failures));
        QVERIFY(!fresh.reachesTheDesktop(Downloads));

        // Where the desktop puts its own, which is the place one has already learned to look.
        QCOMPARE(fresh.corner(), Preferences::Corner::BottomRight);
        QVERIFY(fresh.anythingBubbles());
        QCOMPARE(fresh.warnings().size(), 4);
        for (const QVariant &one : fresh.warnings()) {
            QVERIFY(!one.toMap().value(u"label"_s).toString().isEmpty());
            QVERIFY(!one.toMap().value(u"detail"_s).toString().isEmpty());
        }
    }

    /// A profile that cannot import has no use for a switch about imports, and only the
    /// principal is told about scans; a failure concerns everybody. Until it is told who
    /// reads, every family shows, so a Preferences built alone behaves as it always did.
    void warnings_name_only_what_concerns_the_profile()
    {
        const auto names = [](const Preferences &of) {
            QStringList said;
            for (const QVariant &one : of.warnings())
                said.append(one.toMap().value(u"name"_s).toString());
            return said;
        };
        Preferences chosen;
        QSignalSpy moved(&chosen, &Preferences::changed);
        QCOMPARE(names(chosen).size(), 4);

        chosen.concern(true, true, true);
        QCOMPARE(moved.count(), 0);

        chosen.concern(true, false, true);
        QCOMPARE(moved.count(), 1);
        QVERIFY(!names(chosen).contains(u"scans"_s));
        QCOMPARE(names(chosen).size(), 3);

        chosen.concern(false, false, false);
        QCOMPARE(names(chosen), QStringList{u"failures"_s});
        QVERIFY(!chosen.bubbles(Preferences::Warns::Imports));
        QVERIFY(!chosen.reachesTheDesktop(Preferences::Warns::Imports));
        QVERIFY(chosen.reachesTheDesktop(Preferences::Warns::Failures));

        // What was switched survives: the concern comes back and so does the answer.
        chosen.concern(true, true, true);
        QVERIFY(chosen.bubbles(Preferences::Warns::Imports));
        chosen.concern(false, false, false);

        // With nothing but failures left, a bubble is still wanted: they are never silenced.
        QVERIFY(chosen.anythingBubbles());
        chosen.showBubble(Preferences::Warns::Failures, false);
        QVERIFY(!chosen.anythingBubbles());
    }

    /// Written under its own name and read back. A file holding `warns/2=false` is a file
    /// nobody can read, and the order of an enum is not a promise made to a settings file.
    void what_warns_is_written_under_a_word_and_read_back()
    {
        using enum Preferences::Warns;
        {
            Preferences chosen;
            QSignalSpy moved(&chosen, &Preferences::changed);
            chosen.showBubble(Scans, false);
            chosen.reachTheDesktop(Imports, false);
            chosen.putBubbles(Preferences::Corner::TopLeft);
            QCOMPARE(moved.size(), 3);
            // Asking again for what is already so announces nothing.
            chosen.showBubble(Scans, false);
            chosen.putBubbles(Preferences::Corner::TopLeft);
            QCOMPARE(moved.size(), 3);
        }

        const Preferences again;
        QVERIFY(!again.bubbles(Scans));
        QVERIFY(again.bubbles(Imports));
        QVERIFY(!again.reachesTheDesktop(Imports));
        QCOMPARE(again.corner(), Preferences::Corner::TopLeft);
        QCOMPARE(again.cornerLabel(), u"En haut à gauche"_s);
    }

    /// The card that says where bubbles go is not drawn when nothing makes one: an empty
    /// heading is worse than an absent one.
    void nothing_bubbling_is_a_card_that_is_not_drawn()
    {
        Preferences quiet;
        using enum Preferences::Warns;
        for (const Preferences::Warns which : {Imports, Scans, Downloads, Failures})
            quiet.showBubble(which, false);

        QVERIFY(!quiet.anythingBubbles());
        quiet.showBubble(Failures, true);
        QVERIFY(quiet.anythingBubbles());
    }

    /// A word this file does not know is the bottom right — the same rule the appearance
    /// reads its own file by, and the one place a hand-edited file is answered for.
    void a_corner_this_version_does_not_know_is_the_one_the_desktop_uses()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"corner"_s, u"sous le bureau"_s);
            file.sync();
        }
        const Preferences odd;
        QCOMPARE(odd.corner(), Preferences::Corner::BottomRight);
    }

    /// Lines are the default: they say the whole title, the pages and the state on one row,
    /// where a grid shows covers and cuts long titles.
    void the_volumes_of_a_series_are_lines_until_somebody_says_otherwise()
    {
        Preferences fresh;
        QVERIFY(!fresh.volumesAsGrid());

        QSignalSpy moved(&fresh, &Preferences::changed);
        fresh.showVolumesAsGrid(true);
        QVERIFY(fresh.volumesAsGrid());
        // Once, and not twice. It was said before the file was written and again after it,
        // which is one fact announced twice and everything bound to this object redrawn for
        // nothing.
        QCOMPARE(moved.size(), 1);

        // Asking again for what is already so announces nothing: a binding refreshed by a
        // change that did not happen is a binding refreshed for nothing.
        const int announced = moved.size();
        fresh.showVolumesAsGrid(true);
        QCOMPARE(moved.size(), announced);
    }

    /// Kept once and not per series — a reader's habit, not a state of one page. It therefore
    /// has to survive the object, which is what writing it to the file is for.
    void the_choice_survives_the_run()
    {
        {
            Preferences first;
            first.showVolumesAsGrid(true);
        }
        Preferences again;
        QVERIFY(again.volumesAsGrid());
    }

    /// Every slot starts from an empty file, because "what a fresh install answers" is one
    /// of the answers under test and a leftover from the slot before would hide it.
    void init()
    {
        QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                       u"preferences"_s);
        file.clear();
        file.sync();
    }

    void a_fresh_install_follows_the_desktop()
    {
        const Preferences fresh;
        QCOMPARE(fresh.appearance(), Preferences::Appearance::System);
    }

    /// Written at once and not on the way out: an application that is killed has still been
    /// told what somebody wanted.
    void a_choice_is_on_disk_before_the_application_closes()
    {
        Preferences chosen;
        QSignalSpy told(&chosen, &Preferences::appearanceChosen);
        chosen.chooseAppearance(Preferences::Appearance::Dark);
        QCOMPARE(told.size(), 1);
        QCOMPARE(chosen.appearance(), Preferences::Appearance::Dark);

        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        QCOMPARE(file.value(u"appearance"_s).toString(), u"dark"_s);
    }

    /// The pickers open where they were last used, and that survives the application.
    ///
    /// A library lives in one place and a reader imports from it over and over: opening on
    /// the home folder every time meant walking the same four levels down before every
    /// single import.
    void the_place_a_picker_was_last_used_outlives_the_run()
    {
        {
            Preferences first;
            QCOMPARE(first.lastPlace(), QUrl());
            first.rememberPlace(QUrl(u"file:///home/alice/Documents/Books"_s));
            QCOMPARE(first.lastPlace(),
                     QUrl(u"file:///home/alice/Documents/Books"_s));
        }

        Preferences later;
        QCOMPARE(later.lastPlace(), QUrl(u"file:///home/alice/Documents/Books"_s));
    }

    /// Nothing is remembered from a picker somebody closed without choosing.
    void a_place_that_says_nothing_is_not_remembered()
    {
        Preferences chosen;
        chosen.rememberPlace(QUrl(u"file:///somewhere"_s));
        chosen.rememberPlace(QUrl());
        QCOMPARE(chosen.lastPlace(), QUrl(u"file:///somewhere"_s));
    }

    /// A word and never a number. A file holding `2` is a file nobody can read, and an
    /// enumeration that gains a value in the middle would silently move everyone's choice.
    void the_file_holds_a_word_and_a_later_run_reads_it_back()
    {
        {
            Preferences chosen;
            chosen.chooseAppearance(Preferences::Appearance::Light);
        }
        const Preferences again;
        QCOMPARE(again.appearance(), Preferences::Appearance::Light);

        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        bool number = false;
        file.value(u"appearance"_s).toString().toInt(&number);
        QVERIFY2(!number, "the choice was written as a number");
    }

    /// A word this version does not know is the desktop's choice, which is the answer that
    /// is right whatever the word meant.
    void a_word_from_another_version_reads_as_the_desktop()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"appearance"_s, u"solarized"_s);
            file.sync();
        }
        const Preferences puzzled;
        QCOMPARE(puzzled.appearance(), Preferences::Appearance::System);
    }

    /// Choosing what is already chosen writes nothing and tells nobody. Without this the
    /// theme was rebuilt on every click of the pill already lit.
    void returning_to_system_is_persisted_and_dark_is_restored()
    {
        Preferences chosen;
        chosen.chooseAppearance(Preferences::Appearance::Dark);
        const Preferences dark;
        QCOMPARE(dark.appearance(), Preferences::Appearance::Dark);
        QSignalSpy changed(&chosen, &Preferences::changed);
        chosen.chooseAppearance(Preferences::Appearance::System);
        QCOMPARE(changed.size(), 1);
        const Preferences system;
        QCOMPARE(system.appearance(), Preferences::Appearance::System);
        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        QCOMPARE(file.value(u"appearance"_s).toString(), u"system"_s);
    }

    void choosing_what_is_already_chosen_says_nothing()
    {
        Preferences chosen;
        chosen.chooseAppearance(Preferences::Appearance::Dark);
        QSignalSpy told(&chosen, &Preferences::appearanceChosen);
        QSignalSpy moved(&chosen, &Preferences::changed);
        chosen.chooseAppearance(Preferences::Appearance::Dark);
        QCOMPARE(told.size(), 0);
        QCOMPARE(moved.size(), 0);
    }

    /// The three answers a reader is offered, each with the word and the picto the screen
    /// draws. Worded in C++ like everything else they read.
    void the_three_answers_are_offered_with_their_words_and_pictos()
    {
        const Preferences offered;
        const QVariantList all = offered.appearances();
        QCOMPARE(all.size(), 3);
        QStringList icons;
        for (const QVariant &one : all) {
            const QVariantMap answer = one.toMap();
            QVERIFY(!answer.value(u"label"_s).toString().isEmpty());
            icons << answer.value(u"icon"_s).toString();
        }
        QCOMPARE(icons, QStringList({u"contrast"_s, u"light_mode"_s, u"dark_mode"_s}));
        QVERIFY(!offered.appearanceTitle().isEmpty());
    }

    /// The language the sentences are said in. « Système » is the absence of a key, a code is
    /// one of the list's, and the environment — which wins over the file at the start — is
    /// said under the list and not hidden by it.
    void a_fresh_install_follows_the_language_of_the_system()
    {
        const Preferences fresh;
        QCOMPARE(fresh.language(), QString());
        QCOMPARE(fresh.languageChosen(), 0);
        QCOMPARE(fresh.languageNote(), QString());
        QCOMPARE(Preferences::chosenLanguage(), QString());
    }

    void a_language_is_written_as_its_code_and_read_back_by_the_next_run()
    {
        Preferences chosen;
        QSignalSpy moved(&chosen, &Preferences::changed);
        chosen.chooseLanguage(u"de"_s);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(chosen.language(), u"de"_s);

        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        QCOMPARE(file.value(u"language"_s).toString(), u"de"_s);
        // Read before any window exists, as `main` reads it, and by the next object.
        QCOMPARE(Preferences::chosenLanguage(), u"de"_s);
        const Preferences again;
        QCOMPARE(again.language(), u"de"_s);
        // Its place in the list: the system is 0, then French, English, Spanish, German.
        QCOMPARE(again.languageChosen(), 4);
    }

    void choosing_the_system_removes_the_key_instead_of_writing_a_word()
    {
        Preferences chosen;
        chosen.chooseLanguage(u"ja"_s);
        chosen.chooseLanguageAt(0);
        QCOMPARE(chosen.language(), QString());

        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        QVERIFY(!file.contains(u"language"_s));
        QCOMPARE(Preferences::chosenLanguage(), QString());
    }

    void a_code_the_list_does_not_know_falls_back_to_the_system_without_a_word()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"language"_s, u"klingon"_s);
            file.sync();
        }
        const Preferences puzzled;
        QCOMPARE(puzzled.language(), QString());
        QCOMPARE(puzzled.languageChosen(), 0);
        QCOMPARE(Preferences::chosenLanguage(), QString());

        // And choosing one changes nothing: no signal, nothing written over what was there.
        Preferences chosen;
        QSignalSpy moved(&chosen, &Preferences::changed);
        chosen.chooseLanguage(u"xx"_s);
        chosen.chooseLanguageAt(42);
        QCOMPARE(moved.size(), 0);
    }

    /// « pt-br » by hand in the file is the Brazilian catalogue, as the loader reads it.
    void a_spelling_of_a_code_that_is_in_the_list_is_read_as_that_code()
    {
        QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s, u"preferences"_s);
        file.setValue(u"language"_s, u"pt-br"_s);
        file.sync();
        QCOMPARE(Preferences::chosenLanguage(), u"pt_BR"_s);
    }

    void the_list_offers_the_system_and_the_nine_languages_under_their_own_names()
    {
        const QVariantList all = Preferences().languageOptions();
        QCOMPARE(all.size(), 10);
        QVERIFY(all.constFirst().toMap().value(u"label"_s).toString().startsWith(u"Système ("_s));
        QStringList names;
        for (qsizetype at = 1; at < all.size(); ++at) {
            QCOMPARE(all.at(at).toMap().value(u"value"_s).toInt(), int(at));
            names << all.at(at).toMap().value(u"label"_s).toString();
        }
        QCOMPARE(names, QStringList({u"Français"_s, u"English"_s, u"Español"_s, u"Deutsch"_s,
                                     u"Italiano"_s, u"Nederlands"_s, u"Português (Brasil)"_s,
                                     u"Português (Portugal)"_s, u"日本語"_s}));
        QVERIFY(!Preferences().languageTitle().isEmpty());
    }

    /// The sentences already drawn are not rewritten: it applies at the next start, and says
    /// so only when something was chosen that is not what the program started with.
    void the_line_about_the_next_start_appears_only_after_a_change()
    {
        Preferences chosen;
        QCOMPARE(chosen.languageNote(), QString());
        chosen.chooseLanguage(u"es"_s);
        QCOMPARE(chosen.languageNote(), u"Prend effet au prochain démarrage."_s);
        chosen.chooseLanguage(QString());
        QCOMPARE(chosen.languageNote(), QString());
    }

    void the_environment_wins_and_the_list_says_it_does_not_act()
    {
        const auto restore = qScopeGuard([] { qunsetenv("LEAF_LANGUAGE"); });
        QCOMPARE(Preferences::imposedLanguage(), QString());
        qputenv("LEAF_LANGUAGE", "nl");
        QCOMPARE(Preferences::imposedLanguage(), u"nl"_s);

        Preferences chosen;
        chosen.chooseLanguage(u"es"_s);
        QVERIFY(chosen.languageNote().contains(u"LEAF_LANGUAGE"_s));
        QVERIFY(!chosen.languageNote().contains(u"prochain"_s));
        // The choice is still kept for the day the variable is gone.
        QCOMPARE(chosen.language(), u"es"_s);
    }

    /// Auto is two pages on a landscape window; nothing in the spec defines it, so a fresh
    /// install saying anything else would be a second, silent decision.
    void a_fresh_install_reads_auto_and_fits_the_height()
    {
        const Preferences fresh;
        QCOMPARE(fresh.pageLayout(), Preferences::PageLayout::Auto);
        QCOMPARE(fresh.fit(), Preferences::Fit::Height);
    }

    void the_layout_chosen_survives_a_restart()
    {
        {
            Preferences chosen;
            QSignalSpy moved(&chosen, &Preferences::changed);
            chosen.choosePageLayout(Preferences::PageLayout::Double);
            chosen.chooseFit(Preferences::Fit::Width);
            QCOMPARE(moved.size(), 2);
            // Asking again for what is already so announces nothing.
            chosen.choosePageLayout(Preferences::PageLayout::Double);
            chosen.chooseFit(Preferences::Fit::Width);
            QCOMPARE(moved.size(), 2);
        }
        const Preferences again;
        QCOMPARE(again.pageLayout(), Preferences::PageLayout::Double);
        QCOMPARE(again.fit(), Preferences::Fit::Width);
    }

    /// What the reader chooses here is announced to be kept on the server, whole, under words.
    void a_reading_choice_is_announced_with_all_five_synced_values()
    {
        Preferences chosen;
        chosen.chooseFit(Preferences::Fit::Height);
        chosen.chooseMotion(Preferences::Motion::Slide);
        QSignalSpy kept(&chosen, &Preferences::syncedChanged);
        chosen.chooseFit(Preferences::Fit::Width);
        QCOMPARE(kept.size(), 1);
        const QVariantMap said = kept.at(0).at(0).toMap();
        QCOMPARE(said.size(), 5);
        QCOMPARE(said.value(u"fit"_s).toString(), u"width"_s);
        QCOMPARE(said.value(u"motion"_s).toString(), u"slide"_s);
        // The appearance is this machine's, and is not among them.
        QVERIFY(!said.contains(u"appearance"_s));
        // Nor is what is already so announced.
        chosen.chooseFit(Preferences::Fit::Width);
        QCOMPARE(kept.size(), 1);
    }

    /// A webtoon's strip keeps a width by series and one by chapter, on this device: never
    /// among what follows the profile, since a width in pixels is this screen's. A chapter
    /// of 0 forgets the chapter's own, and what is not a positive number read back is nothing.
    void a_strip_keeps_its_widths_by_series_and_by_chapter_on_this_device()
    {
        Preferences chosen;
        QCOMPARE(chosen.strip(u"s1"_s, u"e1"_s).width, 0.0);
        QSignalSpy synced(&chosen, &Preferences::syncedChanged);
        chosen.keepStrip(u"s1"_s, u"e1"_s, {800, 720, 900});
        chosen.keepStrip(u"s2"_s, u"e9"_s, {500, 500, 0});
        QCOMPARE(synced.size(), 0);
        QVERIFY(!chosen.synced().contains(u"strips"_s));

        const Preferences again;
        QCOMPARE(again.strip(u"s1"_s, u"e1"_s).width, 800.0);
        QCOMPARE(again.strip(u"s1"_s, u"e1"_s).base, 720.0);
        QCOMPARE(again.strip(u"s1"_s, u"e1"_s).chapter, 900.0);
        // Another chapter of the series has the series' width and none of its own.
        QCOMPARE(again.strip(u"s1"_s, u"e2"_s).width, 800.0);
        QCOMPARE(again.strip(u"s1"_s, u"e2"_s).chapter, 0.0);
        QCOMPARE(again.strip(u"s2"_s, u"e9"_s).width, 500.0);

        chosen.keepStrip(u"s1"_s, u"e1"_s, {800, 720, 0});
        QCOMPARE(Preferences().strip(u"s1"_s, u"e1"_s).chapter, 0.0);

        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"strips/s3/width"_s, u"large"_s);
            file.setValue(u"strips/s3/base"_s, -40);
            file.setValue(u"strips/s3/chapters/e1"_s, u"nan"_s);
        }
        const Preferences odd;
        QCOMPARE(odd.strip(u"s3"_s, u"e1"_s).width, 0.0);
        QCOMPARE(odd.strip(u"s3"_s, u"e1"_s).base, 0.0);
        QCOMPARE(odd.strip(u"s3"_s, u"e1"_s).chapter, 0.0);
    }

    /// A webtoon's reading follows this desk and every webtoon: the two sliders' steps, held
    /// between 0 and 10, the mode of its bars and the box « à l'arrêt » — written at once,
    /// never said to the server, and read back as the defaults when the file holds nonsense.
    void a_webtoons_reading_choices_stay_on_this_desk()
    {
        {
            Preferences chosen;
            QCOMPARE(chosen.stripSensitivity(), 5);
            QCOMPARE(chosen.stripAutoSpeed(), 3);
            QCOMPARE(chosen.stripControls(), Preferences::StripControls::Discreet);
            QVERIFY(!chosen.stripAtRest());
            QSignalSpy synced(&chosen, &Preferences::syncedChanged);
            chosen.chooseStripSensitivity(40);
            chosen.chooseStripAutoSpeed(-3);
            chosen.chooseStripControls(Preferences::StripControls::OnTheWayUp);
            chosen.chooseStripAtRest(true);
            QCOMPARE(chosen.stripSensitivity(), 10);
            QCOMPARE(chosen.stripAutoSpeed(), 0);
            QCOMPARE(synced.size(), 0);
        }
        const Preferences again;
        QCOMPARE(again.stripSensitivity(), 10);
        QCOMPARE(again.stripAutoSpeed(), 0);
        QCOMPARE(again.stripControls(), Preferences::StripControls::OnTheWayUp);
        QVERIFY(again.stripAtRest());

        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"strip/sensitivity"_s, u"vive"_s);
            file.setValue(u"strip/controls"_s, u"always"_s);
        }
        const Preferences odd;
        QCOMPARE(odd.stripSensitivity(), 5);
        QCOMPARE(odd.stripControls(), Preferences::StripControls::Discreet);
    }

    /// The server's answer is applied and written locally, but never sent back to it: an echo
    /// is a write for nothing, and on a slow line two of them race.
    void what_the_server_holds_is_adopted_without_being_said_back()
    {
        Preferences chosen;
        chosen.choosePageLayout(Preferences::PageLayout::Single);
        chosen.chooseBackdrop(Preferences::Backdrop::Black);
        QSignalSpy kept(&chosen, &Preferences::syncedChanged);
        QSignalSpy moved(&chosen, &Preferences::changed);
        chosen.adopt({{u"layout"_s, u"double"_s},
                      {u"backdrop"_s, u"grey"_s},
                      {u"volumesAsGrid"_s, true}});
        QCOMPARE(kept.size(), 0);
        QVERIFY(moved.size() >= 1);
        QCOMPARE(chosen.pageLayout(), Preferences::PageLayout::Double);
        QCOMPARE(chosen.backdrop(), Preferences::Backdrop::Grey);
        QVERIFY(chosen.volumesAsGrid());

        // Written to the file, so that offline the next start still has them.
        const Preferences again;
        QCOMPARE(again.pageLayout(), Preferences::PageLayout::Double);
        QCOMPARE(again.backdrop(), Preferences::Backdrop::Grey);

        // And the echo switch is off again: a choice made afterwards is announced.
        chosen.chooseFit(Preferences::Fit::Original);
        QCOMPARE(kept.size(), 1);
    }

    /// A profile that never chose keeps what the machine has; a key from a later version, a
    /// word this one does not know and a flag that is not one are each answered by the rule
    /// of the file, not by a failure.
    void what_the_server_does_not_say_is_left_as_it_is()
    {
        Preferences chosen;
        chosen.chooseFit(Preferences::Fit::Width);
        chosen.chooseMotion(Preferences::Motion::Instant);
        chosen.showVolumesAsGrid(true);

        chosen.adopt({});
        QCOMPARE(chosen.fit(), Preferences::Fit::Width);
        QCOMPARE(chosen.motion(), Preferences::Motion::Instant);

        chosen.adopt({{u"zoom"_s, 3}, {u"volumesAsGrid"_s, u"yes"_s}, {u"fit"_s, u"cover"_s}});
        QVERIFY(chosen.volumesAsGrid());
        QCOMPARE(chosen.fit(), Preferences::Fit::Height);
        QCOMPARE(chosen.motion(), Preferences::Motion::Instant);
    }

    void auto_shows_two_pages_only_on_a_landscape_window()
    {
        const Preferences fresh;
        QCOMPARE(fresh.layoutFor(QSizeF(1600, 900)), Spreads::Layout::Double);
        QCOMPARE(fresh.layoutFor(QSizeF(900, 1600)), Spreads::Layout::Single);
        // Strictly wider: a square window has no room for a second page.
        QCOMPARE(fresh.layoutFor(QSizeF(1000, 1000)), Spreads::Layout::Single);
        // Wider than tall and still under 1100: two pages would each be under four hundred
        // pixels, which is the width `Widths` says a page stops being readable at.
        QCOMPARE(fresh.layoutFor(QSizeF(1000, 700)), Spreads::Layout::Single);
        QCOMPARE(fresh.layoutFor(QSizeF(1099, 700)), Spreads::Layout::Single);
        QCOMPARE(fresh.layoutFor(QSizeF(1100, 700)), Spreads::Layout::Double);
    }

    void a_fixed_layout_ignores_the_window()
    {
        Preferences chosen;
        chosen.choosePageLayout(Preferences::PageLayout::Single);
        QCOMPARE(chosen.layoutFor(QSizeF(1600, 900)), Spreads::Layout::Single);
        chosen.choosePageLayout(Preferences::PageLayout::Double);
        QCOMPARE(chosen.layoutFor(QSizeF(900, 1600)), Spreads::Layout::Double);
    }

    void the_reader_settings_are_written_as_words()
    {
        {
            Preferences chosen;
            chosen.choosePageLayout(Preferences::PageLayout::Single);
            chosen.chooseFit(Preferences::Fit::Original);
        }
        const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                             u"preferences"_s);
        QCOMPARE(file.value(u"reader/layout"_s).toString(), u"single"_s);
        QCOMPARE(file.value(u"reader/fit"_s).toString(), u"original"_s);
    }

    void a_reader_word_from_another_version_reads_as_the_default()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"reader/layout"_s, u"triple"_s);
            file.setValue(u"reader/fit"_s, u"cover"_s);
            file.sync();
        }
        const Preferences puzzled;
        QCOMPARE(puzzled.pageLayout(), Preferences::PageLayout::Auto);
        QCOMPARE(puzzled.fit(), Preferences::Fit::Height);
    }

    /// Black paper and a slide: what the reader was before either was a choice (the choice
    /// of 22/10/2026). Qt 6.4 does not say whether the desktop asks for less motion, so a
    /// fresh install slides whatever the desktop wants.
    void a_fresh_install_reads_black_and_slides()
    {
        const Preferences fresh;
        QCOMPARE(fresh.backdrop(), Preferences::Backdrop::Black);
        QCOMPARE(fresh.motion(), Preferences::Motion::Slide);
    }

    void the_backdrop_and_the_motion_survive_a_restart_written_as_words()
    {
        {
            Preferences chosen;
            QSignalSpy moved(&chosen, &Preferences::changed);
            chosen.chooseBackdrop(Preferences::Backdrop::White);
            chosen.chooseMotion(Preferences::Motion::Instant);
            QCOMPARE(moved.size(), 2);
            chosen.chooseBackdrop(Preferences::Backdrop::White);
            chosen.chooseMotion(Preferences::Motion::Instant);
            QCOMPARE(moved.size(), 2);
        }
        {
            const QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                                 u"preferences"_s);
            QCOMPARE(file.value(u"reader/backdrop"_s).toString(), u"white"_s);
            QCOMPARE(file.value(u"reader/motion"_s).toString(), u"instant"_s);
        }
        Preferences again;
        QCOMPARE(again.backdrop(), Preferences::Backdrop::White);
        QCOMPARE(again.motion(), Preferences::Motion::Instant);
        again.chooseBackdrop(Preferences::Backdrop::Grey);
        again.chooseMotion(Preferences::Motion::Fade);
        const Preferences third;
        QCOMPARE(third.backdrop(), Preferences::Backdrop::Grey);
        QCOMPARE(third.motion(), Preferences::Motion::Fade);
    }

    void a_backdrop_or_a_motion_from_another_version_reads_as_the_default()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.setValue(u"reader/backdrop"_s, u"sepia"_s);
            file.setValue(u"reader/motion"_s, u"curl"_s);
            file.sync();
        }
        const Preferences puzzled;
        QCOMPARE(puzzled.backdrop(), Preferences::Backdrop::Black);
        QCOMPARE(puzzled.motion(), Preferences::Motion::Slide);
    }

    /// The window comes back as it was closed: its size, and whether it was maximised. A
    /// maximised close keeps the size it had before, which is the one it is restored to.
    void the_window_is_remembered_as_it_was_closed()
    {
        {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.remove(u"window"_s);
            file.sync();
        }
        // Left as found: the next window of any test would open at this size.
        const auto forget = qScopeGuard([] {
            QSettings file(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s,
                           u"preferences"_s);
            file.remove(u"window"_s);
            file.sync();
        });
        Preferences first;
        QVERIFY(first.windowFrame().isEmpty());
        first.rememberWindow(1300, 820, false);
        first.rememberWindow(1920, 1080, true);
        const Preferences again;
        const QVariantMap frame = again.windowFrame();
        QCOMPARE(frame.value(u"width"_s).toInt(), 1300);
        QCOMPARE(frame.value(u"height"_s).toInt(), 820);
        QVERIFY(frame.value(u"maximized"_s).toBool());
    }
};

QTEST_MAIN(KeepsAPreference)
#include "keeps_a_preference.moc"
