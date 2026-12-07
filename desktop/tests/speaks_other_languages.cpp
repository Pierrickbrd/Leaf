// A language other than French: the same function, said by the catalogue that was chosen.
//
// French needs no catalogue, so every other test in this directory reads French and proves
// nothing about a translation. This one installs the catalogues the build compiled and reads
// back what a screen would show. It exists so that a sentence added to `Words.cpp` without its
// plural forms, or a catalogue that lost its `%1`, fails here and not in front of a reader.

#include "Words.h"

#include <QCoreApplication>
#include <QTest>

using namespace Qt::StringLiterals;

class SpeaksOtherLanguages : public QObject
{
    Q_OBJECT

    static QString folder() { return QStringLiteral(LEAF_QM_DIR); }

private slots:
    void cleanup() { Words::chooseLanguage(u"fr"_s); }

    /// The list is one table: the nine languages, each with the catalogue the build compiled,
    /// and the code a file may hold is exactly what the table names.
    void the_list_names_nine_languages_each_with_a_catalogue()
    {
        QStringList codes;
        for (const Words::Language &one : Words::languages()) {
            codes << one.code;
            QVERIFY2(!one.name.isEmpty(), qPrintable(one.code));
            QCOMPARE(Words::knownLanguage(one.code), one.code);
            QCOMPARE(Words::languageNamed(one.code), one.name);
            QVERIFY2(Words::chooseLanguage(one.code, folder()), qPrintable(one.code));
            QCOMPARE(Words::spokenLanguage(), one.code);
        }
        QCOMPARE(codes, QStringList({u"fr"_s, u"en"_s, u"es"_s, u"de"_s, u"it"_s, u"nl"_s,
                                     u"pt_BR"_s, u"pt_PT"_s, u"ja"_s}));
        QCOMPARE(Words::knownLanguage(u"pt-br"_s), u"pt_BR"_s);
        QCOMPARE(Words::knownLanguage(u"klingon"_s), QString());
        QCOMPARE(Words::knownLanguage(u"pt"_s), QString());
        QCOMPARE(Words::languageNamed(u"xx"_s), QString());
    }

    /// What « Système » stands for is the language the catalogue would be loaded for, and
    /// French — which is what is shown — when Leaf has none.
    void the_system_is_read_in_the_language_the_catalogue_is_loaded_for()
    {
        QCOMPARE(Words::systemLanguage(u"en_US"_s), u"en"_s);
        QCOMPARE(Words::systemLanguage(u"de_AT"_s), u"de"_s);
        QCOMPARE(Words::systemLanguage(u"pt_PT"_s), u"pt_PT"_s);
        QCOMPARE(Words::systemLanguage(u"pt_BR"_s), u"pt_BR"_s);
        QCOMPARE(Words::systemLanguage(u"pt_AO"_s), u"pt_BR"_s);
        QCOMPARE(Words::systemLanguage(u"ja_JP"_s), u"ja"_s);
        QCOMPARE(Words::systemLanguage(u"fr_CA"_s), u"fr"_s);
        QCOMPARE(Words::systemLanguage(u"zh_CN"_s), u"en"_s);
        QCOMPARE(Words::systemLanguage(u"C"_s), u"en"_s);
        QCOMPARE(Words::systemLanguage(QString()), u"en"_s);
    }

    void a_language_the_build_did_not_compile_changes_nothing()
    {
        QVERIFY(!Words::chooseLanguage(u"xx"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"fr"_s);
        QCOMPARE(Words::readStatus(Api::ReadStatus::Unread), u"Non lues"_s);
    }

    void english_says_the_three_pills_in_its_own_words()
    {
        QVERIFY(Words::chooseLanguage(u"en"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"en"_s);
        QCOMPARE(Words::readStatus(Api::ReadStatus::Unread), u"Unread"_s);
        QCOMPARE(Words::readStatus(Api::ReadStatus::InProgress), u"In progress"_s);
        QCOMPARE(Words::readStatus(Api::ReadStatus::Read), u"Finished"_s);
    }

    // French counts zero as one thing, English as several: « 0 tome », « 0 volumes ». It is the
    // catalogue's plural rule that says so, and not a `count >= 2` left in the code.
    void english_counts_by_its_own_plural_rule()
    {
        QVERIFY(Words::chooseLanguage(u"en"_s, folder()));
        QCOMPARE(Words::volumes(0, Api::Medium::Manga), u"0 volumes"_s);
        QCOMPARE(Words::volumes(1, Api::Medium::Manga), u"1 volume"_s);
        QCOMPARE(Words::volumes(2, Api::Medium::Manga), u"2 volumes"_s);
        QCOMPARE(Words::volumes(1, Api::Medium::Bd), u"1 album"_s);
        QCOMPARE(Words::volumes(12, Api::Medium::Bd), u"12 albums"_s);
    }

    // « Tomes d’Écume » and « Tomes de Nains » are two spellings French chooses between by the
    // name's first letter. English has one heading, and both spellings must reach it.
    void a_language_that_does_not_elide_gives_both_spellings_the_same_words()
    {
        QVERIFY(Words::chooseLanguage(u"en"_s, folder()));
        QCOMPARE(Words::volumesOf(u"Écume"_s), u"Volumes of Écume"_s);
        QCOMPARE(Words::volumesOf(u"Dwarves"_s), u"Volumes of Dwarves"_s);
    }

    // A catalogue the build lists and cannot load is a language the settings would offer and
    // the program would silently not speak.
    void every_catalogue_the_build_compiled_loads_and_says_something_other_than_french()
    {
        // From the table itself, so a language added to it is loaded here too, and not left
        // out by a second list that nobody updated; the first test pins the table's content.
        QStringList codes;
        for (const Words::Language &one : Words::languages()) {
            if (one.code != u"fr"_s)
                codes << one.code;
        }
        QVERIFY(!codes.isEmpty());
        for (const QString &code : codes) {
            QVERIFY2(Words::chooseLanguage(code, folder()), qPrintable(code));
            QCOMPARE(Words::spokenLanguage(), code);
            QVERIFY2(Words::readStatus(Api::ReadStatus::Unread) != u"Non lues"_s,
                     qPrintable(code));
        }
    }

    // A desktop reports « pt_BR » or « ja_JP » and the file is named « leaf_pt_BR » or
    // « leaf_ja »: the request is read in the order region, language, and for Portuguese with
    // no region the Brazilian one, which has the most readers.
    void a_desktop_locale_finds_the_catalogue_that_is_named_for_less_of_it()
    {
        QVERIFY(Words::chooseLanguage(u"pt-br"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"pt_BR"_s);
        QVERIFY(Words::chooseLanguage(u"pt_PT"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"pt_PT"_s);
        QVERIFY(Words::chooseLanguage(u"pt"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"pt_BR"_s);
        QVERIFY(Words::chooseLanguage(u"ja_JP"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"ja"_s);
        QVERIFY(Words::chooseLanguage(u"fr_CA"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"fr"_s);
    }

    // Japanese has one plural form: one and five are said by the same sentence, and the
    // catalogue must have been given exactly that one.
    void japanese_counts_with_a_single_form()
    {
        QVERIFY(Words::chooseLanguage(u"ja"_s, folder()));
        const QString one = Words::volumes(1, Api::Medium::Manga);
        const QString five = Words::volumes(5, Api::Medium::Manga);
        QVERIFY(one.contains(u'1') && !one.contains(u"%n"_s));
        QVERIFY(five.contains(u'5') && !five.contains(u"%n"_s));
        QCOMPARE(one.mid(one.indexOf(u'1') + 1), five.mid(five.indexOf(u'5') + 1));
    }

    void going_back_to_french_is_asking_for_it()
    {
        QVERIFY(Words::chooseLanguage(u"en"_s, folder()));
        QVERIFY(Words::chooseLanguage(u"fr"_s, folder()));
        QCOMPARE(Words::spokenLanguage(), u"fr"_s);
        QCOMPARE(Words::volumes(0, Api::Medium::Manga), u"0 tome"_s);
        QCOMPARE(Words::volumesOf(u"Écume"_s), u"Tomes d’Écume"_s);
    }
};

QTEST_GUILESS_MAIN(SpeaksOtherLanguages)
#include "speaks_other_languages.moc"
