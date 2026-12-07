// The three things French asks for that are invisible when present and obvious when missing.
//
// A test rather than care, because care does not survive the twentieth label. The non-breaking
// space in particular cannot be seen in a diff, cannot be seen in the source, and can only be
// seen on screen once the window is narrow enough to break the line in front of the colon.

#include "Manifest.h"
#include "Orders.h"
#include "Words.h"

#include <QSet>
#include <QTest>

#include <tuple>

using Qt::Literals::StringLiterals::operator""_s;

class WritesFrench : public QObject
{
    Q_OBJECT

private slots:
    // ——— La fiche d'une série ————————————————————————————————————————————————

    /// The machine's « part: field is missing » is said as a sentence for whoever reads the
    /// card, with the part and the field still named; a line that already was one is left alone.
    /// What a series holds is counted in what it holds: a webtoon is chapters and no volume,
    /// and « 0 tome » was written under it (test of 24/11/2026).
    void a_series_of_chapters_is_counted_in_chapters()
    {
        Api::Series webtoon;
        webtoon.medium = Api::Medium::Webtoon;
        webtoon.counts.entries = 2;
        QCOMPARE(Words::holdings(webtoon), u"2 chapitres"_s);
        webtoon.counts.entries = 1;
        QCOMPARE(Words::holdings(webtoon), u"1 chapitre"_s);

        Api::Series manga;
        manga.medium = Api::Medium::Manga;
        manga.holding.ownedVolumes = 7;
        manga.counts.entries = 7;
        QCOMPARE(Words::holdings(manga), u"7 tomes"_s);
        // Nothing at all is still a volume count: there is nothing else to say.
        QCOMPARE(Words::holdings(Api::Series{}), u"0 tome"_s);
    }

    void a_field_the_server_left_out_is_said_in_plain_words()
    {
        QCOMPARE(Words::answerNotUnderstood(u"opened: present is missing"_s),
                 u"Leaf n’a pas compris la réponse du serveur : il manque « present » "
                 u"dans « opened ». Le serveur et l’application ne sont sans doute pas de "
                 u"la même version : mettez le serveur à jour, puis réessayez. Rien ne se "
                 u"corrige dans cette fiche."_s);
        QCOMPARE(Words::answerNotUnderstood(u"Le serveur est injoignable — refusé"_s),
                 u"Le serveur est injoignable — refusé"_s);
    }

    void the_three_tabs_are_worded_once_and_in_order()
    {
        QCOMPARE(Words::tab(Words::Tab::Volumes), u"Tomes"_s);
        QCOMPARE(Words::tab(Words::Tab::Description), u"Description"_s);
        QCOMPARE(Words::tab(Words::Tab::Elsewhere), u"Voir aussi"_s);
    }

    /// Every label of the description, because a switch that grows a case and forgets its
    /// word answers an empty string — which draws a value with nothing in front of it.
    void every_label_of_the_description_has_a_word()
    {
        using enum Words::Fact;
        const QList<Words::Fact> all = {Writers, Artists, Publisher, Collection, Language,
                                        Kind, Direction, Status, Age, Colour, Held, Read,
                                        FirstReceived, LastReceived};
        QSet<QString> said;
        for (const Words::Fact one : all) {
            const QString word = Words::fact(one);
            QVERIFY2(!word.isEmpty(), qPrintable(QString::number(int(one))));
            said.insert(word);
        }
        // And no two of them are the same word: a description with two « Type » rows is a
        // description nobody can read.
        QCOMPARE(said.size(), all.size());
        QCOMPARE(Words::fact(Writers), u"Scénario"_s);
        QCOMPARE(Words::fact(Held), u"Tomes détenus"_s);
    }

    /// A range in its own unit, and never inferred from where the next separator falls: an
    /// arc does not end where the one below it starts.
    void an_arc_writes_its_range_in_its_own_unit()
    {
        using enum Api::Arc::Unit;
        QCOMPARE(Words::arcRange(Volume, 1, 4), u"tomes 1 à 4"_s);
        QCOMPARE(Words::arcRange(Chapter, 42, 68), u"chapitres 42 à 68"_s);
        // A range of one is a range all the same, and says so once rather than twice.
        QCOMPARE(Words::arcRange(Volume, 7, 7), u"tome 7"_s);
        QCOMPARE(Words::arcRange(Chapter, 12.5, 12.5), u"chapitre 12,5"_s);
    }

    /// The window of a series' arcs says its sagas as separators: each with the count and the
    /// span of the arcs under it, the hole between two arcs as a line of its own, and the words
    /// that move a separator. One of each and several, and a span of one said once.
    void the_sagas_say_their_arcs_and_the_holes_between_them()
    {
        using enum Api::Arc::Unit;
        const QString dot = u"\u00A0· "_s;
        QCOMPARE(Words::arcsCount(3, 9), u"3 sagas"_s + dot + u"9 arcs"_s);
        QCOMPARE(Words::arcsCount(1, 1), u"1 saga"_s + dot + u"1 arc"_s);
        QCOMPARE(Words::arcsCount(0, 4), u"4 arcs"_s);
        QVERIFY(Words::arcsCount(0, 0).isEmpty());
        QCOMPARE(Words::arcsSagaSpan(3, u"CHAPTER"_s, 2, 194),
                 u"3 arcs"_s + dot + Words::arcRange(Chapter, 2, 194));
        QCOMPARE(Words::arcsSagaSpan(1, u"CHAPTER"_s, 5, 5),
                 u"1 arc"_s + dot + Words::arcRange(Chapter, 5, 5));
        QCOMPARE(Words::arcsSagaSpan(2, u"VOLUME"_s, 4, 9),
                 u"2 arcs"_s + dot + Words::arcRange(Volume, 4, 9));
        QVERIFY(Words::arcsSagaSpan(0, QString(), 0, 0).isEmpty());
        QCOMPARE(Words::arcsGap(113, 135),
                 Words::arcRange(Chapter, 113, 135) + dot + u"aucun arc"_s);
        QCOMPARE(Words::arcsGap(113, 113), Words::arcRange(Chapter, 113, 113) + dot + u"aucun arc"_s);
        QCOMPARE(Words::arcsNoSaga(), u"Aucune saga"_s);
        QCOMPARE(Words::arcsAddNone(), u"+\u00A0Aucune saga"_s);
        QCOMPARE(Words::arcsStartAt(), u"Commencer à l’arc…"_s);
        QCOMPARE(Words::arcsEditionPick(), u"Pages et tomes de"_s);
        QCOMPARE(Words::arcsInEdition(), u"Dans cette édition"_s);
        QCOMPARE(Words::arcsMoveHint(), u"Séparateur choisi\u00A0: ↑ ↓ pour le déplacer, ou"_s);
        QVERIFY(Words::arcsNote().contains(u"séparateur"_s));
        QVERIFY(!Words::arcsNote().contains(u"va d’un arc à un autre"_s));
    }

    /// A series names two people and counts the rest, but never « et 1 autre »: the name it
    /// would hide takes no more room than the words that hide it.
    void a_series_names_two_people_and_counts_the_others()
    {
        QCOMPARE(Words::andOthers(9), u"et 9 autres"_s);
        Api::Series bare;
        QCOMPARE(Words::makers(bare, {u"Morris"_s}), u"Morris"_s);
        QCOMPARE(Words::makers(bare, {u"Morris"_s, u"René Goscinny"_s}), u"Morris, René Goscinny"_s);
        QCOMPARE(Words::makers(bare, {u"Morris"_s, u"René Goscinny"_s, u"Jul"_s}),
                 u"Morris, René Goscinny, Jul"_s);
        QStringList eleven{u"Morris"_s, u"René Goscinny"_s};
        for (int at = 0; at < 9; ++at)
            eleven << u"Scénariste %1"_s.arg(at);
        QCOMPARE(Words::makers(bare, eleven), u"Morris, René Goscinny et 9 autres"_s);
        QCOMPARE(Words::peopleTitle(u"Lucky Luke"_s), u"Les auteurs de Lucky Luke"_s);
        QCOMPARE(Words::peopleTitle(u"Elfes"_s), u"Les auteurs d’Elfes"_s);
        Api::Series bd;
        bd.medium = Api::Medium::Bd;
        QCOMPARE(Words::peopleCount(11, bd.medium), u"11 personnes\u00A0· rangées par nombre d’albums"_s);
        QCOMPARE(Words::peopleCount(4, std::nullopt), u"4 personnes\u00A0· rangées par nombre de tomes"_s);
    }

    /// A line of the description names three a line, one more than the header: four
    /// writers are four names, and only the fifth is counted. Both went through the
    /// header's two, and Lucky Luke's four writers read « René Goscinny, Jul et 2 autres ».
    void a_description_line_names_three_and_counts_the_others()
    {
        const QStringList four{u"René Goscinny"_s, u"Jul"_s, u"Bob de Groot"_s, u"Laurent Gerra"_s};
        QCOMPARE(Words::namesWithin(four, 3), u"René Goscinny, Jul, Bob de Groot, Laurent Gerra"_s);
        QCOMPARE(Words::namesWithin(four + QStringList{u"Fauche"_s}, 3),
                 u"René Goscinny, Jul, Bob de Groot et 2 autres"_s);
        QCOMPARE(Words::namesWithin(four, 2), u"René Goscinny, Jul et 2 autres"_s);
    }

    /// The two halves of a file an arc runs through — and the open one, for the last file of
    /// an edition, which has no neighbour to bound it.
    void the_stretches_inside_a_crossed_volume_are_written_open_at_the_end()
    {
        QCOMPARE(Words::chapterRange(64, 68), u"chapitres 64 à 68"_s);
        QCOMPARE(Words::fromChapter(69), u"à partir du chapitre 69"_s);
    }

    /// Four families and four lines: eleven events, and a switch that cannot answer event by
    /// event answers by family. The detail of the fourth says out loud that it crosses the
    /// other three, because a reader who is not told finds out by being surprised.
    void what_warns_is_worded_by_family()
    {
        using enum Preferences::Warns;
        QCOMPARE(Words::warns(Imports), u"Imports terminés"_s);
        QCOMPARE(Words::warns(Failures), u"Échecs"_s);
        QSet<QString> said;
        for (const Preferences::Warns which : {Imports, Scans, Downloads, Failures}) {
            QVERIFY2(!Words::warns(which).isEmpty(), qPrintable(Words::warns(which)));
            QVERIFY(!Words::warnsAbout(which).isEmpty());
            said.insert(Words::warns(which));
        }
        QCOMPARE(said.size(), 4);
        QVERIFY(Words::warnsAbout(Failures).contains(u"éteinte"_s));
    }

    /// Six zones, six words — the picture says where, and the word is what a screen reader
    /// announces and what makes the setting findable by searching for it.
    void the_six_zones_of_the_screen_are_each_named()
    {
        using enum Preferences::Corner;
        QCOMPARE(Words::corner(BottomRight), u"En bas à droite"_s);
        QCOMPARE(Words::corner(Top), u"En haut"_s);
        QSet<QString> said;
        for (const Preferences::Corner where :
             {TopLeft, Top, TopRight, BottomLeft, Bottom, BottomRight})
            said.insert(Words::corner(where));
        QCOMPARE(said.size(), 6);
    }

    /// What a bubble says, and the one thing it may offer. A bubble with nothing to propose
    /// has no button at all — an « OK » that only closes is the cross with a word on it.
    void a_bubble_names_what_happened_and_offers_at_most_one_thing()
    {
        QCOMPARE(Words::couldNotSend(u"Elfes"_s), u"Elfes n’a pas pu être envoyé"_s);
        // Nothing to name is still a sentence, rather than a dangling « n'a pas pu ».
        QVERIFY(!Words::couldNotSend(QString()).isEmpty());
        QCOMPARE(Words::bubbleOffer(Toasts::Offer::Retry), u"Réessayer"_s);
        QCOMPARE(Words::bubbleOffer(Toasts::Offer::OpenFolder), u"Ouvrir le dossier"_s);
        QVERIFY(Words::bubbleOffer(Toasts::Offer::Nothing).isEmpty());
        QCOMPARE(Words::moreBubbles(4), u"4 autres"_s);
        QCOMPARE(Words::moreBubbles(1), u"1 autre"_s);
        // Nothing waiting is nothing said, not « 0 autres ».
        QVERIFY(Words::moreBubbles(0).isEmpty());
    }

    /// Nine entries and two lists: a series is not a file, and « enregistrer une copie » of
    /// thirty volumes is not a thing. Each names what it acts on, because the menu is opened
    /// from a tile among fifty and the pointer has moved by the time it is read.
    void the_tray_and_the_refused_key_file_are_worded_whole()
    {
        QCOMPARE(Words::trayOpen(), u"Ouvrir"_s);
        QCOMPARE(Words::trayQuit(), u"Quitter"_s);
        QVERIFY(Words::readableByOthersWindows(u"C:\\clé"_s).startsWith(u"C:\\clé est accessible"_s));
    }

    void the_menu_names_what_each_entry_acts_on()
    {
        using enum Words::Command;
        QCOMPARE(Words::command(MarkSeriesRead), u"Marquer toute la série comme lue"_s);
        QCOMPARE(Words::command(MarkEntryRead), u"Marquer comme lu"_s);
        QCOMPARE(Words::command(ReimportEntry), u"Réimporter ce tome…"_s);
        QCOMPARE(Words::command(EraseSeries), u"Supprimer la série…"_s);
        QCOMPARE(Words::command(AddEditions), u"Ajouter des éditions…"_s);
        QCOMPARE(Words::addEditionsTitle(u"Bleach"_s), u"Ajouter des éditions à Bleach"_s);
        QCOMPARE(Words::unnamedEdition(), u"Édition sans nom"_s);
        QCOMPARE(Words::newEditionOf(u"Bleach"_s), u"Nouvelle édition de «\u00A0Bleach\u00A0»"_s);
        QCOMPARE(Words::renamedExample(u"a.cbz"_s, u"b.cbz"_s), u"a.cbz → b.cbz"_s);
        QCOMPARE(Words::editionNameHelp(),
                 u"Ses tomes iront dans un dossier à ce nom et seront renommés. La lecture en cours est conservée."_s);
        // The quotes hold a non-breaking space each, so a line break never parts « X » from them.
        QCOMPARE(Words::editionNameTaken(u"Originale"_s),
                 u"Ce nom est déjà celui de «\u00A0Originale\u00A0»"_s);
        // An edition is read on the shelf as « Work · Edition », and its menu says edition.
        QCOMPARE(Words::command(EraseEdition), u"Supprimer l’édition…"_s);
        QCOMPARE(Words::command(EditEdition), u"Modifier l’édition…"_s);
        // The ellipsis is the promise that something else opens, and it is the real one and
        // not three dots: three dots break across a line.
        for (const Words::Command one : {ReimportSeries, AddEditions, ReimportEntry, SaveACopy, EraseSeries,
                                         EraseEntry, EraseEdition, EditEdition}) {
            QVERIFY2(Words::command(one).endsWith(u"…"_s),
                     qPrintable(Words::command(one)));
        }
    }

    /// « Supprimer le tome… » on a chapter of a webtoon, and « tomes » over an edition of
    /// albums: a menu said the word of a volume of whatever the file was. Said in one place, by
    /// what the files are — all volumes, all chapters, albums in a BD, anything else generic.
    void a_file_is_called_by_what_it_is()
    {
        using enum Words::Command;
        using Words::Noun;
        QCOMPARE(Words::nounOf(Words::Entries::Volumes, std::nullopt), Noun::Volume);
        QCOMPARE(Words::nounOf(Words::Entries::Volumes, Api::Medium::Bd), Noun::Album);
        QCOMPARE(Words::nounOf(Words::Entries::Chapters, Api::Medium::Bd), Noun::Chapter);
        QCOMPARE(Words::nounOf(Words::Entries::Mixed, Api::Medium::Bd), Noun::Item);
        QCOMPARE(Words::nounOf(Api::Entry::Kind::Chapter, Api::Medium::Webtoon), Noun::Chapter);

        QCOMPARE(Words::command(ReimportEntry, Noun::Chapter), u"Réimporter ce chapitre…"_s);
        QCOMPARE(Words::command(EraseEntry, Noun::Chapter), u"Supprimer le chapitre…"_s);
        QCOMPARE(Words::command(EditEntry, Noun::Chapter), u"Modifier le chapitre…"_s);
        QCOMPARE(Words::command(ReimportEntry, Noun::Album), u"Réimporter cet album…"_s);
        QCOMPARE(Words::command(EraseEntry, Noun::Album), u"Supprimer l’album…"_s);
        QCOMPARE(Words::command(EditEntry, Noun::Album), u"Modifier l’album…"_s);
        // What a series says of itself does not change with the word of its files.
        QCOMPARE(Words::command(EraseSeries, Noun::Chapter), u"Supprimer la série…"_s);
        QCOMPARE(Words::command(EditEntry), u"Modifier le tome…"_s);

        QCOMPARE(Words::tab(Words::Tab::Volumes, Noun::Chapter), u"Chapitres"_s);
        QCOMPARE(Words::tab(Words::Tab::Volumes, Noun::Album), u"Albums"_s);
        QCOMPARE(Words::tab(Words::Tab::Volumes, Noun::Item), u"Éléments"_s);
        QCOMPARE(Words::volumesAxis(Noun::Chapter), u"les chapitres"_s);
        QCOMPARE(Words::volumesAxis(Noun::Album), u"les albums"_s);
        QCOMPARE(Words::noVolumeByThatName(Noun::Chapter), u"Aucun chapitre ne porte ce nom."_s);
        QCOMPARE(Words::noVolumeByThatName(Noun::Album), u"Aucun album ne porte ce nom."_s);
        QCOMPARE(Words::selectionCount(3, true, Noun::Chapter), u"3 chapitres sélectionnés"_s);
        QCOMPARE(Words::selectionCount(1, true, Noun::Album), u"1 album sélectionné"_s);
        QCOMPARE(Words::selectionCount(3, true, Noun::Item), u"3 éléments sélectionnés"_s);
        QCOMPARE(Words::selectionCount(3, false, Noun::Chapter), u"3 séries sélectionnées"_s);
        QCOMPARE(Words::eraseEntryQuestion(98, Noun::Chapter), u"Supprimer le chapitre 98 ?"_s);
        QCOMPARE(Words::eraseEntryQuestion(2, Noun::Album), u"Supprimer l’album 2 ?"_s);
        QCOMPARE(Words::reimportVolume(u"98"_s, Noun::Chapter), u"Réimporter le chapitre 98"_s);
        QCOMPARE(Words::reimportVolume(u"2"_s, Noun::Album), u"Réimporter l’album 2"_s);
        QCOMPARE(Words::reimportVolume(u"2"_s), u"Réimporter le tome 2"_s);

        // What remains of a webtoon once a chapter goes is chapters, and a whole webtoon that
        // goes takes « chapitres lus » with it — both said « tomes » over a series with none.
        QCOMPARE(Words::whatWouldRemain(119, Api::Medium::Webtoon, 98, true, std::optional<double>(99),
                                        Words::Entries::Chapters),
                 u"Il restera 119 chapitres, et le 98 rejoindra les manquants."
                 " La numérotation ne bouge pas\u00A0: le 99 reste le 99."_s);
        QCOMPARE(Words::whatAWholeEditionTakes(120, 1503238553, 4, true, 5, Noun::Chapter),
                 u"120 fichiers, 1,4 Gio. Les 4 chapitres lus et la position dans le 5ᵉ seront "
                 "oubliés avec eux."_s);
        QCOMPARE(Words::whatAWholeEditionTakes(12, 1503238553, 1, false, 1, Noun::Album),
                 u"12 fichiers, 1,4 Gio. L’album lu sera oublié avec eux."_s);
        QCOMPARE(Words::whatAWholeEditionTakes(12, 1503238553, 3, false, 1, Noun::Item),
                 u"12 fichiers, 1,4 Gio. Les 3 éléments lus seront oubliés avec eux."_s);
    }

    /// Each noun has its own whole sentence for what a deletion forgets, and the five cases of
    /// each (the place alone, one read, several read, and the last two with the place) read
    /// the same in French as the assembled pieces did. The mixed kind says « élément ».
    void what_a_deletion_forgets_is_said_whole_for_each_kind_of_entry()
    {
        for (const auto &[noun, one, many, place] : {
                 std::tuple{Words::Noun::Chapter, u"Le chapitre lu"_s, u"chapitres"_s, u"La position dans le 3ᵉ"_s},
                 std::tuple{Words::Noun::Album, u"L’album lu"_s, u"albums"_s, u"La position dans le 3ᵉ"_s},
                 std::tuple{Words::Noun::Item, u"L’élément lu"_s, u"éléments"_s, u"La position dans le 3ᵉ"_s},
                 std::tuple{Words::Noun::Volume, u"Le tome lu"_s, u"tomes"_s, u"La position dans le 3ᵉ"_s}}) {
            const QString head = Words::whatAWholeEditionTakes(2, 10, 0, false, 1) + u" "_s;
            QCOMPARE(Words::whatAWholeEditionTakes(2, 10, 0, true, 3, noun), head + place + u" sera oubliée avec eux."_s);
            QCOMPARE(Words::whatAWholeEditionTakes(2, 10, 1, false, 3, noun), head + one + u" sera oublié avec eux."_s);
            QCOMPARE(Words::whatAWholeEditionTakes(2, 10, 1, true, 3, noun),
                     head + one + u" et la position dans le 3ᵉ seront oubliés avec eux."_s);
            QCOMPARE(Words::whatAWholeEditionTakes(2, 10, 4, false, 3, noun),
                     head + u"Les 4 "_s + many + u" lus seront oubliés avec eux."_s);
            QCOMPARE(Words::whatAWholeEditionTakes(2, 10, 4, true, 3, noun),
                     head + u"Les 4 "_s + many + u" lus et la position dans le 3ᵉ seront oubliés avec eux."_s);
        }
    }

    /// What remains is one whole sentence per noun, the count inside it: a BD says albums, a
    /// series of chapters chapters, a mixture éléments, and one left says « 1 tome ».
    void what_would_remain_is_said_whole_for_each_kind_of_entry()
    {
        QCOMPARE(Words::whatWouldRemain(9, std::nullopt, 3, true, std::nullopt, Words::Entries::Mixed),
                 u"Il restera 9 éléments, et le 3 rejoindra les manquants."_s);
        QCOMPARE(Words::whatWouldRemain(1, std::nullopt, 3, false, std::nullopt, Words::Entries::Chapters),
                 u"Il restera 1 chapitre."_s);
        QCOMPARE(Words::whatWouldRemain(1, Api::Medium::Manga, 3, false, std::nullopt),
                 u"Il restera 1 tome."_s);
    }

    /// Five volumes and forty chapters of their own were counted « 5 tomes », and a scan that
    /// counted every file said « 120 tomes, 120 chapitres » over a webtoon. The count is in the
    /// generic word wherever it mixes, and « En cours » was the edit window's name for what the
    /// page calls « En parution ».
    void a_count_of_a_mixture_is_not_a_count_of_volumes()
    {
        Api::Series mixed;
        mixed.holding.ownedVolumes = 5;
        mixed.counts.entries = 45;
        QCOMPARE(Words::holdings(mixed), u"45 éléments"_s);
        QCOMPARE(Words::weights(mixed), u"45 éléments"_s);
        Api::ScanCounts counted;
        counted.editions = 6;
        counted.entries = 120;
        counted.chapters = 120;
        QCOMPARE(Words::scanCounts(counted), u"6 séries, 120 éléments, 120 chapitres"_s);

        QCOMPARE(Words::heldLabel(Words::Noun::Chapter), u"Chapitres détenus"_s);
        QCOMPARE(Words::heldLabel(Words::Noun::Album), u"Albums détenus"_s);
        QCOMPARE(Words::missingLabel(2, Words::Noun::Chapter), u"Chapitres manquants"_s);
        QCOMPARE(Words::missingVolumes({7, 9}, Words::Noun::Album), u"Albums 7, 9"_s);
        QCOMPARE(Words::peopleCount(3, std::nullopt, Words::Entries::Chapters),
                 u"3 personnes · rangées par nombre de chapitres"_s);
        QCOMPARE(Words::creditDefault(false, std::nullopt, Words::Entries::Chapters),
                 u"Pour les chapitres ne précisant pas de scénariste"_s);
        QCOMPARE(Words::editing().value(u"ongoing"_s).toString(),
                 Words::editionStatus(u"ongoing"_s));
    }

    /// A button with an empty label, a card that ended on nothing, and « fin du tome » over a
    /// chapter: what the reader says of the end follows what it is reading.
    void the_end_of_a_file_is_said_of_what_it_is()
    {
        QCOMPARE(Words::readOnNamed(u"Hors-série"_s), u"Lire «\u00A0Hors-série\u00A0»"_s);
        QCOMPARE(Words::readOnNamed(QString()), u"Lire"_s);
        QCOMPARE(Words::endingUnnumbered(Api::Entry::Kind::Volume, false), u"Terminé"_s);
        QCOMPARE(Words::endingUnnumbered(Api::Entry::Kind::Volume, true),
                 u"Terminé\u00A0· dernier tome de la série"_s);
        QCOMPARE(Words::readerVolumeEnd(u"Chap.13"_s, QString(), Words::Noun::Chapter),
                 u"Chap.13\u00A0· fin du chapitre"_s);
        QCOMPARE(Words::readerVolumeEnd(QString(), QString(), Words::Noun::Album),
                 u"fin de l’album"_s);
        QCOMPARE(Words::readerVolumePanel(Words::Noun::Chapter), u"Le chapitre"_s);
        QCOMPARE(Words::readerVolumePanel(), u"Le tome"_s);
        QCOMPARE(Words::shortcutDoes(Words::ShortcutDoes::VolumeInfo, Words::Noun::Chapter),
                 u"Les infos du chapitre"_s);
        QCOMPARE(Words::shortcutDoes(Words::ShortcutDoes::VolumeInfo), u"Les infos du tome"_s);
    }

    /// The sentence that changes with the volume, and the whole reason it is composed rather
    /// than written once.
    void a_deletion_says_what_it_leaves_behind()
    {
        // In the middle: a hole, and the numbering that does not move with it.
        const QString middle =
            Words::whatWouldRemain(28, Api::Medium::Bd, 23, true, std::optional<double>(24));
        QCOMPARE(middle, u"Il restera 28 albums, et le 23 rejoindra les manquants."
                         " La numérotation ne bouge pas : le 24 reste le 24."_s);
        // At an end: the ceiling comes down and nothing is missing that was not before.
        QCOMPARE(Words::whatWouldRemain(28, Api::Medium::Bd, 29, false, std::nullopt),
                 u"Il restera 28 albums."_s);
    }

    /// What a whole edition takes with it. A deletion that speaks only of files hides half of
    /// what it carries away.
    void a_whole_edition_says_what_goes_besides_the_files()
    {
        QCOMPARE(Words::whatAWholeEditionTakes(29, 1503238553, 4, true, 5),
                 u"29 fichiers, 1,4 Gio. Les 4 tomes lus et la position dans le 5ᵉ seront "
                 "oubliés avec eux."_s);
        // Nothing read: the files and nothing else, rather than a sentence about no readings.
        QCOMPARE(Words::whatAWholeEditionTakes(29, 1503238553, 0, false, 1),
                 u"29 fichiers, 1,4 Gio."_s);
        // One file, and French keeps its singular.
        QVERIFY(Words::whatAWholeEditionTakes(1, 4800, 0, false, 1).startsWith(u"1 fichier,"_s));
    }

    void the_words_a_deletion_uses_are_the_ones_it_means()
    {
        QCOMPARE(Words::eraseEntryQuestion(23), u"Supprimer le tome 23 ?"_s);
        QCOMPARE(Words::reimportHolds(42), u"Série · 42 tomes dans la bibliothèque"_s);
        QCOMPARE(Words::reimportHolds(1), u"Série · 1 tome dans la bibliothèque"_s);
        QCOMPARE(Words::eraseSeriesQuestion(u"Elfes"_s),
                 u"Supprimer « Elfes » ?"_s);
        QCOMPARE(Words::whatGoes(u"La Dryade"_s, 54, 48000000),
                 u"La Dryade — 54 pages, 45,8 Mio"_s);
        // A volume with no title of its own says what it weighs, not a dash leading nowhere.
        QCOMPARE(Words::whatGoes(QString(), 54, 48000000), u"54 pages, 45,8 Mio"_s);
        QCOMPARE(Words::whichFile(u"Tome 23.cbz"_s), u"Fichier : Tome 23.cbz"_s);
        QCOMPARE(Words::typeToConfirm(u"Supprimer"_s),
                 u"Tapez « Supprimer » pour confirmer"_s);
        QVERIFY(Words::noTrash(true).contains(u"les ramènera pas"_s));
        QVERIFY(Words::noTrash(false).contains(u"le ramènera pas"_s));
        QCOMPARE(Words::wouldNotGo({u"Tome 4.cbz"_s}),
                 u"Un fichier n’a pas pu être supprimé : Tome 4.cbz"_s);
        QCOMPARE(Words::wouldNotGo({u"Tome 4.cbz"_s, u"Tome 9.cbz"_s}),
                 u"2 fichiers n’ont pas pu être supprimés : Tome 4.cbz, Tome 9.cbz"_s);
        // Nothing refused is nothing said, not « 0 fichiers ».
        QVERIFY(Words::wouldNotGo({}).isEmpty());
        QCOMPARE(Words::couldNotWrite(u"/home/quelqu'un/Tome 5.cbz"_s),
                 u"Tome 5.cbz n’a pas pu être écrit."_s);
    }

    /// The two blocks of the last tab, titled apart because they are not the same intention.
    void the_last_tab_titles_its_two_blocks_apart()
    {
        QCOMPARE(Words::sameWorkOtherwise(), u"La même œuvre, autrement"_s);
        QCOMPARE(Words::inTheUniverse(), u"Dans l’univers"_s);
        QCOMPARE(Words::outsideTheOrder(), u"Hors parcours"_s);
        QCOMPARE(Words::seriesCount(1), u"1 série"_s);
        QCOMPARE(Words::seriesCount(4), u"4 séries"_s);
        // Nothing to count is no line, rather than « 0 série » under a heading that is not
        // drawn either.
        QVERIFY(Words::seriesCount(0).isEmpty());
    }

    /// The name of the universe, and how many others it holds — the count drops with its
    /// separator when a walk is being drawn, because the walk counts its own steps.
    void the_universe_line_counts_the_others_and_never_itself()
    {
        QCOMPARE(Words::universeLine(u"Terres d'Arran"_s, 3), u"Terres d'Arran · 3 autres"_s);
        QCOMPARE(Words::universeLine(u"Terres d'Arran"_s, 1), u"Terres d'Arran · 1 autre"_s);
        QCOMPARE(Words::universeLine(u"Terres d'Arran"_s, 0), u"Terres d'Arran"_s);
        QVERIFY(Words::universeLine(QString(), 3).isEmpty());
    }

    /// « ici » goes on the tile's own grey line: a tile has one, and a mark floating over a
    /// cover would have to be placed again at every size.
    void the_tile_being_read_says_so_on_the_line_it_already_has()
    {
        QCOMPARE(Words::hereToo(u"29 albums"_s), u"29 albums · ici"_s);
        // A step covering a whole work of an edition nobody holds has no count to carry, and
        // « ici » still has to be said.
        QCOMPARE(Words::hereToo(QString()), u"ici"_s);
    }

    void a_number_is_written_the_way_french_writes_it()
    {
        // A 3.5 is a side story, and « Tome 3.5 » is English.
        QCOMPARE(Words::number(3.5), u"3,5"_s);
        QCOMPARE(Words::number(12.0), u"12"_s);
        QCOMPARE(Words::number(-1), u"-1"_s);
    }

    void the_three_reading_directions_and_the_two_colours()
    {
        QCOMPARE(Words::readingDirection(Api::ReadingDirection::LeftToRight),
                 u"Gauche à droite"_s);
        QCOMPARE(Words::readingDirection(Api::ReadingDirection::RightToLeft),
                 u"Droite à gauche"_s);
        QCOMPARE(Words::readingDirection(Api::ReadingDirection::Vertical), u"Verticale"_s);
        // Positive on both sides: « pas en couleur » is a double negative nobody reads twice.
        QCOMPARE(Words::colour(true), u"Couleur"_s);
        QCOMPARE(Words::colour(false), u"Noir et blanc"_s);
    }

    /// Never below two: there is nothing to choose between when a work has one edition.
    void the_switcher_says_nothing_below_two_editions()
    {
        QVERIFY(Words::editions(0).isEmpty());
        QVERIFY(Words::editions(1).isEmpty());
        QCOMPARE(Words::editions(2), u"2 éditions"_s);
        QVERIFY(Words::arcs(0).isEmpty());
        QCOMPARE(Words::arcs(1), u"1 arc"_s);
        QCOMPARE(Words::arcs(5), u"5 arcs"_s);
    }

    /// From two. A finished series would otherwise carry « ×1 » on every line for no news.
    void how_often_a_volume_was_finished_is_said_from_two()
    {
        QVERIFY(Words::timesFinished(0).isEmpty());
        QVERIFY(Words::timesFinished(1).isEmpty());
        QCOMPARE(Words::timesFinished(6), u"×6"_s);
    }

    /// The label agrees and the value enumerates — commas to the end and no « et », because
    /// this is a list of identifiers and not a sentence.
    void the_missing_volumes_agree_and_enumerate()
    {
        QCOMPARE(Words::missingLabel(1), u"Manquant"_s);
        QCOMPARE(Words::missingLabel(4), u"Manquants"_s);
        QVERIFY(Words::missingVolumes({}).isEmpty());
        QCOMPARE(Words::missingVolumes({7}), u"Tome 7"_s);
        QCOMPARE(Words::missingVolumes({7, 9, 12, 18}), u"Tomes 7, 9, 12, 18"_s);
    }

    void what_a_library_holds_of_an_edition_is_said_out_of_what_it_runs_to()
    {
        QCOMPARE(Words::heldOutOf(29, 30), u"29 sur 30"_s);
        // Nothing declared is nothing to be out of.
        QCOMPARE(Words::heldOutOf(29, 0), u"29"_s);
    }

    /// The ordinal is worth the trouble: « le 5 en cours » reads as a quantity.
    void how_many_are_read_says_whether_one_is_open()
    {
        QCOMPARE(Words::readEntries(4, false, 5), u"4"_s);
        QCOMPARE(Words::readEntries(4, true, 5), u"4 · le 5ᵉ en cours"_s);
        QCOMPARE(Words::readEntries(0, true, 1), u"0 · le 1ᵉʳ en cours"_s);
    }

    void the_page_has_words_for_what_it_has_none_of()
    {
        QCOMPARE(Words::neverRead(), u"Non lu"_s);
        QCOMPARE(Words::inThisLibrary(), u"Dans cette bibliothèque"_s);
        QCOMPARE(Words::volumesAxis(), u"les tomes"_s);
        QVERIFY(Words::noVolumeByThatName().endsWith(u"."_s));
    }

    /// A BD comes in albums. That is the shelf's whole reason for reading the medium.
    void a_bd_comes_in_albums_and_everything_else_in_volumes()
    {
        QCOMPARE(Words::volumes(21, Api::Medium::Manga), u"21 tomes"_s);
        QCOMPARE(Words::volumes(7, Api::Medium::Bd), u"7 albums"_s);
        QCOMPARE(Words::volumes(11, Api::Medium::Comics), u"11 tomes"_s);
        QCOMPARE(Words::volumes(8, std::nullopt), u"8 tomes"_s);
    }

    /// French keeps the singular at zero as well as at one, which English does not.
    void zero_and_one_are_both_singular()
    {
        QCOMPARE(Words::volumes(1, Api::Medium::Manga), u"1 tome"_s);
        QCOMPARE(Words::volumes(0, Api::Medium::Manga), u"0 tome"_s);
        QCOMPARE(Words::volumes(1, Api::Medium::Bd), u"1 album"_s);
        QCOMPARE(Words::volumes(2, Api::Medium::Manga), u"2 tomes"_s);
    }

    /// « BD », never « Bd ». An acronym is why none of this can be a capitalise-the-first
    /// -letter helper run over the contract's spelling.
    void an_acronym_keeps_its_case()
    {
        QCOMPARE(Words::medium(Api::Medium::Bd), u"BD"_s);
        QCOMPARE(Words::medium(Api::Medium::Manga), u"Manga"_s);
        QCOMPARE(Words::medium(Api::Medium::Comics), u"Comics"_s);
    }

    /// One capital, at the start. « Non Lues » is the habit that arrives with every interface
    /// copied from an American one.
    void a_label_carries_exactly_one_capital()
    {
        for (const QString &label : {Words::readStatus(Api::ReadStatus::Unread),
                                     Words::readStatus(Api::ReadStatus::InProgress),
                                     Words::readStatus(Api::ReadStatus::Read)}) {
            QVERIFY2(!label.isEmpty(), "a status with no wording");
            QVERIFY2(label.at(0).isUpper(), qPrintable(label));
            const QString rest = label.mid(1);
            QVERIFY2(rest == rest.toLower(), qPrintable(label));
        }
        QCOMPARE(Words::readStatus(Api::ReadStatus::Unread), u"Non lues"_s);
    }

    /// The one that cannot be seen anywhere but on screen, and only once the line breaks.
    void a_colon_is_preceded_by_a_space_that_will_not_break()
    {
        const QString sorted = Words::labelled(u"Trier"_s, u"Nom"_s);
        QCOMPARE(sorted, u"Trier : Nom"_s);
        QVERIFY2(!sorted.contains(u" :"_s), "a breaking space before the colon");
        QVERIFY(sorted.contains(Words::Nbsp));
    }

    void the_band_reads_its_three_facts_in_order()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 12.0, 47, 190, u"Chapitre 98"_s),
                 u"Tome 12 · Page 47/190 · Chapitre 98"_s);
    }

    /// The language read through on 24/10/2026, one defect each: the agreement of what a
    /// deletion carries away, the zero and the one that took a plural, a wait that was « 1
    /// secondes » or no number at all, and a destination with no article.
    void a_sentence_agrees_with_what_it_counts()
    {
        const QString lost = u"Le tome lu sera oublié avec eux."_s;
        QVERIFY2(Words::whatAWholeEditionTakes(2, 10, 1, false, 0).endsWith(lost),
                 qPrintable(Words::whatAWholeEditionTakes(2, 10, 1, false, 0)));
        QVERIFY(Words::whatAWholeEditionTakes(2, 10, 0, true, 3)
                    .endsWith(u"La position dans le 3ᵉ sera oubliée avec eux."_s));
        QVERIFY(Words::whatAWholeEditionTakes(2, 10, 3, false, 0)
                    .endsWith(u"Les 3 tomes lus seront oubliés avec eux."_s));
        QVERIFY(Words::whatAWholeEditionTakes(2, 10, 1, true, 3)
                    .endsWith(u"Le tome lu et la position dans le 3ᵉ seront oubliés avec eux."_s));

        QCOMPARE(Words::libraryHolds(0), u"Aucune série"_s);
        QVERIFY(Words::waitingBeforeAsking(1).contains(u"1 seconde "_s));
        QVERIFY(Words::waitingBeforeAsking(12).contains(u"12 secondes"_s));
        QVERIFY(Words::tooManyTries(u"1"_s).contains(u"Attendez 1 seconde."_s));
        QVERIFY(Words::tooManyWrongKeys(u"30"_s).contains(u"Attendez 30 secondes."_s));
        QVERIFY(Words::tooManyWrongKeys(QString()).contains(u"Attendez un instant."_s));
        QCOMPARE(Words::profileNote(Api::Kind::Restricted, 1), u"Jusqu’à 1 an"_s);
        QCOMPARE(Words::profileNote(Api::Kind::Restricted, 12), u"Jusqu’à 12 ans"_s);
        QCOMPARE(Words::quotedAxis(u"Auteur"_s), u"«\u00A0Auteur\u00A0»"_s);
    }

    /// The reader's shortcuts card, as approved on 22/10/2026 — every line and
    /// every key worded here, and the house typography held: « 100 % » keeps its sign on its
    /// figure, « l’on » takes the curly apostrophe.
    void the_shortcuts_card_is_worded_as_approved()
    {
        using enum Words::ShortcutDoes;
        QCOMPARE(Words::readerShortcuts(), u"Raccourcis"_s);
        QCOMPARE(Words::shortcutGroup(Words::ShortcutGroup::Navigate), u"Naviguer"_s);
        QCOMPARE(Words::shortcutGroup(Words::ShortcutGroup::Display), u"Affichage"_s);
        QCOMPARE(Words::shortcutGroup(Words::ShortcutGroup::Zoom), u"Zoom"_s);
        QCOMPARE(Words::shortcutGroup(Words::ShortcutGroup::Leave), u"Quitter"_s);
        QCOMPARE(Words::shortcutDoes(TurnByArrow), u"Page précédente, suivante"_s);
        QCOMPARE(Words::shortcutDoes(TurnBySpace), u"Page suivante, précédente"_s);
        QCOMPARE(Words::shortcutDoes(ToTheEnds), u"Première, dernière page"_s);
        // A strip is scrolled, not turned.
        QCOMPARE(Words::shortcutDoes(ScrollByArrow), u"Défiler"_s);
        QCOMPARE(Words::shortcutDoes(ScrollBySpace), u"Descendre, remonter d’un écran"_s);
        QCOMPARE(Words::shortcutDoes(ToTheEndsOfChapter), u"Début, fin du chapitre"_s);
        QCOMPARE(Words::shortcutDoes(AutoRead), u"Lecture automatique"_s);
        QCOMPARE(Words::keyName(Words::KeyName::A), u"A"_s);
        QCOMPARE(Words::keyName(Words::KeyName::Home), u"Début"_s);
        QCOMPARE(Words::keyName(Words::KeyName::End), u"Fin"_s);
        // In a book read right to left ← goes on: the arrows' lines read the other way round.
        QCOMPARE(Words::shortcutDoes(TurnByArrowRightToLeft), u"Page suivante, précédente"_s);
        QCOMPARE(Words::shortcutDoes(ToTheEndsRightToLeft), u"Dernière, première page"_s);
        QCOMPARE(Words::shortcutDoes(BackAPage), u"Page précédente"_s);
        QCOMPARE(Words::shortcutDoes(FullScreen), u"Plein écran"_s);
        QCOMPARE(Words::shortcutDoes(VolumeInfo), u"Les infos du tome"_s);
        QCOMPARE(Words::shortcutDoes(ReaderSettings), u"Les réglages de lecture"_s);
        QCOMPARE(Words::keyName(Words::KeyName::S), u"S"_s);
        QCOMPARE(Words::shortcutDoes(TheseShortcuts), u"Ces raccourcis"_s);
        QCOMPARE(Words::shortcutDoes(ZoomByKey), u"Zoomer, dézoomer"_s);
        QCOMPARE(Words::shortcutDoes(BackToWhole), u"Revenir à 100\u202F%"_s);
        QCOMPARE(Words::shortcutDoes(ZoomByWheel), u"Zoomer à la molette, autour du curseur"_s);
        QCOMPARE(Words::shortcutDoes(ZoomWhereAimed), u"Zoomer là où l’on vise"_s);
        QCOMPARE(Words::shortcutDoes(Pinch), u"Pincer au pavé tactile"_s);
        QCOMPARE(Words::shortcutDoes(CloseWhatIsOpen), u"Fermer ce qui est ouvert"_s);
        QCOMPARE(Words::shortcutDoes(BackToSeries), u"Revenir à la série"_s);
        QCOMPARE(Words::shortcutDoes(CloseReader), u"Fermer le lecteur"_s);
        QCOMPARE(Words::keyName(Words::KeyName::Space), u"Espace"_s);
        QCOMPARE(Words::keyName(Words::KeyName::Shift), u"Maj"_s);
        QCOMPARE(Words::keyName(Words::KeyName::Escape), u"Échap"_s);
        QCOMPARE(Words::shortcutOr(), u"ou"_s);
        QCOMPARE(Words::doubleClick(), u"double-clic"_s);
    }

    /// A chapter is its label, a non-breaking space, a colon and its title — « Level.01 :
    /// Nom » — wherever it is named. The request of 23/10/2026: every screen said
    /// « #13 », when the data says how a chapter is to be called.
    void a_chapter_is_named_by_its_label_and_its_title()
    {
        const QChar n = Words::Nbsp;
        QCOMPARE(Words::chapterName(u"Level.01"_s, u"Nom"_s), u"Level.01"_s + n + u": Nom"_s);
        QCOMPARE(Words::chapterName(u"Chap.\u00A013"_s, u"Le réveil"_s),
                 u"Chap.\u00A013\u00A0: Le réveil"_s);
        // No title: the label alone. A title that is the label again: the label, once.
        QCOMPARE(Words::chapterName(u"Chap. 13"_s, QString()), u"Chap. 13"_s);
        QCOMPARE(Words::chapterName(u"Chap. 13"_s, u" chap. 13 "_s), u"Chap. 13"_s);
        // An empty label is a file asking for the title alone.
        QCOMPARE(Words::chapterName(QString(), u"Épilogue"_s), u"Épilogue"_s);
        QCOMPARE(Words::chapterName(QString(), QString()), QString());
    }

    /// The band says a chapter as the server named it and does not rewrite it: it once made
    /// « Chapitre 13 » of « #13 » on its own, and was then the one screen naming a chapter
    /// differently from the reader.
    void the_band_names_a_chapter_as_the_server_did()
    {
        for (const QString &label : {u"#13"_s, u"Chap.13 : Assaut"_s, u"Prologue"_s,
                                     u"Level.01\u00A0: Nom"_s, u"Chapitre 13 bis"_s}) {
            QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 2.0, std::nullopt, 0, label),
                     u"Tome 2 · "_s + label);
        }
    }

    /// « Non lues 12 » — the count belongs to the pill, and the pill is one string.
    void a_pill_carries_its_count()
    {
        QCOMPARE(Words::pill(Words::readStatus(Api::ReadStatus::Unread), 12),
                 u"Non lues 12"_s);
        QCOMPARE(Words::pill(Words::medium(Api::Medium::Bd), 12), u"BD 12"_s);
        // A count of zero is still a count: the server does not offer a value nothing
        // matches, so this can only arrive from a client that made one up.
        QCOMPARE(Words::pill(u"Comics"_s, 0), u"Comics 0"_s);
    }

    /// « Trier : Nom », with the space that will not break before the colon — and the four
    /// orders the bar offers, worded here and nowhere else.
    void the_bar_names_the_order_in_full()
    {
        QCOMPARE(Words::sortOrder(Api::Sort::Name), u"Nom"_s);
        // "Ajout" and not "Ajout récent": the direction is now said beside the criterion, and
        // a criterion that carries one of them in its name contradicts the other half.
        QCOMPARE(Words::sortOrder(Api::Sort::Added), u"Ajout"_s);
        QCOMPARE(Words::sortOrder(Api::Sort::Read), u"Dernière lecture"_s);
        QCOMPARE(Words::sortOrder(Api::Sort::Volumes), u"Nombre d’éléments"_s);
        QCOMPARE(Words::labelled(u"Trier"_s, Words::sortOrder(Api::Sort::Name)),
                 u"Trier"_s + Words::Nbsp + u": Nom"_s);
    }

    /// What the settings screen says. Written here and nowhere else, for the reason this
    /// file exists: a string spelled in a screen is a string no test ever reads.
    void the_settings_screen_says_where_the_key_came_from()
    {
        // A reader does not have a server, they have a library that answers or does not.
        QCOMPARE(Words::theServer(), u"Connexion"_s);
        QCOMPARE(Words::connected(true), u"Bibliothèque connectée"_s);
        QCOMPARE(Words::connected(false), u"Pas de connexion"_s);
        QCOMPARE(Words::appearanceChoice(Words::Looks::System), u"Système"_s);
        QCOMPARE(Words::appearanceChoice(Words::Looks::Light), u"Clair"_s);
        QCOMPARE(Words::appearanceChoice(Words::Looks::Dark), u"Sombre"_s);
        // Named after where it goes, not after itself: a tooltip repeating the arrow it
        // sits on says nothing the arrow did not.
        QCOMPARE(Words::backTo(Navigation::Destination::Shelf), u"Retour à l’étagère"_s);
        QCOMPARE(Words::backTo(Navigation::Destination::Settings), u"Retour aux réglages"_s);
        QCOMPARE(Words::backTo({}), u"Retour"_s);

        using enum Words::KeyFrom;
        QCOMPARE(Words::keyStorage(Environment), u"Dans l’environnement"_s);
        QCOMPARE(Words::keyStorage(Keyring), u"Dans le trousseau de la session"_s);
        QCOMPARE(Words::keyStorage(ProtectedFile), u"Dans un fichier protégé"_s);
        // Not "no key": the key may be there and its origin unknown, and the screen must
        // not accuse a working setup of being broken.
        QCOMPARE(Words::keyStorage(Unknown), u"Introuvable"_s);
    }

    void the_settings_screen_says_where_the_scan_is()
    {
        using enum Words::Scanning;
        QCOMPARE(Words::scanState(Running), u"En cours…"_s);
        QCOMPARE(Words::scanState(Done), u"Terminé"_s);
        QCOMPARE(Words::scanState(Idle), u"À l’arrêt"_s);
        // A state the server grew and this client was not taught is said, not guessed at.
        QVERIFY(!Words::scanState(Other).isEmpty());
        QVERIFY(Words::scanState(Other) != Words::scanState(Idle));

        // Never run is not a failure, and an empty line would read as a missing answer.
        QCOMPARE(Words::lastScan(0), u"Jamais lancé"_s);
        QVERIFY(Words::lastScan(1788463365455LL).startsWith(u"Dernier scan"_s));
        // Under « En cours… », when it began — and nothing rather than a guess without it.
        QVERIFY(Words::scanStarted(1788463365455LL).startsWith(u"Commencé"_s));
        QVERIFY(Words::scanStarted(0).isEmpty());
    }

    /// Absolute and never « il y a trois heures »: the question asked of a scan is whether
    /// it ran since you changed something, and only a date answers that.
    void a_moment_is_a_date_and_not_a_distance()
    {
        // 3 May 2026, 12:02:45 UTC — read back in this machine's own zone, so the day is
        // asserted and the hour is not.
        const QString said = Words::moment(1777809765000LL);
        QVERIFY2(said.contains(u"2026"_s), qPrintable(said));
        QVERIFY2(said.contains(u"mai"_s), qPrintable(said));
        QVERIFY2(!said.contains(u"May"_s), qPrintable(said));

        // No scan has a date of zero; an empty string is what an absent one looks like.
        QCOMPARE(Words::moment(0), QString());
        QCOMPARE(Words::moment(-1), QString());
    }

    void the_settings_screen_counts_what_the_server_holds()
    {
        QCOMPARE(Words::libraryHolds(0), u"Aucune série"_s);
        QCOMPARE(Words::libraryHolds(1), u"1 série"_s);
        QCOMPARE(Words::libraryHolds(6), u"6 séries"_s);
        QCOMPARE(Words::apiVersion(1, 1), u"API 1 · format 1"_s);
        // A server that answers and one with no address at all are different troubles, and
        // the screen says which.
        QVERIFY(Words::answering(true) != Words::answering(false));
        QVERIFY(Words::sharedFolder(true) != Words::sharedFolder(false));
    }

    /// The eight axes a library can be narrowed by. The contract's spelling goes in, because
    /// that is what the server answers with and what goes back on the wire.
    void the_panel_names_every_axis_it_offers()
    {
        QCOMPARE(Words::axis(u"read"_s), u"Lecture"_s);
        QCOMPARE(Words::axis(u"medium"_s), u"Type"_s);
        QCOMPARE(Words::axis(u"universe"_s), u"Univers"_s);
        QCOMPARE(Words::axis(u"genre"_s), u"Genre"_s);
        QCOMPARE(Words::axis(u"author"_s), u"Auteur"_s);
        QCOMPARE(Words::axis(u"publisher"_s), u"Éditeur"_s);
        QCOMPARE(Words::axis(u"language"_s), u"Langue"_s);
        QCOMPARE(Words::axis(u"status"_s), u"Statut"_s);

        // An axis this client has no word for is not drawn rather than drawn nameless: the
        // server may grow a ninth before this client is taught it.
        QCOMPARE(Words::axis(u"colour"_s), QString());
    }

    /// Whether the work is still being published, which is not whether you have read it.
    /// « En cours » under two headings would be one word doing two jobs.
    void a_work_still_being_published_is_not_a_work_you_are_partway_through()
    {
        QCOMPARE(Words::editionStatus(u"ongoing"_s), u"En parution"_s);
        QCOMPARE(Words::editionStatus(u"completed"_s), u"Terminée"_s);
        QVERIFY(Words::editionStatus(u"ongoing"_s) != Words::readStatus(Api::ReadStatus::InProgress));

        // A word this client has not been taught is shown as it stands: the reader can still
        // choose it, and it is their own library saying it.
        QCOMPARE(Words::editionStatus(u"paused"_s), u"paused"_s);
        QCOMPARE(Words::editionStatus(u"hiatus"_s), u"En pause"_s);
        QCOMPARE(Words::editionStatus(u"cancelled"_s), u"Abandonnée"_s);
    }

    /// A volume's title that only repeats its name is not said twice, whatever the zeros.
    void a_title_that_repeats_the_name_is_left_out()
    {
        const QString name = u"Tome"_s + Words::Nbsp + u"1"_s;
        QCOMPARE(Words::titled(name, u"Tome 1"_s), name);
        QCOMPARE(Words::titled(name, u"tome 01"_s), name);
        QCOMPARE(Words::titled(name, u"Son Gokû"_s), name + Words::Nbsp + u"· Son Gokû"_s);
        QCOMPARE(Words::fieldLabel(u"chapterLabel"_s, Manifest::Level::Work),
                 u"Nom des chapitres"_s);
    }

    /// The library holding part of a drop is said by the series' name, and a card is said read
    /// the way the legend names it.
    void a_drop_held_in_part_is_said_by_name()
    {
        QCOMPARE(Words::heldNamed(u"Blue Period"_s, 12, 14),
                 u"Blue Period existe déjà dans la bibliothèque\u00A0: 12 tomes sur 14. "
                 u"Cet apport sera traité comme un réimport."_s);
        QCOMPARE(Words::readHow(0), u"Complet"_s);
        QCOMPARE(Words::readHow(1), u"ComicInfo"_s);
        QCOMPARE(Words::readHow(3), u"Nu"_s);
    }

    /// What the choosing step counts with: the word in front of the count goes before the count
    /// does, a walk that did not hash says « Lecture » and never « Vérification », and the
    /// line under the zone agrees « 0 tome » and « 1 tome » as the rest of the window does.
    void the_counts_of_the_choosing_step_are_said_as_drawn()
    {
        QCOMPARE(Words::lineCounting(true, 6, 14, false), u"Vérification · 6 / 14"_s);
        QCOMPARE(Words::lineCounting(true, 6, 14, true), u"6 / 14"_s);
        QCOMPARE(Words::lineCounting(false, 6, 14, false), u"Lecture · 6 / 14"_s);
        // Before the folder has said how many it holds: the word alone, nothing to count.
        QCOMPARE(Words::lineCounting(true, 0, 0, false), u"Vérification"_s);
        QCOMPARE(Words::lineCounting(true, 0, 0, true), QString());
        QCOMPARE(Words::lineChecked(true, 14, false), u"Vérifié · 14 / 14"_s);
        QCOMPARE(Words::lineChecked(false, 14, false), u"Lu · 14 / 14"_s);
        QCOMPARE(Words::lineChecked(true, 14, true), u"14 / 14"_s);
        QCOMPARE(Words::lineCheckedFileOnly(false), u"Fichier vérifié, pages non vérifiées"_s);
        QCOMPARE(Words::lineCheckedFileOnly(true), u"Pages non vérifiées"_s);

        QCOMPARE(Words::checkingAll(true, 37, 120),
                 u"Vérification\u00A0: 37 tomes sur 120"_s);
        QCOMPARE(Words::checkingAll(false, 1, 120), u"Lecture\u00A0: 1 tome sur 120"_s);
        QCOMPARE(Words::checkingAll(true, 0, 3), u"Vérification\u00A0: 0 tome sur 3"_s);
        QCOMPARE(Words::readingAll(2, 5), u"Lecture en cours\u00A0: 2 séries sur 5"_s);
        QCOMPARE(Words::readyAll(5), u"Prêt\u00A0: 5 séries à importer"_s);
        QCOMPARE(Words::readyAll(1), u"Prêt\u00A0: 1 série à importer"_s);
        QCOMPARE(Words::decidingAll(2), u"À vous de dire\u00A0: 2 séries"_s);
        QCOMPARE(Words::startWaits(), u"Suivant s’active à la fin"_s);
    }

    /// The one line under the zone says what the whole drop is doing, and each state of it has
    /// its own words: the series before any volume is counted, then the volumes, then the wait
    /// for the server, then what is left to answer, then ready.
    void the_line_under_the_zone_says_what_the_whole_drop_is_doing()
    {
        QCOMPARE(Words::dropProgress({1, 4, 1, 0, 0, true, 0, 5}), Words::readingAll(1, 5));
        QCOMPARE(Words::dropProgress({1, 4, 1, 37, 120, true, 0, 5}),
                 Words::checkingAll(true, 37, 120));
        QCOMPARE(Words::dropProgress({1, 4, 1, 37, 120, false, 0, 5}),
                 Words::checkingAll(false, 37, 120));
        QCOMPARE(Words::dropProgress({5, 0, 2, 120, 120, true, 0, 5}), Words::announcing());
        QCOMPARE(Words::dropProgress({5, 0, 0, 120, 120, true, 2, 5}), Words::decidingAll(2));
        QCOMPARE(Words::dropProgress({5, 0, 0, 120, 120, true, 0, 5}), Words::readyAll(5));
    }

    void a_language_tag_becomes_a_word_for_it()
    {
        QCOMPARE(Words::language(u"fr"_s), u"Français"_s);
        QCOMPARE(Words::language(u"ja"_s), u"日本語"_s);
        // Not a tag anybody speaks: shown as it stands rather than filed under whatever the
        // system happens to answer, which would put every foreign edition under « Français ».
        QCOMPARE(Words::language(u"zzz"_s), u"zzz"_s);
        QCOMPARE(Words::language(QString()), QString());
    }

    /// The order and the way it runs, in the one string the bar shows and the menu repeats on
    /// the criterion in force — which is what makes the second click on it have a target.
    void the_order_says_which_way_it_runs()
    {
        QCOMPARE(Words::sortValue(Api::Sort::Name, false), u"Nom · A → Z"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Name, true), u"Nom · Z → A"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Added, false), u"Ajout · récent → ancien"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Added, true), u"Ajout · ancien → récent"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Read, false), u"Lecture · récente → ancienne"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Read, true), u"Lecture · ancienne → récente"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Volumes, false), u"Éléments · plus → moins"_s);
        QCOMPARE(Words::sortValue(Api::Sort::Volumes, true), u"Éléments · moins → plus"_s);

        // Every one of the eight is a sentence, never an empty string from a value the
        // enumeration grew and this file was not told about.
        using enum Api::Sort;
        for (const Api::Sort order : {Name, Added, Volumes, Read}) {
            for (const bool reversed : {false, true})
                QVERIFY2(!Words::sortValue(order, reversed).isEmpty(), "un tri sans mots");
        }
    }

    /// What a search says about what it found, and about what it did not. Written here rather
    /// than where they are shown, for the reason this whole file exists: a string spelled in a
    /// screen is a string no test ever reads.
    void a_search_says_what_it_found()
    {
        QCOMPARE(Words::overview(), u"Aperçu"_s);
        QCOMPARE(Words::series(6), u"Séries · 6"_s);
        QCOMPARE(Words::files(17), u"Fichiers · 17"_s);
        QCOMPARE(Words::files(1), u"Fichiers · 1"_s);

        QCOMPARE(Words::seeAllSeries(6), u"Voir les 6 séries"_s);
        QCOMPARE(Words::seeAllSeries(1), u"Voir la série"_s);
        QCOMPARE(Words::seeAllFiles(60), u"Voir les 60 fichiers"_s);
        QCOMPARE(Words::seeAllFiles(1), u"Voir le fichier"_s);

        // One is not "les 1 autres".
        QCOMPARE(Words::seeTheOthers(12), u"Voir les 12 autres"_s);
        QCOMPARE(Words::seeTheOthers(1), u"Voir l’autre"_s);

        // A guess is asked, not stated — and French puts a space before the mark.
        QCOMPARE(Words::didYouMean(u"Tsugumi Ōba"_s),
                 u"Vouliez-vous dire Tsugumi Ōba"_s + Words::Nbsp + u"?"_s);
        QVERIFY(Words::didYouMean(u"x"_s).contains(Words::Nbsp));

        QCOMPARE(Words::noSeriesByThatName(), u"Aucune série ne porte ce nom."_s);
        // A search that found nothing says so in a sentence, and says what to try instead.
        QCOMPARE(Words::nothingFound(),
                 u"Rien dans cette bibliothèque ne répond à cette recherche. Essayez un autre "
                 u"mot, ou le nom d’un auteur."_s);
        // An empty shelf is a sentence, and not the same one when the filters emptied it.
        QCOMPARE(Words::emptyShelfHeadline(), u"Votre étagère est vide"_s);
        QVERIFY(Words::emptyShelf().endsWith(u"."_s));
        QVERIFY(Words::emptyShelf() != Words::nothingLeft());
        QCOMPARE(Words::nothingLeftHeadline(), u"Aucune série ne correspond"_s);
        QCOMPARE(Words::shelfTroubleHeadline(), u"L’étagère n’a pas pu s’afficher"_s);
        QVERIFY(Words::searchHint().endsWith(u"…"_s));
        QVERIFY2(!Words::searchHint().contains(u"..."_s), "three dots are not an ellipsis");
        QCOMPARE(Words::filter(), u"Filtrer"_s);
        QCOMPARE(Words::clearTheSearch(), u"Effacer la recherche"_s);
    }

    void a_file_says_which_volume_contains_it()
    {
        Api::Hit chapter;
        chapter.kind = Api::Hit::Kind::Chapter;
        chapter.label = u"Assaut"_s;
        chapter.seriesName = u"Parasite · Édition Deluxe"_s;
        chapter.entryKind = Api::UpNext::Kind::Volume;
        chapter.entryNumber = 8.0;
        chapter.entryTitle = u"Invasion"_s;
        chapter.entryPageCount = 190;
        QCOMPARE(Words::fileContext(chapter),
                 u"Parasite · Édition Deluxe · Tome 8 · Invasion · 190 pages"_s);

        Api::Hit volume;
        volume.kind = Api::Hit::Kind::Entry;
        volume.label = u"Tome 1"_s;
        volume.seriesName = u"Death Note · Black Edition"_s;
        volume.entryNumber = 1.0;
        volume.entryPageCount = 1;
        QCOMPARE(Words::fileContext(volume), u"Death Note · Black Edition · 1 page"_s);

        // A volume nobody titled carries its own label as its title. Said once: the line
        // read « Parasite Reversi · Tome 2 · Tome 2 · 187 pages » on a real library.
        Api::Hit untitled;
        untitled.kind = Api::Hit::Kind::Chapter;
        untitled.label = u"Amour d’été, premier émoi"_s;
        untitled.seriesName = u"Parasite Reversi"_s;
        untitled.entryKind = Api::UpNext::Kind::Volume;
        untitled.entryNumber = 2.0;
        untitled.entryTitle = u"Tome 2"_s;
        untitled.entryPageCount = 187;
        QCOMPARE(Words::fileContext(untitled),
                 u"Parasite Reversi · Tome 2 · 187 pages"_s);
    }

    /// A chapter found by a search is named as the reader names it, not by what was searched:
    /// its title, or « #13 » when the file gave it nothing else.
    void a_chapter_hit_is_named_as_the_reader_names_it()
    {
        Api::Hit chapter;
        chapter.kind = Api::Hit::Kind::Chapter;
        chapter.label = u"#13 : Le réveil"_s;
        chapter.chapterLabel = u"Chap.\u00A013"_s;
        chapter.chapterTitle = u"Le réveil"_s;
        QCOMPARE(Words::hitName(chapter), u"Chap.\u00A013\u00A0: Le réveil"_s);

        // From a server that does not say how, what was searched is all there is.
        chapter.chapterLabel.reset();
        QCOMPARE(Words::hitName(chapter), u"#13 : Le réveil"_s);

        Api::Hit volume;
        volume.kind = Api::Hit::Kind::Entry;
        volume.label = u"Tome 1"_s;
        volume.chapterLabel = u"ignored"_s;
        QCOMPARE(Words::hitName(volume), u"Tome 1"_s);
    }

    void the_band_distinguishes_resuming_from_the_next_entry()
    {
        QCOMPARE(Words::resumeAction(Api::UpNext::Reason::InProgress), u"Reprendre"_s);
        QCOMPARE(Words::resumeAction(Api::UpNext::Reason::NextUp), u"Continuer"_s);
    }

    /// Half a screen leaves no room for the long line. Only the volume abbreviates: the
    /// chapter segment goes rather than turn into an abbreviation nobody has agreed on.
    void a_band_at_half_a_screen_shortens_the_volume_and_drops_the_chapter()
    {
        QCOMPARE(Words::whereShort(Api::UpNext::Kind::Volume, 12.0, 47, 190),
                 u"T12 · Page 47/190"_s);
        QCOMPARE(Words::whereShort(Api::UpNext::Kind::Chapter, 98.0, 47, 190),
                 u"Chapitre 98 · Page 47/190"_s);
    }

    /// A volume nobody has opened has no page to name: « Pas commencé » stands in its place.
    void a_volume_not_started_says_so_in_both_lines()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 2.0, std::nullopt, 5, std::nullopt, true),
                 u"Tome 2 · Pas commencé"_s);
        QCOMPARE(Words::whereShort(Api::UpNext::Kind::Volume, 2.0, std::nullopt, 5, true),
                 u"T2 · Pas commencé"_s);
    }

    /// A chapter entry has already said which chapter it is. Saying it twice reads as two
    /// different chapters. It says it with its chapter's name when the band knows it, and
    /// from its number only when it does not.
    void a_chapter_entry_does_not_name_its_chapter_twice()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Chapter, 98.0, 47, 190,
                              Words::chapterName(u"Level.98"_s, u"Nom"_s)),
                 u"Level.98\u00A0: Nom · Page 47/190"_s);
        QCOMPARE(Words::where(Api::UpNext::Kind::Chapter, 98.0, 47, 190, std::nullopt),
                 u"Chapitre 98 · Page 47/190"_s);
        QCOMPARE(Words::where(Api::UpNext::Kind::Chapter, 98.0, 47, 190, QString()),
                 u"Chapitre 98 · Page 47/190"_s);
    }

    /// Nothing started, nothing to say about a page. A card reading "Page /" is worse than a
    /// shorter card.
    void a_segment_with_nothing_to_say_is_left_out()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 1.0, std::nullopt, 190, std::nullopt),
                 u"Tome 1"_s);
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, std::nullopt, 47, 190, std::nullopt),
                 u"Page 47/190"_s);
    }

    /// A half is a side story, and French writes it with a comma. A whole one carries no
    /// decimal at all — « Tome 12,0 » is neither language.
    void a_half_volume_is_written_with_a_comma()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 3.5, std::nullopt, 0, std::nullopt),
                 u"Tome 3,5"_s);
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 12.0, std::nullopt, 0, std::nullopt),
                 u"Tome 12"_s);
    }

    /// The sentence that stops the shelf looking broken when a lit pill hides everything the
    /// search found. It names the pills exactly as the bar words them.
    void a_search_behind_a_lit_pill_says_so()
    {
        QCOMPARE(Words::nothingHere({u"Manga"_s}, 3),
                 u"Aucun résultat dans Manga · 3 sans les filtres"_s);
        QCOMPARE(Words::nothingHere({u"BD"_s, u"Non lues"_s}, 12),
                 u"Aucun résultat dans BD, Non lues · 12 sans les filtres"_s);
    }

    /// A straight apostrophe is the third of the three, and the easiest to type by accident.
    /// Nothing produced here has one today; this is what keeps it that way.
    void nothing_carries_a_straight_apostrophe()
    {
        QStringList every{Words::labelled(u"Trier"_s, u"Nom"_s),
                          Words::nothingHere({u"BD"_s}, 1),
                          Words::overview(),         Words::series(3),
                          Words::sortValue(Api::Sort::Name, false),
                          Words::sortValue(Api::Sort::Added, true),
                          Words::files(17),          Words::seeTheOthers(1),
                          Words::seeTheOthers(12),   Words::seeAllSeries(3),
                          Words::seeAllFiles(12),    Words::didYouMean(u"Tsugumi Ōba"_s),
                          Words::searchHint(),       Words::searchHintShort(),
                          Words::clearTheSearch(),   Words::filter(),
                          Words::noSeriesByThatName(), Words::nothingFound(),
                          Words::emptyShelfHeadline(), Words::emptyShelf(),
                          Words::nothingLeftHeadline(), Words::nothingLeft(),
                          Words::shelfTroubleHeadline(),
                          Words::noLibrary(),
                          Words::unreachable(u"Connection refused"_s),
                          Words::unreadableAnswer(),
                          Words::answerNotUnderstood(u"opened: present is missing"_s),
                          Words::keyRefused({}),
                          Words::keyRefused(u"expirée"_s),
                          Words::tooManyWrongKeys(u"30"_s),
                          Words::noSuchThing(),
                          Words::serverAnswered(500, {}),
                          Words::serverAnswered(500, u"en panne"_s),
                          Words::waitingBeforeAsking(12),
                          Words::tooManyWaiting(),
                          Words::queryBelongsApart(),
                          Words::nothingConfigured(u"leaf.conf"_s),
                          Words::noAddress(u"leaf.conf"_s),
                          Words::noKey(u"leaf.conf"_s),
                          Words::readableByOthers(u"leaf.conf"_s),
                          Words::importing(),
                          Words::dropFilesHere(),
                          Words::dropHow(),
                          Words::cancel(),
                          Words::goBack(),
                          Words::next(),
                          Words::previous(),
                          Words::importIt(),
                          Words::fileDetail(u"Tome 7.cbz"_s, 48 * 1024 * 1024),
                          Words::pauseIt(),
                          Words::resumeIt(),
                          Words::abandonIt(),
                          Words::noSeriesForThisFile(),
                          Words::decisionsWaiting(1),
                          Words::decisionsWaiting(4),
                          Words::howFar(12 * 1024 * 1024, 134217728),
                          Words::tryingAgainIn(8),
                          Words::couldNotBeRead(u"Tome 7.cbz"_s),
                          Words::couldNotCleanUp(u"Koro"_s),
                          Words::sameDestination(u"Vieux/Death Note"_s, u"Death Note"_s),
                          Words::roleWaitsForTheCards(),
                          Words::impossibleInsideAnEdition(),
                          Words::roleSpoken(u"Vrac"_s, u"Série"_s),
                          Words::rolesGreyed({{u"Univers"_s, Words::impossibleNoSubfolder()}}),
                          Words::declaredOutOfPlace(u"Terres d’Arran"_s, u"universe.json"_s,
                                                    Words::impossibleUniverseInUniverse()),
                          Words::size(4404019200LL),
                          Words::nodeHolds(34, 4404019200LL),
                          Words::checking(12, 68),
                          Words::checking(0, 1),
                          Words::checking(0, 0),
                          Words::reading(23, 50),
                          Words::reading(1, 1),
                          Words::waitingToBeChecked(),
                          Words::willBeCreated(Manifest::Level::Universe),
                          Words::willBeCreated(Manifest::Level::Work),
                          Words::willBeMoved(Manifest::Level::Universe),
                          Words::willBeMoved(Manifest::Level::Work),
                          Words::alreadyInTheLibrary(),
                          Words::willBeSent(),
                          Words::beingSent(),
                          Words::wasFiled(Manifest::Level::Universe),
                          Words::wasFiled(Manifest::Level::Work),
                          Words::failedToSend(),
                          Words::announcing(),
                          Words::nothingToSend(),
                          Words::declarationDiffers(u"Death Note"_s, {u"résumé"_s}),
                          Words::declarationDiffers(QString(), {}),
                          Words::fileNamed(u"Assassinat"_s, u"Tome 1.cbz"_s),
                          Words::holdsReplacements(1, 0),
                          Words::holdsReplacements(6, 0),
                          Words::holdsReplacements(6, 2),
                          Words::insteadOf(u"Assassinat"_s, 1024, true),
                          Words::insteadOf(QString(), 1024, false),
                          Words::willBeReplaced(Manifest::Level::Universe),
                          Words::willBeReplaced(Manifest::Level::Work),
                          Words::levelTitle(Manifest::Level::Universe),
                          Words::levelTitle(Manifest::Level::Work),
                          Words::levelTitle(Manifest::Level::Edition),
                          Words::levelAnd(Manifest::Level::Work,
                                          Words::willBeCreated(Manifest::Level::Work)),
                          Words::levelAnd(Manifest::Level::Edition, QString())};
        for (int i = 0; i <= int(Manifest::Level::Book); ++i)
            every << Words::level(Manifest::Level(i));
        for (int i = 0; i <= int(Words::Importing::Reviewing); ++i)
            every << Words::importStage(Words::Importing(i));
        for (int i = 0; i <= int(Words::Asking::Reader); ++i)
            every << Words::notSetUp(Words::Asking(i));
        for (int i = 0; i <= int(Api::Medium::Other); ++i)
            every << Words::medium(Api::Medium(i));
        for (int i = 0; i <= int(Api::ReadStatus::Read); ++i)
            every << Words::readStatus(Api::ReadStatus(i));
        for (int i = 0; i <= int(Navigation::Destination::Settings); ++i)
            every << Words::destination(Navigation::Destination(i));
        for (int i = 0; i <= int(Widths::Band::Wide); ++i)
            every << Words::band(Widths::Band(i));
        for (int i = 0; i <= int(Api::UpNext::Reason::NextUp); ++i)
            every << Words::resumeAction(Api::UpNext::Reason(i));

        for (const QString &one : std::as_const(every))
            QVERIFY2(!one.contains(u'\''), qPrintable(u"straight apostrophe in: "_s + one));
    }

    /// A book is a level of its own with its own word and its own icon; a level added to the
    /// enum without a case here reads as an empty label in the tree.
    void a_book_has_its_word_and_its_icon()
    {
        QCOMPARE(Words::level(Manifest::Level::Book), u"livre"_s);
        QCOMPARE(Words::levelIcon(Manifest::Level::Book), u"menu_book"_s);
        QCOMPARE(int(Manifest::Level::Book), 5);
    }

    /// What the shape of a folder suggests, said the way the checking frame says it: the
    /// roles, the confidence, the two readings and every clue for or against one. A count
    /// joined by an ordinary space before « · » let « · 84 tomes » open the next line.
    void what_a_folder_s_shape_suggests_is_written_in_french()
    {
        const QChar n = Words::Nbsp;
        QCOMPARE(Words::readingSummary(0, 1, 2, 84),
                 u"1 série"_s + n + u"· 2 éditions"_s + n + u"· 84 tomes"_s);
        QCOMPARE(Words::readingSummary(1, 2, 0, 84),
                 u"1 univers"_s + n + u"· 2 séries"_s + n + u"· 84 tomes"_s);
        QCOMPARE(Words::readingSummary(0, 1, 0, 1), u"1 série"_s + n + u"· 1 tome"_s);
        QCOMPARE(Words::readingName(Shape::Role::Work, 0, 1, 2), u"Une série, deux éditions"_s);
        QCOMPARE(Words::readingName(Shape::Role::Universe, 1, 2, 0),
                 u"Un univers, deux séries"_s);
        QCOMPARE(Words::readingName(Shape::Role::Work, 0, 1, 0),
                 u"Une série, une seule édition"_s);
        QCOMPARE(Words::readingName(Shape::Role::Shelf, 1, 12, 2),
                 u"Une étagère, un univers et 12 séries"_s);

        const QStringList roles{u"Étagère"_s, u"Univers"_s, u"Série"_s, u"Édition"_s,
                                u"Tome"_s,    u"Livre"_s,   u"Non lu"_s};
        for (int i = 0; i <= int(Shape::Role::Unread); ++i)
            QCOMPARE(Words::role(Shape::Role(i)), roles.at(i));
        QCOMPARE(Words::confidence(Shape::Confidence::Certain), QString());
        QCOMPARE(Words::confidence(Shape::Confidence::Likely), u"probable"_s);
        QCOMPARE(Words::confidence(Shape::Confidence::ToConfirm), u"à confirmer"_s);

        QCOMPARE(Words::clueEditionWords({u"Perfect"_s, u"Original"_s}),
                 u"Perfect et Original sont des mots d’édition connus."_s);
        QCOMPARE(Words::clueEditionWords({u"Intégrale"_s}),
                 u"Intégrale est un mot d’édition connu."_s);
        QCOMPARE(Words::clueSameNumbers(2, 1, 42),
                 u"Les deux numérotent leurs tomes de 1 à 42"_s + n
                     + u": probablement la même œuvre en deux présentations."_s);
        QCOMPARE(Words::clueSameNumbers(3, 1, 7),
                 u"Les trois numérotent leurs tomes de 1 à 7"_s + n
                     + u": probablement la même œuvre en trois présentations."_s);
        QCOMPARE(Words::clueOtherNumbers({4, 3}),
                 u"Des numérotations différentes, 4 et 3 tomes"_s + n
                     + u": plutôt des séries distinctes."_s);
        QCOMPARE(Words::clueProperNames(),
                 u"Deux séries distinctes auraient plutôt deux noms propres, comme Elfes et "
                 u"Mages."_s);
        QCOMPARE(Words::clueDistinctNames({u"Akira"_s, u"Blame"_s, u"Claymore"_s, u"Eden"_s}),
                 u"Akira, Blame, Claymore et 1 autre sont des noms propres, sans mot d’édition"_s
                     + n + u": plutôt des séries distinctes."_s);
        QCOMPARE(Words::clueArchivesHere(1, 9),
                 u"Des fichiers directement dedans, numérotés de 1 à 9"_s + n
                     + u": des tomes d’une même œuvre."_s);
        QCOMPARE(Words::clueArchivesHere(),
                 u"Des fichiers directement dedans"_s + n + u": des tomes d’une même œuvre."_s);
        QCOMPARE(Words::clueNoSubfolder(),
                 u"Aucun sous-dossier"_s + n + u": une seule édition suffit."_s);
        QCOMPARE(Words::clueGenericName(u"Vrac"_s),
                 u"«"_s + n + u"Vrac"_s + n + u"» ne ressemble pas au titre d’une œuvre."_s);
        QCOMPARE(Words::clueNameToGive(u"Vrac"_s),
                 u"«"_s + n + u"Vrac"_s + n + u"» ne ressemble pas au titre d’une œuvre"_s + n
                     + u": il faut en donner un."_s);
        QCOMPARE(Words::clueTooDeep(),
                 u"Des fichiers trop profonds"_s + n
                     + u": sous un univers, une série et une édition, il n’y a plus de dossier."_s);
        QCOMPARE(Words::clueHoldsUniverse(u"Terres d’Arran"_s),
                 u"«"_s + n + u"Terres d’Arran"_s + n
                     + u"» est un univers, et un univers ne se range que sur une étagère."_s);
        QCOMPARE(Words::clueManySeries(9),
                 u"9 séries"_s + n + u": plus qu’un univers n’en range d’habitude."_s);
        QCOMPARE(Words::clueNoUniverseInUniverse(),
                 u"Pas d’univers dans un univers"_s + n
                     + u": dans un univers, un dossier est une série."_s);
        QCOMPARE(Words::clueAllDeclared(),
                 u"Tout ce qu’il contient se déclare déjà"_s + n
                     + u": un rangement, pas un univers."_s);
        QCOMPARE(Words::clueDropped(),
                 u"C’est le dossier déposé lui-même"_s + n
                     + u": un dossier qui range toutes ses séries ressemble aussi à un univers."_s);
    }

    /// The role menu: what each role is, and why one is greyed here. A reason joined by an
    /// ordinary space before its colon let « : » open the next line under the role's name.
    void the_role_menu_says_what_each_role_is_and_why_not()
    {
        const QChar n = Words::Nbsp;
        QCOMPARE(Words::roleDetail(Shape::Role::Work),
                 u"Une œuvre, avec une seule édition si rien d’autre n’est dit."_s);
        QCOMPARE(Words::roleDetail(Shape::Role::Book), u"Œuvre, édition et tome à la fois."_s);
        QCOMPARE(Words::roleDetail(Shape::Role::Volume), u"Rangé dans une série, à un numéro."_s);
        QCOMPARE(Words::roleDetail(Shape::Role::Unread),
                 u"Aucun rôle"_s + n + u": il ne sera pas lu."_s);
        for (int i = 0; i <= int(Shape::Role::Unread); ++i)
            QVERIFY(!Words::roleDetail(Shape::Role(i)).isEmpty());

        const QString no = u"Impossible"_s + n + u": "_s;
        QCOMPARE(Words::saidBy(u"work.json"_s),
                 u"Dit par work.json"_s + n + u": à changer dans le fichier."_s);
        QCOMPARE(Words::impossibleNoSubfolder(), no + u"ce dossier n’a pas de sous-dossier."_s);
        QCOMPARE(Words::impossibleHoldsFiles(), no + u"ce dossier contient des fichiers."_s);
        QCOMPARE(Words::impossibleEditionAlone(), no + u"une édition se range dans une série."_s);
        QCOMPARE(Words::impossibleUniverseInUniverse(), no + u"pas d’univers dans un univers."_s);
        QCOMPARE(Words::impossibleFolderInUniverse(),
                 no + u"dans un univers, un dossier est une série."_s);
        QCOMPARE(Words::impossibleShelfInSeries(), no + u"une série ne range pas d’étagère."_s);
        QCOMPARE(Words::impossibleUniverseInSeries(), no + u"une série ne range pas d’univers."_s);
        QCOMPARE(Words::impossibleSeriesInSeries(),
                 no + u"une série ne contient pas d’autre série."_s);
        QCOMPARE(Words::impossibleFilesTooDeep(),
                 no + u"ses fichiers sont plus bas qu’une série et ses éditions."_s);
        QCOMPARE(Words::impossibleBeyondTheModel(), no + u"rien n’est lu à cette profondeur."_s);
        QCOMPARE(Words::roleBeyondTheModel(),
                 u"Hors du modèle"_s + n + u": rien n’est lu à cette profondeur."_s);
        QCOMPARE(Words::impossibleFilesTooDeepForAUniverse(),
                 no + u"ses fichiers sont plus bas qu’un univers, une série et une édition."_s);
        QCOMPARE(Words::clueEditionsDeclared(),
                 u"Ce qu’il contient se déclare édition"_s + n
                     + u": une édition se range dans une série."_s);
        QCOMPARE(Words::impossibleNotAFolder(), no + u"ce n’est pas un dossier."_s);
        QCOMPARE(Words::impossibleBookIsAnArchive(), no + u"un livre seul est une archive."_s);
        QCOMPARE(Words::impossibleFilingMoves(),
                 u"Impossible ici"_s + n
                     + u": ranger ce fichier dans une série, c’est le déplacer dans son dossier."_s);
        QCOMPARE(Words::impossibleDeclaredBelow(u"Terres d’Arran"_s, u"universe.json"_s),
                 no + u"«"_s + n + u"Terres d’Arran"_s + n
                     + u"», plus bas, est dit par universe.json."_s);
    }

    /// The placeholder card's own name for each screen — the five strings first written
    /// straight into `Main.qml`, where nothing tests them. `Navigation::label` returns exactly
    /// this, so this is what a QML change to that property would actually be checked against.
    void each_destination_names_itself()
    {
        QCOMPARE(Words::destination(Navigation::Destination::Shelf), u"Étagère"_s);
        QCOMPARE(Words::destination(Navigation::Destination::Series), u"Série"_s);
        QCOMPARE(Words::destination(Navigation::Destination::Reader), u"Lecteur"_s);
        QCOMPARE(Words::destination(Navigation::Destination::Health), u"Santé"_s);
        QCOMPARE(Words::destination(Navigation::Destination::Settings), u"Réglages"_s);
    }

    /// The card's second line — one label per band, the same three `Widths::bandFor` names.
    void each_band_is_named_in_french()
    {
        QCOMPARE(Words::band(Widths::Band::Wide), u"Large"_s);
        QCOMPARE(Words::band(Widths::Band::Medium), u"Moyenne"_s);
        QCOMPARE(Words::band(Widths::Band::Narrow), u"Étroite"_s);
    }

    /// « Étagère » and « Étroite » are the two of these eight new words that open on an
    /// accented capital. Nothing else here guards that: a straight "E" compiles, links, and
    /// is wrong to nobody but a reader looking at the actual screen. Pinned to the code point
    /// itself, not to another literal, since a copy-pasted "E" would match a wrong literal
    /// just as happily as the right one.
    void the_capitals_that_take_an_accent_keep_it()
    {
        QCOMPARE(Words::destination(Navigation::Destination::Shelf).at(0).unicode(),
                 char16_t(0x00C9)); // É
        QCOMPARE(Words::band(Widths::Band::Narrow).at(0).unicode(), char16_t(0x00C9)); // É
    }

    /// Each of `readStatus`, `medium`, `destination` and `band` switches exhaustively over its
    /// own enum; the trailing `return {}` after every one of them is what an out-of-range
    /// value — the shape an untrusted `int` cast from QML would take — reaches instead of
    /// undefined behaviour. `Navigation::required()` is guarded the same way, for the same
    /// reason: a switch with no `default:` is deliberate, and this is what the compiler-visible
    /// gap after it is for.
    void a_value_outside_its_enumeration_returns_nothing_rather_than_crashing()
    {
        QVERIFY(Words::readStatus(static_cast<Api::ReadStatus>(99)).isEmpty());
        QVERIFY(Words::medium(static_cast<Api::Medium>(99)).isEmpty());
        QVERIFY(Words::destination(static_cast<Navigation::Destination>(99)).isEmpty());
        QVERIFY(Words::band(static_cast<Widths::Band>(99)).isEmpty());
        QVERIFY(Words::resumeAction(static_cast<Api::UpNext::Reason>(99)).isEmpty());
        QVERIFY(Words::notSetUp(static_cast<Words::Asking>(99)).isEmpty());
        QVERIFY(Words::importStage(static_cast<Words::Importing>(99)).isEmpty());
    }

    /// Every sentence Leaf says when something is wrong was a `tr(...)` literal at its call
    /// site, and no catalogue is installed — so `tr` handed its own English back and the
    /// settings screen read « The server could not be reached ». These are the words a
    /// reader meets on their worst day; they are the last place to leave in English.
    void what_goes_wrong_is_said_in_french_too()
    {
        QCOMPARE(Words::notSetUp(Words::Asking::Shelf),
                 u"Leaf n’a pas pu s’installer"_s + Words::Nbsp
                         + u": il n’y a rien à afficher."_s);
        QCOMPARE(Words::unreachable(u"Connexion refusée"_s),
                 u"Le serveur est injoignable — Connexion refusée"_s);
        QCOMPARE(Words::serverAnswered(404, {}), u"Le serveur a répondu 404."_s);
        // What the server says in English is said in French when the table knows the sentence,
        // and a sentence it does not know is shown as the server wrote it, after the number.
        QCOMPARE(Words::serverAnswered(400, u"name taken"_s), u"Un autre profil porte déjà ce nom."_s);
        QCOMPARE(Words::serverAnswered(400, u"64 imports are already open: finish or abandon some before opening another"_s),
                 u"64 imports sont déjà ouverts"_s + Words::Nbsp
                         + u": terminez-en ou abandonnez-en avant d’en ouvrir un autre."_s);
        QCOMPARE(Words::serverAnswered(418, u"the kettle is not a teapot"_s),
                 u"Le serveur a répondu 418"_s + Words::Nbsp + u": the kettle is not a teapot"_s);
        // The sentences that carry a name or a number are read by their shape.
        QCOMPARE(Words::serverSaid(u"\"Tome 3.cbz\" is already there — rename one of the two first"_s),
                 u"«"_s + Words::Nbsp + u"Tome 3.cbz"_s + Words::Nbsp
                         + u"» est déjà là"_s + Words::Nbsp + u": renommez d’abord l’un des deux."_s);
        QCOMPARE(Words::serverSaid(u"file larger than the 512 MB limit"_s),
                 u"Ce fichier dépasse la limite de 512 Mo."_s);
        QCOMPARE(Words::serverSaid(u"unknown entry"_s), u"Ce tome n’existe pas."_s);
        QCOMPARE(Words::serverSaid(u"this entry's file is not there any more"_s),
                 u"Le fichier de ce tome n’est plus là."_s);
        QCOMPARE(Words::serverSaid(u"the kettle is not a teapot"_s), QString());
        QCOMPARE(Words::keyRefused(u"the kettle is not a teapot"_s),
                 u"La clé a été refusée"_s + Words::Nbsp + u": the kettle is not a teapot"_s);
        QCOMPARE(Words::keyRefused(u"name taken"_s),
                 u"La clé a été refusée"_s + Words::Nbsp + u": Un autre profil porte déjà ce nom."_s);
    }

    /// The nine kinds of trouble a scan reports, each said in French. They were worded and
    /// nothing read them: a kind the server grows and this file does not know comes back
    /// empty, and the card above it would then carry a heading of nothing at all.
    void every_kind_of_trouble_a_scan_reports_has_a_french_heading()
    {
        const QStringList kinds{u"ERRORS"_s,           u"MISSING_METADATA"_s,
                                u"DISREGARDED"_s,      u"CONTRADICTIONS"_s,
                                u"IDENTITY"_s,         u"WITHOUT_METADATA"_s,
                                u"DUPLICATE_NUMBERS"_s, u"DUPLICATE_PAGES"_s,
                                u"DERIVED_ARCS"_s};
        QStringList said;
        for (const QString &kind : kinds) {
            const QString heading = Words::finding(kind);
            QVERIFY2(!heading.isEmpty(), qPrintable(u"no heading for "_s + kind));
            QVERIFY2(!heading.contains(u'\''), qPrintable(heading));
            said << heading;
        }
        // Nine kinds and nine headings: two kinds sharing one would read as one card.
        QCOMPARE(QSet<QString>(said.constBegin(), said.constEnd()).size(), kinds.size());
        // And a word this version has not learned says nothing rather than guessing.
        QVERIFY(Words::finding(u"SOMETHING_ELSE"_s).isEmpty());
    }

    /// The counted sentences all have a singular and a plural, and say nothing at zero —
    /// a card that reads « 0 tome relu » is a card about nothing.
    void what_a_scan_counted_is_said_once_or_not_at_all()
    {
        QVERIFY(Words::reanalysed(0).isEmpty());
        QCOMPARE(Words::reanalysed(1), u"1 élément relu"_s);
        QCOMPARE(Words::reanalysed(7), u"7 éléments relus"_s);
        // Silent at nought on both halves, because on every scan but one both are nought
        // and a line of two zeroes teaches a reader to stop reading the card.
        // The folder is named, not described « ailleurs »: a reader has to recognise the
        // place before agreeing to leave it.
        QCOMPARE(Words::alreadyElsewhere(u"Elfes"_s, u"Mangas"_s),
                 u"« Elfes » est déjà dans « Mangas » — le ranger ici l’y "
                 u"déplacera."_s);
        QVERIFY(Words::alreadyElsewhere(u"Elfes"_s, QString())
                    .contains(u"déjà dans la bibliothèque"_s));
        QVERIFY(Words::placesCarried(0, 0).isEmpty());
        QCOMPARE(Words::placesCarried(1, 0), u"1 reprise de lecture conservée"_s);
        QCOMPARE(Words::placesCarried(42, 0), u"42 reprises de lecture conservées"_s);
        QCOMPARE(Words::placesCarried(42, 1),
                 u"42 reprises de lecture conservées · 1 perdue"_s);
        QCOMPARE(Words::placesCarried(0, 2), u"2 perdues"_s);
        QVERIFY(Words::withoutStartPage(0).isEmpty());
        QCOMPARE(Words::withoutStartPage(1), u"1 chapitre sans page de départ"_s);
        QCOMPARE(Words::withoutStartPage(3), u"3 chapitres sans page de départ"_s);
        QVERIFY(Words::andMore(0).isEmpty());
        QCOMPARE(Words::andMore(1), u"et un autre"_s);
        QCOMPARE(Words::andMore(12), u"et 12 autres"_s);
        QVERIFY(Words::scanFailed(u"le disque est plein"_s).contains(u"le disque est plein"_s));
    }

    /// A page number with nothing behind it — `pageCount` at zero — is left out exactly like
    /// no page at all, not printed as "Page 3/0".
    void a_page_with_no_page_count_is_left_out_too()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 5.0, 3, 0, std::nullopt), u"Tome 5"_s);
    }

    /// A chapter recorded as an empty string is the same fact as no chapter at all — the field
    /// was present in the JSON and empty, not absent, and the two must read the same.
    void a_blank_chapter_is_left_out_like_a_missing_one()
    {
        QCOMPARE(Words::where(Api::UpNext::Kind::Volume, 12.0, 47, 190,
                              std::optional<QString>(QString())),
                 u"Tome 12 · Page 47/190"_s);
    }

    /// The levels of the model, said in the reader's language — and their icon, which is
    /// the same sign everywhere the application names them.
    void every_level_of_the_model_is_said_and_marked()
    {
        using enum Manifest::Level;

        QCOMPARE(Words::level(Universe), u"univers"_s);
        QCOMPARE(Words::level(Work), u"série"_s);
        QCOMPARE(Words::level(Edition), u"édition"_s);
        QCOMPARE(Words::level(Chapter), u"chapitre"_s);
        QCOMPARE(Words::level(Volume), u"tome"_s);

        QCOMPARE(Words::levelIcon(Universe), u"public"_s);
        QCOMPARE(Words::levelIcon(Work), u"collections_bookmark"_s);
        QCOMPARE(Words::levelIcon(Edition), u"book_2"_s);
        QCOMPARE(Words::levelIcon(Chapter), u"bookmark"_s);
        QCOMPARE(Words::levelIcon(Volume), u"book"_s);
    }

    /// What becomes of a node, in seven sentences and not one more — and the two forms of
    /// the three that end in a past participle. A tree of sixty lines each worded
    /// differently is a tree nobody reads: the same thing has to be said with the same word
    /// wherever it arrives, and « série · sera créé » is the wrong word repeated once per
    /// row.
    void what_becomes_of_a_node_is_said_the_same_way_everywhere()
    {
        using enum Manifest::Level;

        QCOMPARE(Words::willBeCreated(Universe), u"sera créé"_s);
        QCOMPARE(Words::willBeCreated(Work), u"sera créée"_s);
        QCOMPARE(Words::willBeMoved(Universe), u"sera déplacé"_s);
        QCOMPARE(Words::willBeMoved(Work), u"sera déplacée"_s);
        QCOMPARE(Words::wasFiled(Universe), u"envoyé"_s);
        QCOMPARE(Words::wasFiled(Work), u"envoyée"_s);
        QCOMPARE(Words::willBeReplaced(Universe), u"sera remplacé"_s);
        QCOMPARE(Words::willBeReplaced(Work), u"sera remplacée"_s);
        // And the past tense of the same two, which is what a node reads once the commit
        // has run. Said apart from `willBe…` because a tree that still promised « sera
        // créée » over a series that had just been created was the one line on the screen
        // saying the import had not happened.
        QCOMPARE(Words::wasCreated(Universe), u"créé"_s);
        QCOMPARE(Words::wasCreated(Work), u"créée"_s);
        QCOMPARE(Words::wasMoved(Universe), u"déplacé"_s);
        QCOMPARE(Words::wasMoved(Work), u"déplacée"_s);

        // A tome and a chapter never disagree: both are masculine.
        QCOMPARE(Words::wasFiled(Chapter), u"envoyé"_s);
        QCOMPARE(Words::wasFiled(Volume), u"envoyé"_s);

        QCOMPARE(Words::alreadyInTheLibrary(), u"déjà là"_s);
        QCOMPARE(Words::willBeSent(), u"à envoyer"_s);
        QCOMPARE(Words::beingSent(), u"envoi"_s);
        QCOMPARE(Words::failedToSend(), u"échec"_s);
        // A container says what will really happen under it, and counts it.
        // A question while nobody has answered it, an answer once somebody has — the two
        // are not the same fact, and saying the second in both cases made the box under it
        // look like it did nothing.
        // A volume says what it declares itself to be, beside what it is called on disk —
        // and its file name alone when it declares nothing, because an archive without a
        // title is not one titled after its own file name.
        QCOMPARE(Words::fileNamed(u"Assassinat"_s, u"Tome 1.cbz"_s),
                 u"Assassinat · Tome 1.cbz"_s);
        QCOMPARE(Words::fileNamed(QString(), u"Tome 1.cbz"_s), u"Tome 1.cbz"_s);

        // A declaration says what the two disagree about, by field name — the values do
        // not fit on a line and are not the question anyway.
        QVERIFY(Words::declarationDiffers(u"Death Note"_s, {u"résumé"_s, u"arcs"_s})
                    .contains(u"résumé, arcs"_s));
        QVERIFY(Words::declarationDiffers(u"Death Note"_s, {u"résumé"_s})
                    .contains(u"Death Note"_s));
        // One that names itself nothing still says that it differs.
        QVERIFY(!Words::declarationDiffers(QString(), {u"titre"_s}).isEmpty());

        QCOMPARE(Words::holdsReplacements(1, 0), u"1 tome remplaçable"_s);
        QCOMPARE(Words::holdsReplacements(6, 0), u"6 tomes remplaçables"_s);
        QCOMPARE(Words::holdsReplacements(1, 1), u"1 tome sera remplacé"_s);
        QCOMPARE(Words::holdsReplacements(6, 2), u"2 tomes seront remplacés"_s);
        // And a volume says what it would land on — the title it declares, or the fact
        // that the server did not open it, which is not the same as having none.
        QVERIFY(Words::insteadOf(u"Assassinat"_s, 1024, true).contains(u"Assassinat"_s));
        QVERIFY(Words::insteadOf(u"Assassinat"_s, 1024, true).contains(u"1 Kio"_s));
        QVERIFY(Words::insteadOf(QString(), 1024, false).contains(u"non relu"_s));
    }

    /// The level and the state joined the one way French joins them — and the level alone
    /// when there is no state yet, because a trailing « · » on nothing reads as broken
    /// rather than as not yet known.
    void a_node_says_its_level_and_what_it_becomes_together()
    {
        using enum Manifest::Level;

        QCOMPARE(Words::levelAnd(Work, Words::willBeCreated(Work)), u"Série · sera créée"_s);
        QCOMPARE(Words::levelAnd(Universe, Words::willBeCreated(Universe)),
                 u"Univers · sera créé"_s);
        // The level alone still begins like a label: it is one.
        QCOMPARE(Words::levelAnd(Edition, QString()), u"Édition"_s);
        // And the lower-case form is still what a sentence inside another one needs.
        QCOMPARE(Words::level(Edition), u"édition"_s);
    }

    /// One vocabulary for sizes, in binary units correctly named — not the lambda inside
    /// `howFar` that divided by 1024² and called the result « Mo »: wrong by five percent,
    /// and this tree would have said « Gio » right beside it.
    void sizes_share_one_binary_vocabulary()
    {
        QCOMPARE(Words::size(0), u"0 o"_s);
        QCOMPARE(Words::size(512), u"512 o"_s);
        QCOMPARE(Words::size(1048576), u"1,0 Mio"_s);
        QCOMPARE(Words::size(4404019200LL), u"4,1 Gio"_s);
        // A whole library dropped in one folder crosses Gio before a single volume does —
        // the drop this screen exists to accept, and `size` stopped one unit short of it.
        QCOMPARE(Words::size(3298534883328LL), u"3,0 Tio"_s);
        QCOMPARE(Words::size(2251799813685248LL), u"2,0 Pio"_s);

        // `howFar` says the same thing about the same bytes now, in `size`'s own units.
        QCOMPARE(Words::howFar(12 * 1024 * 1024, 134217728), u"12,0 Mio sur 128,0 Mio"_s);
    }

    /// A card once read « 1024 Kio »: comparing the raw byte count to a threshold and
    /// rounding for display afterwards left a window of about a thousand bytes below each
    /// power of 1024 where the value had already rounded up to it but the unit had not
    /// promoted yet.
    void a_value_just_under_a_power_of_1024_promotes_rather_than_rounds_up_to_it()
    {
        QCOMPARE(Words::size(1048575), u"1,0 Mio"_s);              // one byte under 1 Mio
        QCOMPARE(Words::size(1073741823), u"1,0 Gio"_s);           // one byte under 1 Gio
        QCOMPARE(Words::size(1099511627775LL), u"1,0 Tio"_s);      // one byte under 1 Tio
        QCOMPARE(Words::size(1125899906842623LL), u"1,0 Pio"_s);   // one byte under 1 Pio
    }

    /// What a node holds, and how far its checking has got. The count is what tells a wait
    /// from a freeze: « Vérification » alone, fixed for thirty seconds, has already made
    /// the application look crashed.
    void what_a_node_holds_and_where_its_checking_is_are_counted()
    {
        QCOMPARE(Words::nodeHolds(34, 4404019200LL), u"34 tomes\u00A0· 4,1 Gio"_s);
        QCOMPARE(Words::nodeHolds(1, 1048576), u"1 tome\u00A0· 1,0 Mio"_s);
        QVERIFY(Words::nodeHolds(0, 0).isEmpty());
        // A file's line: its name and its weight, the separator never opening a line.
        QCOMPARE(Words::fileDetail(u"Tome 7.cbz"_s, 1048576), u"Tome 7.cbz\u00A0· 1,0 Mio"_s);

        QCOMPARE(Words::checking(12, 68), u"Vérification · 12/68 tomes"_s);
        // A single volume does not pluralise — the file already has what it takes to
        // accord a count, and "0/1 tomes" was the one line here that never asked it to.
        QCOMPARE(Words::checking(0, 1), u"Vérification · 0/1 tome"_s);
        // Nothing to check is not "0/0": it is the word alone.
        QCOMPARE(Words::checking(0, 0), u"Vérification"_s);

        // The same count without a checksum, under the word for the work actually done:
        // every archive is opened to read what it says, and that is not a verification.
        QCOMPARE(Words::reading(23, 50), u"Lecture · 23/50 tomes"_s);
        QCOMPARE(Words::reading(1, 1), u"Lecture · 1/1 tome"_s);
        // And the card that stopped to be checked says what it waits for.
        QCOMPARE(Words::importStage(Words::Importing::Reviewing), u"À vérifier"_s);

        QCOMPARE(Words::waitingToBeChecked(), u"En attente"_s);
        // Three moments, three words. « En attente » used to say all of them, so nothing
        // told a reader whether a verification had finished — the one thing they watch for
        // on a folder of twenty-seven gigabytes.
        QCOMPARE(Words::announcing(), u"Vérifié…"_s);
        QCOMPARE(Words::importStage(Words::Importing::Ready), u"Prêt"_s);
        QVERIFY(Words::announcing() != Words::waitingToBeChecked());
        QVERIFY(Words::importStage(Words::Importing::Ready) != Words::waitingToBeChecked());
    }

    /// What a commit landed, counted kind by kind and never as a bare number.
    ///
    /// A commit that could not install everything is not a failure: the card says which of
    /// the four things happened to how many. Only the volumes actually installed are always
    /// named — the other three appear when they are not zero, because « 0 mal arrivé » on
    /// every successful import is the sentence that teaches a reader to stop reading.
    void what_a_commit_landed_is_said_kind_by_kind()
    {
        QCOMPARE(Words::whatLanded(1, 0, 0, 0), u"1 tome envoyé"_s);
        QCOMPARE(Words::whatLanded(3, 0, 0, 0), u"3 tomes envoyés"_s);

        const QString all = Words::whatLanded(2, 1, 1, 4);
        QVERIFY2(all.contains(u"encore à venir"_s), qPrintable(all));
        QVERIFY2(all.contains(u"mal arrivé"_s), qPrintable(all));
        // Never deleted, only reported — and the word has to say so, rather than leaving a
        // count a reader takes for something lost.
        QVERIFY2(all.contains(u"déjà là et non annoncés"_s), qPrintable(all));
        QCOMPARE(all.count(u"·"_s), 3);
    }

    /// Every way an archive can fail to hold together, in French.
    ///
    /// These are the `concerns` the server and the client both produce — the reading a scan
    /// does, run on the file in your hand. They reach a card as a list under its name, and
    /// each one is the only thing that will ever explain why a volume the reader can see on
    /// disk is not the volume they think it is.
    void an_archive_that_does_not_hold_together_says_which_way()
    {
        const QList<QString> said{Words::archiveTooBig(), Words::catalogueMissing(),
                                  Words::sidecarTooBig(),
                                  Words::sidecarCompressedInAnUnknownWay(),
                                  Words::sidecarCouldNotBeInflated()};
        for (const QString &one : said) {
            QVERIFY(!one.isEmpty());
            QVERIFY2(one.endsWith(u'.'), qPrintable(one));
        }
        // Five sentences and five meanings: a list where two of them read the same is a
        // list that says nothing on the line that matters.
        QCOMPARE(QSet<QString>(said.begin(), said.end()).size(), said.size());

        // One of a list, and it is the mark that makes it one — the `.qml` file draws the
        // rows and never puts the bullet there itself.
        QVERIFY(Words::concern(Words::catalogueMissing()).endsWith(Words::catalogueMissing()));
        QVERIFY(Words::concern(u"x"_s).startsWith(u"·"_s));
    }

    /// What the reader says of the book in hand, and of the one after it. The entry is
    /// « Tome 12 » as everywhere else in Leaf — the same spelling as the resume band, not a
    /// second one — and the end card names what its one button opens.
    void the_reader_names_the_book_and_what_follows()
    {
        QCOMPARE(Words::readerVolume(12), u"Tome 12"_s);
        QCOMPARE(Words::readerVolume(3.5), u"Tome 3,5"_s);
        QCOMPARE(Words::readerChapter(108), u"Chapitre 108"_s);
        QCOMPARE(Words::readerVolume(12),
                 Words::where(Api::UpNext::Kind::Volume, 12, std::nullopt, 0, std::nullopt));
        QCOMPARE(Words::readOn(Api::Entry::Kind::Volume, 13), u"Lire le tome 13"_s);
        QCOMPARE(Words::readOn(Api::Entry::Kind::Chapter, 108), u"Lire le chapitre 108"_s);
        QCOMPARE(Words::finishedVolume(12), u"Tome 12 terminé"_s);
        QCOMPARE(Words::finishedChapter(108), u"Chapitre 108 terminé"_s);
        QCOMPARE(Words::lastOfSeries(Api::Entry::Kind::Volume), u"dernier tome de la série"_s);
        QCOMPARE(Words::lastOfSeries(Api::Entry::Kind::Chapter),
                 u"dernier chapitre de la série"_s);
        QCOMPARE(Words::ending(Api::Entry::Kind::Volume, 12, false), u"Tome 12 terminé"_s);
        // The separator never opens a line: the space before it does not break.
        QCOMPARE(Words::ending(Api::Entry::Kind::Volume, 21, true),
                 u"Tome 21 terminé"_s + Words::Nbsp + u"· dernier tome de la série"_s);
        QCOMPARE(Words::ending(Api::Entry::Kind::Chapter, 108, true),
                 u"Chapitre 108 terminé"_s + Words::Nbsp + u"· dernier chapitre de la série"_s);
        QCOMPARE(Words::notSetUp(Words::Asking::Reader),
                 u"Leaf n’a pas pu s’installer"_s + Words::Nbsp + u": il n’y a rien à lire."_s);
    }

    /// The bar's second line and the bubble over the progress bar, from the server's two
    /// halves of a chapter — and each of them still a sentence when a half is missing,
    /// rather than a separator hanging on nothing.
    void the_reader_says_where_the_page_is_in_the_book()
    {
        const QChar n = Words::Nbsp;
        QCOMPARE(Words::readerWhere(u"Tome 12"_s, u"Chap.099"_s, u"Coup de sifflet"_s),
                 u"Tome 12"_s + n + u"· Chap.099"_s + n + u": Coup de sifflet"_s);
        QCOMPARE(Words::readerWhere(u"Tome 12"_s, u"Chap.099"_s, QString()),
                 u"Tome 12"_s + n + u"· Chap.099"_s);
        QCOMPARE(Words::readerWhere(u"Tome 12"_s, QString(), QString()), u"Tome 12"_s);
        QCOMPARE(Words::readerScrubbing(u"Chap.099"_s, u"Coup de sifflet"_s, 47),
                 u"Chap.099"_s + n + u": Coup de sifflet"_s + n + u"· page 47"_s);
        // A title alone when the label is empty, which is how a file asks for it.
        QCOMPARE(Words::readerWhere(u"Tome 12"_s, QString(), u"Épilogue"_s),
                 u"Tome 12"_s + n + u"· Épilogue"_s);
        // A chapter that arrived on its own is named by its chapter, once.
        QCOMPARE(Words::readerWhere(u"Chap. 13"_s, u"Chap. 13"_s, u"Le réveil"_s),
                 u"Chap. 13"_s + n + u": Le réveil"_s);
        QCOMPARE(Words::readerScrubbing(QString(), QString(), 3), u"page 3"_s);
        QCOMPARE(Words::readerScrubbing(QString(), u"Coup de sifflet"_s, 3),
                 u"Coup de sifflet"_s + n + u"· page 3"_s);
        QCOMPARE(Words::readerOutOf(190), u"/"_s + n + u"190"_s);
        // A narrow space and not `Nbsp` before the sign, and one that never breaks either.
        QCOMPARE(Words::readerZoom(2), u"200"_s + Words::NarrowNbsp + u"%"_s);
        QCOMPARE(Words::NarrowNbsp, QChar(0x202F));
        QCOMPARE(Words::readerZoom(1.5), u"150\u202F%"_s);
        QCOMPARE(Words::readerZoom(1.734), u"173\u202F%"_s);
        QCOMPARE(Words::readerFullScreen(true), u"Plein écran"_s);
        QCOMPARE(Words::readerFullScreen(false), u"Quitter le plein écran"_s);
        QCOMPARE(Words::readerPage(true), u"Page suivante"_s);
        QCOMPARE(Words::readerChapterStep(false), u"Chapitre précédent"_s);
        QCOMPARE(Words::readerVolumePanel(), u"Le tome"_s);
        QCOMPARE(Words::readerChapterSpan(98, 106), u"98 à 106"_s);
        QCOMPARE(Words::readerChapterSpan(98, 98), u"98"_s);
        QCOMPARE(Words::readerVolumeHead(u"Tome 12"_s, u"Coup de sifflet"_s),
                 u"Tome 12\u00A0· Coup de sifflet"_s);
        QCOMPARE(Words::readerVolumeHead(u"Tome 12"_s, QString()), u"Tome 12"_s);
        // A title that is the label again is said once: « Tome 3 · Tome 3 » in the
        // test of 22/10/2026, from files that title a volume by its number.
        QCOMPARE(Words::readerVolumeHead(u"Tome 3"_s, u"Tome 3"_s), u"Tome 3"_s);
        QCOMPARE(Words::readerVolumeHead(u"Tome 3"_s, u" tome 3 "_s), u"Tome 3"_s);
        QCOMPARE(Words::readerVolumeHead(u"Tome 3"_s, u"  "_s), u"Tome 3"_s);
        QCOMPARE(Words::readerVolumeHead(u"Tome 3"_s, u"Tome 30"_s),
                 u"Tome 3\u00A0· Tome 30"_s);
        // The bar's line has the same two halves for a chapter, and says them once too.
        QCOMPARE(Words::readerWhere(u"Tome 3"_s, u"#13"_s, u"#13"_s),
                 u"Tome 3\u00A0· #13"_s);
        QCOMPARE(Words::readerWhere(u"Tome 3"_s, u"Chap.13"_s, u"chap.13 "_s),
                 u"Tome 3\u00A0· Chap.13"_s);
        // And so does the bubble over the progress bar, which still read « #13 · #13 ».
        QCOMPARE(Words::readerScrubbing(u"#13"_s, u"#13"_s, 4), u"#13"_s + n + u"· page 4"_s);
        QCOMPARE(Words::readerScrubbing(u"Chap.13"_s, u" chap.13"_s, 4),
                 u"Chap.13"_s + n + u"· page 4"_s);
        QCOMPARE(Words::readerScrubbing(u"#13"_s, u"#130"_s, 4),
                 u"#13"_s + n + u": #130"_s + n + u"· page 4"_s);
        QCOMPARE(Words::readerPublished(u"2015-03-04"_s), u"4 mars 2015"_s);
        QCOMPARE(Words::readerPublished(u"2011-03-01"_s), u"1er mars 2011"_s);
        QCOMPARE(Words::readerPublished(u"mars 2011"_s), u"mars 2011"_s);
        QCOMPARE(Words::readerReadAt(47, 190, false), u"page 47\u00A0/\u00A0190"_s);
        QCOMPARE(Words::readerReadAt(190, 190, true), u"terminé"_s);
        QCOMPARE(Words::readerReadAt(57, 190, false, true), Words::percentRead(0.3));
        QCOMPARE(Words::readerReadAt(190, 190, true, true), u"terminé"_s);
        QCOMPARE(Words::readerChapterPage(3), u"p.\u00A03"_s);
        QCOMPARE(Words::readerFact(Words::ReaderFact::Published), u"Paru le"_s);
        QCOMPARE(Words::readerSettings(), u"Réglages de lecture"_s);
    }

    /// The line under the progress bar (spec §02): the chapter being read on the side reading
    /// starts from, and where the volume ends on the other. The title follows the label
    /// drawn apart from it, so it carries its own separator, which never opens a line.
    void the_line_under_the_progress_bar_names_the_chapter_and_the_end()
    {
        const QChar n = Words::Nbsp;
        QCOMPARE(Words::readerBesideLabel(u"Chap.099"_s, u"Coup de sifflet"_s),
                 n + u": Coup de sifflet"_s);
        // No label: the title stands in its place, with nothing in front of it.
        QCOMPARE(Words::readerBesideLabel(QString(), u"Épilogue"_s), u"Épilogue"_s);
        QCOMPARE(Words::readerBesideLabel(u"Chap.099"_s, QString()), QString());
        // A title that is the label again is the label's to say, once (« #13 · #13 »,
        // test of 22/10/2026), whatever its case or the spaces around it.
        QCOMPARE(Words::readerBesideLabel(u"#13"_s, u"#13"_s), QString());
        QCOMPARE(Words::readerBesideLabel(u"Chap.13"_s, u" CHAP.13 "_s), QString());
        QCOMPARE(Words::readerBesideLabel(u"#13"_s, u"#130"_s), n + u": #130"_s);
        QCOMPARE(Words::readerVolumeEnd(u"Chap.107"_s, u"Fin"_s),
                 u"Chap.107"_s + n + u"· fin du tome"_s);
        QCOMPARE(Words::readerVolumeEnd(QString(), u"Épilogue"_s),
                 u"Épilogue"_s + n + u"· fin du tome"_s);
        QCOMPARE(Words::readerVolumeEnd(QString(), QString()), u"fin du tome"_s);
    }

    /// The line under the four directions says what the files declare, in bold, and keeps its
    /// colon off the end of the line it follows: an ordinary space let « La série déclare »
    /// end a line and the colon start the next. The bold is markup the QML draws as styled
    /// text, so no French and no emphasis rule lives in a `.qml` file.
    void the_line_under_the_directions_names_what_the_series_declares()
    {
        using Direction = Api::ReadingDirection;
        const QChar n = Words::Nbsp;
        const QString tail = u". Ce que vous choisissez ici ne vaut que pour cette série, mais sur "
                             u"tous vos appareils."_s;
        QCOMPARE(Words::readerDeclares(Direction::RightToLeft),
                 u"La série déclare"_s + n + u": <b>droite"_s + n + u"→"_s + n + u"gauche</b>"_s
                     + tail);
        QCOMPARE(Words::readerDeclares(Direction::LeftToRight),
                 u"La série déclare"_s + n + u": <b>gauche"_s + n + u"→"_s + n + u"droite</b>"_s
                     + tail);
        QCOMPARE(Words::readerDeclares(Direction::Vertical),
                 u"La série déclare"_s + n + u": <b>haut"_s + n + u"→"_s + n + u"bas</b>"_s
                     + tail);
        // A series that declares nothing is read left to right; the line says so, because
        // « Par défaut » would otherwise mean nothing the reader can see.
        QCOMPARE(Words::readerDeclares(std::nullopt),
                 u"La série ne déclare rien"_s + n + u": <b>gauche"_s + n + u"→"_s + n
                     + u"droite</b> par défaut"_s + tail);
    }

    /// The card's words: four directions in words alone, three layouts, three fits, three
    /// backdrops, three motions, and the names of the rows and of the two halves they sit in.
    void the_reader_card_words_its_choices()
    {
        using Direction = Api::ReadingDirection;
        QCOMPARE(Words::readerCardTitle(), u"Lecture"_s);
        QCOMPARE(Words::readerCloseCard(), u"Fermer les réglages"_s);
        QCOMPARE(Words::readerThisSeries(), u"Pour cette série"_s);
        QCOMPARE(Words::readerBackToSeries(), u"Revenir à la série"_s);
        QCOMPARE(Words::readerStayHere(), u"Rester sur cette page"_s);
        QCOMPARE(Words::readerThisDesk(), u"Sur cet appareil"_s);
        QCOMPARE(Words::readerDirection(std::nullopt), u"Par défaut"_s);
        QCOMPARE(Words::readerDirection(Direction::LeftToRight), u"De gauche à droite"_s);
        QCOMPARE(Words::readerDirection(Direction::RightToLeft), u"De droite à gauche"_s);
        QCOMPARE(Words::readerDirection(Direction::Vertical), u"De haut en bas"_s);
        QCOMPARE(Words::readerLayout(Preferences::PageLayout::Single), u"Simple"_s);
        QCOMPARE(Words::readerLayout(Preferences::PageLayout::Double), u"Deux pages"_s);
        QCOMPARE(Words::readerLayout(Preferences::PageLayout::Auto), u"Auto"_s);
        QCOMPARE(Words::readerFit(Preferences::Fit::Height), u"Hauteur"_s);
        QCOMPARE(Words::readerFit(Preferences::Fit::Width), u"Largeur"_s);
        QCOMPARE(Words::readerFit(Preferences::Fit::Original), u"Original"_s);
        QCOMPARE(Words::readerBackdrop(Preferences::Backdrop::Black), u"Noir"_s);
        QCOMPARE(Words::readerBackdrop(Preferences::Backdrop::Grey), u"Gris"_s);
        QCOMPARE(Words::readerBackdrop(Preferences::Backdrop::White), u"Blanc"_s);
        QCOMPARE(Words::readerMotion(Preferences::Motion::Slide), u"Glisser"_s);
        QCOMPARE(Words::readerMotion(Preferences::Motion::Fade), u"Fondu"_s);
        // Not « Aucune », which beside « Changement de page » said the change was switched off.
        QCOMPARE(Words::readerMotion(Preferences::Motion::Instant), u"Sans effet"_s);
        using Group = Words::ReaderDeskGroup;
        QCOMPARE(Words::readerDeskGroup(Group::Pages), u"Pages"_s);
        QCOMPARE(Words::readerDeskGroup(Group::Comfort), u"Confort"_s);
        using Row = Words::ReaderSetting;
        QCOMPARE(Words::readerSetting(Row::Layout), u"Mise en page"_s);
        QCOMPARE(Words::readerSetting(Row::Fit), u"Ajustement"_s);
        QCOMPARE(Words::readerSetting(Row::Backdrop), u"Fond"_s);
        QCOMPARE(Words::readerSetting(Row::Motion), u"Changement de page"_s);
        QCOMPARE(Words::readerDeskNote(), u"Pour tous les livres, sur ce bureau seulement."_s);
    }

    /// The stage and how far it has got, joined here — and the stage alone when there is no
    /// « how far » yet, because a trailing separator on nothing reads as broken.
    void a_card_says_its_stage_and_its_progress_under_one_separator()
    {
        const QString far = Words::howFar(12 * 1024 * 1024, 134217728);
        const QString both = Words::stageAnd(Words::importStage(Words::Importing::Sending), far);
        QVERIFY2(both.contains(far), qPrintable(both));
        QVERIFY2(both.contains(Words::importStage(Words::Importing::Sending)), qPrintable(both));
        QCOMPARE(Words::stageAnd(Words::importStage(Words::Importing::Ready), QString()),
                 Words::importStage(Words::Importing::Ready));
    }

    // ——— Les profils ————————————————————————————————————————————————————————

    /// The two questions of the profile screens, with a non-breaking space in front of the mark
    /// and a curly apostrophe wherever one stands.
    void the_profile_questions_keep_their_space_and_their_apostrophe()
    {
        const QString nbsp = QString(Words::Nbsp);
        QCOMPARE(Words::forgotCode(), u"Code oublié"_s + nbsp + u"?"_s);
        QCOMPARE(Words::eraseProfile(u"Camille"_s), u"Supprimer Camille"_s + nbsp + u"?"_s);
        QCOMPARE(Words::noRecoveryCommand(),
                 u"Pas de code de secours"_s + nbsp
                     + u"? Il ne reste que le serveur, avec cette commande"_s + nbsp + u":"_s);
        QCOMPARE(Words::backToShelf(), u"Revenir à l’étagère"_s);
        QCOMPARE(Words::addNeedsCode(), u"L’ajout d’un profil est protégé par le code."_s);
    }

    /// A name or a number goes through `%1`, and no sentence is left with its hole open.
    void a_text_with_a_name_or_a_number_fills_its_hole()
    {
        QCOMPARE(Words::switchToProfile(u"Camille"_s), u"Passer à Camille"_s);
        QCOMPARE(Words::editProfile(u"Camille"_s), u"Modifier Camille"_s);
        QCOMPARE(Words::yearsOld(10), u"10 ans"_s);
        QCOMPARE(Words::opensOn(u"Camille"_s), u"S’ouvre sur Camille"_s);
        QVERIFY(Words::deviceSeen(1792931520000).startsWith(u"Vu le "_s));
        QVERIFY(Words::deviceSeen(0).isEmpty());
        QCOMPARE(Words::seriesForYou(42), u"42 séries pour vous"_s);
        QVERIFY(Words::codeHintHeld(u"Camille"_s).endsWith(u"ici Camille."_s));
        QVERIFY(!Words::retainedOn(u"Salon"_s).contains(u"%"_s));
    }

    /// The line under a profile is made of parts, and a part that is empty leaves no separator.
    void the_line_under_a_profile_is_composed_from_its_parts()
    {
        using enum Api::Kind;
        QCOMPARE(Words::profileLine(Principal, {}, {Words::youMark()}),
                 u"Profil principal · vous"_s);
        QCOMPARE(Words::profileLine(Reader, {}, {Words::retainedHere()}),
                 u"Profil lecteur · retenu sur cet ordinateur"_s);
        QCOMPARE(Words::profileLine(Reader, {}, {QString(), Words::retainedOn(u"Salon"_s)}),
                 u"Profil lecteur · retenu sur Salon"_s);
        QCOMPARE(Words::profileLine(Restricted, 10, {}),
                 u"Profil restreint · séries jusqu’à 10 ans"_s);
        // No age, or a kind this client was not taught: the plain word, never « jusqu’à 0 ».
        QCOMPARE(Words::profileLine(Restricted, {}, {}), u"Profil restreint"_s);
        QCOMPARE(Words::profileLine(Other, 12, {}), u"Profil restreint"_s);
    }

    /// The keys listed on À propos are the application's, and the list says so before them: in
    /// the reader Escape, Space and the arrows do other things, and a list that did not say
    /// where it stops read as true there too. Its last line is the way to the reader's own.
    void the_shortcut_list_says_the_reader_has_its_own_keys()
    {
        QCOMPARE(Words::appShortcutsScope(),
                 u"Ces touches valent partout, sauf dans le lecteur, qui a les siennes."_s);
        QCOMPARE(Words::appShortcut(Words::AppShortcut::ReaderKeys),
                 u"Les raccourcis du lecteur, quand un tome est ouvert"_s);
    }

    /// The profile texts all read as French: no straight apostrophe, no hole left open.
    void the_profile_texts_carry_no_straight_apostrophe()
    {
        const QStringList said{
            Words::addOne(), Words::keepOnThisDevice(), Words::manageProfiles(),
            Words::switchNeedsCode(), Words::leaveNeedsCode(), Words::enterCode(),
            Words::addAProfile(), Words::back(), Words::confirm(), Words::newProfile(),
            Words::yourProfile(), Words::profileName(), Words::profileColour(),
            Words::takenColourNote(), Words::whatItMayDo(), Words::readerRole(),
            Words::restrictedRole(), Words::mayImport(), Words::mayEdit(), Words::mayErase(),
            Words::readerExplained(), Words::restrictedExplained(), Words::seriesUpTo(), Words::ageLimitNote(),
            Words::codeToCreate(), Words::codeAgain(), Words::aCode(), Words::whenCodeAsked(),
            Words::toLeaveRestricted(), Words::alsoToComeBack(), Words::principalExplained(),
            Words::codeHintFree(), Words::eraseConsequence(), Words::profilesTab(),
            Words::whatEachMayDo(), Words::devicesTab(), Words::aboutTab(), Words::atOpening(),
            Words::opensOnThisComputer(), Words::askWhoReads(), Words::otherDevices(),
            Words::removeDevice(), Words::shortcuts(), Words::thisClient(),
            Words::serverHeading(), Words::youMark(), Words::retainedHere(),
            Words::codeFirst(), Words::recoveryTitle(), Words::recoveryExplained(),
            Words::recoveryNoted(), Words::recoveryCardExplained(), Words::recoveryRedraw(),
            Words::recoveryRedrawNote(), Words::recoverExplained(), Words::recoveryField(),
            Words::newCodeField(), Words::replaceCode(), Words::currentCode(),
            Words::currentCodeAsked(), Words::wrongRecovery(),
            Words::eventColumn(), Words::bubbleColumn(), Words::desktopColumn(),
            Words::appShortcutsScope()};
        for (const QString &one : said) {
            QVERIFY(!one.isEmpty());
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
            QVERIFY2(!one.contains(u"%1"_s), qPrintable(one));
        }
        // And the ones that take a name or a number, filled: no ordinary space before a
        // two-part mark, whichever string they end up in.
        QStringList all = said;
        all << Words::forgotCode() << Words::noRecoveryCommand()
            << Words::switchToProfile(u"Camille"_s) << Words::editProfile(u"Camille"_s)
            << Words::yearsOld(10) << Words::codeHintHeld(u"Camille"_s)
            << Words::retainedOn(u"Salon"_s) << Words::seriesUpToYears(10)
            << Words::eraseProfile(u"Camille"_s) << Words::opensOn(u"Camille"_s)
            << Words::seriesForYou(3);
        for (const QString &one : all) {
            for (const QString &mark : {u" ?"_s, u" :"_s, u" ;"_s, u" !"_s})
                QVERIFY2(!one.contains(mark), qPrintable(one));
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
        }
    }

    /// French counts nought and one in the singular: « 1 séries pour vous » was what the first
    /// version said to a profile that sees one series.
    void a_count_is_singular_for_nought_and_one()
    {
        QCOMPARE(Words::seriesForYou(0), u"0 série pour vous"_s);
        QCOMPARE(Words::seriesForYou(1), u"1 série pour vous"_s);
        QCOMPARE(Words::seriesForYou(2), u"2 séries pour vous"_s);
        QCOMPARE(Words::yearsOld(1), u"1 an"_s);
        QCOMPARE(Words::yearsOld(2), u"2 ans"_s);
        QCOMPARE(Words::seriesUpToYears(1), u"séries jusqu’à 1 an"_s);
        QCOMPARE(Words::seriesUpToYears(12), u"séries jusqu’à 12 ans"_s);
    }

    // ——— Les doutes d'une fiche d'import ————————————————————————————————————————

    /// The lines of who made a work, as « Label=names, … » to compare at a glance.
    static QStringList shown(const QList<Words::CreditLine> &lines)
    {
        QStringList out;
        for (const Words::CreditLine &line : lines)
            out << line.label + u'=' + line.names.join(u", "_s);
        return out;
    }

    /// Isayama writes and draws: one author, said once — « Scénario : Isayama · Dessin :
    /// Isayama » said him twice and read as two people.
    void one_person_who_writes_and_draws_is_one_author()
    {
        QCOMPARE(shown(Words::creditLines({u"Hajime Isayama"_s}, {u"Hajime Isayama"_s})),
                 QStringList{u"Auteur=Hajime Isayama"_s});
    }

    void a_writer_and_a_drawer_are_two_lines()
    {
        QCOMPARE(shown(Words::creditLines({u"Tsugumi Ōba"_s}, {u"Takeshi Obata"_s})),
                 (QStringList{u"Scénario=Tsugumi Ōba"_s, u"Dessin=Takeshi Obata"_s}));
    }

    /// Morris drew and wrote, Goscinny wrote, Achdé drew: Morris once, as an author, and the
    /// others under their one role — in that order, whatever order they came in.
    void someone_in_both_lists_is_said_once_among_others()
    {
        QCOMPARE(shown(Words::creditLines({u"Morris"_s, u"René Goscinny"_s},
                                          {u"Morris"_s, u"Achdé"_s})),
                 (QStringList{u"Auteur=Morris"_s, u"Scénario=René Goscinny"_s,
                              u"Dessin=Achdé"_s}));
        // One person spelt two ways the search folds together is one person.
        QCOMPARE(shown(Words::creditLines({u"Ōba"_s}, {u"OBA"_s})), QStringList{u"Auteur=Ōba"_s});
    }

    /// « Auteur » is a person and agrees with how many; « Scénario » and « Dessin » are roles
    /// and do not.
    void the_author_label_agrees_and_the_roles_do_not()
    {
        QCOMPARE(shown(Words::creditLines({u"A"_s, u"B"_s}, {u"A"_s, u"B"_s})),
                 QStringList{u"Auteurs=A, B"_s});
        QCOMPARE(shown(Words::creditLines({u"A"_s, u"B"_s}, {})),
                 QStringList{u"Scénario=A, B"_s});
        QCOMPARE(shown(Words::creditLines({}, {u"A"_s, u"B"_s})), QStringList{u"Dessin=A, B"_s});
        QVERIFY(Words::creditLines({}, {}).isEmpty());
    }

    /// A section heading names a role and does not agree, in whatever language the line's own
    /// label is: compared with « Auteurs » in French, it was the plural everywhere else.
    void the_heading_of_a_shared_credit_is_singular_whatever_the_label()
    {
        const Words::CreditLine several =
            Words::creditLines({u"A"_s, u"B"_s}, {u"A"_s, u"B"_s}).constFirst();
        const Words::CreditLine one =
            Words::creditLines({u"A"_s}, {u"A"_s}).constFirst();
        QCOMPARE(several.heading, one.label);
        QCOMPARE(several.heading, one.heading);
    }

    /// The header named the writers alone: Death Note read « Tsugumi Ōba », and Takeshi Obata,
    /// who drew every page, was nowhere. Both, each person once.
    void the_header_names_the_drawer_too()
    {
        Api::Series death;
        death.credits.authors = {u"Tsugumi Ōba"_s};
        death.credits.artists = {u"Takeshi Obata"_s};
        QVERIFY(Words::makers(death).startsWith(u"Tsugumi Ōba, Takeshi Obata"_s));
        Api::Series titan;
        titan.credits.authors = {u"Hajime Isayama"_s};
        titan.credits.artists = {u"Hajime Isayama"_s};
        QCOMPARE(Words::makers(titan).count(u"Isayama"_s), 1);
    }

    /// Who a series is by, on every screen, says « Scénario » and « Dessin » — the edit window
    /// said « Auteurs » and « Dessinateurs » for the same two fields.
    void the_credit_fields_say_script_and_drawing_everywhere()
    {
        for (const Manifest::Level level : {Manifest::Level::Work, Manifest::Level::Volume}) {
            QCOMPARE(Words::fieldLabel(u"authors"_s, level), u"Scénario"_s);
            QCOMPARE(Words::fieldLabel(u"artists"_s, level), u"Dessin"_s);
        }
        QCOMPARE(Words::editing().value(u"authors"_s).toString(), u"Scénario"_s);
        QCOMPARE(Words::editing().value(u"artists"_s).toString(), u"Dessin"_s);
    }

    /// Under a series' credit in its window, which volumes the name stands for, by the word the
    /// series uses for them: the field held the union of every volume, and saving it froze into
    /// the series the writer of a single album.
    void the_hint_names_the_medium_word()
    {
        QCOMPARE(Words::creditDefault(false, Api::Medium::Bd),
                 u"Pour les albums ne précisant pas de scénariste"_s);
        QCOMPARE(Words::creditDefault(true, Api::Medium::Manga),
                 u"Pour les tomes ne précisant pas de dessinateur"_s);
        QCOMPARE(Words::creditDefault(true, std::nullopt),
                 u"Pour les tomes ne précisant pas de dessinateur"_s);
    }

    /// What a series' volumes lack is said once on the series, with how many wait for it: one
    /// tome, forty-one tomes — the role, never « Scénariste ».
    void a_credit_lacking_says_how_many_volumes_wait_for_it()
    {
        QCOMPARE(Words::creditLacking(41), u"Aucun auteur ni dessinateur pour 41 tomes"_s);
        QCOMPARE(Words::creditLacking(1), u"Aucun auteur ni dessinateur pour 1 tome"_s);
        QCOMPARE(Words::creditLacking(12, Words::Entries::Chapters),
                 u"Aucun auteur ni dessinateur pour 12 chapitres"_s);
    }

    /// The line under an order counts its series and its steps; what is not written in it is
    /// said as written again or as read from another order, and neither is a plural when alone.
    /// An order of one inclusion reading one step writes as many steps as it reads, and it is
    /// still « incluse »: told by the counts, it was said to copy what it includes.
    void an_order_line_counts_series_steps_and_what_is_not_its_own()
    {
        QCOMPARE(Words::orderLine(5, 7, 3, false), u"5 séries · 7 étapes, dont 3 recopiées"_s);
        QCOMPARE(Words::orderLine(5, 7, 3, true), u"5 séries · 7 étapes, dont 3 incluses"_s);
        QCOMPARE(Words::orderLine(3, 3, 0, false), u"3 séries · 3 étapes"_s);
        QCOMPARE(Words::orderLine(1, 1, 0, false), u"1 série · 1 étape"_s);
        QCOMPARE(Words::orderLine(1, 1, 1, false), u"1 série · 1 étape, dont 1 recopiée"_s);
        QCOMPARE(Words::orderLine(1, 2, 1, true), u"1 série · 2 étapes, dont 1 incluse"_s);
        QCOMPARE(Words::orderLine(1, 1, 1, true), u"1 série · 1 étape, dont 1 incluse"_s);
        QCOMPARE(Words::orderLine(0, 0, 0, false), u"0 série · 0 étape"_s);
    }

    /// Credits and reading orders as the checking frame says them: each count agrees
    /// with its noun from one on, a separator « · » is held to the word before it, a colon is
    /// held to its label, guillemets hold the name they quote, and no apostrophe is straight.
    void credits_and_orders_are_said_in_the_singular_and_the_plural()
    {
        const QString nb = Words::Nbsp;
        const QString arran = u"Terres d’Arran"_s;
        const QString quoted = u"«"_s + nb + arran + nb + u"»"_s;
        QCOMPARE(Words::creditsLine({u"Auteur A"_s}, {u"Auteur B"_s}),
                 u"Scénario"_s + nb + u": Auteur A"_s + nb + u"· Dessin"_s + nb + u": Auteur B"_s);
        QCOMPARE(Words::creditsLine({u"A"_s, u"B"_s}, {}), u"Scénario"_s + nb + u": A, B"_s);
        QCOMPARE(Words::creditsLine({}, {u"B"_s}), u"Dessin"_s + nb + u": B"_s);
        QCOMPARE(Words::volumesCredited(u"Elfes"_s), u"Tomes d’Elfes"_s + nb + u"· crédits"_s);
        QCOMPARE(Words::volumesCredited(u"Écume"_s), u"Tomes d’Écume"_s + nb + u"· crédits"_s);
        QCOMPARE(Words::volumesCredited(u"Nains"_s), u"Tomes de Nains"_s + nb + u"· crédits"_s);
        // A « y » said as a consonant keeps its « de ».
        QCOMPARE(Words::volumesCredited(u"Yoko Tsuno"_s),
                 u"Tomes de Yoko Tsuno"_s + nb + u"· crédits"_s);
        QCOMPARE(Words::creditsFooter(12), u"12 auteurs au total"_s);
        QCOMPARE(Words::creditsFooter(1), u"1 auteur au total"_s);
        // What holds a series back comes first, and nothing else is counted as missing.
        QCOMPARE(Words::creditsFooter(12, 2),
                 u"2 valeurs manquent encore"_s + nb + u"· 12 auteurs au total"_s);
        QStringList twelve;
        for (const QChar letter : u"ABCDEFGHIJKL"_s)
            twelve << u"Auteur "_s + letter;
        QCOMPARE(Words::creditsListed(twelve), u"Auteur A, Auteur B, Auteur C et 9 autres"_s);
        QCOMPARE(Words::creditsListed(twelve.first(4)),
                 u"Auteur A, Auteur B, Auteur C et 1 autre"_s);
        QCOMPARE(Words::creditsListed(twelve.first(2)), u"Auteur A et Auteur B"_s);
        QCOMPARE(Words::creditsListed(twelve.first(1)), u"Auteur A"_s);

        QCOMPARE(Words::ordersSummary(1, 5, 2),
                 u"1 univers · 5 séries · universe.json et 2 ordres de lecture"_s);
        QCOMPARE(Words::ordersSummary(1, 1, 1),
                 u"1 univers · 1 série · universe.json et 1 ordre de lecture"_s);
        QCOMPARE(Words::ordersCopied(arran, u"Tout Aquilon"_s),
                 u"«"_s + nb + u"Tout Aquilon"_s + nb + u"» recopie les étapes de "_s + quoted
                     + nb + u"; les inclure à la place laisserait un seul endroit à tenir à jour."_s);

        for (const QString &one :
             {Words::ordersCopied(arran, arran),
              Words::volumesCredited(u"Elfes"_s)})
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
    }

    /// The window of a volume's chapters: its count agrees with its noun, a separator « · »
    /// is held to the word before it, and an arc says where it runs or where it opens.
    void the_chapters_window_says_its_count_and_its_arcs()
    {
        const QString nb = Words::Nbsp;
        QCOMPARE(Words::chaptersCount(12, 188), u"12 chapitres"_s + nb + u"· 188 pages"_s);
        QCOMPARE(Words::chaptersCount(1, 1), u"1 chapitre"_s + nb + u"· 1 page"_s);
        QCOMPARE(Words::chaptersCount(0, -1), u"0 chapitre"_s);
        QCOMPARE(Words::chaptersArcRuns(1, 14, 3), u"chapitres 1 à 14, sur 3 tomes"_s);
        QCOMPARE(Words::chaptersArcRuns(1, 4, 1), u"chapitres 1 à 4, sur 1 tome"_s);
        QCOMPARE(Words::chaptersArcStarts(7, 114), u"chapitre 7, page 114"_s);
        QCOMPARE(Words::chaptersArcStarts(7.5, std::nullopt), u"chapitre 7,5"_s);
        QCOMPARE(Words::chaptersArcState(false), u"se poursuit"_s);
        QCOMPARE(Words::chaptersArcState(true), u"commence ici"_s);
        // The server's own, `DEFAULT_CHAPTER_LABEL`.
        QCOMPARE(Words::defaultChapterLabel(), u"Chap."_s + nb + u"{n}"_s);
        QCOMPARE(Words::chapterLabelHint(),
                 u"{n} est le numéro, {n:000} le complète de zéros (Chap.007)"_s + nb
                     + u"; sans {n}, le numéro suit le nom."_s);
        QCOMPARE(Words::chaptersAdd(), u"+"_s + nb + u"Chapitre"_s);
        QCOMPARE(Words::chaptersWindowTitle(u"Tome 2"_s), u"Chapitres du tome 2"_s);
        QCOMPARE(Words::chaptersWindowTitle(u"Le Grand Livre"_s), u"Chapitres de «"_s + nb + u"Le Grand Livre"_s + nb + u"»"_s);
        QVERIFY(!Words::chaptersArcsNote().contains(u'\''));
    }

    /// What the green asterisk after a field's name means, said once at the right of the bar:
    /// a required field was only told apart by the red it wore when empty, so a filled one
    /// looked as optional as a summary.
    void the_required_legend_says_what_the_asterisk_means()
    {
        QCOMPARE(Words::requiredLegend(), u"obligatoire"_s);
    }

    /// The pills, the computed credits and the orders as the sheet draws them: what an empty
    /// list offers by the field it is, the × of a word said with its field — the colon held to
    /// it, the word held in its guillemets — and each label with its accented capital.
    void the_words_of_pills_credits_and_orders_on_a_sheet()
    {
        const QString nb = Words::Nbsp;
        QCOMPARE(Words::addWord(u"tags"_s), u"+ Étiquette"_s);
        // A list of names says what it waits for in words, inside its box (planche 2m).
        QCOMPARE(Words::addWord(u"authors"_s), u"Ajouter un nom"_s);
        QCOMPARE(Words::addWord(u"artists"_s), u"Ajouter un nom"_s);
        QCOMPARE(Words::addWord(u"genres"_s), u"+ Genre"_s);
        QCOMPARE(Words::removeWordFrom(u"Étiquettes"_s, u"Terres d’Arran"_s),
                 u"Étiquettes"_s + nb + u": retirer «"_s + nb + u"Terres d’Arran"_s + nb + u"»"_s);
        QCOMPARE(Words::seriesCredits(), u"Auteurs de la série"_s);
        QCOMPARE(Words::showEveryCredit(), u"Voir tous les auteurs"_s);
        QCOMPARE(Words::foldTheCredits(), u"Replier les auteurs"_s);
        QCOMPARE(Words::readingOrders(), u"Ordres de lecture"_s);
        QCOMPARE(Words::defaultOrder(), u"Par défaut"_s);
        QCOMPARE(Words::subsetOrder(), u"Sous-ensemble"_s);
    }

    /// What the order editor says: its footer counts what is written and what is read once
    /// flattened, its button counts the orders it saves, a loop is named by both orders, and
    /// a guillemet is held to the name it quotes.
    void the_words_of_the_order_editor()
    {
        const QString nb = Words::Nbsp;
        const auto quoted = [&nb](const QString &name) { return u"«"_s + nb + name + nb + u"»"_s; };
        const QString arran = u"Terres d’Arran"_s;
        const QString tout = u"Tout Aquilon"_s;
        QCOMPARE(Words::orderFooter(5, 7),
                 u"5 étapes écrites"_s + nb + u"· 7 une fois aplati"_s);
        QCOMPARE(Words::orderFooter(1, 1), u"1 étape écrite"_s + nb + u"· 1 une fois aplati"_s);
        QCOMPARE(Words::orderFooter(0, 0), u"0 étape écrite"_s + nb + u"· 0 une fois aplati"_s);
        QCOMPARE(Words::saveOrders(1), u"Enregistrer l’ordre"_s);
        QCOMPARE(Words::saveOrders(0), u"Enregistrer l’ordre"_s);
        QCOMPARE(Words::saveOrders(2), u"Enregistrer les ordres"_s);
        QCOMPARE(Words::includeWouldLoop(arran, tout),
                 u"Dans "_s + quoted(arran) + u", inclure "_s + quoted(tout)
                     + u" ramènerait à "_s + quoted(arran) + u"."_s);
        QCOMPARE(Words::inheritedFrom(arran),
                 u"Lu dans "_s + quoted(arran) + nb + u"· se modifie là-bas"_s);
        QCOMPARE(Words::includeStep(arran), u"Inclure "_s + quoted(arran));
        QCOMPARE(Words::orderUnit({}), u"Œuvre entière"_s);
        QCOMPARE(Words::orderUnit(u"VOLUME"_s), u"Tomes"_s);
        QCOMPARE(Words::orderUnit(u"CHAPTER"_s), u"Chapitres"_s);
        QCOMPARE(Words::rangeBackwards(),
                 u"La plage va à rebours"_s + nb + u": son premier numéro passe le dernier."_s);
        QCOMPARE(Words::rangeNeedsEdition(u"Elfes"_s),
                 quoted(u"Elfes"_s) + u" a plusieurs éditions, et leurs tomes ne se comptent pas"
                                      u" de la même façon"_s
                     + nb + u": choisissez laquelle."_s);
        QCOMPARE(Words::chapterRangeNamesNoEdition(),
                 u"Un chapitre est le même dans chaque édition"_s + nb
                     + u": une plage de chapitres n’en nomme aucune."_s);
        QCOMPARE(Words::orderPastTheCeiling(),
                 u"Le serveur ne lirait pas cet ordre en entier"_s + nb
                     + u": il dépasserait ce qu’un univers peut tenir une fois aplati."_s);
        QCOMPARE(Words::includeExplained(),
                 u"L’étape nomme un ordre du même univers"_s + nb
                     + u"; ses étapes sont lues à sa place, à jour."_s);
        QCOMPARE(Words::followsIt(arran, tout),
                 u"Si "_s + quoted(arran) + u" change, "_s + quoted(tout) + u" suit."_s);
        QCOMPARE(Words::nothingCopied(),
                 u"Rien n’est recopié"_s + nb + u": il n’y a qu’un endroit à tenir à jour."_s);
        QCOMPARE(Words::absentFromDrop(),
                 u"Absente de ce dépôt"_s + nb
                     + u": l’étape est gardée, l’œuvre est peut-être déjà sur le serveur."_s);
        QCOMPARE(Words::removeStep(u"Elfes"_s), u"Retirer "_s + quoted(u"Elfes"_s));
        QCOMPARE(Words::orderDisregarded(u"Doublon"_s),
                 quoted(u"Doublon"_s) + u" porte l’identifiant d’un ordre écrit avant lui"_s + nb
                     + u": le serveur ne le lit pas, et rien ne peut l’inclure."_s);
        QCOMPARE(Words::noEdition(), u"Aucune"_s);
        QCOMPARE(Words::chooseIncludedOrder(), u"Choisir l’ordre à inclure"_s);
        QCOMPARE(Words::flatSteps(7), u"7 étapes"_s);
        QCOMPARE(Words::flatSteps(1), u"1 étape"_s);
        QCOMPARE(Words::stepNumbered(2), u"Étape 2"_s);
        QCOMPARE(Words::addWorkStep(), u"+ Une œuvre"_s);
        QCOMPARE(Words::keepInclusion(), u"Garder l’inclusion"_s);
    }

    /// An inclusion the announcement refuses is said by its order and its step, counted from 1
    /// as a reader counts, with the colon held to its word and the name inside guillemets held.
    void a_refused_inclusion_names_its_order_its_step_and_why()
    {
        const QString quoted = u"«"_s + Words::Nbsp + u"nowhere"_s + Words::Nbsp + u"»"_s;
        const QString named = Words::orderRefused(u"a"_s, 2, Orders::Refusal::NamesNothing,
                                                  u"nowhere"_s);
        QVERIFY2(named.startsWith(u"Ordre «"_s + Words::Nbsp + u"a"_s + Words::Nbsp +
                                  u"», étape 2"_s),
                 qPrintable(named));
        QVERIFY2(named.contains(Words::Nbsp + u": "_s), qPrintable(named));
        QVERIFY2(named.contains(quoted), qPrintable(named));
        const QStringList all{
            named, Words::orderRefused(u"a"_s, 1, Orders::Refusal::CarriesMore, {}),
            Words::orderRefused(u"a"_s, 3, Orders::Refusal::ClosesLoop, u"b"_s),
            Words::ordersPastTheCeiling()};
        for (const QString &one : all) {
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
            QVERIFY2(!one.endsWith(u'.'), qPrintable(one));
        }
        QCOMPARE((QSet<QString>(all.cbegin(), all.cend())).size(), 4);
    }

    /// A duplicate number is written the way the rest of Leaf writes one: « 686,5 », with a
    /// comma, never the « 686.5 » a bare `QString::number` would print.
    void a_duplicate_number_is_written_in_french()
    {
        QCOMPARE(Words::sameNumberTwice(4), u"Un autre fichier porte aussi le numéro 4"_s);
        QCOMPARE(Words::sameNumberTwice(686.5),
                 u"Un autre fichier porte aussi le numéro 686,5"_s);
    }

    /// What a sheet says when a file could not be read: each one a sentence, none with a
    /// straight apostrophe, and the archive's own trouble kept in front of what it costs.
    void what_could_not_be_read_on_a_sheet_says_what_it_costs()
    {
        const QString archive = Words::archiveUnreadable(Words::notAnArchive());
        QVERIFY(archive.startsWith(Words::notAnArchive()));
        QVERIFY(archive.size() > Words::notAnArchive().size());
        QVERIFY(!Words::archiveUnreadable({}).isEmpty());
        QVERIFY(Words::sidecarUnreadable(u"work.json"_s)
                    .contains(u"«"_s + Words::Nbsp + u"work.json"_s + Words::Nbsp + u"»"_s));
        for (const QString &one : {archive, Words::comicInfoUnreadable(),
                                   Words::sidecarUnreadable(u"work.json"_s),
                                   Words::oneShotUnreadable()}) {
            QVERIFY2(one.endsWith(u'.'), qPrintable(one));
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
        }
    }

    // ——— Le cadre de vérification ———————————————————————————————————————————————

    /// The line under « Importer » says what was dropped and where its values come from. A
    /// universe nobody dropped is not « 0 univers », and one file is « 1 fichier », not
    /// « 1 fichiers ».
    void the_line_under_the_title_counts_what_was_dropped_and_names_its_source()
    {
        QCOMPARE(Words::apportSummary(0, 1, 14, Words::Source::ComicInfo),
                 u"1 série · 14 fichiers · ComicInfo.xml"_s);
        QCOMPARE(Words::apportSummary(1, 2, 42, Words::Source::Leaf),
                 u"1 univers · 2 séries · 42 fichiers · JSON Leaf"_s);
        QCOMPARE(Words::apportSummary(0, 1, 1, Words::Source::Nothing),
                 u"1 série · 1 fichier · aucune information"_s);
        QCOMPARE(Words::apportSummary(2, 3, 5, Words::Source::Several),
                 u"2 univers · 3 séries · 5 fichiers · plusieurs sources"_s);
    }

    /// A yes-or-no value of a declaration is worded in `Words`, in lower case, and a number
    /// with a fraction is written with the language's own separator: « 2,5 » and not « 2.5 ».
    void a_declared_yes_or_no_and_a_decimal_number_are_words_of_the_language()
    {
        QCOMPARE(Words::yes(), u"oui"_s);
        QCOMPARE(Words::no(), u"non"_s);
        QCOMPARE(Words::decimal(2.5), u"2,5"_s);
        QCOMPARE(Words::decimal(12), u"12"_s);
    }

    /// What a field lacking a value reads, and the fields by name, capital and accent included.
    void a_missing_field_and_the_fields_are_one_word_each()
    {
        QCOMPARE(Words::missing(), u"Manquant"_s);
        QCOMPARE(Words::notFilledIn(), u"Non renseigné"_s);
        QCOMPARE(Words::fieldLabel(u"readingDirection"_s, Manifest::Level::Work),
                 u"Sens de lecture"_s);
        QCOMPARE(Words::fieldLabel(u"volumeCount"_s, Manifest::Level::Work), u"Tomes prévus"_s);
        QCOMPARE(Words::fieldLabel(u"publisher"_s, Manifest::Level::Edition), u"Éditeur"_s);
        // A key this client has not been taught is shown by its name rather than as nothing.
        QCOMPARE(Words::fieldLabel(u"ageRating"_s, Manifest::Level::Work), u"ageRating"_s);
    }

    /// A credit is named by its role at every level: « Scénario » and « Dessin » on a series
    /// as on its volumes — a series' « Auteurs » beside its volumes' « Scénario » read as two
    /// fields for one. A tag is « Étiquette », which is not a genre.
    void credits_and_tags_are_named_by_what_they_are_on_the_sheet_that_holds_them()
    {
        for (const Manifest::Level level :
             {Manifest::Level::Volume, Manifest::Level::Chapter, Manifest::Level::Book})
            QCOMPARE(Words::fieldLabel(u"authors"_s, level), u"Scénario"_s);
        QCOMPARE(Words::fieldLabel(u"authors"_s, Manifest::Level::Work), u"Scénario"_s);
        QCOMPARE(Words::fieldLabel(u"artists"_s, Manifest::Level::Volume), u"Dessin"_s);
        QCOMPARE(Words::fieldLabel(u"artists"_s, Manifest::Level::Work), u"Dessin"_s);
        QCOMPARE(Words::fieldLabel(u"tags"_s, Manifest::Level::Work), u"Étiquettes"_s);
    }

    /// The search over the list says what it finds, and the whole drop what its identical
    /// lines spare: « identique » agrees with the count, « non renvoyés » with the bytes.
    void the_frame_says_what_it_searches_and_what_is_spared()
    {
        QCOMPARE(Words::searchTheDrop(), u"Chercher une série, un auteur…"_s);
        QCOMPARE(Words::identicalSpared(1, 9), u"1 identique\u00A0: 9 o non renvoyés"_s);
        QCOMPARE(Words::identicalSpared(15, 22LL * 1024 * 1024 * 1024),
                 u"15 identiques\u00A0: 22,0 Gio non renvoyés"_s);
    }

    /// What the ticks say: « cochée » agrees with the count, and the note says why a name
    /// or a number is never offered for every series at once.
    void the_ticked_series_are_counted_and_the_grouped_values_explained()
    {
        QCOMPARE(Words::forTicked(1), u"Pour la série cochée"_s);
        QCOMPARE(Words::forTicked(4), u"Pour les 4 cochées"_s);
        QCOMPARE(Words::applyToTicked(1), u"Appliquer à la série"_s);
        QCOMPARE(Words::applyToTicked(4), u"Appliquer aux 4"_s);
        QCOMPARE(Words::leaveUnchanged(), u"Ne pas changer"_s);
        QCOMPARE(Words::groupedActions(), u"actions groupées"_s);
        QCOMPARE(Words::groupedNote(),
                 u"Une valeur choisie ici est écrite dans chacune des séries cochées. Les "
                 u"noms et les numéros se règlent une série à la fois\u00A0: ils ne se "
                 u"copient pas."_s);
        QCOMPARE(Words::tickAll(), u"Tout"_s);
        QCOMPARE(Words::reviewNext(), u"Prochain point à vérifier"_s);
        QCOMPARE(Words::groupedOutcome(4, 0, 0), u"4 séries changées."_s);
        QCOMPARE(Words::groupedOutcome(1, 0, 0), u"1 série changée."_s);
        QCOMPARE(Words::groupedOutcome(3, 1, 0),
                 u"3 séries changées, 1 qui portait déjà ces valeurs."_s);
        QCOMPARE(Words::groupedOutcome(0, 2, 1),
                 u"Aucune série changée, 2 qui portaient déjà ces valeurs, 1 qui ne peut "
                 u"plus être corrigée."_s);
        QCOMPARE(Words::tickedCount(0), u"Aucune série cochée"_s);
        QCOMPARE(Words::tickedCount(1), u"1 série cochée"_s);
        QCOMPARE(Words::tickedCount(4), u"4 séries cochées"_s);
    }

    /// How far the walk has come, kept whole on one line: « 23 / » left at the end of a line
    /// and « 50 dossiers lus » at the start of the next read as two numbers.
    void the_frame_counts_the_folders_read_without_breaking_the_count()
    {
        QCOMPARE(Words::foldersRead(23, 50), u"23 / 50 dossiers lus"_s);
        QCOMPARE(Words::foldersRead(0, 1), u"0 / 1 dossier lu"_s);
        QCOMPARE(Words::whileRead(u"2 univers"_s, 23, 50),
                 u"2 univers · "_s + Words::foldersRead(23, 50));
    }

    /// What waits is counted by why, and said not to hold back the rest: « attendent »,
    /// « Elles » and « retiennent » agree with the whole, each reason keeps its own count.
    void the_series_left_waiting_are_counted_by_why_in_the_singular_and_the_plural()
    {
        QCOMPARE(Words::waitingSeries(0, 0, 0), QString());
        QCOMPARE(Words::waitingSeries(2, 1, 0),
                 u"3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne "
                 u"retiennent pas les autres."_s);
        QCOMPARE(Words::waitingSeries(1, 0, 0),
                 u"1 série attend : 1 à compléter. Elle ne retient pas les autres."_s);
        QCOMPARE(Words::waitingSeries(0, 1, 0),
                 u"1 série attend : 1 encore en lecture. Elle ne retient pas les autres."_s);
        QCOMPARE(Words::waitingSeries(0, 0, 1),
                 u"1 série attend : 1 en échec. Elle ne retient pas les autres."_s);
        QCOMPARE(Words::waitingSeries(1, 2, 1),
                 u"4 séries attendent : 1 à compléter, 2 encore en lecture, 1 en échec. "
                 u"Elles ne retiennent pas les autres."_s);
    }

    /// A card refused is said by one word on its line, and taken away by another.
    void a_failed_card_is_named_and_removed_in_a_word()
    {
        QCOMPARE(Words::failedChip(), u"Échec"_s);
        QCOMPARE(Words::removeIt(), u"Retirer"_s);
    }

    /// The frame's fixed labels: the apostrophe of « Tout l’apport » is the typographic one,
    /// like every other in this file.
    void the_frame_names_its_tree_and_its_filters()
    {
        QCOMPARE(Words::apport(), u"Apport"_s);
        QCOMPARE(Words::wholeApport(), u"Tout l’apport"_s);
        QCOMPARE(Words::withoutUniverse(), u"Sans univers"_s);
        QCOMPARE(Words::seriesOfTheUniverse(), u"Séries de l’univers"_s);
        QCOMPARE(Words::volumesOf(u"Blue Period"_s), u"Tomes de Blue Period"_s);
        // Elided as the credited title over the same list is: « Tomes de Elfes » was the other.
        QCOMPARE(Words::volumesOf(u"Elfes"_s), u"Tomes d’Elfes"_s);
        QCOMPARE(Words::volumesOf(u"Œdipe"_s), u"Tomes d’Œdipe"_s);
        QCOMPARE(Words::volumesOf(u"Yoko Tsuno"_s), u"Tomes de Yoko Tsuno"_s);
        QCOMPARE(Words::reviewFilter(Words::Reviewed::All), u"Tout"_s);
        QCOMPARE(Words::reviewFilter(Words::Reviewed::ToReview), u"À revoir"_s);
        QCOMPARE(Words::reviewFilter(Words::Reviewed::Ready), u"Prêtes"_s);
        QCOMPARE(Words::reviewFilter(Words::Reviewed::Identical), u"Identiques"_s);
        QCOMPARE(Words::reviewGroup(Words::Reviewed::ToReview, 2), u"À revoir · 2"_s);
        QCOMPARE(Words::showIt(), u"Afficher"_s);
        QCOMPARE(Words::hideIt(), u"Masquer"_s);
        QCOMPARE(Words::nothingToImport(), u"Rien à importer"_s);
    }

    /// The folded group of identical files says how many and what they spare, singular or
    /// plural — the bytes are the point: « déjà là » alone does not say why it is quick.
    void the_identical_group_says_how_many_and_what_they_spare()
    {
        QCOMPARE(Words::identicalGroup(1, 9), u"Identiques · 1 · 9 o non renvoyés"_s);
        QCOMPARE(Words::identicalGroup(12, 3 * 1024), u"Identiques · 12 · 3 Kio non renvoyés"_s);
    }

    /// What the rail says under the tree: how many ComicInfo.xml will be converted, the verb
    /// agreeing with the count, or that everything is already said.
    void the_rail_note_agrees_with_how_many_files_it_converts()
    {
        const QString then = u"il sera converti en entry.json, puis retiré."_s;
        QCOMPARE(Words::comicInfoConverted(1),
                 u"Le nouveau fichier a un ComicInfo.xml"_s + Words::Nbsp + u": "_s + then);
        QCOMPARE(Words::comicInfoConverted(2),
                 u"Les 2 nouveaux fichiers ont un ComicInfo.xml"_s + Words::Nbsp + u": "_s + then);
        QCOMPARE(Words::everythingSaid(),
                 u"Univers, séries, éditions et tomes disent déjà ce qu’ils sont."_s);
    }

    /// The sentences of a reimport agree in number, and every colon keeps its non-breaking
    /// space.
    void a_reimport_agrees_in_number_and_keeps_its_colons()
    {
        QCOMPARE(Words::aimedChanges(1, 0, 0), u"1 ajouté"_s);
        QCOMPARE(Words::aimedChanges(2, 1, 3), u"2 ajoutés · 1 remplacé · 3 absents"_s);
        QCOMPARE(Words::aimedChanges(0, 2, 1), u"2 remplacés · 1 absent"_s);
        QCOMPARE(Words::applyChanges(1), u"Appliquer 1 changement"_s);
        QCOMPARE(Words::applyChanges(8), u"Appliquer 8 changements"_s);
        QCOMPARE(Words::infosChanged(1), u"1 info modifiée"_s);
        QCOMPARE(Words::infosChanged(4), u"4 infos modifiées"_s);
        QCOMPARE(Words::aimedVolumeNote(u"2"_s), u"Cible : le tome 2"_s);
        QCOMPARE(Words::reimportSeriesHolds(u"Édition française"_s, 1),
                 u"Série · Édition française · 1 tome dans la bibliothèque"_s);
        QCOMPARE(Words::pagesGoFromTo(196, 200, true), u"196 → 200 pages · progression gardée"_s);
        QCOMPARE(Words::pagesGoFromTo(196, 200, false), u"196 → 200 pages"_s);
        QCOMPARE(Words::titleAdded(u"Le ciel"_s), u"titre ajouté « Le ciel »"_s);
        QCOMPARE(Words::comicInfoSays(u"5"_s, 204), u"ComicInfo : Tome 5 · 204 p."_s);
        QCOMPARE(Words::chaptersSpan(3, u"5"_s, u"7"_s), u"3 (5 à 7)"_s);
        QCOMPARE(Words::progressStays(u"2"_s),
                 u"Votre progression appartient au tome 2 : elle ne bouge pas."_s);
        QCOMPARE(Words::identicalNothingToDo(9), u"Identiques · 9 · rien à faire"_s);
    }

    /// « Réimporter le tome Tome 2 » : a volume called « Tome 2 » on its folder was introduced
    /// by the word it already said. A name that holds the word is shown as it is — in any case,
    /// at the start of a line and inside a sentence — and a bare number still gets it.
    void a_volume_named_with_the_word_tome_is_not_introduced_by_it()
    {
        QCOMPARE(Words::reimportVolume(u"2"_s), u"Réimporter le tome 2"_s);
        QCOMPARE(Words::reimportVolume(u"Tome 2"_s), u"Réimporter le Tome 2"_s);
        QCOMPARE(Words::reimportVolume(u"tome 2"_s), u"Réimporter le tome 2"_s);
        QCOMPARE(Words::aimedVolumeNote(u"Tome 2"_s), u"Cible : le Tome 2"_s);
        QCOMPARE(Words::volumeNumbered(u"2"_s), u"Tome 2"_s);
        QCOMPARE(Words::volumeNumbered(u"Tome 2"_s), u"Tome 2"_s);
        QCOMPARE(Words::filePutAtVolume(u"Tome 5"_s), u"Ranger au Tome 5"_s);
        QCOMPARE(Words::fileIsAnotherVolume(u"Tome 5"_s, u"2"_s),
                 u"Ce fichier est le Tome 5, pas le tome 2."_s);
        QCOMPARE(Words::volumeIsReplaced(u"2"_s, u"Tome 2"_s),
                 u"Le tome 2 est remplacé. Le Tome 2 reste intact."_s);
        QCOMPARE(Words::replaceChapterTitle(u"Tome 2"_s), u"Remplacer un chapitre du Tome 2"_s);
        QCOMPARE(Words::spliceFooter(u"Tome 2"_s), u"L’archive du Tome 2 est réécrite une fois."_s);
    }

    /// « Blue Period existe déjà : 12 tomes sur 14 » — the count agrees, and the colon keeps
    /// its non-breaking space.
    void a_series_already_held_says_how_much_of_it()
    {
        QCOMPARE(Words::alreadyHeld(u"Blue Period"_s, 12, 14),
                 u"Blue Period existe déjà"_s + Words::Nbsp + u": 12 tomes sur 14"_s);
        QCOMPARE(Words::alreadyHeld(u"Blue Period"_s, 1, 14),
                 u"Blue Period existe déjà"_s + Words::Nbsp + u": 1 tome sur 14"_s);
    }

    /// Under a sheet's title: its level, and where the essential came from, the participle
    /// agreeing with the level — « Série · lue », « Univers · lu ».
    void a_sheet_says_its_level_and_where_it_was_read()
    {
        QCOMPARE(Words::sheetSubtitle(Manifest::Level::Work, u"ComicInfo.xml"_s, false),
                 u"Série · lue dans ComicInfo.xml"_s);
        QCOMPARE(Words::sheetSubtitle(Manifest::Level::Universe, u"universe.json"_s, false),
                 u"Univers · lu dans universe.json"_s);
        QCOMPARE(Words::sheetSubtitle(Manifest::Level::Volume, u"Tome 3.cbz"_s, true),
                 u"Tome · deviné d’après son nom"_s);
        QCOMPARE(Words::sheetSubtitle(Manifest::Level::Edition, {}, false),
                 u"Édition · rien n’est dit"_s);
    }

    /// The footer counts what is still missing and what will be rewritten, each agreeing
    /// with its own count: « 1 valeur manque encore · 2 archives seront réécrites ».
    void the_footer_agrees_with_both_its_counts()
    {
        QCOMPARE(Words::reviewFooter(1, 2),
                 u"1 valeur manque encore · 2 archives seront réécrites"_s);
        QCOMPARE(Words::reviewFooter(2, 1),
                 u"2 valeurs manquent encore · 1 archive sera réécrite"_s);
        QCOMPARE(Words::reviewFooter(0, 0), u"Rien ne manque · aucune archive réécrite"_s);
        // The writer and the drawer of a series count as the values they are.
        QCOMPARE(Words::lackingValues(2), u"2 valeurs manquent encore"_s);
        QCOMPARE(Words::lackingValues(1), u"1 valeur manque encore"_s);
        QCOMPARE(Words::lackingValues(0), u"Rien ne manque"_s);
        // Nothing travels and a declaration will still be written: the button says only
        // what it does, not « Importer 0 tome ».
        QCOMPARE(Words::importVolumes(0), u"Importer"_s);
        QCOMPARE(Words::importVolumes(1), u"Importer 1 tome"_s);
        QCOMPARE(Words::importVolumes(2), u"Importer 2 tomes"_s);
    }

    /// The words of the way through an import: its three steps and the three buttons that
    /// walk them — « Suivant » on, « Précédent » back, « Importer » at the last.
    void the_steps_of_an_import_are_named_in_french()
    {
        QCOMPARE(Words::importStep(1), u"Choisir"_s);
        QCOMPARE(Words::importStep(2), u"Vérifier"_s);
        QCOMPARE(Words::importStep(3), u"Envoyer"_s);
        QCOMPARE(Words::next(), u"Suivant"_s);
        QCOMPARE(Words::previous(), u"Précédent"_s);
        QCOMPARE(Words::importIt(), u"Importer"_s);
        QCOMPARE(Words::importAll(), u"Importer tout"_s);
        QCOMPARE(Words::finishIt(), u"Terminer"_s);
        QCOMPARE(Words::closeIt(), u"Fermer"_s);
    }

    /// A webtoon of 120 chapters read « 120 tomes » on every line of its import: the kind of
    /// what is counted is decided once (`entriesOf`) and each sentence takes its noun from it.
    void the_import_counts_chapters_as_chapters_and_a_mixture_as_elements()
    {
        using Words::Entries;
        const QString nbsp = Words::Nbsp;
        QCOMPARE(Words::entriesOf(0, 120), Entries::Chapters);
        QCOMPARE(Words::entriesOf(14, 0), Entries::Volumes);
        QCOMPARE(Words::entriesOf(3, 2), Entries::Mixed);
        // Nothing known is not volumes: the generic word is the one that is never wrong.
        QCOMPARE(Words::entriesOf(0, 0), Entries::Mixed);

        QCOMPARE(Words::recapTitle(120, Entries::Chapters),
                 u"Prêt à envoyer"_s + nbsp + u": 120 chapitres"_s);
        QCOMPARE(Words::recapTitle(1, Entries::Chapters),
                 u"Prêt à envoyer"_s + nbsp + u": 1 chapitre"_s);
        QCOMPARE(Words::recapTitle(5, Entries::Mixed),
                 u"Prêt à envoyer"_s + nbsp + u": 5 éléments"_s);
        QCOMPARE(Words::recapVolumes(Entries::Chapters), u"Chapitres"_s);
        QCOMPARE(Words::recapVolumes(Entries::Mixed), u"Éléments"_s);
        QVERIFY(Words::recapVerifies(Entries::Chapters).contains(u"un chapitre qui diffère"_s));
        QVERIFY(Words::recapVerifies(Entries::Mixed).contains(u"un élément qui diffère"_s));
        QCOMPARE(Words::verifyEachFile(Entries::Chapters),
                 u"Vérifier que chaque chapitre arrive intact"_s);
        QCOMPARE(Words::verifyEachFile(Entries::Mixed),
                 u"Vérifier que chaque élément arrive intact"_s);
        QCOMPARE(Words::checkingAll(true, 76, 120, Entries::Chapters),
                 u"Vérification"_s + nbsp + u": 76 chapitres sur 120"_s);
        QCOMPARE(Words::checkingAll(false, 1, 120, Entries::Mixed),
                 u"Lecture"_s + nbsp + u": 1 élément sur 120"_s);
        QCOMPARE(Words::checking(12, 68, Entries::Chapters), u"Vérification · 12/68 chapitres"_s);
        QCOMPARE(Words::reading(0, 1, Entries::Mixed), u"Lecture · 0/1 élément"_s);
        QCOMPARE(Words::sendingTitle(4, 12, Entries::Chapters),
                 u"Envoi en cours"_s + nbsp + u": 4 chapitres sur 12"_s);
        QCOMPARE(Words::sentTitle(120, 120, Entries::Chapters),
                 u"Envoi terminé"_s + nbsp + u": 120 chapitres"_s);
        QCOMPARE(Words::sentTitle(4, 12, Entries::Mixed),
                 u"Envoi interrompu"_s + nbsp + u": 4 éléments sur 12"_s);
        QCOMPARE(Words::whatLanded(1, 0, 0, 0, Entries::Chapters), u"1 chapitre envoyé"_s);
        QCOMPARE(Words::whatLanded(3, 0, 0, 0, Entries::Mixed), u"3 éléments envoyés"_s);
        QCOMPARE(Words::nodeHolds(120, 1048576, Entries::Chapters),
                 u"120 chapitres\u00A0· 1,0 Mio"_s);
        QCOMPARE(Words::seriesHolds(2, 120, 1048576, Entries::Chapters),
                 u"2 éditions\u00A0· 120 chapitres\u00A0· 1,0 Mio"_s);
        QCOMPARE(Words::heldNamed(u"Cohabitation"_s, 3, 14, Entries::Chapters),
                 u"Cohabitation existe déjà dans la bibliothèque"_s + nbsp
                     + u": 3 chapitres sur 14. Cet apport sera traité comme un réimport."_s);
        QCOMPARE(Words::holdsReplacements(1, 0, Entries::Chapters), u"1 chapitre remplaçable"_s);
        QCOMPARE(Words::holdsReplacements(6, 2, Entries::Chapters),
                 u"2 chapitres seront remplacés"_s);
        QCOMPARE(Words::holdsReplacements(6, 0, Entries::Mixed), u"6 éléments remplaçables"_s);
        QCOMPARE(Words::volumesOf(u"Cohabitation"_s, Entries::Chapters),
                 u"Chapitres de Cohabitation"_s);
        QCOMPARE(Words::volumesOf(u"Elfes"_s, Entries::Mixed), u"Éléments d’Elfes"_s);
        QCOMPARE(Words::dropProgress({1, 4, 1, 37, 120, true, 0, 5, Entries::Chapters}),
                 Words::checkingAll(true, 37, 120, Entries::Chapters));
    }

    /// The same `volumeCount` in the file, said by the word of what the series holds.
    void the_announced_count_of_a_series_of_chapters_says_chapters()
    {
        using Words::Entries;
        const auto level = Manifest::Level::Work;
        QCOMPARE(Words::fieldLabel(u"volumeCount"_s, level), u"Tomes prévus"_s);
        QCOMPARE(Words::fieldLabel(u"volumeCount"_s, level, Entries::Volumes), u"Tomes prévus"_s);
        QCOMPARE(Words::fieldLabel(u"volumeCount"_s, level, Entries::Chapters),
                 u"Chapitres prévus"_s);
        QCOMPARE(Words::fieldLabel(u"medium"_s, level), u"Type"_s);
        QCOMPARE(Words::editedCount(true), u"Nombre de chapitres"_s);
        QCOMPARE(Words::editedCount(false), u"Nombre de tomes"_s);
        QCOMPARE(Words::editedCount(false, true), u"Nombre d’albums"_s);
        QCOMPARE(Words::editEntryTitle(Words::Noun::Chapter), u"Modifier le chapitre"_s);
        QCOMPARE(Words::editEntryTitle(Words::Noun::Volume), u"Modifier le tome"_s);
        QCOMPARE(Words::medium(Api::Medium::Artbook), u"Livre d’art"_s);
    }

    /// The third step counts volumes, which is what a reader counts — « 53 tomes », and not the
    /// A send that ended with a line short is not « terminé »: « Envoi terminé : 0 tome sur
    /// 76 » read as a success that had sent nothing.
    void an_ended_send_with_a_failed_line_says_it_was_interrupted()
    {
        const QString nbsp = Words::Nbsp;
        QCOMPARE(Words::sentTitle(0, 76), u"Envoi interrompu"_s + nbsp + u": 0 tome sur 76"_s);
        QCOMPARE(Words::sentTitle(69, 79), u"Envoi interrompu"_s + nbsp + u": 69 tomes sur 79"_s);
    }

    /// « 76 fichiers » the same sum was called — and says under each line what the client
    /// knows of it, separated by the one separator the rest of the import uses.
    void the_third_step_counts_volumes_and_says_what_a_line_is()
    {
        const QString nbsp = Words::Nbsp;
        QCOMPARE(Words::recapTitle(53), u"Prêt à envoyer"_s + nbsp + u": 53 tomes"_s);
        QCOMPARE(Words::recapTitle(1), u"Prêt à envoyer"_s + nbsp + u": 1 tome"_s);
        QCOMPARE(Words::recapVolumes(), u"Tomes"_s);
        QCOMPARE(Words::recapState(), u"État"_s);
        QCOMPARE(Words::sendingTitle(69, 79),
                 u"Envoi en cours"_s + nbsp + u": 69 tomes sur 79"_s);
        // No count in it: once everything is up, a number would be a count that is over.
        QCOMPARE(Words::finalisingTitle(), u"Finalisation…"_s);
        QCOMPARE(Words::sentTitle(79, 79), u"Envoi terminé"_s + nbsp + u": 79 tomes"_s);
        QCOMPARE(Words::sentAbout((qint64(1) << 30), 2),
                 Words::size((qint64(1) << 30)) + u" envoyés · 2 lignes en échec"_s);
        QCOMPARE(Words::percentSent(0.466), u"46"_s + nbsp + u"%"_s);
        QCOMPARE(Words::percentSent(1.0), u"100"_s + nbsp + u"%"_s);
        QCOMPARE(Words::percentSent(-1.0), u"0"_s + nbsp + u"%"_s);

        using Level = Manifest::Level;
        QCOMPARE(Words::lineAbout(Level::Work, 0, 2, u"sera créée"_s, 0),
                 u"Série · 2 éditions · sera créée · JSON Leaf lu"_s);
        QCOMPARE(Words::lineAbout(Level::Universe, 3, 5, QString(), -1),
                 u"Univers · 3 séries · 5 éditions"_s);
        QCOMPARE(Words::lineAbout(Level::Edition, 0, 0, QString(), 1),
                 u"Édition · ComicInfo.xml lu"_s);
        // Nothing read says nothing, rather than « nu » or a guess.
        QCOMPARE(Words::lineAbout(Level::Work, 0, 1, QString(), 2), u"Série · 1 édition"_s);
        QCOMPARE(Words::lineQueued(u"Série"_s), u"En attente · Série"_s);
        QCOMPARE(Words::linePaused(u"Série"_s), u"En pause · Série"_s);
        QCOMPARE(Words::importAll(), u"Importer tout"_s);
        QCOMPARE(Words::recapFoot(),
                 u"Importer tout lance l’envoi. Vous pourrez fermer la fenêtre"_s + nbsp
                     + u": il continue."_s);
    }

    /// The sentences the sheet says out loud: the reading direction nobody said, and a number
    /// typed that does not read as one — quoted, so « 12a » is seen as what was typed.
    void what_the_sheet_warns_of_is_written_in_french()
    {
        QCOMPARE(Words::readingDirectionUnsaid(),
                 u"Le sens de lecture n’est dit nulle part. Il faut le choisir"_s + Words::Nbsp
                     + u": une série lue à l’envers ne se remarque pas."_s);
        const QString typed = u"«"_s + Words::Nbsp + u"12a"_s + Words::Nbsp + u"»"_s;
        QCOMPARE(Words::notANumber(u"12a"_s, false),
                 typed + u" ne se lit pas comme un nombre."_s);
        QCOMPARE(Words::notANumber(u"12a"_s, true),
                 typed + u" ne se lit pas comme un nombre entier."_s);
        QCOMPARE(Words::notAChoice(u"12a"_s), typed + u" n’est pas une des valeurs proposées."_s);
    }

    /// What the frame says about roles, each count in the singular and in the plural:
    /// « Confirmer les 1 lectures » is what a count glued to a plural noun writes the day
    /// there is one.
    void what_the_frame_says_about_roles_agrees_with_its_counts()
    {
        const QChar n = Words::Nbsp;
        const QString dot = QString(n) + u"· "_s;
        QCOMPARE(Words::proposedApport(), u"Apport"_s + dot + u"rôle proposé"_s);
        QCOMPARE(Words::whatWillBeWritten(), u"Ce qui sera écrit"_s);
        QCOMPARE(Words::readingsPossible(2), u"Deux lectures possibles"_s);
        QCOMPARE(Words::readingsPossible(12), u"12 lectures possibles"_s);
        QCOMPARE(Words::anArchive(), u"Archive"_s);
        QCOMPARE(Words::roleHint(),
                 u"Le rôle d’un dossier se change d’un clic sur son étiquette. Les dossiers "
                 u"qu’il contient se relisent aussitôt."_s);
        QCOMPARE(Words::nothingSaid(),
                 u"Rien n’est dit"_s + n + u": tout est lu d’après la forme des dossiers"_s);
        QCOMPARE(Words::onlyABookAtTheRoot(),
                 u"Seul un livre seul peut se poser à la racine d’un univers"_s);

        QCOMPARE(Words::dropSummary(1, 100, Words::Source::Nothing),
                 u"1 dossier"_s + dot + u"100 fichiers"_s + dot + u"ni JSON ni ComicInfo.xml"_s);
        QCOMPARE(Words::dropSummary(2, 1, Words::Source::Leaf),
                 u"2 dossiers"_s + dot + u"1 fichier"_s + dot + u"JSON Leaf"_s);
        QCOMPARE(Words::rootSummary(1, 5, 2),
                 u"1 univers"_s + dot + u"5 séries"_s + dot + u"2 archives à sa racine"_s);
        QCOMPARE(Words::rootSummary(2, 1, 1),
                 u"2 univers"_s + dot + u"1 série"_s + dot + u"1 archive à leur racine"_s);

        QCOMPARE(Words::readingChip(Shape::Role::Universe, Shape::Confidence::Likely, false),
                 u"Un univers"_s + dot + u"probable"_s);
        QCOMPARE(Words::readingChip(Shape::Role::Work, Shape::Confidence::ToConfirm, false),
                 u"Une série"_s + dot + u"à confirmer"_s);
        QCOMPARE(Words::readingChip(Shape::Role::Work, Shape::Confidence::Certain, true),
                 u"Une série"_s + dot + u"nom à donner"_s);
        QCOMPARE(Words::readingChip(Shape::Role::Shelf, Shape::Confidence::Certain, false),
                 u"Une étagère"_s);

        QCOMPARE(Words::foldersHeld({{u"Elfes"_s, 4}, {u"Mages"_s, 3}}, 0),
                 u"2 dossiers"_s + n + u": Elfes (4 tomes), Mages (3 tomes)"_s);
        QCOMPARE(Words::foldersHeld({{u"Bonus"_s, 1}}, 0),
                 u"1 dossier"_s + n + u": Bonus (1 tome)"_s);
        QCOMPARE(Words::foldersHeld({}, 9), u"9 fichiers directement dedans"_s);
        QCOMPARE(Words::foldersHeld({}, 1), u"1 fichier directement dedans"_s);
        QCOMPARE(Words::foldersHeld({{u"A"_s, 1}, {u"B"_s, 2}, {u"C"_s, 3}, {u"D"_s, 4}}, 2),
                 u"4 dossiers"_s + n + u": A (1 tome), B (2 tomes), C (3 tomes) et 1 autre"_s
                     + dot + u"2 fichiers directement dedans"_s);

        QCOMPARE(Words::mostLikely(), u"Plus probable"_s);
        QCOMPARE(Words::nameToGive(), u"Nom à donner"_s);
        QCOMPARE(Words::whyTheFirst(), u"Pourquoi la première"_s);
        QCOMPARE(Words::why(), u"Pourquoi"_s);
        QCOMPARE(Words::writtenTimes(u"entry.json"_s, 84),
                 u"entry.json"_s + n + u"×"_s + n + u"84"_s);
        // A folder's name is put in as it is: « Rayon 100%2 » read as a place to fill took
        // the count of its volumes in the middle of its own name.
        QCOMPARE(Words::foldersHeld({{u"Rayon 100%2"_s, 3}}, 0),
                 u"1 dossier"_s + n + u": Rayon 100%2 (3 tomes)"_s);
        QCOMPARE(Words::writesNote(),
                 u"Une fois confirmée, la lecture est écrite dans ces fichiers"_s + n
                     + u": la forme du disque n’aura plus à être devinée."_s);

        QCOMPARE(Words::roleOption(Shape::Role::Book), u"Livre seul"_s);
        QCOMPARE(Words::roleOption(Shape::Role::Volume), u"Tome d’une série"_s);
        QCOMPARE(Words::roleOption(Shape::Role::Work), u"Série"_s);
        QCOMPARE(Words::oneShotUnreadableReason(),
                 u"Impossible"_s + n
                     + u": son oneshot.json ne se lit pas, et rien n’est écrit par-dessus."_s);
        QCOMPARE(Words::declareABook(), u"Le déclarer livre seul"_s);
        QCOMPARE(Words::declareABookDetail(),
                 u"oneshot.json est écrit dans l’archive"_s + n + u"; elle reste à la racine."_s);
        QCOMPARE(Words::fileInASeries(), u"Le ranger dans une série"_s);
        QCOMPARE(Words::unreadAtTheRoot(),
                 u"Posé à la racine d’un univers sans se déclarer livre"_s + n
                     + u": il ne sera pas lu. Il n’apparaîtra nulle part tant qu’il n’a pas "
                       u"de rôle."_s);
        QCOMPARE(Words::clueHoldsAShelf(u"Terres d’Arran"_s),
                 u"«"_s + n + u"Terres d’Arran"_s + n
                     + u"» est une étagère, et un univers ne range que des séries."_s);
        QCOMPARE(Words::noRoleNotRead(), u"Aucun rôle"_s + n + u": il ne sera pas lu"_s);
        QCOMPARE(Words::atTheRoot(2), u"À la racine"_s + dot + u"2"_s);
        QCOMPARE(Words::insideOf(u"BD"_s), u"Dans «"_s + n + u"BD"_s + n + u"»"_s);

        QCOMPARE(Words::leftOutCount(1), u"1 archive sans rôle ne sera pas lue"_s);
        QCOMPARE(Words::leftOutCount(2), u"2 archives sans rôle ne seront pas lues"_s);
        QCOMPARE(Words::confirmReadings(1), u"Confirmer la lecture"_s);
        QCOMPARE(Words::confirmReadings(3), u"Confirmer les 3 lectures"_s);
        QCOMPARE(Words::nothingSentBeforeReadings(1),
                 u"Rien n’est envoyé avant que la lecture soit confirmée."_s);
        QCOMPARE(Words::nothingSentBeforeReadings(3),
                 u"Rien n’est envoyé avant que les 3 lectures soient confirmées."_s);
        QCOMPARE(Words::afterLeftOut(0, u"Rien ne manque"_s), u"Rien ne manque"_s);
        QCOMPARE(Words::afterLeftOut(2, u"Rien ne manque"_s),
                 Words::leftOutCount(2) + dot + u"Rien ne manque"_s);

        const QString nb = QString(QChar(0x00A0));
        QCOMPARE(Words::command(Words::Command::ReplaceChapter), u"Remplacer un chapitre…"_s);
        QCOMPARE(Words::replaceChapterTitle(u"2"_s), u"Remplacer un chapitre du tome 2"_s);
        QCOMPARE(Words::chaptersOfVolume(u"2"_s), u"Chapitres du tome 2"_s);
        QCOMPARE(Words::chapterListed(u"6"_s, u"Couleurs froides"_s),
                 u"6"_s + nb + u"· Couleurs froides"_s);
        QCOMPARE(Words::chapterListed(u"6"_s, {}), u"6"_s);
        QCOMPARE(Words::chapterListed({}, u"Couleurs froides"_s), u"Couleurs froides"_s);
        QCOMPARE(Words::pagesRangeChange(63, 121, 63, 124), u"pages 63 à 121 → 63 à 124"_s);
        QCOMPARE(Words::chapterShifted(3), u"Décalé de 3"_s);
        QCOMPARE(Words::spliceExtra(3), u"3 pages en plus"_s);
        QCOMPARE(Words::spliceExtra(1), u"1 page en plus"_s);
        QCOMPARE(Words::spliceExtra(-2), u"2 pages en moins"_s);
        QCOMPARE(Words::spliceExtra(0), u"Même longueur"_s);
        QCOMPARE(Words::spliceVolumeNote(u"2"_s, 188, 191),
                 u"Le tome 2 passe de 188 à 191 pages"_s + nb
                     + u"; les chapitres suivants sont décalés."_s);
        QCOMPARE(Words::spliceVolumeNote(u"2"_s, 188, 188), u"Le tome 2 garde ses 188 pages."_s);
        QCOMPARE(Words::spliceProgressKept(112, u"6"_s),
                 u"Votre progression, page 112, reste dans le chapitre 6"_s + nb
                     + u": elle est gardée."_s);
        QCOMPARE(Words::spliceProgressBrought(131, 124),
                 u"Votre progression, page 131, est ramenée à la page 124."_s);
        QCOMPARE(Words::spliceSource(u"blue_period_t02_v2.cbz"_s),
                 u"Source"_s + nb + u": blue_period_t02_v2.cbz"_s);
        QCOMPARE(Words::spliceFooter(u"2"_s), u"L’archive du tome 2 est réécrite une fois."_s);
        QCOMPARE(Words::replaceChapterLabel(), u"Remplacer le chapitre"_s);

        QCOMPARE(Words::reimportUniverse(u"Dragon Ball"_s),
                 u"Réimporter l’univers « "_s + u"Dragon Ball"_s + u" »…"_s);
        QCOMPARE(Words::universeSubtitle(3, 4),
                 u"Univers · 3 séries dans la bibliothèque · 4 dans l’apport"_s);
        QCOMPARE(Words::moveDetail(QString(), 18, 20), u"à la racine, 18 → 20 tomes dans l’univers"_s);
        QCOMPARE(Words::moveDetail(u"BD"_s, 18, 20),
                 u"dans « "_s + u"BD"_s + u" », 18 → 20 tomes dans l’univers"_s);
        QCOMPARE(Words::newSeriesDetail(26), u"nouvelle série · 26 tomes"_s);
        QCOMPARE(Words::absentSeriesDetail(3), u"absente de l’apport · 3 tomes"_s);
        QCOMPARE(Words::changedSeriesDetail(2, 1), u"2 tomes modifiés · 1 tome ajouté"_s);
        QCOMPARE(Words::existsAlreadyAt(QString()), u"Elle existe déjà, à la racine."_s);
        QCOMPARE(Words::existsAlreadyAt(u"BD"_s),
                 u"Elle existe déjà, dans « "_s + u"BD"_s + u" »."_s);
        QCOMPARE(Words::moveKeepsDetail(18, 2),
                 u"18 tomes gardent leur progression ; 2 sont ajoutés."_s);
        QCOMPARE(Words::moveKeepsDetail(1, 1), u"1 tome garde sa progression ; 1 est ajouté."_s);
        QCOMPARE(Words::createSecondSeries(), u"Créer une seconde série"_s);
        QCOMPARE(Words::universeOrdersNote(), u"Univers + ordre nommé ajouté"_s);
        QCOMPARE(Words::alreadyInLibrary(u"Blue Period"_s),
                 u"« "_s + u"Blue Period"_s + u" » est déjà dans la bibliothèque."_s);
        QCOMPARE(Words::reimportOnto(u"Blue Period"_s),
                 u"Réimporter sur « "_s + u"Blue Period"_s + u" »"_s);

        QCOMPARE(Words::filedUnder(u"Blue Period › Originale"_s),
                 u"Sera rangé sous Blue Period › Originale"_s);
        QCOMPARE(Words::reshelved(42, u"Blue Period › Originale"_s),
                 u"42 tomes → passent dans Blue Period › Originale et prennent ce nom, lecture conservée"_s);
        QCOMPARE(Words::reshelved(1, u"X"_s), u"1 tome → passe dans X et prend ce nom, lecture conservée"_s);

        // Swept like every other sentence: no straight apostrophe in any of them.
        for (const QString &one :
             {Words::roleHint(), Words::nothingSaid(), Words::onlyABookAtTheRoot(),
              Words::writesNote(), Words::declareABookDetail(), Words::unreadAtTheRoot(),
              Words::oneShotUnreadableReason(), Words::nothingSentBeforeReadings(2),
              Words::greyedRolesHint()})
            QVERIFY2(!one.contains(u'\''), qPrintable(one));
    }

    // ——— Ce que chaque sorte de fichier s'appelle ——————————————————————————————

    /// An album is not a volume, and a mixture is neither: every sentence that names what a
    /// series holds says it in the word of its kind, in every place that says it. « Supprimer le
    /// tome 2 » under a BD was the sentence of a table written for volumes alone (24/11/2026).
    void every_kind_of_file_is_named_in_its_own_word_wherever_it_is_named()
    {
        using Words::Noun;
        QCOMPARE(Words::counted(28, Noun::Album), u"28 albums"_s);
        QCOMPARE(Words::counted(1, Noun::Album), u"1 album"_s);
        QCOMPARE(Words::counted(9, Noun::Item), u"9 éléments"_s);
        QCOMPARE(Words::counted(12, Noun::Volume), u"12 tomes"_s);
        QCOMPARE(Words::counted(120, Noun::Chapter), u"120 chapitres"_s);

        QCOMPARE(Words::heldLabel(Noun::Album), u"Albums détenus"_s);
        QCOMPARE(Words::heldLabel(Noun::Item), u"Éléments détenus"_s);
        QCOMPARE(Words::volumesAxis(Noun::Item), u"les éléments"_s);
        QCOMPARE(Words::noVolumeByThatName(Noun::Item), u"Aucun élément ne porte ce nom."_s);
        QCOMPARE(Words::editEntryTitle(Noun::Item), u"Modifier l’élément"_s);

        QCOMPARE(Words::coverBackTo(Noun::Item), u"Revenir au premier élément"_s);
        QCOMPARE(Words::coverBackTo(Noun::Volume), u"Revenir au tome 1"_s);
        QCOMPARE(Words::coverIsFirst(Noun::Item), u"Couverture du premier élément"_s);
        QCOMPARE(Words::coverIsFirst(Noun::Volume), u"Couverture du tome 1"_s);

        QCOMPARE(Words::eraseEntryQuestion(2, Noun::Item), u"Supprimer l’élément 2 ?"_s);
        QCOMPARE(Words::eraseSeveralEntriesQuestion(3, Noun::Chapter),
                 u"Supprimer 3 chapitres ?"_s);
        QCOMPARE(Words::eraseSeveralEntriesQuestion(3, Noun::Item),
                 u"Supprimer 3 éléments ?"_s);
        QCOMPARE(Words::eraseSeveralEntriesQuestion(3, Noun::Volume),
                 u"Supprimer 3 tomes ?"_s);
        QCOMPARE(Words::eraseSeveralEntriesQuestion(1, Noun::Volume),
                 u"Supprimer 1 tome ?"_s);

        QCOMPARE(Words::command(Words::Command::ReimportEntry, Noun::Item),
                 u"Réimporter cet élément…"_s);
        QCOMPARE(Words::command(Words::Command::EraseEntry, Noun::Item),
                 u"Supprimer l’élément…"_s);
        QCOMPARE(Words::command(Words::Command::EditEntry, Noun::Item),
                 u"Modifier l’élément…"_s);

        QCOMPARE(Words::shortcutDoes(Words::ShortcutDoes::VolumeInfo, Noun::Album),
                 u"Les infos de l’album"_s);
        QCOMPARE(Words::shortcutDoes(Words::ShortcutDoes::VolumeInfo, Noun::Chapter),
                 u"Les infos du chapitre"_s);
    }

    // ——— Les phrases que seul un cas rare dit ——————————————————————————————————

    /// What is said of an export, of an archive that cannot be read whole, of a folder that
    /// cannot be made and of an update that cannot be installed. They are told so seldom that
    /// nothing else would catch a colon with an ordinary space in front of it.
    void the_rare_sentences_keep_their_typography()
    {
        QCOMPARE(Words::linkCopied(), u"Copié"_s);
        QCOMPARE(Words::deviceRelayed(u"Salon"_s), u"Salon relié"_s);
        QCOMPARE(Words::chooseLead(), u"ou choisir"_s);
        QCOMPARE(Words::nameNotAccepted(),
                 u"Ce nom ne convient pas : de 1 à 40 caractères, sans caractère de "
                 u"contrôle."_s);
        QCOMPARE(Words::memberCompressedInAnUnknownWay(),
                 u"Un fichier de cette archive est compressé d’une façon inconnue."_s);
        QCOMPARE(Words::memberCouldNotBeRead(),
                 u"Un fichier de cette archive n’a pas pu être lu en entier."_s);

        QCOMPARE(Words::exportingNow(u"Dune"_s), u"Export de « Dune »"_s);
        QCOMPARE(Words::exportOfSeveral(2), u"2 séries"_s);
        QCOMPARE(Words::exportOfSeveral(1), u"1 série"_s);
        QCOMPARE(Words::exportDone(), u"Export terminé"_s);
        QCOMPARE(Words::exportStopped(), u"L’export s’est arrêté"_s);
        QCOMPARE(Words::nothingToExport(), u"Il n’y a rien à exporter ici."_s);
        QCOMPARE(Words::exportDoneDetail(u"Dune"_s, {}), u"Dune"_s);
        QCOMPARE(Words::exportDoneDetail(u"Dune"_s, {u"a.cbz"_s, u"b.cbz"_s}),
                 u"Dune · 2 fichiers absents du disque : a.cbz, b.cbz"_s);
        QCOMPARE(Words::couldNotMakeFolder(u"/x"_s), u"Le dossier /x n’a pas pu être créé."_s);

        QCOMPARE(Words::updateFailed(u"coupé"_s),
                 u"La mise à jour n’a pas pu être téléchargée — coupé"_s);
        QCOMPARE(Words::updateUnverified(),
                 u"Le fichier téléchargé n’est pas celui de la publication : rien n’a été "
                 u"installé."_s);
        QVERIFY(Words::keyringKeptTheKey().endsWith(u"entrée server-key du service Leaf."_s));
    }
};

QTEST_APPLESS_MAIN(WritesFrench)
#include "writes_french.moc"
