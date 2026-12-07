#include "Words.h"

#include "Fold.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QLocale>
#include <QPointer>
#include <QTranslator>
#include <QSet>

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <memory>

using Qt::Literals::StringLiterals::operator""_s;

namespace {

/// A sentence said in the language the reader chose. The source is French, and a French
/// source needs no catalogue: with none installed `translate` returns the source itself, which
/// is why the tests, that install nothing, still read French.
///
/// The one thing French cannot do without a catalogue is a plural. A count goes in as `%n`
/// and the ending that depends on it as `(s)`, the way Qt's own documentation writes it, and
/// French is settled here, by the rule it has always had in this file: zero and one take the
/// singular, two and above do not. Any other language answers with its own plural forms, one
/// per form its grammar has, and never reaches the `(s)`.
///
/// A name that `lupdate` must find: it reads `say("…")` as `tr("…")` (see
/// `LUPDATE_OPTIONS` in CMakeLists.txt), so a sentence goes through it as a plain literal.
QString say(const char *source, const char *disambiguation = nullptr, int n = -1)
{
    QString text = QCoreApplication::translate("Words", source, disambiguation, n);
    if (n >= 0)
        text.replace(u"(s)"_s, n >= 2 ? u"s"_s : QString());
    return text;
}

/// The locale of the language the reader chose, for what a catalogue cannot spell: the names of
/// months, the decimal mark, the order of a date. French when no language was chosen, and when
/// the code names no locale Qt knows — `QLocale` answers the C locale to that, whose months
/// are English and which would have been a surprise in the middle of a French sentence.
QLocale spokenLocale()
{
    QLocale locale(Words::spokenLanguage());
    if (locale.language() == QLocale::C)
        locale = QLocale(QLocale::French);
    // Grouping is never wanted in what this prints: « 1 234 » would break a line at the space
    // and read as two numbers.
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale;
}

/// Whether « de » is written « d’ » before this name: a vowel, accented or tied, and a name
/// opening on a « y » said as a consonant keeps its « de ». The test is on the name and not on
/// the language, so each language says in its own catalogue what to do with the two
/// spellings, and a language that never elides gives both the same translation.
bool elides(const QString &name)
{
    const QString first =
        name.left(1).normalized(QString::NormalizationForm_D).left(1).toLower();
    return !first.isEmpty() && u"aeiouœæ"_s.contains(first);
}

} // namespace

// The helpers below say sentences, and `lupdate` gives a sentence the context of the namespace
// it is written in: outside `Words` it has none, and the sentence is dropped from the catalogue.
namespace Words {

namespace {

/// « tome 2 » for the name « 2 », and « Tome 2 » for the name « Tome 2 »: a name that already
/// says the word it would be introduced by is shown as it is. A volume called « Tome 2 » on its
/// folder was announced « Réimporter le tome Tome 2 ». The word is looked for in any case, and
/// the name keeps its own capital inside a sentence. The phrase is a source with a hole, so a
/// language puts its word before or after the number; the word alone is a source too, because
/// the name is looked at for the word of the language being read as well as for the French one.
QString called(const QString &name, bool capital = false)
{
    if (name.contains(u"tome"_s, Qt::CaseInsensitive))
        return name;
    //: The word « tome » on its own, lowercase. A volume's name that already contains this word
    //: is shown as it is, instead of being introduced by it a second time.
    if (const QString word = say("tome"); name.contains(word, Qt::CaseInsensitive))
        return name;
    //: A volume named by its number, lowercase, inside a sentence: « tome 2 ». %1 is the number
    //: or the name the files gave it.
    return capital ? say("Tome %1").arg(name) : say("tome %1").arg(name);
}

/// The noun with its definite article, at the head of a sentence: « Le tome », « Le chapitre »,
/// « L’album », « L’élément ». The article elides before the two nouns that open on a vowel,
/// which a `%1` in a sentence cannot do, so the pair is said here once.
QString theOne(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: The noun of a chapter with its article, opening a sentence: « Le chapitre ».
        return say("Le chapitre");
    case Album:
        //: The noun of an album of a BD with its article, opening a sentence: « L’album ».
        return say("L’album");
    case Item:
        //: The generic noun for a volume or a chapter with its article, opening a sentence: « L’élément ».
        return say("L’élément");
    case Volume:
        break;
    }
    //: The noun of a volume with its article, opening a sentence: « Le tome ».
    return say("Le tome");
}

/// Only a volume shortens. A chapter's number is the entry's own identity, and « Ch. 98 » is
/// an abbreviation nobody has agreed on — so the short line drops the chapter segment rather
/// than inventing a spelling for it.
QString entry(Api::UpNext::Kind kind, double value, bool briefly)
{
    if (kind == Api::UpNext::Kind::Chapter)
        //: A chapter named by its number, « Chapitre 98 »; %1 is the number.
        return say("Chapitre %1").arg(Words::number(value));
    //: A volume named by its number, short, in the narrowest lines: « T13 ». %1 is the number.
    return briefly ? say("T%1").arg(Words::number(value))
                   //: A volume named by its number: « Tome 13 ». %1 is the number.
                   : say("Tome %1").arg(Words::number(value));
}

/// What the band can say of how far the reader is: nothing yet, or a per cent for a webtoon.
struct Standing
{
    bool notStarted;
    QString percent;
};

QString line(Api::UpNext::Kind kind, std::optional<double> number_, std::optional<int> page,
             int pageCount, const std::optional<QString> &chapter, bool briefly,
             const Standing &standing)
{
    QStringList parts;
    const bool named = chapter && !chapter->isEmpty();

    // A chapter entry is named by its chapter when the band knows it — « Chap. 13 : Le
    // réveil », as the reader names it — and from its number only when it does not.
    if (kind == Api::UpNext::Kind::Chapter && named && !briefly)
        parts << *chapter;
    else if (number_.has_value())
        parts << entry(kind, *number_, briefly);

    if (standing.notStarted)
        //: In the line under a series' name, for a volume nobody has opened yet: « Tome 2 · Pas commencé ».
        parts << say("Pas commencé");
    else if (page.has_value() && pageCount > 0)
        //: Where the reader stands in a volume, in the line under a series' name: « Page 12/187 ». %1 is the page, %2 the number of pages.
        parts << say("Page %1/%2").arg(*page).arg(pageCount);

    // A webtoon says how far through in per cent, as its tile does, and never a page.
    if (!standing.percent.isEmpty())
        parts << standing.percent;

    // A chapter entry already said which chapter it is; repeating it would read as two. The
    // name is the server's, never rewritten here: the band once turned « #13 » into
    // « Chapitre 13 » on its own (test of 22/10/2026), and was then the one screen of the
    // application that named the chapter differently from the reader.
    if (named && kind != Api::UpNext::Kind::Chapter)
        parts << *chapter;

    return parts.join(u" · "_s);
}

/// Whether a title says nothing its label has not said: empty once trimmed, or the label
/// again, whatever its case or the spaces around it. The test of 22/10/2026 read
/// « Tome 3 · Tome 3 » over the panel of a volume whose files title it by its number.
bool saysNothingMore(const QString &title, const QString &label)
{
    const QString said = title.trimmed();
    return said.isEmpty() || said.compare(label.trimmed(), Qt::CaseInsensitive) == 0;
}

} // namespace

const QChar Nbsp = QChar(0x00A0);
const QChar NarrowNbsp = QChar(0x202F);

QString chapterName(const QString &label, const QString &title)
{
    const QString said = label.trimmed();
    if (said.isEmpty())
        return title.trimmed();
    if (saysNothingMore(title, said))
        return said;
    //: Words::chapterName() — A chapter named by its label and its title: « Chap. 13 : Le réveil ». %1 is the label, %2 the title.
    return say("%1 : %2").arg(said, title.trimmed());
}

QString volumes(int count, std::optional<Api::Medium> medium)
{
    //: What a series holds, under its tile: a count of the albums of a comic (BD).
    if (medium == Api::Medium::Bd)
        //: Words::volumes() — "21 tomes", "7 albums", "1 tome". A BD comes in albums and everything else in volumes — which is a fact about the medium, so it is read from the medium and not from the shelf.
        return say("%n album(s)", nullptr, count);
    //: What a series holds, under its tile: a count of its volumes (manga, books, anything
    //: that is not a BD).
    return say("%n tome(s)", nullptr, count);
}

QString holdings(const Api::Series &one)
{
    // Volumes beside chapters of their own are counted together: « 5 tomes » over an edition
    // of five volumes and forty chapters said it held five files.
    if (const Noun noun = nounOf(one); noun == Noun::Item && one.counts.entries > 0)
        return counted(one.counts.entries, noun);
    if (one.holding.ownedVolumes > 0 || one.counts.entries <= 0)
        return volumes(one.holding.ownedVolumes, one.medium);
    //: Words::holdings() — What a series holds, under its tile: « 12 tomes », or « 120 chapitres » when it holds no volume and files that are all chapters — a webtoon is downloaded as chapters and read « 0 tome » for as long as the line counted volumes only. %n is the number of chapters.
    return say("%n chapitre(s)", nullptr, one.counts.entries);
}

QString readStatus(Api::ReadStatus status)
{
    using enum Api::ReadStatus;

    switch (status) {
    //: A filter pill over the series, the first of three: nothing in it has been read.
    case Unread:
        //: Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».
        return say("Non lues");
    //: A filter pill over the series, the second of three: started and not finished.
    case InProgress:
        //: Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».
        return say("En cours");
    //: A filter pill over the series, the third of three: read to the end.
    case Read:
        //: Words::readStatus() — The pills, left to right: « Non lues », « En cours », « Terminées ».
        return say("Terminées");
    }
    return {};
}

QString pill(const QString &label, int count)
{
    return u"%1 %2"_s.arg(label).arg(count);
}

QString medium(Api::Medium value)
{
    using enum Api::Medium;

    switch (value) {
    case Manga:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Manga");
    // An acronym keeps its case. This is the reason none of this is a capitalise-the-first
    // -letter helper applied to the contract's spelling.
    case Bd:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("BD");
    case Comics:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Comics");
    case Manhwa:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Manhwa");
    case Manhua:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Manhua");
    case Webtoon:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Webtoon");
    case Artbook:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Livre d’art");
    case Other:
        //: Words::medium() — The pills, right: « Manga », « BD », « Comics ». The acronym stays an acronym.
        return say("Autre");
    }
    return {};
}

Entries entriesOf(qint64 volumes, qint64 chapters)
{
    using enum Entries;
    if (chapters > 0 && volumes <= 0)
        return Chapters;
    return volumes > 0 && chapters <= 0 ? Volumes : Mixed;
}

Entries entriesOf(const Api::Series &one)
{
    // Nothing held says nothing of the kind: « tomes », as every page said before it was told
    // otherwise, rather than the generic word over a series that has not been counted yet.
    if (one.counts.entries <= 0)
        return Entries::Volumes;
    const qint64 volumes = one.holding.ownedVolumes;
    return entriesOf(volumes, std::max<qint64>(0, one.counts.entries - volumes));
}

Noun nounOf(Entries kind, std::optional<Api::Medium> medium)
{
    using enum Noun;
    using enum Entries;
    switch (kind) {
    case Chapters:
        return Chapter;
    case Volumes:
        return medium == Api::Medium::Bd ? Album : Volume;
    case Mixed:
        break;
    }
    return Item;
}

Noun nounOf(Api::Entry::Kind kind, std::optional<Api::Medium> medium)
{
    return nounOf(kind == Api::Entry::Kind::Chapter ? Entries::Chapters : Entries::Volumes,
                  medium);
}

Noun nounOf(const Api::Series &one)
{
    return nounOf(entriesOf(one), one.medium);
}

QString counted(int count, Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::counted() — A count of chapters: « 120 chapitres ». %n is the number.
        return say("%n chapitre(s)", nullptr, count);
    case Album:
        //: Words::counted() — A count of the albums of a BD: « 28 albums ». %n is the number.
        return say("%n album(s)", nullptr, count);
    case Item:
        //: Words::counted() — A count of what is a mixture of volumes and chapters, or not known yet: « 9 éléments ». %n is the number.
        return say("%n élément(s)", nullptr, count);
    case Volume:
        break;
    }
    //: Words::counted() — A count of volumes: « 12 tomes ». %n is the number.
    return say("%n tome(s)", nullptr, count);
}

QString clearEveryFilter()
{
    //: Words::clearEveryFilter() — « Tout effacer » — the one command of the filter panel's heading, and the only way out of a selection spread across eight axes that a reader has lost track of.
    return say("Tout effacer");
}

QString nothingToFilter()
{
    //: Words::nothingToFilter() — What the panel says when the library gives it nothing to narrow by: six series all unread and all manga leave no axis that cuts anything, and an empty panel with no sentence in it reads as a panel that failed to load.
    return say("Rien à filtrer ici : tout ce que vous avez porte les mêmes réponses.");
}

QString emptyShelfHeadline()
{
    //: Words::emptyShelfHeadline() — What an empty shelf says, headline then sentence. The shelf of a library with nothing in it drew a bar, a row of pills and four hundred and fifty pixels of bare paper in the audit of 23/10/2026: not one word to tell an empty library from a …
    return say("Votre étagère est vide");
}

QString emptyShelf()
{
    //: Words::emptyShelf()
    return say("Cette bibliothèque ne contient encore aucune série. Importez des fichiers, ou lancez un scan dans les réglages s’ils sont déjà dans son dossier.");
}

QString nothingLeftHeadline()
{
    //: Words::nothingLeftHeadline() — What a shelf emptied by its own filters says — not the same thing as a library with nothing in it, and a reader told « vide » would go looking for the files.
    return say("Aucune série ne correspond");
}

QString nothingLeft()
{
    //: Words::nothingLeft()
    return say("Les filtres choisis ne laissent aucune série. Retirez-en un, ou effacez-les tous.");
}

QString shelfTroubleHeadline()
{
    //: Words::shelfTroubleHeadline() — The headline over what went wrong when the shelf could not fill, said above the trouble itself: the trouble names the cause, this names what it cost.
    return say("L’étagère n’a pas pu s’afficher");
}

QString searchWithin(const QString &axisTitle)
{
    //: Words::searchWithin() — « Chercher dans Auteur… » — the field that narrows one long axis, named after the axis so that nobody mistakes it for the one that asks the server a question.
    return say("Chercher dans %1…").arg(axisTitle.toLower());
}

QString quotedAxis(const QString &axisTitle)
{
    // « Chercher dans auteur… » named no thing; the axis is a name and is quoted as one.
    return u"« %1 »"_s.arg(axisTitle);
}

QString noValueByThatName()
{
    //: Words::noValueByThatName() — What one axis says when its own field matches none of its values.
    return say("Aucune valeur ne porte ce nom.");
}

QString theServer()
{
    // Not « Le serveur »: a reader does not have a server, they have a library that is
    // reachable or is not. The word names what they would notice, not what runs.
    //: Words::theServer() — The three things the settings screen says, in the order it says them.
    return say("Connexion");
}

QString theKey()
{
    //: Words::theKey()
    return say("La clé");
}

QString theScan()
{
    //: Words::theScan()
    return say("Le scan");
}

QString appearance()
{
    //: Words::appearance()
    return say("Apparence");
}

QString readerDefaults()
{
    //: Words::readerDefaults() — The card of the reader's own habits — layout, fit, backdrop, motion — as the general settings hold them: what a volume opens with, before it is changed from inside the reader.
    return say("Lecteur");
}

QString appearanceChoice(Looks which)
{
    using enum Looks;

    switch (which) {
    case Light:
        //: Words::appearanceChoice()
        return say("Clair");
    case Dark:
        //: Words::appearanceChoice()
        return say("Sombre");
    case System:
        break;
    }
    //: Words::appearanceChoice()
    return say("Système");
}

QString connected(bool reachable)
{
    // What a reader needs of a server is whether their books are there. The address, the
    // version and where the key sits are a deployment's business, and appear only when
    // something is wrong — which is the one moment they help.
    //: Words::connected() — « Bibliothèque connectée », « Pas de connexion ». What a reader needs of a server: not its address, not its version — whether their books are there.
    return reachable ? say("Bibliothèque connectée") : say("Pas de connexion");
}

QString backTo(std::optional<Navigation::Destination> destination)
{
    using enum Navigation::Destination;
    // The article is the destination's own — « à l’étagère », « aux réglages » — so it is
    // written with each, never inserted: « Retour à étagère » was what the rule produced.
    if (!destination)
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour");
    switch (*destination) {
    case Shelf:
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour à l’étagère");
    case Series:
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour à la série");
    case Reader:
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour au lecteur");
    case Health:
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour à la santé");
    case Settings:
        //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
        return say("Retour aux réglages");
    }
    //: Words::backTo() — What the back button says it does. Named after where it goes rather than « Retour »: a tooltip that repeats the arrow it sits on says nothing the arrow did not.
    return say("Retour");
}

QString whatItFound()
{
    //: Words::whatItFound() — « Ce qu’il a trouvé » — the card beside the scan, which is what the scan is for.
    return say("Ce qu’il a trouvé");
}

QString generalSettings()
{
    //: Words::generalSettings() — Its sections, behind the same pills the search scopes use. Two today; the reader's own preferences will be a third, and adding one is adding a line here.
    return say("Général");
}

QString librarySettings()
{
    //: Words::librarySettings()
    return say("Bibliothèque");
}

QString keyStorage(KeyFrom where)
{
    using enum KeyFrom;

    switch (where) {
    case Environment:
        //: Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.
        return say("Dans l’environnement");
    case Keyring:
        //: Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.
        return say("Dans le trousseau de la session");
    case ProtectedFile:
        //: Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.
        return say("Dans un fichier protégé");
    case Unknown:
        //: Words::keyStorage() — Where the key came from — « Dans l’environnement », « Dans le trousseau », « Dans un fichier protégé ». Worth showing rather than hiding: somebody told their key sits in a file can decide to move it, and somebody who is not, cannot.
        return say("Introuvable");
    }
    return {};
}

QString scanState(Scanning state)
{
    using enum Scanning;

    switch (state) {
    case Running:
        //: Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
        return say("En cours…");
    case Done:
        //: Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
        return say("Terminé");
    case Idle:
        //: Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
        return say("À l’arrêt");
    case Unknown:
        //: Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
        return say("Inconnu");
    case Other:
        // The server grew a state this client has not been taught. Saying so is better than
        // showing nothing, and better than guessing which of the three it resembles.
        //: Words::scanState() — What the scan is doing, and what it found. « Jamais lancé » is not a failure: a library scanned at startup and never since is the ordinary case.
        return say("Dans un état que Leaf ne connaît pas");
    }
    return {};
}

QString startAScan()
{
    //: Words::startAScan()
    return say("Lancer un scan");
}

QString theCache()
{
    //: Words::theCache()
    return say("Cache");
}

QString exportReading()
{
    //: Words::exportReading()
    return say("Exporter ma lecture");
}

QString exportExplained()
{
    //: Words::exportExplained()
    return say("Enregistre en un fichier JSON les séries que ce profil peut voir, leurs tomes et où il en est dans chacun. Ni chemins, ni clés, ni autres profils.");
}

QString readingExported(const QString &path)
{
    //: Words::readingExported() — « Export enregistré : /chemin/leaf-lecture.json »
    return say("Export enregistré : %1").arg(path);
}

QString readingExportName()
{
    // Not a sentence: the server names the attachment the same way, in every language, and an
    // export saved under a translated name is a file the message above misnames.
    return u"leaf-lecture.json"_s;
}

QString purgeTheCache()
{
    //: Words::purgeTheCache()
    return say("Vider le cache");
}

QString purgeExplained()
{
    //: Words::purgeExplained()
    return say("Supprime les couvertures et les pages redimensionnées que le serveur garde sur son disque. Rien de la bibliothèque ni des lectures n’est touché : les images sont recalculées à la demande, un peu plus lentement la première fois.");
}

QString cachePurged(qint64 files, qint64 bytes)
{
    if (files == 0)
        //: Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.
        return say("Le cache était déjà vide.");
    if (files == 1)
        //: Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.
        return say("Cache vidé : 1 fichier, %1.").arg(size(bytes));
    //: Words::cachePurged() — « Cache vidé : 12 fichiers, 3,4 Mio. », or that there was nothing to empty.
    return say("Cache vidé : %1 fichiers, %2.").arg(files).arg(size(bytes));
}

namespace {

/// « 1 seconde », « 30 secondes » from the `Retry-After` header as it came, a string: one that
/// is not a number is a wait of no length worth printing, and said as « un instant » rather
/// than « Attendez  secondes ».
QString waitOf(const QString &seconds)
{
    bool number = false;
    const int count = seconds.toInt(&number);
    //: A wait whose length the server did not say: « Attendez un instant. »
    return number ? say("%n seconde(s)", nullptr, count) : say("un instant");
}

/// « 1ᵉʳ », « 5ᵉ »: the ordinal of an open volume, in the sentences that say which one. The
/// suffix is French — « 1st », « 5th » are another language's — so each is a source.
QString ordinal(int which)
{
    //: The first, as an ordinal number: « 1ᵉʳ ». %1 is 1. Used for « le 1ᵉʳ en cours ».
    return which == 1 ? say("%1ᵉʳ").arg(which)
                      //: Any ordinal number from the second on: « 5ᵉ ». %1 is the number.
                      : say("%1ᵉ").arg(which);
}

} // namespace

QString scanCounts(const Api::ScanCounts &counted_)
{
    QStringList said;
    // Universes are rare, so an absent one says nothing rather than « 0 univers ».
    if (counted_.universes > 0)
        //: Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
        said << say("%n univers", nullptr, counted_.universes);
    //: Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
    said << say("%n série(s)", nullptr, counted_.editions);
    //: Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
    said << say("%n élément(s)", nullptr, counted_.entries);
    if (counted_.chapters > 0)
        //: Words::scanCounts() — « 6 séries, 59 tomes, 546 chapitres » — what the library holds, as the last scan counted it. The counts describe the library and not the work done on it: an unchanged rescan still reports every chapter, because that is how many there are.
        said << say("%n chapitre(s)", nullptr, counted_.chapters);
    return said.join(u", "_s);
}

QString reanalysed(int entries)
{
    if (entries <= 0)
        return {};
    //: Words::reanalysed() — « 12 éléments relus » — how many files, volumes or chapters, the scan read again because they changed. %n is the number.
    return say("%n élément(s) relu(s)", nullptr, entries);
}

QString placesCarried(int carried, int lost)
{
    if (carried <= 0 && lost <= 0)
        return {};
    QStringList said;
    if (carried > 0) {
        //: Words::placesCarried() — « 42 reprises de lecture conservées » — how many reading positions the scan carried over to the volumes it identified. %n is the number.
        said << say("%n reprise(s) de lecture conservée(s)", nullptr, carried);
    }
    if (lost > 0)
        //: Words::placesCarried() — « 42 reprises de lecture conservées · 1 perdue » — said only when a scan had any to carry, which is the one after a library stops being identified by its folder names. A line of two zeroes on every other scan teaches a reader to stop …
        said << say("%n perdue(s)", nullptr, lost);
    return said.join(u" · "_s);
}

QString finding(const QString &kind)
{
    if (kind == u"ERRORS"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("N’a pas pu être lu");
    if (kind == u"MISSING_METADATA"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Rien de déclaré");
    if (kind == u"DISREGARDED"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Lu, puis écarté");
    if (kind == u"CONTRADICTIONS"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Dit deux choses à la fois");
    if (kind == u"IDENTITY"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("L’identité ne correspond pas au dossier");
    if (kind == u"WITHOUT_METADATA"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Ne dit rien de soi");
    if (kind == u"DUPLICATE_NUMBERS"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Deux fois le même numéro");
    if (kind == u"DUPLICATE_PAGES"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Deux fois le même nom de page");
    if (kind == u"DERIVED_ARCS"_s)
        //: Words::finding() — What one kind of finding is called. A word this client has not been taught comes back empty, and the screen shows the items without a heading rather than dropping them.
        return say("Arcs déduits, donc par tome");
    return {};
}

QString withoutStartPage(int chapters)
{
    if (chapters <= 0)
        return {};
    //: Words::withoutStartPage() — « 3 chapitres sans page de départ » — chapters of the scan whose file does not say on which page they start. %n is the number.
    return say("%n chapitre(s) sans page de départ", nullptr, chapters);
}

QString scanFailed(const QString &why)
{
    //: Words::scanFailed()
    return say("Le scan a échoué : %1").arg(why);
}

QString notificationHistory()
{
    //: Words::notificationHistory() — « Dernières notifications » and what it says before there is one: the list of what the bubbles said lately, in the notifications tab.
    return say("Dernières notifications");
}

QString nothingToldYet()
{
    //: Words::nothingToldYet()
    return say("Rien à signaler pour l’instant.");
}

QString seeAllFindings(int count)
{
    //: Words::seeAllFindings() — « Tout voir (12) » and « Replier »: a finding of the scan is three lines until asked for the rest, so that nine of them do not stack into a wall.
    return say("Tout voir (%1)").arg(count);
}

QString foldFindings()
{
    //: Words::foldFindings()
    return say("Replier");
}

QString andMore(int rest)
{
    if (rest <= 0)
        return {};
    //: Words::andMore() — « et 18 autres » — a list is capped at sixteen, and the cap has to be visible or the screen quietly claims there were sixteen.
    return rest == 1 ? say("et un autre") : say("et %1 autres").arg(rest);
}

QString moment(qint64 milliseconds)
{
    if (milliseconds <= 0)
        return {};
    return spokenLocale().toString(QDateTime::fromMSecsSinceEpoch(milliseconds),
                                   u"d MMMM yyyy, HH:mm"_s);
}

QString lastScan(qint64 milliseconds)
{
    const QString when = moment(milliseconds);
    // Never run is not a failure: a library scanned once at startup and never since is the
    // ordinary case, and an empty line would read as a missing answer.
    //: Words::lastScan()
    return when.isEmpty() ? say("Jamais lancé") : say("Dernier scan : %1").arg(when);
}

QString scanStarted(qint64 milliseconds)
{
    const QString when = moment(milliseconds);
    //: Words::scanStarted() — « Commencé : 12 mars 2026, 14:03 » — when the last scan started. %1 is the date and the time.
    return when.isEmpty() ? QString() : say("Commencé : %1").arg(when);
}

QString answering(bool reachable)
{
    //: Words::answering() — « Répond », « Ne répond pas ». The second is not the same as having no address at all, and the screen says which — one is fixed by reading, the other by looking at the machine.
    return reachable ? say("Répond") : say("Ne répond pas");
}

QString libraryHolds(int series)
{
    if (series == 0)
        //: Words::libraryHolds()
        return say("Aucune série");
    //: Words::libraryHolds() — How many series the library holds, in the settings: « 12 séries ». %n is the number.
    return say("%n série(s)", nullptr, series);
}

QString apiVersion(int api, int format)
{
    //: Words::apiVersion()
    return say("API %1 · format %2").arg(api).arg(format);
}

QString sharedFolder(bool there)
{
    //: Words::sharedFolder()
    return there ? say("Dossier de dépôt partagé") : say("Pas de dossier de dépôt partagé");
}

QString axis(const QString &name)
{
    if (name == u"read"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Lecture", "filter axis");
    if (name == u"medium"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Type");
    if (name == u"universe"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Univers");
    if (name == u"genre"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Genre");
    if (name == u"author"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Auteur");
    if (name == u"publisher"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Éditeur");
    if (name == u"language"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Langue");
    if (name == u"status"_s)
        //: Words::axis() — The eight axes a library can be narrowed by, worded for the panel that offers them. The contract's own spelling goes in — `read`, `medium`, `universe`… — because that is what the server answers with and what goes back on the wire; a word …
        return say("Statut");
    return {};
}

QString editionStatus(const QString &word)
{
    if (word == u"ongoing"_s)
        //: Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …
        return say("En parution");
    if (word == u"completed"_s)
        //: Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …
        return say("Terminée");
    if (word == u"hiatus"_s)
        //: Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …
        return say("En pause", "publication status");
    if (word == u"cancelled"_s)
        //: Words::editionStatus() — « En parution », « Terminée » — whether the work is still being published, which is not the same question as whether *you* have read it. Worded apart from `readStatus` on purpose: « En cours » under two different headings is one word doing …
        return say("Abandonnée");
    // The server may learn a third — « hiatus » was refused once and may not always be — and
    // a word this client has not been taught is shown rather than dropped: the reader can
    // still choose it, and it is their own library that is saying it.
    return word;
}

QString runAnnounced(const QString &status, int declared, std::optional<Api::Medium> medium,
                     Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::runAnnounced() — The same line for a series made of chapters: « En parution · 120 chapitres annoncés ». %1 is the state, %n the number of chapters.
        return say("%1 · %n chapitre(s) annoncé(s)", nullptr, declared).arg(status);
    //: Words::runAnnounced() — « En parution · 30 albums annoncés » — the state of the run beside what the publisher announces, one line, because « En parution » alone leaves « out of how many? » unanswered. The space before « · » does not break. %1 is the state, %n the number of albums (a BD comes in albums).
    return medium == Api::Medium::Bd
        ? say("%1 · %n album(s) annoncé(s)", nullptr, declared).arg(status)
        //: Words::runAnnounced() — The same line for everything that is not a BD: « En parution · 30 tomes annoncés ». %1 is the state, %n the number of volumes.
        : say("%1 · %n tome(s) annoncé(s)", nullptr, declared).arg(status);
}

QString language(const QString &tag)
{
    const QLocale spoken(tag);
    QString name = spoken.nativeLanguageName();
    // An unknown tag gives the system language rather than nothing, which would file every
    // foreign edition under « Français ». The tag itself is the honest answer there.
    if (name.isEmpty() || spoken.language() == QLocale::C
        || (!tag.isEmpty() && spoken.name().left(2) != tag.left(2).toLower()))
        return tag;
    name[0] = name[0].toUpper();
    return name;
}

QString sortOrder(Api::Sort value)
{
    using enum Api::Sort;

    switch (value) {
    case Name:
        //: Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.
        return say("Nom");
    case Added:
        //: Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.
        return say("Ajout");
    case Volumes:
        //: Words::sortOrder() — « Nom », « Ajout », « Nombre d’éléments », « Dernière lecture » — the four the bar offers, and the only place they are worded. The server counts every file of an edition, volume or chapter, so the word is the generic one.
        return say("Nombre d’éléments");
    case Read:
        //: Words::sortOrder() — « Nom », « Ajout », « Nombre de tomes », « Dernière lecture » — the four the bar offers, and the only place they are worded. The value is the information, so the bar shows it in full rather than an icon alone.
        return say("Dernière lecture");
    }
    return {};
}

QString sortValue(Api::Sort value, bool reversed)
{
    using enum Api::Sort;

    switch (value) {
    case Name:
        //: Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.
        return reversed ? say("Nom · Z → A") : say("Nom · A → Z");
    case Added:
        //: Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.
        return reversed ? say("Ajout · ancien → récent") : say("Ajout · récent → ancien");
    case Volumes:
        //: Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.
        return reversed ? say("Éléments · moins → plus") : say("Éléments · plus → moins");
    case Read:
        //: Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.
        return reversed ? say("Lecture · ancienne → récente")
                        //: Words::sortValue() — The criterion and its effective direction, compact enough for the application bar.
                        : say("Lecture · récente → ancienne");
    }
    return {};
}

QString sortedBy(const QString &value)
{
    //: Words::sortedBy() — The label of the sort button in the application bar: « Trier : Nom · A → Z ». %1 is the criterion and its direction, already said.
    return say("Trier : %1").arg(value);
}

QString labelled(const QString &label, const QString &value)
{
    //: Words::labelled() — A label, a colon and its value, with a non-breaking space before the colon: « Dernier scan : 12 mars 2026 ». %1 is the label, %2 the value.
    return say("%1 : %2").arg(label, value);
}

QString where(Api::UpNext::Kind kind, std::optional<double> number_, std::optional<int> page,
              int pageCount, const std::optional<QString> &chapter, bool notStarted,
              const QString &percent)
{
    return line(kind, number_, page, pageCount, chapter, false, {notStarted, percent});
}

QString whereShort(Api::UpNext::Kind kind, std::optional<double> number_,
                   std::optional<int> page, int pageCount, bool notStarted,
                   const QString &percent)
{
    return line(kind, number_, page, pageCount, std::nullopt, true, {notStarted, percent});
}

QString resumeAction(Api::UpNext::Reason reason)
{
    using enum Api::UpNext::Reason;

    switch (reason) {
    case InProgress:
        //: Words::resumeAction() — « Reprendre » while you are inside an entry; « Continuer » for the next unread entry.
        return say("Reprendre");
    case NextUp:
        //: Words::resumeAction() — « Reprendre » while you are inside an entry; « Continuer » for the next unread entry.
        return say("Continuer");
    }
    return {};
}

QString files(int count)
{
    //: Words::files() — « Fichiers · 17 » — the heading over what a search found that is not a series. The count is the whole of it: a file is a line, and the lines say what they are by being lines.
    return say("Fichiers · %1").arg(count);
}

QString overview()
{
    //: Words::overview() — The three scopes of a search. Counts stay in the labels because a scope named only « Séries » makes the reader enter it merely to learn whether anything is there.
    return say("Aperçu");
}

QString series(int count)
{
    //: Words::series()
    return say("Séries · %1").arg(count);
}

QString seeAllSeries(int count)
{
    if (count == 1)
        //: Words::seeAllSeries() — The overview never unfolds in place: these actions change scope, so the page above the series cannot turn into sixty file rows and push the series several screens away.
        return say("Voir la série");
    //: Words::seeAllSeries() — The overview never unfolds in place: these actions change scope, so the page above the series cannot turn into sixty file rows and push the series several screens away.
    return say("Voir les %1 séries").arg(count);
}

QString seeAllFiles(int count)
{
    if (count == 1)
        //: Words::seeAllFiles()
        return say("Voir le fichier");
    //: Words::seeAllFiles()
    return say("Voir les %1 fichiers").arg(count);
}

QString fileContext(const Api::Hit &hit)
{
    QStringList parts;
    if (hit.seriesName && !hit.seriesName->isEmpty())
        parts << *hit.seriesName;

    // An entry already names itself on the first line. A chapter does not: add the volume
    // that contains it, then its optional title. `where` owns French number formatting.
    QString container;
    if (hit.kind == Api::Hit::Kind::Chapter && hit.entryNumber.has_value()) {
        const Api::UpNext::Kind kind = hit.entryKind.value_or(Api::UpNext::Kind::Volume);
        container = where(kind, hit.entryNumber, std::nullopt, 0, std::nullopt);
        if (!container.isEmpty())
            parts << container;
    }
    // A volume nobody titled carries its own label as its title, so the line read « Parasite
    // Reversi · Tome 2 · Tome 2 · 187 pages ». The title is worth a place only when it says
    // something the volume's own name did not.
    if (hit.entryTitle && !hit.entryTitle->isEmpty() && *hit.entryTitle != hit.label
        && *hit.entryTitle != container && *hit.entryTitle != hitName(hit))
        parts << *hit.entryTitle;
    if (hit.entryPageCount.has_value() && *hit.entryPageCount > 0) {
        //: Words::fileContext() — The size of a volume in the second line of a search result: « 187 pages ». %n is the number of pages.
        parts << say("%n page(s)", nullptr, *hit.entryPageCount);
    }
    return parts.join(u" · "_s);
}

QString hitName(const Api::Hit &hit)
{
    // What was searched is a chapter's title, or what its file said when it has none — the
    // « #13 » the rest of the application no longer shows. A chapter is named as the reader
    // names it, whenever the server says how.
    if (hit.kind == Api::Hit::Kind::Chapter && hit.chapterLabel)
        return chapterName(*hit.chapterLabel, hit.chapterTitle.value_or(QString()));
    return hit.label;
}

QString seeTheOthers(int remaining)
{
    // One is not "les 1 autres". French has a singular and this sentence is short enough to
    // carry it, so it carries it.
    if (remaining == 1)
        //: Words::seeTheOthers() — « Voir les 12 autres », and « Voir l’autre » when there is one. It unfolds in place, so the wording says how many are hidden rather than where they would be.
        return say("Voir l’autre");
    //: Words::seeTheOthers() — « Voir les 12 autres », and « Voir l’autre » when there is one. It unfolds in place, so the wording says how many are hidden rather than where they would be.
    return say("Voir les %1 autres").arg(remaining);
}

QString didYouMean(const QString &name)
{
    //: Words::didYouMean() — « Vouliez-vous dire Tsugumi Ōba ? » — the approximate guess, and only when the search found nothing at all. A guess shown like an exact hit costs more trust than finding nothing, so it is phrased as a question, with the space French puts …
    return say("Vouliez-vous dire %1 ?").arg(name);
}

QString searchHint()
{
    //: Words::searchHint() — « Rechercher une série, un tome, un chapitre… », and the short form for a bar that has lost the width for it. The long one names the three things the search can find, which is the only place a reader is told.
    return say("Rechercher une série, un tome, un chapitre…");
}

QString searchHintShort()
{
    //: Words::searchHintShort()
    return say("Rechercher…");
}

QString clearTheSearch()
{
    //: Words::clearTheSearch() — « Effacer la recherche » — what the cross in the field does. Never drawn: it is what a screen reader announces, and what nothing else would say.
    return say("Effacer la recherche");
}

QString filter()
{
    //: Words::filter() — « Filtrer » — the bar's own command, and where the pills fold when the window narrows.
    return say("Filtrer");
}

QString noSeriesByThatName()
{
    //: Words::noSeriesByThatName() — « Aucune série ne porte ce nom. » — under the lines, when a search found files and no series at all. The grid disappears rather than stay empty, and this says why.
    return say("Aucune série ne porte ce nom.");
}

QString nothingFound()
{
    //: Words::nothingFound() — What a search that found nothing at all says, alone on its screen: a sentence, where the screen drew two headings reading « 0 » over bare paper before (23/10/2026).
    return say("Rien dans cette bibliothèque ne répond à cette recherche. Essayez un autre mot, ou le nom d’un auteur.");
}

QString nothingHere(const QStringList &pills, int withoutThem)
{
    // The pills arrive already worded, so this sentence names them exactly as the bar does.
    // Section 05's rule still applies to the sentence itself: one capital, at the start.
    //: Words::nothingHere() — « aucun résultat dans manga · 3 sans les filtres » — the sentence under the field when a search finds nothing behind a lit pill. Without it the screen just looks broken.
    return say("Aucun résultat dans %1 · %2 sans les filtres").arg(pills.join(u", "_s))
        .arg(withoutThem);
}

QString destination(Navigation::Destination value)
{
    using enum Navigation::Destination;

    switch (value) {
    case Shelf:
        //: Words::destination() — The screen's own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
        return say("Étagère");
    case Series:
        //: Words::destination() — The screen's own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
        return say("Série");
    case Reader:
        //: Words::destination() — The screen's own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
        return say("Lecteur");
    case Health:
        //: Words::destination() — The screen's own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
        return say("Santé");
    case Settings:
        //: Words::destination() — The screen's own name — « Étagère », « Série », « Lecteur », « Santé », « Réglages » — which is otherwise the one string this client would put in a `.qml` file and never test.
        return say("Réglages");
    }
    return {};
}

QString band(Widths::Band value)
{
    using enum Widths::Band;

    switch (value) {
    case Wide:
        //: Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.
        return say("Large");
    case Medium:
        //: Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.
        return say("Moyenne");
    case Narrow:
        //: Words::band() — The band a window is in, said the way a person reads it — « Large », « Moyenne », « Étroite » — for the same reason `destination` exists: so nothing switches on the enum from inside QML.
        return say("Étroite");
    }
    return {};
}

QString readerVolume(double number_)
{
    return entry(Api::UpNext::Kind::Volume, number_, false);
}

QString readerChapter(double number_)
{
    return entry(Api::UpNext::Kind::Chapter, number_, false);
}

QString readOn(Api::Entry::Kind kind, double number_)
{
    //: Words::readOn() — « Lire le tome 13 », « Lire le chapitre 108 » — the one button of the end card, saying what it opens. A chapter that arrived on its own is not a volume, and « Lire le tome 108 » would send the reader looking for a book that does not exist. %1 is the number of the chapter.
    return kind == Api::Entry::Kind::Chapter ? say("Lire le chapitre %1").arg(number(number_))
                                             //: Words::readOn() — The same button for a volume: « Lire le tome 13 ». %1 is the number of the volume.
                                             : say("Lire le tome %1").arg(number(number_));
}

QString nextEntryCaption(Api::Entry::Kind kind)
{
    //: Words::nextEntryCaption() — Label under the play button of the card a webtoon offers at the foot of a chapter: « Chapitre suivant ». The number of the chapter is written above it, on the picture.
    return kind == Api::Entry::Kind::Chapter ? say("Chapitre suivant")
                                             //: Words::nextEntryCaption() — The same label when what follows is a volume: « Tome suivant ».
                                             : say("Tome suivant");
}

QString closeNextOffer()
{
    //: Words::closeNextOffer() — What the cross of the card offering the next chapter does, for whoever reads the screen aloud. Never drawn.
    return say("Fermer la suite proposée");
}

QString readOnNamed(const QString &name)
{
    if (name.trimmed().isEmpty())
        //: Words::readOnNamed() — The button of the end card when the next file has neither number nor name: « Lire ».
        return say("Lire");
    //: Words::readOnNamed() — The button of the end card when the next file has no number: « Lire « Hors-série » ». The quotes hold a non-breaking space each. %1 is its name.
    return say("Lire « %1 »").arg(name.trimmed());
}

QString finishedVolume(double number_)
{
    //: Words::finishedVolume() — « Tome 13 terminé », on the end card of the reader. %1 is the number of the volume; the word agrees with « tome ».
    return say("Tome %1 terminé").arg(number(number_));
}

QString finishedChapter(double number_)
{
    //: Words::finishedChapter() — « Chapitre 98 terminé », on the end card of the reader. %1 is the number of the chapter; the word agrees with « chapitre ».
    return say("Chapitre %1 terminé").arg(number(number_));
}

QString lastOfSeries(Api::Entry::Kind kind)
{
    //: Words::lastOfSeries() — « dernier tome de la série », « dernier chapitre de la série » — said after the line above when nothing follows, so that a card with no button reads as an end and not as a suite that failed to load.
    return kind == Api::Entry::Kind::Chapter ? say("dernier chapitre de la série")
                                             //: Words::lastOfSeries() — « dernier tome de la série », « dernier chapitre de la série » — said after the line above when nothing follows, so that a card with no button reads as an end and not as a suite that failed to load.
                                             : say("dernier tome de la série");
}

QString ending(Api::Entry::Kind kind, double number_, bool last)
{
    const QString finished = kind == Api::Entry::Kind::Chapter ? finishedChapter(number_)
                                                               : finishedVolume(number_);
    if (!last)
        return finished;
    return finished + Nbsp + u"· "_s + lastOfSeries(kind);
}

QString endingUnnumbered(Api::Entry::Kind kind, bool last)
{
    //: Words::endingUnnumbered() — The end card's first line for a file that has no number: « Terminé ».
    const QString finished = say("Terminé");
    return last ? finished + Nbsp + u"· "_s + lastOfSeries(kind) : finished;
}

QString readerWhere(const QString &entry, const QString &chapter, const QString &title)
{
    const QString named = chapterName(chapter, title);
    if (named.isEmpty())
        return entry;
    // A chapter that arrived on its own is named by its chapter, and saying it twice read
    // « Chap. 13 · Chap. 13 : Le réveil ».
    if (entry.isEmpty() || saysNothingMore(entry, chapter))
        return named;
    return entry + Nbsp + u"· "_s + named;
}

QString readerScrubbing(const QString &chapter, const QString &title, int page)
{
    // `chapterName` keeps the rule the bar follows: « #13 · #13 · page 4 » was still possible
    // here after the bar's line had learned to say a chapter once (the test, 22/10/2026).
    const QString named = chapterName(chapter, title);
    //: Words::readerScrubbing() — The label shown while the reader drags its progress bar: « Chap. 13 : Le réveil · page 4 », or « page 4 » alone when the chapter has no name. %1 is the chapter's name, %2 the page.
    return named.isEmpty() ? say("page %1").arg(page)
                           : say("%1 · page %2").arg(named).arg(page);
}

QString readerBesideLabel(const QString &label, const QString &title)
{
    // Drawn right after the label, so a title that only repeats it read « #13 · #13 » under
    // the bar (the test, 22/10/2026): it is the label's to say, once. What it does say
    // follows the colon `chapterName` puts everywhere else a chapter is named.
    if (label.trimmed().isEmpty())
        return title.trimmed();
    if (saysNothingMore(title, label))
        return QString();
    //: Words::readerBesideLabel() — The title drawn right after the label of a chapter, introduced by the colon: « : Le réveil ». %1 is the title.
    return say(" : %1").arg(title.trimmed());
}

QString readerVolumeEnd(const QString &label, const QString &title, Noun noun)
{
    //: Words::readerVolumeEnd() — « Chap.107 · fin du tome » — the other end of that line: the last chapter of the volume by its label, by its title when it has no label, and « fin du tome » alone when it has neither.
    QString end = say("fin du tome");
    if (noun == Noun::Chapter)
        //: Words::readerVolumeEnd() — The same end for a file that is a chapter on its own: « Chap.107 · fin du chapitre ».
        end = say("fin du chapitre");
    else if (noun == Noun::Album)
        //: Words::readerVolumeEnd() — The same end for an album of a BD: « Chap.107 · fin de l’album ».
        end = say("fin de l’album");
    // The label alone, the line being half a caption wide; the title only for a chapter the
    // file asked to be called by its title, which has no label to give.
    const QString lastChapter = label.trimmed().isEmpty() ? title.trimmed() : label.trimmed();
    return lastChapter.isEmpty() ? end : lastChapter + Nbsp + u"· "_s + end;
}

QString readerOutOf(int count)
{
    return u"/"_s + Nbsp + QString::number(count);
}

QString readerZoom(qreal level)
{
    //: Words::readerZoom() — The zoom level of the reader: « 150 % ». %1 is the number; the space before the sign is a narrow non-breaking one, and the language writes it, or not, as it writes percentages.
    return say("%1 %").arg(qRound(level * 100));
}

QString readerLoupe()
{
    //: Words::readerLoupe() — « Zoom temporaire · Échap » — said in the bar at the foot while a pinch magnifies a strip: nothing of it is kept, and the reader is told so, and how to leave it.
    return say("Zoom temporaire · Échap");
}

QString readerAmong(int count)
{
    //: Words::readerAmong() — « sur 187 », after the page the reader is on, in the bar's caption. %1 is the number of pages.
    return say("sur %1").arg(count);
}

QString readerZoomStep(bool larger)
{
    //: Words::readerZoomStep() — « Agrandir », « Réduire » — the zoom steps of a webtoon's band, for the bubble and for whoever reads the screen aloud.
    return larger ? say("Agrandir") : say("Réduire");
}

QString readerAutoRead(bool running)
{
    //: Words::readerAutoRead() — « Lecture automatique », and « Arrêter la lecture automatique » while it runs: the A of a webtoon's band.
    return running ? say("Arrêter la lecture automatique") : say("Lecture automatique");
}

QString readerChapterSpan(double from, double to)
{
    if (std::abs(to - from) < 0.0001)
        return number(from);
    //: Words::readerChapterSpan() — The chapters a volume holds, as a range: « 12 à 18 ». %1 and %2 are the first and the last chapter number.
    return say("%1 à %2").arg(number(from), number(to));
}

QString readerVolumeHead(const QString &entry, const QString &title)
{
    return saysNothingMore(title, entry) ? entry : entry + Nbsp + u"· "_s + title;
}

QString fileFact(FileFact which)
{
    using enum FileFact;
    switch (which) {
    case File:
        //: Words::fileFact()
        return say("Fichier");
    case Size:
        //: Words::fileFact()
        return say("Taille");
    case Added:
        //: Words::fileFact()
        return say("Ajouté le");
    }
    return {};
}

QString readerFact(ReaderFact which)
{
    using enum ReaderFact;
    switch (which) {
    case Series:
        //: Words::readerFact()
        return say("Série");
    case Pages:
        //: Words::readerFact()
        return say("Pages");
    case Chapters:
        //: Words::readerFact()
        return say("Chapitres");
    case Published:
        //: Words::readerFact()
        return say("Paru le");
    case Isbn:
        //: Words::readerFact()
        return say("ISBN");
    case Read:
        //: Words::readerFact()
        return say("Lu");
    }
    return {};
}

QString readerCopyIsbn()
{
    //: Words::readerCopyIsbn() — « Cliquer pour copier », under the ISBN drawn as a barcode in the volume's panel.
    return say("Cliquer pour copier");
}

QString readerPublished(const QString &iso)
{
    const QDate date = QDate::fromString(iso, Qt::ISODate);
    if (!date.isValid())
        return iso;
    // « 1er » and not « 1 »: the first of the month is the one day French writes as an
    // ordinal.
    //: Words::readerPublished() — « 4 mars 2015 », « 1er mars 2015 » — a date as the server writes it (« 2015-03-04 »). What does not read as a date is returned as it came, since a wrong date is worse than a plain one.
    const QString day = date.day() == 1 ? say("1er") : QString::number(date.day());
    //: Words::readerPublished() — The order a date is written in: day, month, year (« 4 mars 2015 »). %1 is the day, %2 the name of the month, %3 the year.
    return say("%1 %2 %3").arg(day, spokenLocale().monthName(date.month(), QLocale::LongFormat),
                               QString::number(date.year()));
}

QString editedCount(bool chapters, bool albums)
{
    if (albums && !chapters)
        //: Words::editedCount() — Label of the field holding how many albums the publisher announces, on the edit window of a BD.
        return say("Nombre d’albums");
    //: Words::editedCount() — Label of the field holding how many chapters the publisher announces, on the edit window of a series that holds chapters and no volume.
    return chapters ? say("Nombre de chapitres")
                    //: Words::editedCount() — Label of the field holding how many volumes the publisher announces.
                    : say("Nombre de tomes");
}

QVariantMap editing()
{
    // « Janvier », « Février »: a list of twelve says them as the dropdown lists them, and the
    // locale spells them, so no month is typed here.
    QVariantList months;
    const QLocale spoken = spokenLocale();
    for (int month = 1; month <= 12; ++month) {
        const QString name = spoken.monthName(month, QLocale::LongFormat);
        months.append(name.left(1).toUpper() + name.mid(1));
    }
    QVariantMap words = {
        //: Words::editing() — window title of the form that edits a series.
        {u"series"_s, say("Modifier la série")},
        //: Words::editing() — window title of the form that edits one volume.
        {u"entry"_s, say("Modifier le tome")},
        //: Words::editing() — label of the title field.
        {u"title"_s, say("Titre")},
        //: Words::editing() — label of the summary field.
        {u"summary"_s, say("Résumé")},
        //: Words::editing() — label of the field for the writers of a work, as a comic credits them.
        {u"authors"_s, say("Scénario")},
        //: Words::editing() — label of the field for the artists of a work, as a comic credits them.
        {u"artists"_s, say("Dessin")},
        //: Words::editing() — label of the genres field.
        {u"genres"_s, say("Genres")},
        //: Words::editing() — label of the tags field.
        {u"tags"_s, say("Étiquettes")},
        //: Words::editing() — label of the publisher field.
        {u"publisher"_s, say("Éditeur")},
        //: Words::editing() — label of the collection field (the publisher's line of books).
        {u"collection"_s, say("Collection")},
        //: Words::editing() — label of the language field.
        {u"language"_s, say("Langue")},
        //: Words::editing() — label of the age rating field (the age a work is meant for).
        {u"ageRating"_s, say("Âge")},
        //: Words::editing() — label of the field holding how many volumes the publisher announces.
        {u"volumeCount"_s, say("Nombre de tomes")},
        //: Words::editing() — label of the publication status field.
        {u"status"_s, say("Statut")},
        //: Words::editing() — label of the field choosing the kind of work (manga, BD, comics…).
        {u"medium"_s, say("Type")},
        //: Words::editing() — label of the field holding the volume number.
        {u"number"_s, say("Numéro")},
        //: Words::editing() — label of the ISBN field (the code printed as a barcode on a book).
        {u"isbn"_s, say("ISBN")},
        //: Words::editing() — label of the publication date field.
        {u"publishedOn"_s, say("Parution")},
        //: Words::editing() — placeholder of a field that takes several values: type to search the existing ones or to create a new one, Enter adds it.
        {u"list"_s, say("Chercher ou créer, Entrée pour ajouter")},
        //: Words::editing() — option offered under a list field to create a new value; %1 is what was typed, between quotation marks.
        {u"create"_s, say("Créer « %1 »")},
        //: Words::editing() — placeholder of the date field: the day, month, year order the date is typed in.
        {u"dateHint"_s, say("JJ/MM/AAAA")},
        //: Words::editing() — message under the date field: the three shapes a date can be typed in (day/month/year, month/year, year).
        {u"dateShape"_s, say("La date s’écrit JJ/MM/AAAA, MM/AAAA ou AAAA.")},
        //: Words::editing() — message under the date field: the year is missing.
        {u"dateNeedsYear"_s, say("Indiquez l’année de parution.")},
        //: Words::editing() — message under the date field: the year is not written with four digits.
        {u"dateYearInvalid"_s, say("L’année s’écrit avec quatre chiffres.")},
        //: Words::editing() — message under the date field: the month is missing.
        {u"dateNeedsMonth"_s, say("Indiquez le mois de parution.")},
        //: Words::editing() — message under the date field: there is no such month.
        {u"dateMonthInvalid"_s, say("Ce mois n’existe pas.")},
        //: Words::editing() — message under the date field: the month has no such day.
        {u"dateDayInvalid"_s, say("Ce jour n’existe pas dans ce mois.")},
        //: Words::editing() — tooltip of the button that opens the calendar beside the date field.
        {u"openCalendar"_s, say("Choisir dans le calendrier")},
        //: Words::editing() — accessible name of the calendar popup.
        {u"calendar"_s, say("Calendrier")},
        //: Words::editing() — accessible name of the year shown in the calendar.
        {u"calendarYear"_s, say("Année affichée")},
        //: Words::editing() — tooltip of the calendar button that goes to the previous month.
        {u"previousMonth"_s, say("Mois précédent")},
        //: Words::editing() — tooltip of the calendar button that goes to the next month.
        {u"nextMonth"_s, say("Mois suivant")},
        //: Words::editing() — tooltip of the calendar button that goes to the previous year.
        {u"previousYear"_s, say("Année précédente")},
        //: Words::editing() — tooltip of the calendar button that goes to the next year.
        {u"nextYear"_s, say("Année suivante")},
        //: Words::editing() — label of the cover section of the form.
        {u"cover"_s, say("Couverture")},
        //: Words::editing() — what the cover section says when the series has no cover.
        {u"noCover"_s, say("Aucune couverture")},
        //: Words::editing() — menu item: pick an image file from the disk as the cover.
        {u"chooseImage"_s, say("Choisir une image…")},
        //: Words::editing() — menu item: pick a page of a volume as the cover.
        {u"choosePage"_s, say("Choisir une page…")},
        //: Words::editing() — menu item: pick which volume's cover stands for the series.
        {u"chooseVolume"_s, say("Choisir un tome…")},
        //: Words::editing() — button under the cover that opens the menu of ways to change it.
        {u"changeCover"_s, say("Changer…")},
        //: Words::editing() — menu item: go back to using the cover of volume 1.
        {u"backToFirst"_s, say("Revenir au tome 1")},
        //: Words::editing() — menu item: go back to the default cover.
        {u"backToDefault"_s, say("Revenir par défaut")},
        //: Words::editing() — file dialog filter: image files, with their extensions between parentheses (keep the extensions).
        {u"imageFiles"_s, say("Images (*.jpg *.jpeg *.png *.webp)")},
        //: Words::editing() — title of the file dialog that picks an image for the cover.
        {u"chooseImageTitle"_s, say("Choisir l’image de couverture")},
        //: Words::editing() — title of the dialog that picks a page for the cover.
        {u"choosePageTitle"_s, say("Choisir la page de couverture")},
        //: Words::editing() — title of the dialog that picks a volume for the cover.
        {u"chooseVolumeTitle"_s, say("Choisir le tome de couverture")},
        //: Words::editing() — a page in the page picker; %1 is its number.
        {u"pageNumber"_s, say("Page %1")},
        //: Words::editing() — caption: the cover is the one of volume 1.
        {u"coverFirst"_s, say("Couverture du tome 1")},
        //: Words::editing() — caption: the cover is the default one.
        {u"coverDefaultVolume"_s, say("Couverture par défaut")},
        //: Words::editing() — caption: the cover is a page of the volume; %1 is the page number.
        {u"coverChosenPage"_s, say("Page %1 du tome")},
        //: Words::editing() — caption: the cover is an image picked from the disk.
        {u"coverChosenImage"_s, say("Image choisie")},
        //: Words::editing() — error under the cover: the chosen image cannot be read.
        {u"coverUnreadable"_s, say("Cette image ne peut pas être lue.")},
        //: Words::editing() — error under the cover: the chosen image is above 20 megabytes.
        {u"coverTooLarge"_s, say("Cette image dépasse 20 Mo.")},
        //: Words::editing() — error under the number field: the number is required.
        {u"numberMissing"_s, say("Le numéro est obligatoire.")},
        //: Words::editing() — error under the number field: it must be a number, written with the decimal mark of the language (12 or 2,5).
        {u"numberInvalid"_s, say("Le numéro doit être un nombre, comme 12 ou 2,5.")},
        //: Words::editing() — option of a choice list: nothing stated.
        {u"unsaid"_s, say("Non précisé")},
        // The same words as the page says them in (`editionStatus`): « En cours » here and
        // « En parution » there were two names for one value.
        {u"ongoing"_s, editionStatus(u"ongoing"_s)},
        {u"completed"_s, editionStatus(u"completed"_s)},
        {u"hiatus"_s, editionStatus(u"hiatus"_s)},
        {u"cancelled"_s, editionStatus(u"cancelled"_s)},
        //: Words::editing() — button that saves the form.
        {u"save"_s, say("Enregistrer")},
        //: Words::editing() — button that closes the form without saving.
        {u"cancel"_s, say("Annuler")},
        //: Words::editing() — note by the Save button: saving rewrites the archive file on the disk.
        {u"rewrites"_s, say("Le fichier sera réécrit : l’archive est modifiée sur le disque.")},
        //: Words::editing() — note under the summary of an edition: it belongs to this edition only.
        {u"ownSummary"_s, say("Ce résumé est celui de cette édition.")},
        //: Words::editing() — note under the summary of an edition: it belongs to the work and is shared by all its editions.
        {u"workSummary"_s, say("Ce résumé est celui de l’œuvre, commun à ses éditions.")}};
    words.insert(u"months"_s, months);
    // « L M M J V S D », Monday first as France reads a week; the locale spells the initials.
    QVariantList weekdays;
    for (int day = 1; day <= 7; ++day)
        weekdays.append(spoken.dayName(day, QLocale::NarrowFormat).toUpper());
    words.insert(u"weekdays"_s, weekdays);
    return words;
}

QString readerReadAt(int page, int count, bool finished, bool webtoon)
{
    if (finished)
        //: Words::readerReadAt() — « page 47 / 190 », or « terminé » for a volume read to its end and not opened since.
        return say("terminé");
    // A webtoon is read without pages: « 30 % », as its tile says.
    if (webtoon)
        return count > 0 ? percentRead(qreal(page) / qreal(count)) : QString();
    //: Words::readerReadAt() — « page 47 / 190 », or « terminé » for a volume read to its end and not opened since.
    //: Words::readerReadAt() — Where a volume stands in the reader's panel: « page 12 / 187 ». %1 is the page, %2 the number of pages.
    return say("page %1 / %2").arg(page).arg(count);
}

QString readerChapterPage(int page)
{
    //: Words::readerChapterPage() — The page a chapter starts on, in the reader's panel: « p. 34 ». %1 is the page.
    return say("p. %1").arg(page);
}

QString readerVolumePanel(Noun noun)
{
    // « Le tome », « Le chapitre », « L’album »: the same article-and-noun the sentences use.
    return theOne(noun);
}

QString readerSettings()
{
    //: Words::readerSettings()
    return say("Réglages de lecture");
}

QString readerFullScreen(bool on)
{
    //: Words::readerFullScreen()
    return on ? say("Plein écran") : say("Quitter le plein écran");
}

QString readerPage(bool forward)
{
    //: Words::readerPage()
    return forward ? say("Page suivante") : say("Page précédente");
}

QString readerChapterStep(bool forward)
{
    //: Words::readerChapterStep()
    return forward ? say("Chapitre suivant") : say("Chapitre précédent");
}

QString readerCardTitle()
{
    //: Words::readerCardTitle() — The settings card. Two groups, named for what they reach: what is kept for the series on the server and so follows the reader to every device, and what is kept on this desk alone. « Lecture » — the card's own heading — and what its cross …
    return say("Lecture");
}

QString readerCloseCard()
{
    //: Words::readerCloseCard()
    return say("Fermer les réglages");
}

QString readerBackToSeries()
{
    //: Words::readerBackToSeries() — The two quiet links of the end card: leave for the series page, and put the card away to stay on the last page.
    return say("Revenir à la série");
}

QString readerStayHere()
{
    //: Words::readerStayHere()
    return say("Rester sur cette page");
}

QString readerThisSeries()
{
    //: Words::readerThisSeries()
    return say("Pour cette série");
}

QString readerThisDesk()
{
    //: Words::readerThisDesk()
    return say("Sur cet appareil");
}

QString readerDirection(std::optional<Api::ReadingDirection> which)
{
    using enum Api::ReadingDirection;
    if (!which)
        //: Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.
        return say("Par défaut");
    switch (*which) {
    case LeftToRight:
        //: Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.
        return say("De gauche à droite");
    case RightToLeft:
        //: Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.
        return say("De droite à gauche");
    case Vertical:
        break;
    }
    //: Words::readerDirection() — The four directions, in words and nothing else: « Par défaut » when `std::nullopt`. A picture of an arrow beside « De droite à gauche » says it twice, and the order of one troubles the other.
    return say("De haut en bas");
}

QString readerLayout(Preferences::PageLayout which)
{
    using enum Preferences::PageLayout;
    switch (which) {
    case Single:
        //: Words::readerLayout()
        return say("Simple");
    case Double:
        //: Words::readerLayout()
        return say("Deux pages");
    case Auto:
        break;
    }
    //: Words::readerLayout()
    return say("Auto");
}

QString readerFit(Preferences::Fit which)
{
    using enum Preferences::Fit;
    switch (which) {
    case Height:
        //: Words::readerFit()
        return say("Hauteur");
    case Width:
        //: Words::readerFit()
        return say("Largeur");
    case Original:
        break;
    }
    //: Words::readerFit()
    return say("Original");
}

QString readerBackdrop(Preferences::Backdrop which)
{
    using enum Preferences::Backdrop;
    switch (which) {
    case Grey:
        //: Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.
        return say("Gris");
    case White:
        //: Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.
        return say("Blanc");
    case Black:
        break;
    }
    //: Words::readerBackdrop() — « Noir », « Gris », « Blanc » — what is behind the pages.
    return say("Noir");
}

QString readerMotion(Preferences::Motion which)
{
    using enum Preferences::Motion;
    switch (which) {
    case Fade:
        //: Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.
        return say("Fondu");
    case Instant:
        //: Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.
        return say("Sans effet");
    case Slide:
        break;
    }
    //: Words::readerMotion() — « Glisser », « Fondu », « Sans effet » — how a page that comes takes the place of the last. Not « Aucune »: alone on its row, under « Changement de page », it read as the change of page being switched off rather than drawn without a motion.
    return say("Glisser");
}

QString readerDeskGroup(ReaderDeskGroup which)
{
    using enum ReaderDeskGroup;
    switch (which) {
    case Pages:
        //: Words::readerDeskGroup()
        return say("Pages");
    case Scrolling:
        //: Words::readerDeskGroup()
        return say("Défilement");
    case Controls:
        //: Words::readerDeskGroup()
        return say("Commandes");
    case Comfort:
        break;
    }
    //: Words::readerDeskGroup()
    return say("Confort");
}

QString readerSetting(ReaderSetting which)
{
    using enum ReaderSetting;
    switch (which) {
    case Layout:
        //: Words::readerSetting()
        return say("Mise en page");
    case Fit:
        //: Words::readerSetting()
        return say("Ajustement");
    case Backdrop:
        //: Words::readerSetting()
        return say("Fond");
    case Sensitivity:
        //: Words::readerSetting()
        return say("Sensibilité");
    case AutoSpeed:
        //: Words::readerSetting()
        return say("Lecture automatique");
    case Controls:
        //: Words::readerSetting()
        return say("Commandes");
    case Motion:
        break;
    }
    //: Words::readerSetting()
    return say("Changement de page");
}

QString readerDeclares(std::optional<Api::ReadingDirection> declared)
{
    // What the files say, as a path between two edges, in bold. A series that says nothing is
    // read from the left, so « Par défaut » has something to mean even then.
    const auto along = [](const QString &path) { return u"<b>"_s + path + u"</b>"_s; };
    QString said;
    if (!declared) {
        //: Words::readerDeclares() — « La série déclare : **droite → gauche**. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils. » The bold is `<b>…</b>` for a `Text` in styled-text format, so the emphasis is decided here with the words and …
        said = say("La série ne déclare rien : %1 par défaut. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils.")
                   .arg(along(say("gauche → droite")));
    } else {
        using enum Api::ReadingDirection;
        QString way;
        if (*declared == RightToLeft) {
            //: Words::readerDeclares() — The direction a series' files declare, as a path between two edges: « droite → gauche ». Shown in bold inside the sentence, so no markup here.
            way = along(say("droite → gauche"));
        } else if (*declared == Vertical) {
            way = along(say("haut → bas"));
        } else {
            way = along(say("gauche → droite"));
        }
        //: Words::readerDeclares() — « La série déclare : droite → gauche. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils. » %1 is the direction, in bold (`<b>…</b>`, for a `Text` in styled-text format).
        said = say("La série déclare : %1. Ce que vous choisissez ici ne vaut que pour cette série, mais sur tous vos appareils.")
                   .arg(way);
    }
    return said;
}

QString readerDeskNote()
{
    //: Words::readerDeskNote() — « Pour tous les livres, sur ce bureau seulement. »
    return say("Pour tous les livres, sur ce bureau seulement.");
}

QString readerStripDeskNote()
{
    //: Words::readerStripDeskNote() — « Pour tous les webtoons, sur ce bureau seulement. »
    return say("Pour tous les webtoons, sur ce bureau seulement.");
}

QString readerStepEnd(StepEnd which)
{
    using enum StepEnd;
    switch (which) {
    case Gentle:
        //: Words::readerStepEnd()
        return say("Douce");
    case Lively:
        //: Words::readerStepEnd()
        return say("Vive");
    case Slow:
        //: Words::readerStepEnd()
        return say("Lente");
    case Fast:
        break;
    }
    //: Words::readerStepEnd()
    return say("Rapide");
}

QString readerStripControls(Preferences::StripControls which)
{
    using enum Preferences::StripControls;
    switch (which) {
    case OnTheWayUp:
        //: Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon's bars go and come back.
        return say("En remontant");
    case OnClick:
        //: Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon's bars go and come back.
        return say("Au clic");
    case Discreet:
        break;
    }
    //: Words::readerStripControls() — « Discrètes », « En remontant », « Au clic » — when a webtoon's bars go and come back.
    return say("Discrètes");
}

QString readerStripControlsHint(Preferences::StripControls which)
{
    using enum Preferences::StripControls;
    switch (which) {
    case OnTheWayUp:
        //: Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.
        return say("En descendant. Reviennent en remontant d’un quart d’écran, au clic ou à Tab.");
    case OnClick:
        //: Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.
        return say("Au clic ou à Tab seulement. Défiler ne les touche pas.");
    case Discreet:
        break;
    }
    //: Words::readerStripControlsHint() — The line under those pills, saying what the one chosen does.
    return say("En descendant. Reviennent au clic ou à Tab.");
}

QString readerStripAtRest()
{
    //: Words::readerStripAtRest() — « Reviennent aussi à l’arrêt, après 5 s sans défiler ».
    return say("Reviennent aussi à l’arrêt, après 5 s sans défiler");
}

QString readerShortcuts()
{
    //: Words::readerShortcuts() — « Raccourcis » — the card of the reader's keys: its title, and what the bar's button that opens it says under the pointer.
    return say("Raccourcis");
}

QString shortcutGroup(ShortcutGroup which)
{
    using enum ShortcutGroup;
    switch (which) {
    case Navigate:
        //: Words::shortcutGroup()
        return say("Naviguer");
    case Display:
        //: Words::shortcutGroup()
        return say("Affichage");
    case Zoom:
        //: Words::shortcutGroup()
        return say("Zoom");
    case Leave:
        //: Words::shortcutGroup()
        return say("Quitter");
    }
    return {};
}

QString shortcutDoes(ShortcutDoes which, Noun noun)
{
    if (which == ShortcutDoes::VolumeInfo && noun != Noun::Volume) {
        if (noun == Noun::Chapter)
            //: Words::shortcutDoes() — The key that opens the panel of the file being read, when it is a chapter.
            return say("Les infos du chapitre");
        if (noun == Noun::Album)
            //: Words::shortcutDoes() — The key that opens the panel of the file being read, when it is an album of a BD.
            return say("Les infos de l’album");
    }
    using enum ShortcutDoes;
    switch (which) {
    case TurnByArrow:
        //: Words::shortcutDoes()
        return say("Page précédente, suivante");
    case TurnByArrowRightToLeft:
        //: Words::shortcutDoes()
        return say("Page suivante, précédente");
    case TurnBySpace:
        //: Words::shortcutDoes()
        return say("Page suivante, précédente");
    case ScrollByArrow:
        //: Words::shortcutDoes()
        return say("Défiler");
    case ScrollBySpace:
        //: Words::shortcutDoes()
        return say("Descendre, remonter d’un écran");
    case ToTheEndsOfChapter:
        //: Words::shortcutDoes()
        return say("Début, fin du chapitre");
    case AutoRead:
        //: Words::shortcutDoes()
        return say("Lecture automatique");
    case ToTheEnds:
        //: Words::shortcutDoes()
        return say("Première, dernière page");
    case ToTheEndsRightToLeft:
        //: Words::shortcutDoes()
        return say("Dernière, première page");
    case BackAPage:
        //: Words::shortcutDoes()
        return say("Page précédente");
    case FullScreen:
        //: Words::shortcutDoes()
        return say("Plein écran");
    case VolumeInfo:
        //: Words::shortcutDoes()
        return say("Les infos du tome");
    case ReaderSettings:
        //: Words::shortcutDoes()
        return say("Les réglages de lecture");
    case TheseShortcuts:
        //: Words::shortcutDoes()
        return say("Ces raccourcis");
    case ZoomByKey:
        //: Words::shortcutDoes()
        return say("Zoomer, dézoomer");
    case BackToWhole:
        // « 100 % », the sign held to its figure as `readerZoom` holds it.
        //: Words::shortcutDoes()
        return say("Revenir à 100 %");
    case ZoomByWheel:
        //: Words::shortcutDoes()
        return say("Zoomer à la molette, autour du curseur");
    case ZoomWhereAimed:
        //: Words::shortcutDoes()
        return say("Zoomer là où l’on vise");
    case Pinch:
        //: Words::shortcutDoes()
        return say("Pincer au pavé tactile");
    case CloseWhatIsOpen:
        //: Words::shortcutDoes()
        return say("Fermer ce qui est ouvert");
    case BackToSeries:
        //: Words::shortcutDoes()
        return say("Revenir à la série");
    case CloseReader:
        //: Words::shortcutDoes()
        return say("Fermer le lecteur");
    }
    return {};
}

QString keyName(KeyName which)
{
    using enum KeyName;
    switch (which) {
    case Space:
        //: Words::keyName()
        return say("Espace");
    case Shift:
        //: Words::keyName()
        return say("Maj");
    case Ctrl:
        //: Words::keyName()
        return say("Ctrl");
    case Alt:
        //: Words::keyName()
        return say("Alt");
    case Escape:
        //: Words::keyName()
        return say("Échap");
    case F:
        return u"F"_s;
    case F11:
        return u"F11"_s;
    case I:
        return u"I"_s;
    case Question:
        return u"?"_s;
    case F1:
        return u"F1"_s;
    case Zero:
        return u"0"_s;
    case W:
        return u"W"_s;
    case Enter:
        //: Words::keyName()
        return say("Entrée");
    case Tab:
        //: Words::keyName()
        return say("Tab");
    case Menu:
        //: Words::keyName()
        return say("Menu");
    case F10:
        return u"F10"_s;
    case Slash:
        return u"/"_s;
    case A:
        return u"A"_s;
    case Home:
        //: Words::keyName()
        return say("Début", "keyboard key");
    case End:
        //: Words::keyName()
        return say("Fin");
    case S:
        return u"S"_s;
    }
    return {};
}

QString shortcutAnd()
{
    return u"+"_s;
}

QString shortcutSlash()
{
    return u"/"_s;
}

QString shortcutOr()
{
    //: Words::shortcutOr()
    return say("ou");
}

QString doubleClick()
{
    //: Words::doubleClick()
    return say("double-clic");
}

QString notSetUp(Asking what)
{
    using enum Asking;

    switch (what) {
    case Shelf:
        //: Words::notSetUp() — What the shelf says when Leaf could not set itself up: « Leaf n’a pas pu s’installer : il n’y a rien à afficher. » One sentence for each screen that can be asking, since the verb at the end is the screen's.
        return say("Leaf n’a pas pu s’installer : il n’y a rien à afficher.");
    case Search:
        //: Words::notSetUp() — The same sentence for the search: « … il n’y a rien à rechercher. »
        return say("Leaf n’a pas pu s’installer : il n’y a rien à rechercher.");
    case Filters:
        //: Words::notSetUp() — The same sentence for the filters: « … il n’y a rien à filtrer. »
        return say("Leaf n’a pas pu s’installer : il n’y a rien à filtrer.");
    case Resume:
        //: Words::notSetUp() — The same sentence for the « continue reading » band: « … il n’y a rien à reprendre. »
        return say("Leaf n’a pas pu s’installer : il n’y a rien à reprendre.");
    case State:
        //: Words::notSetUp() — The same sentence for what asks the server for its state: « … il n’y a rien à demander. »
        return say("Leaf n’a pas pu s’installer : il n’y a rien à demander.");
    case Reader:
        //: Words::notSetUp() — The same sentence for the reader: « … il n’y a rien à lire. »
        return say("Leaf n’a pas pu s’installer : il n’y a rien à lire.");
    }
    return {};
}

QString noLibrary()
{
    //: Words::noLibrary() — « Leaf ne sait pas où est votre bibliothèque. » — no address at all, which is a setup that never happened rather than a server that is down.
    return say("Leaf ne sait pas où est votre bibliothèque.");
}

QString unreachable(const QString &why)
{
    //: Words::unreachable() — « Le serveur est injoignable — connexion refusée ». The tail is Qt's own words for the network error, which Qt does translate; only Leaf's half of the sentence was English.
    return say("Le serveur est injoignable — %1").arg(why);
}

QString otherApi(int theirs, int ours)
{
    return theirs > ours
               //: Words::otherApi() — The server is a later major version than the application: the application must be updated.
               ? say("Ce serveur est plus récent que cette application : mettez Leaf à jour pour le lire.")
               //: Words::otherApi() — The server is an older major version than the application: the server must be updated.
               : say("Ce serveur est trop ancien pour cette application : il faut le mettre à jour.");
}

QString unreadableAnswer()
{
    //: Words::unreadableAnswer() — « Leaf n’a pas pu lire la réponse du serveur… » — an answer that is not the JSON its own contract promises.
    return say("Leaf n’a pas pu lire la réponse du serveur : ce n’est pas ce qu’il attend. Le serveur et l’application ne sont sans doute pas de la même version.");
}

QString answerNotUnderstood(const QString &raw)
{
    // « opened: present is missing » is how the client names a field the server did not send:
    // the part, a colon, the field and what is wrong with it. Said in plain words, with the
    // part and the field kept between quotes for whoever has to find them in the code.
    const qsizetype colon = raw.indexOf(u": "_s);
    if (colon <= 0 || raw.indexOf(u' ') < colon)
        return raw;
    const QString part = raw.left(colon);
    QString detail = raw.mid(colon + 2);
    if (detail.endsWith(u" is missing"_s))
        //: Words::answerNotUnderstood() — What the client says when the server answered and the answer lacks what it needs, from the machine's « part: field is missing ». A line that is not in that shape is returned as it came: it was already a sentence.
        detail = say("il manque « %1 »").arg(detail.chopped(11));
    //: Words::answerNotUnderstood() — The whole message when a part of the server's answer is missing or wrong. %1 is what is wrong (« il manque « present » »), %2 the part of the answer it was found in; both stay between quotation marks for whoever has to look for them in the code.
    return say("Leaf n’a pas compris la réponse du serveur : %1 dans « %2 ». "
               "Le serveur et l’application ne sont sans doute pas de la même version : "
               "mettez le serveur à jour, puis réessayez. Rien ne se corrige dans cette fiche.")
        .arg(detail, part);
}

QString keyRefused(const QString &said)
{
    if (said.isEmpty())
        //: Words::keyRefused() — « La clé a été refusée. », and what the server said after it when it said anything.
        return say("La clé a été refusée.");
    const QString french = serverSaid(said);
    //: Words::keyRefused() — « La clé a été refusée : <ce que le serveur a dit> ». %1 is the server's sentence, in French when the table knows it and as it came otherwise.
    return say("La clé a été refusée : %1").arg(french.isEmpty() ? said : french);
}

QString certificateMismatch()
{
    //: Words::certificateMismatch() — « Le serveur à cette adresse ne se présente pas comme la bibliothèque attendue. … » — the pinned certificate, refused, in words for anyone. It offers no way past: a certificate that is not the pinned one is either a server that changed or …
    return say("Le serveur à cette adresse ne se présente pas comme la bibliothèque attendue. Par prudence, Leaf ne lui envoie rien : prévenez la personne qui a installé la bibliothèque.");
}

QString noLibraryLinked()
{
    //: Words::noLibraryLinked() — The screen's title, its one paragraph, and the names of its two fields.
    return say("Aucune bibliothèque reliée");
}

QString linkIntro()
{
    //: Words::linkIntro()
    return say("Ouvrez le lien de liaison sur cet appareil, ou collez-le ici. Un appareil déjà relié peut l’afficher, ou la personne qui a installé la bibliothèque vous le donner.");
}

QString linkField()
{
    //: Words::linkField()
    return say("Lien de liaison");
}

QString linkPlaceholder()
{
    //: Words::linkPlaceholder() — What the empty field shows: the shape of what goes in it.
    return say("leaf://…");
}

QString deviceNameField()
{
    //: Words::deviceNameField()
    return say("Nom de cet appareil");
}

QString deviceNameHelp()
{
    //: Words::deviceNameHelp()
    return say("Pré-rempli avec le nom de la machine. C’est celui que le serveur affichera.");
}

QString linkAction(bool found)
{
    //: Words::linkAction() — « Relier » while there is nothing to link to, « Relier à cette bibliothèque » once found.
    return found ? say("Relier à cette bibliothèque") : say("Relier");
}

QString lookForTheLibrary()
{
    //: Words::lookForTheLibrary() — The button of a link that was read and not yet looked for.
    return say("Chercher la bibliothèque");
}

QString lookingForTheLibrary()
{
    //: Words::lookingForTheLibrary() — Said while the address in the link is being reached, before anything is known of it.
    return say("Leaf cherche la bibliothèque à cette adresse…");
}

QString libraryFound(const QString &host)
{
    //: Words::libraryFound() — « Bibliothèque trouvée : 192.168.1.20 », and under it what was checked and what it holds.
    return say("Bibliothèque trouvée : %1").arg(host);
}

QString libraryFoundDetail(bool pinned, int series)
{
    const QString holds = libraryHolds(series);
    //: Words::libraryFoundDetail()
    return pinned ? say("Vérifiée · %1").arg(holds) : holds;
}

QString notALink()
{
    //: Words::notALink() — « Ce n’est pas un lien de liaison. … » — what is not a link is told where one comes from and what it looks like.
    return say("Ce n’est pas un lien de liaison. Collez celui qu’a donné un appareil relié ou la personne qui a installé la bibliothèque : il commence par leaf://.");
}

QString noLibraryAnswers()
{
    //: Words::noLibraryAnswers() — « Aucune bibliothèque Leaf ne répond à ce lien … » — `device add` gives one link per address the server listens on, and only some of them are reachable from a given device.
    return say("Aucune bibliothèque Leaf ne répond à ce lien depuis cet appareil. Si on vous a donné plusieurs liens, essayez-en un autre.");
}

QString linkNoLongerValid()
{
    //: Words::linkNoLongerValid() — « Ce lien n’est plus valable … » — expired, already used, or never issued: the server gives one answer for the three, and so does this.
    return say("Ce lien n’est plus valable : demandez-en un nouveau.");
}

QString nameTaken(const QString &name)
{
    //: Words::nameTaken() — « Un autre appareil s’appelle déjà Bureau. » — the code is still good.
    return say("Un autre appareil s’appelle déjà %1.").arg(name);
}

QString nameNotAccepted()
{
    //: Words::nameNotAccepted() — The server refused the name itself: empty, too long, or holding a control character.
    return say("Ce nom ne convient pas : de 1 à 40 caractères, sans caractère de contrôle.");
}

QString tooManyTries(const QString &seconds)
{
    //: Words::tooManyTries() — Failed codes count against the same throttle as wrong keys, and this is said in terms of codes rather than of keys — this device has no key yet.
    return say("Trop d’essais ratés depuis cet appareil. Attendez %1.").arg(waitOf(seconds));
}

QString tooManyWrongKeys(const QString &seconds)
{
    //: Words::tooManyWrongKeys() — « Trop de clés fausses ont été essayées. Attendez 30 secondes. » — the server's own `Retry-After`, said rather than counted down, because nothing here ticks.
    return say("Trop de clés fausses ont été essayées. Attendez %1.").arg(waitOf(seconds));
}

QString noSuchThing()
{
    //: Words::noSuchThing() — « Il n’y a rien de tel ici. » — a 404 the server did not word itself.
    return say("Il n’y a rien de tel ici.");
}

/// What the server says in English, in French. The server's sentences are for its log and for
/// whoever reads a response by hand; a person using the application reads French, and met
/// « Le serveur a répondu 400 : 64 imports are already open » on an import of sixty-seven series.
/// A sentence this table does not know is shown as the server wrote it, after the number of the
/// answer: every sentence the server can send belongs in this table, so that this is never needed.
QString serverSaid(const QString &english)
{
    using Said = QString (*)();
    static const QHash<QString, Said> known{
        {u"name taken"_s, [] { return say("Un autre profil porte déjà ce nom."); }},
        {u"colour taken"_s, [] { return say("Un autre profil porte déjà cette couleur."); }},
        {u"unknown colour"_s, [] { return say("Cette couleur n’existe pas."); }},
        {u"a restricted profile is given an age from 3 to 17"_s, [] { return say("Un profil restreint a un âge de 3 à 17 ans."); }},
        {u"the principal profile is neither deleted nor restricted"_s, [] { return say("Le profil principal ne peut être ni supprimé ni restreint."); }},
        {u"code required"_s, [] { return say("Il faut d’abord créer le code de la bibliothèque."); }},
        {u"a profile is restricted"_s, [] { return say("Le code ne peut pas être retiré tant qu’un profil est restreint."); }},
        {u"the code is 4 to 8 characters"_s, [] { return say("Le code fait de 4 à 8 caractères."); }},
        {u"a name cannot be empty"_s, [] { return say("Le nom ne peut pas être vide."); }},
        {u"a name is 40 characters at most"_s, [] { return say("Un nom fait 40 caractères au plus."); }},
        {u"a birth month is written YYYY-MM, in the past, for an age of 3 to 30"_s, [] { return say("Le mois de naissance s’écrit AAAA-MM, dans le passé, pour un âge de 3 à 30 ans."); }},
        {u"no such profile"_s, [] { return say("Ce profil n’existe pas."); }},
        {u"no such device"_s, [] { return say("Cet appareil n’existe pas."); }},
        {u"the code is typed twice"_s, [] { return say("Le code se saisit deux fois."); }},
        {u"the two codes differ"_s, [] { return say("Les deux codes ne sont pas identiques."); }},
        {u"code"_s, [] { return say("Ce code n’est pas le bon."); }},
        {u"a restricted profile adds no profile"_s, [] { return say("Un profil restreint n’ajoute aucun profil."); }},
        {u"only the principal profile may restrict a profile"_s, [] { return say("Seul le profil principal peut restreindre un profil."); }},
        {u"only the principal profile has a device keep a restricted profile"_s, [] { return say("Seul le profil principal peut faire garder un profil restreint à un appareil."); }},
        {u"a profile changes only its own name and colour"_s, [] { return say("Un profil ne change que son propre nom et sa propre couleur."); }},
        {u"only the principal profile may do this"_s, [] { return say("Seul le profil principal peut faire cela."); }},
        {u"no personal library"_s, [] { return say("Il n’y a pas de bibliothèque perso."); }},
        {u"no personal library for you"_s, [] { return say("Vous n’avez pas de bibliothèque perso."); }},
        {u"no such personal library"_s, [] { return say("Cette bibliothèque perso n’existe pas."); }},
        {u"not your library"_s, [] { return say("Cette bibliothèque n’est pas la vôtre."); }},
        {u"the personal library is locked"_s, [] { return say("La bibliothèque perso est verrouillée."); }},
        {u"password"_s, [] { return say("Ce mot de passe n’est pas le bon."); }},
        {u"that is not a recovery key"_s, [] { return say("Ce n’est pas une clé de récupération."); }},
        {u"a cover is a jpeg, png or webp image"_s, [] { return say("Une couverture est une image JPEG, PNG ou WebP."); }},
        {u"the image cannot be read"_s, [] { return say("L’image ne peut pas être lue."); }},
        {u"the image is empty"_s, [] { return say("L’image est vide."); }},
        {u"the image is too large to be a cover"_s, [] { return say("L’image est trop grande pour une couverture."); }},
        {u"an image placed beside this file already covers it: remove it first"_s, [] { return say("Une image placée à côté de ce fichier la couvre déjà : retirez-la d’abord."); }},
        {u"invalid id"_s, [] { return say("Identifiant invalide."); }},
        {u"the local drop is not configured"_s, [] { return say("Le dossier de dépôt local n’est pas configuré."); }},
        {u"this import was opened by an earlier server, which kept its files elsewhere: abandon it and import again"_s, [] { return say("Cet import a été ouvert par un ancien serveur, qui gardait ses fichiers ailleurs : abandonnez-le et importez de nouveau."); }},
        {u"the target is not in this library"_s, [] { return say("La cible n’est pas dans cette bibliothèque."); }},
        {u"the target is the library itself"_s, [] { return say("La cible est la bibliothèque elle-même."); }},
        {u"a scan is running: the library is opened when it is over"_s, [] { return say("Une analyse est en cours : la bibliothèque s’ouvrira quand elle sera terminée."); }},
        {u"the common library is opening, ask again in a moment"_s, [] { return say("La bibliothèque commune s’ouvre : réessayez dans un instant."); }},
        {u"unknown code"_s, [] { return say("Ce code de liaison est inconnu."); }},
        {u"another file of this edition already has that number"_s, [] { return say("Un autre fichier de cette édition porte déjà ce numéro."); }},
        {u"the volume cannot be given that cover: its pages would not read in order"_s, [] { return say("Ce tome ne peut pas recevoir cette couverture : ses pages ne se liraient plus dans l’ordre."); }},
        {u"the volume has no pages"_s, [] { return say("Ce tome n’a aucune page."); }},
        {u"this edition has no folder of its own, so it has no description of its own — the work\u{27}s is the one it shows"_s, [] { return say("Cette édition n’a pas de dossier à elle, donc pas de description à elle : c’est celle de la série qui s’affiche."); }},
        {u"this edition has no folder of its own, so it has no name to hold — give it one by putting its volumes in a folder with an edition.json in it"_s, [] { return say("Cette édition n’a pas de dossier à elle, donc pas de nom à garder : donnez-lui-en un en rangeant ses tomes dans un dossier qui contient un edition.json."); }},
        {u"choose a profile"_s, [] { return say("Choisissez d’abord un profil."); }},
        {u"internal error"_s, [] { return say("Erreur interne du serveur."); }},
        {u"this entry\u{27}s file is not there any more"_s, [] { return say("Le fichier de ce tome n’est plus là."); }},
        {u"unknown entry"_s, [] { return say("Ce tome n’existe pas."); }},
        {u"unknown file"_s, [] { return say("Ce fichier n’existe pas."); }},
        {u"unknown key"_s, [] { return say("Cette clé n’existe pas."); }},
        {u"unknown page"_s, [] { return say("Cette page n’existe pas."); }},
        {u"a work cannot be moved into a folder that sits inside it"_s, [] { return say("Une série ne peut pas être déplacée dans un dossier qui se trouve à l’intérieur d’elle-même."); }},
        {u"the chapter aimed at is not in its volume"_s, [] { return say("Le chapitre visé n’est pas dans ce tome."); }},
        {u"the chapter aimed at does not say which page it starts on"_s, [] { return say("Le chapitre visé n’indique pas à quelle page il commence."); }},
    };
    if (const auto at = known.constFind(english); at != known.cend())
        return at.value()();
    // « 64 imports are already open: … » — the one that carries a number.
    static const QRegularExpression open(u"^(\\d+) imports are already open"_s);
    if (const QRegularExpressionMatch match = open.match(english); match.hasMatch())
        //: Words::serverSaid() — The server refuses to open another import: %1 are already open, the most it keeps.
        return say("%1 imports sont déjà ouverts : terminez-en ou abandonnez-en avant d’en ouvrir un autre.")
            .arg(match.captured(1));
    // The sentences that carry a name or a number, each by the shape of its English.
    struct Shaped {
        QRegularExpression shape;
        QString (*say)(const QString &);
    };
    static const QList<Shaped> shaped{
        {QRegularExpression(u"^\"(.+)\" is already there — rename one of the two first$"_s), [](const QString &one) { return say("« %1 » est déjà là : renommez d’abord l’un des deux.").arg(one); }},
        {QRegularExpression(u"^file larger than the (\\d+) MB limit$"_s), [](const QString &one) { return say("Ce fichier dépasse la limite de %1 Mo.").arg(one); }},
        {QRegularExpression(u"^(.+) is larger than this server accepts in one upload$"_s), [](const QString &one) { return say("%1 dépasse ce que ce serveur accepte en un seul envoi.").arg(one); }},
        {QRegularExpression(u"^the image is larger than (\\d+) MB$"_s), [](const QString &one) { return say("L’image dépasse %1 Mo.").arg(one); }},
        {QRegularExpression(u"^this key does not carry the \"(.+)\" right$"_s), [](const QString &one) { return say("Cette clé n’a pas le droit « %1 ».").arg(one); }},
        {QRegularExpression(u"^the series has no volume (.+)$"_s), [](const QString &one) { return say("Cette série n’a pas de tome %1.").arg(one); }},
        {QRegularExpression(u"^too many wrong (?:codes|passwords|keys)[^a-z]*try again later$"_s), [](const QString &) { return say("Trop d’essais ratés : réessayez plus tard."); }},
        {QRegularExpression(u"^an edition has no name or one already taken, so nothing was installed: (.+)$"_s), [](const QString &one) { return say("Une édition n’a pas de nom, ou en a un déjà pris : rien n’a été installé (%1).").arg(one); }},
        {QRegularExpression(u"^the folder of an edition already exists, so nothing was installed: (.+)$"_s), [](const QString &one) { return say("Le dossier d’une édition existe déjà : rien n’a été installé (%1).").arg(one); }},
    };
    for (const Shaped &one : shaped) {
        if (const QRegularExpressionMatch match = one.shape.match(english); match.hasMatch())
            return one.say(match.lastCapturedIndex() >= 1 ? match.captured(1) : QString());
    }
    return {};
}

QString serverAnswered(int status, const QString &said)
{
    if (said.isEmpty())
        //: Words::serverAnswered() — « Le serveur a répondu 500. », when the server sent no sentence.
        return say("Le serveur a répondu %1.").arg(status);
    if (const QString french = serverSaid(said); !french.isEmpty())
        return french;
    //: Words::serverAnswered() — « Le serveur a répondu 400 : <sa phrase> » — a sentence the table above does not know is shown as the server wrote it, after the number.
    return say("Le serveur a répondu %1 : %2").arg(status).arg(said);
}

QString waitingBeforeAsking(int seconds)
{
    //: Words::waitingBeforeAsking() — « Encore 12 secondes avant de redemander. » — Leaf stopped asking on purpose, and says so, because a screen that has simply gone quiet reads as a screen that is broken.
    return say("Encore %1 avant de redemander.").arg(say("%n seconde(s)", nullptr, seconds));
}

QString tooManyWaiting()
{
    //: Words::tooManyWaiting() — « Trop de demandes attendent déjà que Leaf ouvre votre bibliothèque. »
    return say("Trop de demandes attendent déjà que Leaf ouvre votre bibliothèque.");
}

QString queryBelongsApart()
{
    //: Words::queryBelongsApart() — « Un paramètre se donne à part du chemin, pas collé dedans. » — a caller's mistake and not a reader's, but it comes out on the same screens as the rest.
    return say("Un paramètre se donne à part du chemin, pas collé dedans.");
}

QString nothingConfigured(const QString &file)
{
    //: Words::nothingConfigured() — Second line of the message that says there is no library to open: where to put the address and the key. %1 is the settings file; LEAF_ADDRESS and LEAF_KEY are environment variables and keep their names.
    return noLibrary() + u"\n"_s
           + say("Mettez une adresse et une clé dans %1, ou dans LEAF_ADDRESS et LEAF_KEY.").arg(file);
}

QString noAddress(const QString &file)
{
    //: Words::noAddress() — The client has no server address. %1 is the settings file; LEAF_ADDRESS is an environment variable and keeps its name.
    return say("Pas d’adresse pour le serveur. Posez-la dans %1, ou dans LEAF_ADDRESS.").arg(file);
}

QString noKey(const QString &file)
{
    //: Words::noKey()
    return say("Pas de clé pour le serveur. Posez-la dans %1, dans LEAF_KEY, ou dans le trousseau.").arg(file);
}

QString readableByOthers(const QString &path)
{
    //: Words::readableByOthers() — « … est lisible par d’autres que vous, il n’a donc pas été lu du tout. » A key file anyone can read is a key already given away; Leaf refuses it rather than use it, and says the one command that fixes it.
    return say("%1 est lisible par d’autres que vous, il n’a donc pas été lu du tout. Faites-en un chmod 600.").arg(path);
}

QString readableByOthersWindows(const QString &path)
{
    //: Words::readableByOthersWindows() — Windows: « … est accessible à d’autres que vous, il n’a donc pas été lu du tout. » The key file's access list names other accounts; Leaf refuses it rather than use it, and says where to remove them.
    return say("%1 est accessible à d’autres que vous, il n’a donc pas été lu du tout. Retirez les autres comptes de l’onglet Sécurité des propriétés du fichier.").arg(path);
}

QString settingsFromEnvironment()
{
    //: Words::settingsFromEnvironment() — Said when the client is asked to write its settings while `LEAF_ADDRESS` or `LEAF_KEY` is set. The environment wins for the run; a link written underneath it would stay invisible until the day the environment went away, so nothing is …
    return say("L’adresse et la clé de cet appareil sont fixées au lancement de Leaf, qui ne peut pas les changer. Demandez à la personne qui a configuré cet appareil de les retirer.");
}

QString keyringKeptTheKey()
{
    //: Words::keyringKeptTheKey() — Said when unlinking could not take the key out of the keyring. Everything else is forgotten already; this names the one thing left and where it sits, so it can be removed by hand.
    return say("La clé n’a pas pu être retirée du trousseau de la session. Retirez-la à la main, entrée server-key du service Leaf.");
}

QString linkedLibrary()
{
    //: Words::linkedLibrary() — The card's title, and the names of its two lines.
    return say("Bibliothèque reliée");
}

QString thisDevice()
{
    //: Words::thisDevice()
    return say("Cet appareil");
}

QString linkedOnLabel()
{
    //: Words::linkedOnLabel()
    return say("Relié le");
}

QString linkedOn(const QDateTime &when)
{
    if (!when.isValid())
        return {};
    return spokenLocale().toString(when.toLocalTime().date(), u"d MMMM yyyy"_s);
}

QString renameDevice()
{
    //: Words::renameDevice() — What the pencil beside the name does. Never drawn: a screen reader says it.
    return say("Renommer");
}

QString changeAddress()
{
    //: Words::changeAddress() — « Modifier l’adresse », the shape of what goes in its field, and the button that tries it.
    return say("Modifier l’adresse");
}

QString addressPlaceholder()
{
    //: Words::addressPlaceholder()
    return say("https://…");
}

QString tryThisAddress()
{
    //: Words::tryThisAddress()
    return say("Essayer cette adresse");
}

QString tryingTheAddress()
{
    //: Words::tryingTheAddress() — Said while the key is tried at the new address, before anything is known of it.
    return say("Leaf essaie la clé de cet appareil à cette adresse…");
}

QString notAnAddress()
{
    //: Words::notAnAddress() — What was typed is not an address a library can be at.
    return say("Ce n’est pas une adresse de bibliothèque. Elle s’écrit comme https://leaf.exemple.fr.");
}

QString httpsElsewhere()
{
    //: Words::httpsElsewhere() — « Vers une autre machine, l’adresse d’une bibliothèque commence par https://. » — plain http only ever on the loopback; what an address looks like, not why.
    return say("Vers une autre machine, l’adresse d’une bibliothèque commence par https://.");
}

QString keyUnknownThere()
{
    //: Words::keyUnknownThere() — The new address answered, and did not know this device's key: not the same library, or not this device's. Nothing is written.
    return say("La bibliothèque à cette adresse ne connaît pas la clé de cet appareil : ce n’est pas la même. L’adresse n’a pas changé.");
}

QString unlinkDevice()
{
    //: Words::unlinkDevice() — « Délier cet appareil » and its confirmation: the question, what goes, how to come back, what to do when the server does not answer, and the button.
    return say("Délier cet appareil");
}

QString unlinkQuestion()
{
    //: Words::unlinkQuestion()
    return say("Délier cet appareil ?");
}

QString unlinkWhat(const QString &name)
{
    //: Words::unlinkWhat()
    return say("Sa clé est retirée du serveur : %1 ne pourra plus lire la bibliothèque. Rien n’est supprimé de la bibliothèque, et la progression reste sur le serveur.").arg(
               //: Words::unlinkWhat()
               name.isEmpty() ? say("cet appareil") : name);
}

QString unlinkComeBack()
{
    //: Words::unlinkComeBack()
    return say("Pour revenir, il faudra un nouveau code.");
}

QString unlinkIfSilent(const QString &name)
{
    // Configured by hand, the device has no name here: the server's list has it. The command
    // that removes it is the README's to give; a screen says who can run it.
    //: Words::unlinkIfSilent()
    return say("Cet appareil oubliera la bibliothèque. Si le serveur ne répond pas, demandez à la personne qui l’a installée de retirer %1 de la liste des appareils de la bibliothèque.").arg(name.isEmpty() ? say("cet appareil") : name);
}

QString unlinkedWithoutTheServer(const QString &name)
{
    //: Words::unlinkedWithoutTheServer() — The link screen, after an unlinking the server did not confirm — it did not answer, or the client was holding back and never asked: the key may still work there.
    return say("Cet appareil a oublié la bibliothèque, mais le serveur n’a pas confirmé : demandez à la personne qui l’a installée de retirer %1 de la liste des appareils de la bibliothèque.").arg(name.isEmpty() ? say("cet appareil") : name);
}

QString unlinkedAnOldKey()
{
    // No key in the sentence: it is on a screen, and a screen is photographed and shared.
    //: Words::unlinkedAnOldKey() — The link screen, after an unlinking the server refused with a 409: this device came in with a key from `LEAF_KEYS`, which no device command removes — only the file does. The README says how; the screen says who.
    return say("Cet appareil a oublié la bibliothèque. Il y entrait avec une ancienne clé, que le serveur ne peut pas retirer seul : demandez à la personne qui a installé la bibliothèque de la supprimer.");
}

QString unlinkGo()
{
    //: Words::unlinkGo()
    return say("Délier");
}

QString deviceRevoked()
{
    //: Words::deviceRevoked() — « Cet appareil a été retiré de la bibliothèque. … » — the link screen, opened because the server no longer knows this device's key: `device revoke` was run.
    return say("Cet appareil a été retiré de la bibliothèque. Reliez-le de nouveau pour la lire.");
}

QString revokedUnderEnvironment()
{
    //: Words::revokedUnderEnvironment() — The same refusal for a key the environment set, which Leaf does not erase.
    return say("La bibliothèque ne reconnaît plus la clé de cet appareil. Elle est fixée au lancement de Leaf, qui ne peut pas l’oublier : demandez à la personne qui a configuré cet appareil de la retirer, puis reliez-le.");
}

QString cutShortByANewPin()
{
    //: Words::cutShortByANewPin() — A command cancelled because the pin changed under it, and not by anything the server said: it may have arrived, and it may not.
    return say("La demande a été interrompue parce que l’adresse de la bibliothèque a changé. Elle n’est peut-être pas arrivée : refaites-la.");
}

QString relayAnother()
{
    //: Words::relayAnother() — « Relier un autre appareil » — the button, and the panel it opens: what to do with the link, how long it lasts, and the one action this client has for it.
    return say("Relier un autre appareil");
}

QString relayIntro()
{
    // Unbroken between the number and its unit: « 10 » alone at the end of a line reads as
    // ten of something the next line has to say.
    //: Words::relayIntro()
    return say("Ouvrez ce lien sur l’appareil à relier, ou scannez le code QR. Valable 10 minutes, une seule fois.");
}

QString copyTheLink()
{
    //: Words::copyTheLink()
    return say("Copier");
}

QString linkCopied()
{
    //: Words::linkCopied() — Said in place of « Copier » for a moment, so that a click that worked looks like one.
    return say("Copié");
}

QString relayTimeLeft(int seconds)
{
    const int left = qMax(0, seconds);
    //: Words::relayTimeLeft() — « Valable encore 9:42 · une seule fois » — minutes and seconds, the way a timer reads.
    return say("Valable encore %1:%2 · une seule fois").arg(left / 60).arg(left % 60, 2, 10,
                                                                          QChar(u'0'));
}

QString deviceRelayed(const QString &name)
{
    //: Words::deviceRelayed() — Said when a device has just been linked with the code: « Salon relié ». %1 is the name of the device.
    return say("%1 relié").arg(name);
}

QString relaySameNetwork()
{
    //: Words::relaySameNetwork() — Under a link the server built from one of its own network addresses, there being no public one: it opens the library from the same network and nowhere else.
    return say("Ce lien fonctionne sur le même réseau que la bibliothèque.");
}

QString onlyThisComputer()
{
    //: Words::onlyThisComputer() — In place of « Relier un autre appareil » and « Délier cet appareil », when the server says nobody else reaches it. Plain words, and nothing more: a person on the machine that runs the library was once shown 127.0.0.1, a tunnel, sudo and …
    return say("Cette bibliothèque n’est accessible que depuis cet ordinateur.");
}

QString relayRanOut()
{
    //: Words::relayRanOut() — The code ran out, or was withdrawn elsewhere, before anybody used it.
    return say("Ce lien n’est plus valable. Demandez-en un autre.");
}

QString anotherLink()
{
    //: Words::anotherLink() — Another code, for a panel whose code ran out.
    return say("Un autre lien");
}

QString closeThePanel()
{
    //: Words::closeThePanel()
    return say("Fermer");
}

QString importing()
{
    //: Words::importing() — « Importer » — the dialog's own name, and the bar button's.
    return say("Importer");
}

QString dropFilesHere()
{
    //: Words::dropFilesHere() — « Déposez vos fichiers ici », and underneath, how. The second line exists because the first one alone leaves a reader wondering whether the window is the target or the box is.
    return say("Déposez des dossiers ou des CBZ");
}

QString toSendTotal(int files, qint64 bytes)
{
    //: Words::toSendTotal() — The total under the import list: « 12 fichiers à envoyer · 340 Mio ». %n is the number of files, %1 their size.
    return say("%n fichier(s) à envoyer · %1", nullptr, files).arg(size(bytes));
}

QString recapTitle(int volumes, Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::recapTitle() — Title of the recap before sending, when everything that goes is chapters: « Prêt à envoyer : 120 chapitres ». %n is the number of chapters.
        return say("Prêt à envoyer : %n chapitre(s)", nullptr, volumes);
    if (kind == Entries::Mixed)
        //: Words::recapTitle() — The same title when what goes is a mixture of volumes and chapters, or not yet known: « Prêt à envoyer : 12 éléments ». %n is the number of entries.
        return say("Prêt à envoyer : %n élément(s)", nullptr, volumes);
    //: Words::recapTitle() — The third step, « Envoyer »: what is about to travel, said once at the top and then line by line, and the same frame once a line has gone. Volumes, which is what a reader counts: the archives are what a folder holds that is sent.
    //: Words::recapTitle() — Title of the recap before sending: « Prêt à envoyer : 12 tomes ». %n is the number of volumes.
    return say("Prêt à envoyer : %n tome(s)", nullptr, volumes);
}

QString recapAbout(qint64 bytes, int cards)
{
    //: Words::recapAbout()
    //: Words::recapAbout() — Under the title of the recap: « 340 Mio · 4 séries · rien n’a encore été envoyé ». %1 is the size, %n the number of series.
    return say("%1 · %n série(s) · rien n’a encore été envoyé", nullptr, cards).arg(size(bytes));
}

QString recapExplains()
{
    //: Words::recapExplains()
    return say("Voici ce que le serveur va recevoir, tel que vous l’avez réglé à l’étape précédente. Aucune case à cocher ici : tout ce qui est dans la liste part.");
}

QString recapSeries()
{
    //: Words::recapSeries()
    return say("Série");
}

QString recapVolumes(Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::recapVolumes() — Header of the column that counts what each line sends, when everything sent is chapters.
        return say("Chapitres");
    if (kind == Entries::Mixed)
        //: Words::recapVolumes() — The same header when what is sent is a mixture of volumes and chapters, or not yet known.
        return say("Éléments");
    //: Words::recapVolumes()
    return say("Tomes");
}

QString recapSize()
{
    //: Words::recapSize()
    return say("Taille");
}

QString recapState()
{
    //: Words::recapState()
    return say("État");
}

QString recapVerifies(Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::recapVerifies() — The same sentence when everything that goes is chapters.
        return say("Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises ; un chapitre qui diffère n’est pas installé. Plus long, plus sûr.");
    if (kind == Entries::Mixed)
        //: Words::recapVerifies() — The same sentence when what goes is a mixture of volumes and chapters, or not yet known.
        return say("Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises ; un élément qui diffère n’est pas installé. Plus long, plus sûr.");
    //: Words::recapVerifies() — Under the checking box of the third step, which only recalls what the first chose.
    return say("Choisi à l’étape 1. Chaque page est comparée à l’arrivée, modifications de l’étape 2 comprises ; un tome qui diffère n’est pas installé. Plus long, plus sûr.");
}

QString importAll()
{
    //: Words::importAll() — « Importer tout » — the button that sends every line not yet going nor done.
    return say("Importer tout");
}

QString finishIt()
{
    //: Words::finishIt() — « Terminer » — that same button once every line has arrived: it closes the window.
    return say("Terminer");
}

QString finalisingTitle()
{
    //: Words::finalisingTitle() — Banner title once every file has been sent and the server is still putting them away (re-reading, checking, filing): several seconds with nothing else to say. Ends with an ellipsis.
    return say("Finalisation…");
}

QString sendingTitle(int done, int whole, Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::sendingTitle() — Title while the import uploads chapters: « Envoi en cours : 4 chapitres sur 12 ». %n is the chapters done, %1 the chapters in all.
        return say("Envoi en cours : %n chapitre(s) sur %1", nullptr, done).arg(whole);
    if (kind == Entries::Mixed)
        //: Words::sendingTitle() — Title while the import uploads a mixture of volumes and chapters: « Envoi en cours : 4 éléments sur 12 ». %n is the entries done, %1 the entries in all.
        return say("Envoi en cours : %n élément(s) sur %1", nullptr, done).arg(whole);
    //: Words::sendingTitle() — « Envoi en cours : 69 tomes sur 79 » and « 3,1 Gio sur 7,5 Gio » — the banner once a line has gone.
    //: Words::sendingTitle() — Title while the import uploads: « Envoi en cours : 4 tomes sur 12 ». %n is the volumes done, %1 the volumes in all.
    return say("Envoi en cours : %n tome(s) sur %1", nullptr, done).arg(whole);
}

QString sendingAbout(qint64 sent, qint64 whole)
{
    return howFar(sent, whole);
}

QString sendingExplains()
{
    //: Words::sendingExplains()
    return say("Le bouton rond de chaque ligne lance, met en pause (vraiment) ou reprend. ✕ remet la ligne à 0 : elle reste dans la liste et peut être relancée.");
}

QString bannerExplains(bool going, bool finished)
{
    if (!going)
        return recapExplains();
    return finished ? QString() : sendingExplains();
}

QString sentTitle(int done, int whole, Entries kind)
{
    if (kind != Entries::Volumes) {
        const bool chapters = kind == Entries::Chapters;
        if (done == whole)
            //: Words::sentTitle() — Title of an upload that arrived whole: « Envoi terminé : 120 chapitres ». %n is the number of chapters.
            return chapters ? say("Envoi terminé : %n chapitre(s)", nullptr, done)
                            //: Words::sentTitle() — The same title for a mixture of volumes and chapters: « Envoi terminé : 12 éléments ». %n is the number of entries.
                            : say("Envoi terminé : %n élément(s)", nullptr, done);
        //: Words::sentTitle() — Title of an upload of chapters that stopped before the end: « Envoi interrompu : 4 chapitres sur 12 ». %n is the chapters done, %1 the chapters in all.
        return chapters ? say("Envoi interrompu : %n chapitre(s) sur %1", nullptr, done).arg(whole)
                        //: Words::sentTitle() — The same title for a mixture of volumes and chapters: « Envoi interrompu : 4 éléments sur 12 ». %n is the entries done, %1 the entries in all.
                        : say("Envoi interrompu : %n élément(s) sur %1", nullptr, done).arg(whole);
    }
    // « Envoi terminé : 0 tome sur 76 » read as a success that had sent nothing.
    if (done == whole)
        //: Words::sentTitle() — « Envoi terminé : 79 tomes », or « Envoi interrompu : 69 tomes sur 79 » when a line did not arrive.
        return say("Envoi terminé : %n tome(s)", nullptr, done);
    //: Words::sentTitle() — « Envoi terminé : 79 tomes », or « Envoi interrompu : 69 tomes sur 79 » when a line did not arrive.
    //: Words::sentTitle() — Title of an upload that stopped before the end: « Envoi interrompu : 4 tomes sur 12 ». %n is the volumes done, %1 the volumes in all.
    return say("Envoi interrompu : %n tome(s) sur %1", nullptr, done).arg(whole);
}

QString sentAbout(qint64 bytes, int failed)
{
    //: Words::sentAbout() — Under the title of a finished upload: « 340 Mio envoyés », with the lines that failed after it when there are some: « 340 Mio envoyés · 2 lignes en échec ». %1 is the size, %n the number of failed lines.
    return failed > 0 ? say("%1 envoyés · %n ligne(s) en échec", nullptr, failed).arg(size(bytes))
                      //: Words::sentAbout() — Under the title of a finished upload with no failure: « 340 Mio envoyés ». %1 is the size.
                      : say("%1 envoyés").arg(size(bytes));
}

QString recapFoot()
{
    //: Words::recapFoot() — The foot's sentence before and after a line has gone.
    return say("Importer tout lance l’envoi. Vous pourrez fermer la fenêtre : il continue.");
}

QString sendingFoot()
{
    //: Words::sendingFoot()
    return say("Vous pouvez fermer cette fenêtre : l’envoi continue.");
}

QString percentSent(double fraction)
{
    //: Words::percentSent() — How much of an upload is done: « 42 % ». %1 is the number; the space before the sign is a non-breaking one, and the language writes it, or not, as it writes percentages.
    return say("%1 %").arg(int(std::clamp(fraction, 0.0, 1.0) * 100.0));
}

QString lineAbout(Manifest::Level level, int works, int editions, const QString &state,
                  int origin)
{
    using enum Manifest::Level;
    QStringList parts{levelTitle(level)};
    if (level == Universe && works > 0)
        //: Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card's own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
        parts << say("%n série(s)", nullptr, works);
    if ((level == Universe || level == Work) && editions > 0)
        //: Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card's own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
        parts << say("%n édition(s)", nullptr, editions);
    if (!state.isEmpty())
        parts << state;
    if (origin == 0)
        //: Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card's own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
        parts << say("JSON Leaf lu");
    else if (origin == 1)
        //: Words::lineAbout() — What a line says under its name: « Série · 2 éditions · sera créée · JSON Leaf lu ». `works` and `editions` count what stands under the card's own root; `state` is what becomes of that root, empty when nothing is known; `origin` is how the …
        parts << say("ComicInfo.xml lu");
    return parts.join(u" · "_s);
}

QString lineQueued(const QString &about)
{
    //: Words::lineQueued() — The state of a line of the import that waits its turn, before what the line is about: « En attente · 3 séries ». %1 is that description.
    return say("En attente · %1").arg(about);
}

QString linePaused(const QString &about)
{
    //: Words::linePaused() — The state of a line of the import that is paused, before what the line is about: « En pause · 3 séries ». %1 is that description.
    return say("En pause · %1").arg(about);
}

QString lineResetting()
{
    //: Words::lineResetting() — A line put back to zero, until the server has answered again.
    return say("Remise à zéro…");
}

QString lineStart()
{
    //: Words::lineStart() — The tooltips of the three marks of a line: send it, stop it, put it back to zero.
    return say("Envoyer cette ligne");
}

QString lineStop()
{
    //: Words::lineStop()
    return say("Mettre en pause");
}

QString lineRetry()
{
    //: Words::lineRetry()
    return say("Relancer");
}

QString lineCancel()
{
    //: Words::lineCancel()
    return say("Remettre à zéro");
}

QString heldNotResent(int files)
{
    if (files <= 0)
        return {};
    //: Words::heldNotResent() — « 12 fichiers déjà dans la bibliothèque, non renvoyés » — empty when none is. %n is how many files.
    return say("%n fichier(s) déjà dans la bibliothèque, non renvoyé(s)", nullptr, files);
}

QString readHow(int origin)
{
    if (origin == 0)
        //: Words::readHow() — How a whole card was read — « Complet » (its own JSON), « ComicInfo » (a ComicInfo.xml), « Nu » (nothing).
        return say("Complet");
    //: Words::readHow() — How a whole card was read — « Complet » (its own JSON), « ComicInfo » (a ComicInfo.xml), « Nu » (nothing).
    return origin == 1 ? say("ComicInfo") : say("Nu");
}

QString heldNamed(const QString &name, int held, int whole, Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::heldNamed() — The same sentence when the drop is chapters: « Cohabitation Forcée existe déjà dans la bibliothèque : 3 chapitres sur 14. … » %1 is the series' name, %n the chapters the library already holds, %2 the chapters the drop holds.
        return say("%1 existe déjà dans la bibliothèque : %n chapitre(s) sur %2. Cet apport sera traité comme un réimport.", nullptr, held).arg(name).arg(whole);
    if (kind == Entries::Mixed)
        //: Words::heldNamed() — The same sentence when the drop is a mixture of volumes and chapters: « … : 3 éléments sur 14. … » %1 is the series' name, %n the entries the library already holds, %2 the entries the drop holds.
        return say("%1 existe déjà dans la bibliothèque : %n élément(s) sur %2. Cet apport sera traité comme un réimport.", nullptr, held).arg(name).arg(whole);
    //: Words::heldNamed() — « Blue Period existe déjà dans la bibliothèque : 3 tomes sur 14. Cet apport sera traité comme un réimport. » %1 is the series' name, %n the volumes the library already holds, %2 the volumes the drop holds.
    return say("%1 existe déjà dans la bibliothèque : %n tome(s) sur %2. Cet apport sera traité comme un réimport.", nullptr, held).arg(name).arg(whole);
}

QString lineCounting(bool hashing, qint64 done, qint64 whole, bool brief)
{
    //: Words::lineCounting() — What a line of the choosing step says of its own count: « Vérification · 6 / 14 » while the walk hashes, « Lecture · 6 / 14 » while it only reads, and bare « 6 / 14 » when the line has no room for the word (`brief`). Said over the line and …
    const QString word = hashing ? importStage(Importing::Asking) : say("Lecture", "import step");
    if (whole <= 0)
        return brief ? QString() : word;
    const QString count = u"%1 / %2"_s.arg(done).arg(whole);
    return brief ? count : word + u" · "_s + count;
}

QString lineChecked(bool hashed, qint64 whole, bool brief)
{
    const QString count = u"%1 / %1"_s.arg(whole);
    if (brief)
        return count;
    //: Words::lineChecked() — « Vérifié · 14 / 14 » once a walk that hashed is over, « Lu · 14 / 14 » when it did not; bare « 14 / 14 » when brief.
    return (hashed ? say("Vérifié") : say("Lu")) + u" · "_s + count;
}

QString lineCheckedFileOnly(bool brief)
{
    //: Words::lineCheckedFileOnly() — What the same line says when a walk that hashed could not hash the pages of some archive of the folder: « Fichier vérifié, pages non vérifiées », and « Pages non vérifiées » when brief. Never « Vérifié », which would say the pages that a …
    return brief ? say("Pages non vérifiées") : say("Fichier vérifié, pages non vérifiées");
}

QString checkingAll(bool hashing, qint64 done, qint64 whole, Entries kind)
{
    if (kind != Entries::Volumes) {
        const bool chapters = kind == Entries::Chapters;
        if (hashing)
            //: Words::checkingAll() — « Vérification : 37 chapitres sur 120 » over a whole drop of chapters. %n is the chapters checked, %1 the chapters in all.
            return chapters ? say("Vérification : %n chapitre(s) sur %1", nullptr, int(done)).arg(whole)
                            //: Words::checkingAll() — The same line for a mixture of volumes and chapters, or while it is not known yet: « Vérification : 37 éléments sur 120 ». %n is the entries checked, %1 the entries in all.
                            : say("Vérification : %n élément(s) sur %1", nullptr, int(done)).arg(whole);
        //: Words::checkingAll() — « Lecture : 37 chapitres sur 120 » over a whole drop of chapters when nothing is verified by fingerprint. %n is the chapters read, %1 the chapters in all.
        return chapters ? say("Lecture : %n chapitre(s) sur %1", nullptr, int(done)).arg(whole)
                        //: Words::checkingAll() — The same line for a mixture of volumes and chapters, or while it is not known yet: « Lecture : 37 éléments sur 120 ». %n is the entries read, %1 the entries in all.
                        : say("Lecture : %n élément(s) sur %1", nullptr, int(done)).arg(whole);
    }
    //: Words::checkingAll() — « Vérification : 37 tomes sur 120 » over the whole drop — the one line that says why « Suivant » is not yet there. %n is the volumes checked, %1 the volumes in all.
    return hashing ? say("Vérification : %n tome(s) sur %1", nullptr, int(done)).arg(whole)
                   //: Words::checkingAll() — « Lecture : 37 tomes sur 120 » over the whole drop when nothing is verified by fingerprint — the one line that says why « Suivant » is not yet there. %n is the volumes read, %1 the volumes in all.
                   : say("Lecture : %n tome(s) sur %1", nullptr, int(done)).arg(whole);
}

QString readingAll(int done, int whole)
{
    //: Words::readingAll() — « Lecture en cours : 2 séries sur 5 » — before any folder has said how many volumes it holds.
    //: Words::readingAll() — The one line over the folders being read: « Lecture en cours : 3 séries sur 8 ». %n is the folders read, %1 the folders to read in all.
    return say("Lecture en cours : %n série(s) sur %1", nullptr, done).arg(whole);
}

QString readyAll(int series)
{
    //: Words::readyAll() — The one line over the folders once everything is read: « Prêt : 8 séries à importer ». %n is the number of series.
    return say("Prêt : %n série(s) à importer", nullptr, series);
}

QString decidingAll(int series)
{
    //: Words::decidingAll() — « À vous de dire : 2 séries » — what the drop still asks, once it is all read. %n is the number of series waiting for a decision.
    return say("À vous de dire : %n série(s)", nullptr, series);
}

QString dropProgress(const DropCounts &counts)
{
    const auto &[foldersRead, foldersToRead, reading, checked, toCheck, hashing, deciding,
                 listed, entries] = counts;
    // Still reading: the volumes are the finer count as soon as one folder has said how many it
    // holds, and the series are what there is until then.
    if (foldersToRead > 0) {
        return toCheck > 0 ? checkingAll(hashing, checked, toCheck, entries)
                           : readingAll(foldersRead, foldersRead + foldersToRead);
    }
    // Every folder read, and the server still to answer for some: not ready, and not asking.
    if (reading > 0)
        return announcing();
    return deciding > 0 ? decidingAll(deciding) : readyAll(listed);
}

QString startWaits()
{
    //: Words::startWaits() — « Suivant s’active à la fin » — beside the count, for as long as it counts.
    return say("Suivant s’active à la fin");
}

QString startWaitsHint()
{
    //: Words::startWaitsHint() — What the greyed « Suivant » says when it is hovered.
    return say("Disponible quand tout est lu et vérifié");
}

QString dropWhat()
{
    //: Words::dropWhat() — The drop zone's one sentence under its title: what may be dropped, and what is read of it.
    return say("Plusieurs univers, séries ou tomes à la fois. Leaf lit ce qu’ils disent déjà, que ce soit du JSON Leaf ou un fichier ComicInfo.");
}

QString readSoFar(int cards)
{
    //: Words::readSoFar() — « Déjà lu, 3 éléments » — over the cards of what was dropped.
    //: Words::readSoFar() — Under the drop zone while folders are still being read: « Déjà lu, 12 éléments ». %n is the number of items read so far.
    return say("Déjà lu, %n élément(s)", nullptr, cards);
}

QString everythingIsChecked()
{
    //: Words::everythingIsChecked() — The footer's sentence while the cards are shown: nothing is written before it was seen.
    return say("Tout passe par la vérification : rien n’est écrit avant d’avoir été vu.");
}

QString emptyTheQueue()
{
    //: Words::emptyTheQueue() — « Vider » — gives up what was dropped and goes back to the empty drop zone.
    return say("Vider");
}

QString dropHow()
{
    //: Words::dropHow()
    return say("Depuis votre gestionnaire de fichiers, n’importe où sur la fenêtre");
}

QString folderCount(int series)
{
    //: Words::folderCount() — At the end of a folder's line in the list of an import: it is a folder of the drop, not a universe, and holds %1 series.
    return say("dossier · %1").arg(series);
}

QString importLimit(int most)
{
    //: Words::importLimit() — Under the drop zone: the most series one import takes. %1 is the number, the server's limit of imports open at once.
    return say("On importe %1 séries au plus à la fois.").arg(most);
}

QString chooseReassurance()
{
    //: Words::chooseReassurance() — Under the drop zone: nothing leaves the machine on the choosing step.
    return say("Aucun octet n’est envoyé à cette étape. Leaf lit d’abord, propose ensuite, et ne range qu’après votre accord.");
}

QString cancel()
{
    //: Words::cancel() — The commands along the bottom, in the order they appear and change.
    return say("Annuler");
}

QString trayOpen()
{
    //: Words::trayOpen() — The menu of the icon in the notification area (Windows): bring the window to the front.
    return say("Ouvrir");
}

QString trayQuit()
{
    //: Words::trayQuit() — The menu of the icon in the notification area (Windows): close the application.
    return say("Quitter");
}

QString goBack()
{
    //: Words::goBack()
    return say("Revenir en arrière");
}

QString next()
{
    //: Words::next() — « Suivant » — the way on from the first step and from the second.
    return say("Suivant");
}

QString previous()
{
    //: Words::previous() — « Précédent » — the way back from the second step and from the third.
    return say("Précédent");
}

QString importIt()
{
    //: Words::importIt() — « Importer » — the third step's button, the one that starts the transfer.
    return say("Importer");
}

QString importStage(Importing stage)
{
    using enum Importing;

    switch (stage) {
    case Asking:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Vérification");
    case Deciding:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("À vous de dire");
    case Ready:
        // « Prêt » and not « En attente »: a folder read, announced and waiting for somebody
        // to press « Importer » is not the same as one queued behind another, and both said
        // « En attente ».
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Prêt");
    case Sending:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Envoi en cours");
    case Filing:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Rangement");
    case Filed:
        // « Envoyé » and not « Rangé »: what a reader watched was an upload, and the word
        // that closes it is the one that named it.
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Envoyé");
    case Paused:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("En pause");
    case Failed:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("Échec");
    case Reviewing:
        //: Words::importStage() — « En attente », « Envoi », « Rangé »… — one word per stage, for the row that shows it.
        return say("À vérifier");
    }
    return {};
}

QString howFar(qint64 sent, qint64 whole)
{
    // One vocabulary for sizes: the transfer bar and the import tree say the same thing
    // about the same bytes, in the same units, rather than each carrying its own.
    //: Words::howFar() — « 12,0 Mio sur 128,0 Mio » — how far one file has got, in `size`'s own units rather than a vocabulary of its own.
    return say("%1 sur %2").arg(size(sent), size(whole));
}

QString tryingAgainIn(int seconds)
{
    //: Words::tryingAgainIn() — « Nouvelle tentative dans 8 s » — said, because a queue that retries in silence is a queue that looks stuck.
    return say("Nouvelle tentative dans %1 s").arg(seconds);
}

QString noSeriesForThisFile()
{
    //: Words::noSeriesForThisFile() — « Aucune série ne correspond. Un fichier seul rejoint une série existante ; pour en créer une, déposez le dossier. » The honest answer, and the one that teaches the model rather than pretending a single file can create anything.
    return say("Aucune série ne correspond. Un fichier seul rejoint une série existante ; pour en créer une, déposez le dossier.");
}

QString pauseIt()
{
    //: Words::pauseIt() — « Pause », « Reprendre », « Abandonner » — the three things a row can be told. The third is worded apart on purpose: it is the only one that throws something away.
    return say("Pause");
}

QString resumeIt()
{
    //: Words::resumeIt()
    return say("Reprendre");
}

QString abandonIt()
{
    //: Words::abandonIt()
    return say("Abandonner");
}

QString decisionsWaiting(int many)
{
    if (many <= 0)
        return {};
    //: Words::decisionsWaiting() — « 3 décisions » / « une décision » — what the bar's button says while the dialog is shut. A transfer that finished and a question nobody saw look the same from there.
    return many == 1 ? say("une décision") : say("%1 décisions").arg(many);
}

QString whatLanded(int installed, int pending, int corrupt, int orphans, Entries kind)
{
    QStringList said;
    if (kind == Entries::Chapters)
        //: Words::whatLanded() — The first fact about what an upload of chapters put on the server: « 120 chapitres envoyés ». %n is the number of chapters.
        said << say("%n chapitre(s) envoyé(s)", nullptr, installed);
    else if (kind == Entries::Mixed)
        //: Words::whatLanded() — The first fact about what an upload of volumes and chapters put on the server: « 12 éléments envoyés ». %n is the number of entries.
        said << say("%n élément(s) envoyé(s)", nullptr, installed);
    else
        //: Words::whatLanded() — The first fact about what an upload put on the server: « 12 tomes envoyés ». %n is the number of volumes.
        said << say("%n tome(s) envoyé(s)", nullptr, installed);
    if (pending > 0)
        //: Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.
        said << say("%n encore à venir", nullptr, pending);
    if (corrupt > 0)
        //: Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.
        said << say("%n mal arrivé(s)", nullptr, corrupt);
    // Never deleted, only reported — and the word says so rather than leaving a count a
    // reader could take for a loss.
    if (orphans > 0)
        //: Words::whatLanded() — « 38 tomes envoyés · 2 encore à venir · 1 mal arrivé » — what a commit did, and what it could not. Said even when everything went home, because « rien à signaler » and a row that simply stopped saying anything look the same.
        said << say("%n déjà là et non annoncé(s)", nullptr, orphans);
    return said.join(u" · "_s);
}

QString couldNotBeRead(const QString &name)
{
    //: Words::couldNotBeRead() — « « Tome 7.cbz » n'a pas pu être lu. » — the local file went away, or turned unreadable, between the moment it was chosen and the moment its bytes were wanted.
    return say("« %1 » n’a pas pu être lu.").arg(name);
}

QString couldNotCleanUp(const QString &name)
{
    //: Words::couldNotCleanUp() — « Le nettoyage de Koro a échoué : ses octets restent sur le serveur. » — `abandon()`'s own `Row::trouble`, on the rare occasion its `DELETE` got a refusal rather than the 204 the contract otherwise promises. The row is reinserted, …
    return say("Le nettoyage de %1 a échoué : ses octets restent sur le serveur.").arg(name);
}

QString acceptCreations()
{
    //: Words::acceptCreations() — « Accepter » — the answer to the list of what an import would create.
    return say("Accepter");
}

QString alreadyElsewhere(const QString &name, const QString &folder)
{
    if (folder.isEmpty())
        //: Words::alreadyElsewhere() — « « Elfes » est déjà dans « Mangas » — le ranger ici l'y déplacera » — the sixth case of an import, said in full because every part of it matters: what is already there, where it is, and what ticking the box would do to it. The folder is …
        return say("« %1 » est déjà dans la bibliothèque — le ranger ici l’y déplacera.").arg(name);
    //: Words::alreadyElsewhere() — « « Elfes » est déjà dans « Mangas » — le ranger ici l'y déplacera » — the sixth case of an import, said in full because every part of it matters: what is already there, where it is, and what ticking the box would do to it. The folder is …
    return say("« %1 » est déjà dans « %2 » — le ranger ici l’y déplacera.").arg(name, folder);
}

QString verifyEachFile(Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::verifyEachFile() — The same label when everything dropped is chapters.
        return say("Vérifier que chaque chapitre arrive intact");
    if (kind == Entries::Mixed)
        //: Words::verifyEachFile() — The same label when what is dropped is a mixture of volumes and chapters, or not yet known.
        return say("Vérifier que chaque élément arrive intact");
    //: Words::verifyEachFile() — « Vérifier que chaque tome arrive intact », and what that means in full. The label said « Vérifier chaque fichier », which does not say **against what** — and the person who asked for the option had to ask what it did. A checkbox whose own …
    return say("Vérifier que chaque tome arrive intact");
}

QString verifyingMeans()
{
    //: Words::verifyingMeans()
    return say("Calcule l’empreinte de chaque page avant l’envoi et la recompare à l’arrivée, y compris après les modifications de la phase 2. Plus long à préparer.");
}

QString chooseLead()
{
    //: Words::chooseLead() — « ou choisir » — the verb, said once and in faint ink, for the two pickers under it. Two buttons each carrying their own verb read as two unrelated commands competing under the invitation to drop. One verb and two objects read as one idea …
    return say("ou choisir");
}

QString chooseFiles()
{
    //: Words::chooseFiles() — « Des fichiers » — the other way in, for a reader who does not drag. The title is the picker window's own, which on this desktop is the only place it shows.
    return say("Choisir des fichiers…");
}

QString chooseFilesTitle()
{
    //: Words::chooseFilesTitle()
    return say("Fichiers à importer");
}

QString chooseFolder()
{
    //: Words::chooseFolder() — And the folder, which is a second picker and not a mode of the first: the desktop offers one window for files and one for a folder, and a single button would quietly do half the job. Dropping does both at once, which is why it is what the …
    return say("Choisir un dossier…");
}

QString chooseFolderTitle()
{
    //: Words::chooseFolderTitle()
    return say("Dossier à importer");
}

QString sameDestination(const QString &one, const QString &other)
{
    //: Words::sameDestination() — Two things dropped would be filed at the same place. %1 and %2 are their names, between quotation marks.
    return say("« %1 » arriverait au même endroit que « %2 ». Déposez-les séparément.")
        .arg(one, other);
}

QString declaredOutOfPlace(const QString &name, const QString &file, const QString &why)
{
    //: Words::declaredOutOfPlace() — A file declares something at a level where it cannot be. %1 is the name declared, between quotation marks; %2 is the file that declares it; %3 is a sentence saying why it cannot be there.
    return say("« %1 » est dit par %2 là où il ne peut pas être. %3 Corrigez ce fichier, puis "
               "déposez le dossier à nouveau.")
        .arg(name, file, why);
}

QString level(Manifest::Level level)
{
    using enum Manifest::Level;

    switch (level) {
    case Universe:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("univers");
    case Work:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("série");
    case Edition:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("édition");
    case Chapter:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("chapitre");
    case Volume:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("tome");
    case Book:
        //: Words::level() — The name of a level of the model, and the icon that marks it. Both live here because they serve everywhere the application names these levels — the scan report, the search, the import tree — and a universe drawn one way on one screen and …
        return say("livre");
    }
    return {};
}

QString levelTitle(Manifest::Level level)
{
    using enum Manifest::Level;

    switch (level) {
    case Universe:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Univers");
    case Work:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Série");
    case Edition:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Édition");
    case Chapter:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Chapitre");
    case Volume:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Tome");
    case Book:
        //: Words::levelTitle() — The same level as a label begins: « Univers », « Série », « Édition ». Written out rather than computed from `level`, for the reason this whole file exists — a capital put on by code is a capital nobody sweeps, and « édition » would have …
        return say("Livre");
    }
    return {};
}

QString levelIcon(Manifest::Level level)
{
    using enum Manifest::Level;

    switch (level) {
    case Universe:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("public");
    case Work:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("collections_bookmark");
    case Edition:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("book_2");
    case Chapter:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("bookmark");
    case Volume:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("book");
    case Book:
        //: Words::levelIcon() — The file's own name, without `.svg` or a path — `LevelMark.qml` composes the two.
        return say("menu_book");
    }
    return {};
}

namespace {

/// Whether the level's own word is feminine — « série », « édition » — so a past participle
/// standing after it agrees. The other three levels, including a tome and a chapter, are
/// both masculine, so they never disagree with each other about it.
bool feminine(Manifest::Level level)
{
    return level == Manifest::Level::Work || level == Manifest::Level::Edition;
}

} // namespace

QString willBeCreated(Manifest::Level level)
{
    //: Words::willBeCreated() — What becomes of one node of an import's tree, in seven sentences and not one more. A tree of sixty lines each carrying a different wording is a tree nobody reads: the same thing has to be said with the same word wherever it happens. They …
    return feminine(level) ? say("sera créée") : say("sera créé");
}

QString willBeMoved(Manifest::Level level)
{
    //: Words::willBeMoved()
    return feminine(level) ? say("sera déplacée") : say("sera déplacé");
}

QString alreadyInTheLibrary()
{
    //: Words::alreadyInTheLibrary()
    return say("déjà là");
}

QString willBeSent()
{
    //: Words::willBeSent()
    return say("à envoyer");
}

QString beingSent()
{
    //: Words::beingSent()
    return say("envoi");
}

QString wasFiled(Manifest::Level level)
{
    //: Words::wasFiled()
    return feminine(level) ? say("envoyée") : say("envoyé");
}

QString failedToSend()
{
    //: Words::failedToSend() — « échec » — the volume the queue tried to send and could not. Without a word for it, the node kept saying « à envoyer » at the exact moment somebody looked at it to see what had gone wrong; the row's own `trouble` says why, but the node …
    return say("échec");
}

QString wasCreated(Manifest::Level level)
{
    //: Words::wasCreated() — What a container says once its card is done: « créée », « déplacée », « envoyée ». The tree kept saying « sera créé » under a card whose badge already read « Envoyé » — seventy-six volumes in the library and a line still promising they …
    return feminine(level) ? say("créée") : say("créé");
}

QString wasMoved(Manifest::Level level)
{
    //: Words::wasMoved()
    return feminine(level) ? say("déplacée") : say("déplacé");
}

QString wasSent(Manifest::Level level)
{
    //: Words::wasSent()
    return feminine(level) ? say("envoyée") : say("envoyé");
}

QString willBeReplaced(Manifest::Level level)
{
    //: Words::willBeReplaced() — « sera remplacé » — the volume the library already holds under this path, which the arriving one does not match. It agrees with its level for the reason the three above it do. A commit installs by renaming, and a rename onto an existing …
    return feminine(level) ? say("sera remplacée") : say("sera remplacé");
}

QString levelAnd(Manifest::Level level, const QString &state)
{
    // Qualified: the parameter is named after the function it calls, the same way
    // `willBeCreated`'s own argument is — `Words::level` is unreachable by its bare name
    // once shadowed.
    if (state.isEmpty())
        return Words::levelTitle(level);
    return u"%1 · %2"_s.arg(Words::levelTitle(level), state);
}

QString nodeLine(Manifest::Level level, const QString &state, const QString &holds)
{
    QStringList said{levelTitle(level)};
    if (!state.isEmpty())
        said << state;
    if (!holds.isEmpty())
        said << holds;
    return said.join(u" · "_s);
}

QString holdsReplacements(int count, int chosen, Entries kind)
{
    if (kind != Entries::Volumes) {
        const bool chapters = kind == Entries::Chapters;
        if (chosen <= 0) {
            if (count == 1)
                //: Words::holdsReplacements() — What a container of chapters says instead of « déjà là » when something under it would be overwritten, while nobody has ticked it: « 1 chapitre remplaçable ».
                return chapters ? say("1 chapitre remplaçable")
                                //: Words::holdsReplacements() — The same for a mixture of volumes and chapters: « 1 élément remplaçable ».
                                : say("1 élément remplaçable");
            //: Words::holdsReplacements() — « 6 chapitres remplaçables ». %1 is the number of chapters.
            return chapters ? say("%1 chapitres remplaçables").arg(count)
                            //: Words::holdsReplacements() — « 6 éléments remplaçables ». %1 is the number of entries.
                            : say("%1 éléments remplaçables").arg(count);
        }
        if (chosen == 1)
            //: Words::holdsReplacements() — Once one is ticked: « 1 chapitre sera remplacé ».
            return chapters ? say("1 chapitre sera remplacé")
                            //: Words::holdsReplacements() — Once one is ticked, for a mixture of volumes and chapters: « 1 élément sera remplacé ».
                            : say("1 élément sera remplacé");
        //: Words::holdsReplacements() — Once several are ticked: « 2 chapitres seront remplacés ». %1 is the number of chapters ticked.
        return chapters ? say("%1 chapitres seront remplacés").arg(chosen)
                        //: Words::holdsReplacements() — Once several are ticked, for a mixture of volumes and chapters: « 2 éléments seront remplacés ». %1 is the number of entries ticked.
                        : say("%1 éléments seront remplacés").arg(chosen);
    }
    if (chosen <= 0) {
        // « remplaçable » and not « à remplacer »: nothing here has to be replaced, and a
        // line that reads like a task left undone would push somebody to do it.
        //: Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …
        return count == 1 ? say("1 tome remplaçable")
                          //: Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …
                          : say("%1 tomes remplaçables").arg(count);
    }
    //: Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …
    return chosen == 1 ? say("1 tome sera remplacé")
                       //: Words::holdsReplacements() — What a container says instead of « déjà là » when something under it would be overwritten — and whether that is still a question or already an answer. « 1 tome remplaçable » while nobody has ticked it, « 1 tome sera remplacé » once …
                       : say("%1 tomes seront remplacés").arg(chosen);
}

QString fileNamed(const QString &title, const QString &fileName)
{
    if (title.isEmpty())
        return fileName;
    return u"%1 · %2"_s.arg(title, fileName);
}

QString declarationDiffers(const QString &presentName, const QStringList &differs)
{
    const QString named = presentName.isEmpty()
        //: Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …
        ? say("la déclaration déjà là")
        //: Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …
        : say("la déclaration de « %1 »").arg(presentName);
    if (differs.isEmpty())
        //: Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …
        return say("%1 diffère").arg(named);
    //: Words::declarationDiffers() — « la déclaration de « Assassination Classroom » diffère · résumé, arcs » — the sidecar the library already holds, and what the two disagree about. The field names and not the values: a summary is four hundred words and a line of a tree is …
    return say("%1 diffère · %2").arg(named, differs.join(u", "_s));
}

QString insteadOf(const QString &title, qint64 bytes, bool read)
{
    QStringList said;
    if (!read)
        //: Words::insteadOf() — « à la place de « Assassinat » · 102,2 Mio » — what the library already holds where this volume would land. The one sentence that turns « sera remplacé » from a warning into a decision somebody can take. Measured on a real library: two …
        said << say("non relu");
    else if (!title.isEmpty())
        said << u"« %1 »"_s.arg(title);
    said << size(bytes);
    //: Words::insteadOf() — « à la place de « Assassinat » · 102,2 Mio » — what the library already holds where this volume would land. The one sentence that turns « sera remplacé » from a warning into a decision somebody can take. Measured on a real library: two …
    return say("à la place de %1").arg(said.join(u" · "_s));
}

QString size(qint64 bytes)
{
    // Binary units, correctly named. The only formatter before this one was the lambda
    // inside `howFar`, dividing by 1024² and writing « Mo » — wrong by five percent, and
    // the import tree would have said « Gio » right beside it.
    if (bytes < 1024)
        //: Words::size() — A size under a kibibyte, in bytes: « 512 o ». %1 is the count; the unit is the language's own symbol for the byte.
        return say("%1 o").arg(bytes);

    // Rounded for display before the unit is chosen, not after: comparing the raw value to
    // 1024 let 1 048 575 bytes (one below a mebibyte) round up to display as « 1024 Kio »
    // instead of promoting to « 1,0 Mio », and the same gap sat below the next threshold too.
    if (const qint64 kio = std::llround(bytes / 1024.0); kio < 1024)
        //: Words::size() — « 4,1 Gio » — sizes, in binary units correctly named. The only formatter before this one was a lambda inside `howFar` dividing by 1024² and writing « Mo » — wrong by five percent, and the import tree would have said « Gio » right beside it.
        return say("%1 Kio").arg(kio);

    // Mio, Gio, Tio, Pio — a whole library dropped in one folder crosses every one of these
    // before a single volume does, which is exactly the drop this screen exists to accept.
    // The table stops at Pio because nothing this client imports gets there; adding a unit
    // above it is one more entry here, not a new formula.
    double value = double(bytes) / (1024.0 * 1024.0);
    int unit = 0;
    while (unit < 3 && std::llround(value * 10.0) >= 10240) {
        value /= 1024.0;
        ++unit;
    }
    // Each unit is a sentence with a hole, not a suffix glued on: the symbol, and the space
    // before it, are the language's to write. Said at the call, so that nothing keeps a
    // translated word between two languages.
    const QString shown = spokenLocale().toString(value, 'f', 1);
    if (unit == 0)
        //: Words::size() — A size in mebibytes, one decimal: « 4,1 Mio ». %1 is the number, already written with the language's decimal mark.
        return say("%1 Mio").arg(shown);
    if (unit == 1)
        //: Words::size() — A size in gibibytes, one decimal: « 4,1 Gio ». %1 is the number, already written with the language's decimal mark.
        return say("%1 Gio").arg(shown);
    if (unit == 2)
        //: Words::size() — A size in tebibytes, one decimal: « 4,1 Tio ». %1 is the number, already written with the language's decimal mark.
        return say("%1 Tio").arg(shown);
    //: Words::size() — A size in pebibytes, one decimal: « 4,1 Pio ». %1 is the number, already written with the language's decimal mark.
    return say("%1 Pio").arg(shown);
}

QString seriesHolds(int editions, qint64 volumes, qint64 bytes, Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::seriesHolds() — A series of chapters in a list: « 2 éditions · 120 chapitres · 1,2 Gio ».
        return QStringList{say("%n édition(s)", nullptr, editions),
                           //: Words::seriesHolds() — A series of chapters in a list: « 2 éditions · 120 chapitres · 1,2 Gio ».
                           say("%n chapitre(s)", nullptr, int(volumes)), size(bytes)}
            .join(QString(Nbsp) + u"· "_s);
    if (kind == Entries::Mixed)
        //: Words::seriesHolds() — A series of volumes and chapters in a list: « 2 éditions · 14 éléments · 1,2 Gio ».
        return QStringList{say("%n édition(s)", nullptr, editions),
                           //: Words::seriesHolds() — A series of volumes and chapters in a list: « 2 éditions · 14 éléments · 1,2 Gio ».
                           say("%n élément(s)", nullptr, int(volumes)), size(bytes)}
            .join(QString(Nbsp) + u"· "_s);
    //: Words::seriesHolds() — A series in a list: « 2 éditions · 76 tomes · 1,2 Gio ».
    return QStringList{say("%n édition(s)", nullptr, editions),
                       //: Words::seriesHolds() — A series in a list: « 2 éditions · 76 tomes · 1,2 Gio ».
                       say("%n tome(s)", nullptr, int(volumes)), size(bytes)}
        .join(QString(Nbsp) + u"· "_s);
}

QString titled(const QString &name, const QString &title)
{
    // A title that only repeats the name — « Tome 1 » on tome 1, « Tome 01 » as well — says
    // nothing the name did not: « Tome 1 · Tome 1 » was two copies of one word.
    if (const auto bare =
            [](const QString &text) {
                QString out;
                for (const QChar one : text.toCaseFolded()) {
                    // « 01 » is « 1 »: a zero is kept only behind another digit (« 10 »).
                    if (one.isLetter()
                        || (one.isDigit()
                            && (one != u'0' || (!out.isEmpty() && out.back().isDigit()))))
                        out += one;
                }
                return out;
            };
        bare(title) == bare(name))
        return name;
    return name + Nbsp + u"· "_s + title;
}

QString nodeHolds(qint64 volumes, qint64 bytes, Entries kind)
{
    if (volumes <= 0)
        return {};
    if (kind == Entries::Chapters)
        //: Words::nodeHolds() — « 120 chapitres · 1,2 Gio » — what a node holds when everything under it is chapters. %n is the number of chapters, %1 their size.
        return say("%n chapitre(s) · %1", nullptr, int(volumes)).arg(size(bytes));
    if (kind == Entries::Mixed)
        //: Words::nodeHolds() — « 14 éléments · 1,2 Gio » — what a node holds when volumes and chapters are mixed under it, or when it is not known which. %n is the number of entries, %1 their size.
        return say("%n élément(s) · %1", nullptr, int(volumes)).arg(size(bytes));
    //: Words::nodeHolds() — « 34 tomes · 4,1 Gio » — what a node holds. Empty when it holds nothing, because a line reading « 0 tome · 0 o » says nothing a reader needs. The space before « · » does not break, as in `fileDetail` beside it in the same column.
    return say("%n tome(s) · %1", nullptr, int(volumes)).arg(size(bytes));
}

QString fileDetail(const QString &fileName, qint64 bytes)
{
    return fileName + Nbsp + u"· "_s + size(bytes);
}

QString checking(qint64 done, qint64 whole, Entries kind)
{
    if (whole <= 0)
        return importStage(Importing::Asking);
    if (kind == Entries::Chapters)
        //: Words::checking() — « Vérification · 12/68 chapitres » — the same count over chapters. %n is the number of chapters in all, %1 the number checked.
        return say("Vérification · %1/%n chapitre(s)", nullptr, int(whole)).arg(done);
    if (kind == Entries::Mixed)
        //: Words::checking() — « Vérification · 12/68 éléments » — the same count over a mixture of volumes and chapters, or while it is not known which. %n is the number of entries in all, %1 the number checked.
        return say("Vérification · %1/%n élément(s)", nullptr, int(whole)).arg(done);
    // Accorded like every other count in this file — « 0/1 tome », not « 0/1 tomes » — the
    // one line here that never asked `whole` to agree with its own noun.
    //: Words::checking() — « Vérification · 12/68 tomes ». The count is what tells a wait from a freeze: the word alone, fixed for thirty seconds, has already made the application look crashed for long enough that the desktop offered to kill it.
    return say("Vérification · %1/%n tome(s)", nullptr, int(whole)).arg(done);
}

QString reading(qint64 done, qint64 whole, Entries kind)
{
    if (whole <= 0)
        //: Words::reading() — « Lecture · 23/50 tomes » — the same count when no checksum is computed. The walk still opens every archive to read what it says about itself, which takes long enough on a real series to need a count, and is not a verification: « …
        return say("Lecture", "import step");
    if (kind == Entries::Chapters)
        //: Words::reading() — « Lecture · 23/50 chapitres » — the same count over chapters. %n is the number of chapters in all, %1 the number read.
        return say("Lecture · %1/%n chapitre(s)", nullptr, int(whole)).arg(done);
    if (kind == Entries::Mixed)
        //: Words::reading() — « Lecture · 23/50 éléments » — the same count over a mixture of volumes and chapters, or while it is not known which. %n is the number of entries in all, %1 the number read.
        return say("Lecture · %1/%n élément(s)", nullptr, int(whole)).arg(done);
    //: Words::reading() — « Lecture · 23/50 tomes » — the same count when no checksum is computed. The walk still opens every archive to read what it says about itself, which takes long enough on a real series to need a count, and is not a verification: « …
    return say("Lecture · %1/%n tome(s)", nullptr, int(whole)).arg(done);
}

QString waitingToBeChecked()
{
    //: Words::waitingToBeChecked() — « En attente » — a folder at `Stage::Asking` that is not the one the pool is actually walking: still queued behind another one (`describeNext` reads a single folder at a time). « Vérification » and « Lecture » name a walk in progress, and …
    return say("En attente");
}

QString nothingToSend()
{
    //: Words::nothingToSend() — « Rien à envoyer » — a folder the library already holds whole, with nothing ticked. Said rather than left reading « Prêt », which promised a transfer that would move no byte. A card in this state goes when « Importer » is pressed: it has …
    return say("Rien à envoyer");
}

QString announcing()
{
    // « Vérifié… » and not « Annonce… »: the announcement is the contract's word for what is
    // happening, and what a reader is watching for is the thing that just ended. The
    // ellipsis is what says something is still running — the pendant of the « Vérification ·
    // 12/68 tomes » that came before it.
    //: Words::announcing() — « Vérifié… » — the folder has been read to the last byte and the server is being told what is in it. Named after what just ended rather than after what is running, because the end of the verification is what a reader is watching for. The …
    return say("Vérifié…");
}

QString couldNotBeOpened()
{
    //: Words::couldNotBeOpened() — The archive would not open at all — a permission, a vanished file, a device gone.
    return say("Ce fichier n’a pas pu être ouvert.");
}

QString notAnArchive()
{
    //: Words::notAnArchive() — It opened, and there is no zip in it. A `.cbz` that is a renamed `.rar` reaches here.
    return say("Ce fichier n’est pas une archive.");
}

QString archiveTooBig()
{
    //: Words::archiveTooBig() — Bigger than this client reads in one go. Said rather than attempted, because attempting it is what fills a laptop's memory.
    return say("Cette archive est trop grande pour être lue ici.");
}

QString catalogueMissing()
{
    //: Words::catalogueMissing() — A zip whose central directory points past its own end: written by something that stopped halfway, or truncated in transit.
    return say("Cette archive annonce un catalogue qui n’y est pas.");
}

QString sidecarTooBig()
{
    //: Words::sidecarTooBig() — The declaration inside the archive is too large to be one. A sidecar is a few hundred bytes; anything else is a file that happens to share its name.
    return say("Le fichier de métadonnées de cette archive est trop gros pour en être un.");
}

QString sidecarCompressedInAnUnknownWay()
{
    //: Words::sidecarCompressedInAnUnknownWay() — Compressed by a method this reader does not implement. Deflate and stored are what a `.cbz` uses; the rest exists and is not worth carrying.
    return say("Le fichier de métadonnées de cette archive est compressé d’une façon inconnue.");
}

QString memberCompressedInAnUnknownWay()
{
    //: Words::memberCompressedInAnUnknownWay() — Why a volume's members could not be hashed, as opposed to its sidecar read.
    return say("Un fichier de cette archive est compressé d’une façon inconnue.");
}

QString memberCouldNotBeRead()
{
    //: Words::memberCouldNotBeRead()
    return say("Un fichier de cette archive n’a pas pu être lu en entier.");
}

QString sidecarCouldNotBeInflated()
{
    //: Words::sidecarCouldNotBeInflated() — Deflate said no. The archive is readable, this one member is not.
    return say("Le fichier de métadonnées de cette archive n’a pas pu être décompressé.");
}

QString folderTooDeep()
{
    // The non-breaking space before the « ? » is why this sentence had to come here: it
    // spent its whole life in `Manifest.cpp` with an ordinary one, where the guard that
    // reads `Words.cpp` could never look at it.
    //: Words::folderTooDeep() — The walk stopped: a folder deeper than the model goes, which on a real disk means a symbolic link pointing back at a parent.
    return say("Ce dossier est trop profond pour être lu — un lien qui boucle ?");
}

QString notAFolder()
{
    //: Words::notAFolder() — Asked of something that is not a folder at all.
    return say("Ce n’est pas un dossier.");
}

QString stageAnd(const QString &stage, const QString &howFar)
{
    if (howFar.isEmpty())
        return stage;
    return u"%1 · %2"_s.arg(stage, howFar);
}

QString concern(const QString &said)
{
    return u"· %1"_s.arg(said);
}

// ——— La fiche d'une série ————————————————————————————————————————————————————

QString number(double value)
{
    if (std::abs(value - std::round(value)) < 0.0001)
        return QString::number(static_cast<qint64>(std::llround(value)));
    return spokenLocale().toString(value, 'g', 4);
}

QString decimal(double value)
{
    return spokenLocale().toString(value, 'g', 10);
}

QString tab(Tab which, Noun noun)
{
    using enum Noun;
    using enum Tab;
    switch (which) {
    case Volumes:
        switch (noun) {
        case Chapter:
            //: Words::tab() — The first tab of a series page when everything it holds is chapters.
            return say("Chapitres");
        case Album:
            //: Words::tab() — The first tab of the page of a BD, whose volumes are albums.
            return say("Albums");
        case Item:
            //: Words::tab() — The first tab of a series page that holds volumes and chapters together, or nothing yet.
            return say("Éléments");
        case Volume:
            break;
        }
        //: Words::tab()
        return say("Tomes");
    case Description:
        //: Words::tab()
        return say("Description");
    case Elsewhere:
        //: Words::tab()
        return say("Voir aussi");
    }
    return {};
}

QString creditDefault(bool drawing, std::optional<Api::Medium> medium, Entries kind)
{
    if (kind != Entries::Volumes) {
        const bool chapters = kind == Entries::Chapters;
        //: Words::creditDefault() — « Pour les chapitres ne précisant pas de scénariste », over a series of chapters. The same sentence says « éléments » over volumes and chapters together.
        const QString held = chapters ? say("chapitres") : say("éléments");
        //: Words::creditDefault() — Under a series' credit in its window: « Pour les chapitres ne précisant pas de scénariste ». %1 is what the series holds, %2 the role.
        return say("Pour les %1 ne précisant pas de %2").arg(
            held, drawing ? say("dessinateur") : say("scénariste"));
    }
    // The plural of `volumes`, without its count: a BD is held in albums, the rest in tomes.
    //: Words::creditDefault() — Under a series' credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …
    const QString held = medium == Api::Medium::Bd ? say("albums") : say("tomes");
    //: Words::creditDefault() — Under a series' credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …
    return say("Pour les %1 ne précisant pas de %2").arg(
        //: Words::creditDefault() — Under a series' credit in its window: « Pour les albums ne précisant pas de scénariste ». What the field holds is the default its volumes draw on, not the union of what they name, and nothing else on the window said so. `drawing` for « …
        held, drawing ? say("dessinateur") : say("scénariste"));
}

QList<CreditLine> creditLines(const QStringList &authors, const QStringList &artists)
{
    QSet<QString> drawing;
    for (const QString &name : artists)
        drawing.insert(Fold::searchKey(name));
    QSet<QString> met;
    QStringList both;
    QStringList script;
    QStringList drawn;
    for (const QString &name : authors) {
        const QString key = Fold::searchKey(name);
        if (!met.contains(key)) {
            met.insert(key);
            (drawing.contains(key) ? both : script) << name;
        }
    }
    for (const QString &name : artists) {
        const QString key = Fold::searchKey(name);
        if (!met.contains(key)) {
            met.insert(key);
            drawn << name;
        }
    }
    QList<CreditLine> lines;
    if (!both.isEmpty())
        //: Words::creditLines() — The label of the line of people who wrote and drew a work: « Auteur » for one, « Auteurs » for several. A comic's author does both.
        lines << CreditLine{both.size() >= 2 ? say("Auteurs") : say("Auteur"), both, say("Auteur")};
    if (!script.isEmpty())
        //: Words::creditLines() — The label of the line of people who wrote the story of a work, in the credits under a series: « Scénario ».
        lines << CreditLine{say("Scénario"), script};
    if (!drawn.isEmpty())
        //: Words::creditLines() — The label of the line of people who drew a work, in the credits under a series: « Dessin ».
        lines << CreditLine{say("Dessin"), drawn};
    return lines;
}

QString makers(const Api::Series &one, const QStringList &people, const QString &link)
{
    const auto written = [&link](const QString &text) {
        return link.isEmpty() ? text : text.toHtmlEscaped();
    };
    QStringList said;
    QStringList named = people;
    if (named.isEmpty()) {
        // Whoever wrote and whoever drew, each once: Death Note read « Tsugumi Ōba », and
        // Takeshi Obata, who drew every page, was nowhere on it.
        QStringList writers = one.credits.authors;
        if (writers.isEmpty() && one.credits.author && !one.credits.author->isEmpty())
            writers << *one.credits.author;
        for (const CreditLine &line : creditLines(writers, one.credits.artists))
            named << line.names;
    }
    if (!named.isEmpty())
        said << namesWithin(named, 2, link);
    if (one.publication.publisher)
        said << written(*one.publication.publisher);
    if (one.medium)
        said << written(medium(*one.medium));
    if (one.run)
        said << written(editionStatus(Api::spell(*one.run)));
    return said.join(u" · "_s);
}

QString andOthers(int count)
{
    //: Words::andOthers() — « et 9 autres » — the people a line does not name. %n is how many.
    return say("et %n autre(s)", nullptr, count);
}

QString namesWithin(const QStringList &names, int most, const QString &link)
{
    const bool all = names.size() <= most + 1;
    QStringList shown;
    for (const QString &name : names.first(all ? names.size() : most))
        shown << (link.isEmpty() ? name : name.toHtmlEscaped());
    if (all)
        return shown.join(u", "_s);
    const QString others = andOthers(int(names.size()) - most);
    return shown.join(u", "_s) + u' '
           //: Words::namesWithin() — `most` names and « et N autres » — two in the header, three a line of the description — but never « et 1 autre », since the name it would hide takes no more room than the words hiding it. With a `link`, written for a rich text and the …
           + (link.isEmpty() ? others : say("<a href=\"%1\">%2</a>").arg(link, others));
}

QString volumeCredits(const Api::Entry &one)
{
    if (one.authorsInherited && one.artistsInherited)
        return {};
    QStringList lines;
    for (const CreditLine &line : creditLines(one.credits.authors, one.credits.artists))
        //: Words::volumeCredits() — One line of the credits of a volume: « Scénario : A, B ». %1 is the role, %2 the names of the people.
        lines << say("%1 : %2").arg(line.label, line.names.join(u", "_s));
    return lines.join(Nbsp + u"· "_s);
}

QString peopleTitle(const QString &work)
{
    //: Words::peopleTitle() — The heading over the list of the people of one work: « Les auteurs de Blue Period ». %1 is the name of the work. French writes « d’ » before a vowel, so the source has both; a language that does not elide gives them the same translation.
    if (elides(work))
        return say("Les auteurs d’%1").arg(work);
    //: Words::peopleTitle() — The same heading before a name that does not open on a vowel: « Les auteurs de Blue Period ». %1 is the name of the work.
    return say("Les auteurs de %1").arg(work);
}

QString peopleCount(int count, std::optional<Api::Medium> medium, Entries kind)
{
    if (kind == Entries::Chapters)
        //: Words::peopleCount() — « 3 personnes · rangées par nombre de chapitres » over a series of chapters.
        return say("%n personne(s) · rangées par nombre de chapitres", nullptr, count);
    if (kind == Entries::Mixed)
        //: Words::peopleCount() — « 3 personnes · rangées par nombre d’éléments » over a series of volumes and chapters together.
        return say("%n personne(s) · rangées par nombre d’éléments", nullptr, count);
    //: Words::peopleCount()
    return medium == Api::Medium::Bd
        ? say("%n personne(s) · rangées par nombre d’albums", nullptr, count)
        : say("%n personne(s) · rangées par nombre de tomes", nullptr, count);
}

QString weights(const Api::Series &one)
{
    QStringList said;
    // What this library holds, counted in the medium's own word — a BD comes in albums.
    // A webtoon holds chapters and no volume: « 0 tome » over a hundred and twenty chapters
    // said the library was empty, so what is there is counted by its own word.
    if (one.holding.ownedVolumes == 0 && one.counts.entries > 0)
        //: Words::weights() — « 29 albums · 5 arcs · Tout public · Gauche à droite » — what it weighs. The count of volumes follows the medium, so a BD is counted in albums; the rest is left out when it is not recorded.
        said << say("%n chapitre(s)", nullptr, one.counts.entries);
    else if (nounOf(one) == Noun::Item)
        said << counted(one.counts.entries, Noun::Item);
    else
        said << volumes(one.holding.ownedVolumes, one.medium);
    if (const QString spread = arcs(one.counts.arcs); !spread.isEmpty())
        said << spread;
    if (one.classification.ageRating && !one.classification.ageRating->isEmpty())
        said << *one.classification.ageRating;
    // A webtoon scrolls, and « Verticale » beside it names nothing it chose: it is read the one
    // way, and nothing in its page offers another.
    if (one.reading.files && one.medium != Api::Medium::Webtoon)
        said << readingDirection(*one.reading.files);
    return said.join(u" · "_s);
}

QString editions(int count)
{
    // Never below two: there is nothing to choose between when a work has one edition.
    //: Words::editions() — « 2 éditions » — what the switcher offers. Never drawn below two: there is nothing to choose between when a work has one edition, and an implicit edition has no name to show.
    return count < 2 ? QString() : say("%n édition(s)", nullptr, count);
}

QString arcs(int count)
{
    //: Words::arcs() — « 5 arcs », and nothing at all at nought.
    return count <= 0 ? QString() : say("%n arc(s)", nullptr, count);
}

QString dotted(const QString &first, const QString &second)
{
    return first + u" · "_s + second;
}

QString neverRead()
{
    //: Words::neverRead() — « Non lu ». Written in full on a line, where an empty cell reads as an information that is missing rather than as a state, and under a cover in the grid, in the line of its size — never over the picture, where thirty of them would be thirty stains.
    return say("Non lu");
}

QString timesFinished(int times)
{
    // From two. A finished series would otherwise carry « ×1 » on every line for no news.
    return times < 2 ? QString() : u"×%1"_s.arg(times);
}

QString missingLabel(int count, Noun noun)
{
    // The chapters that are missing are named in the label and not in the value, which is a
    // list of numbers: « Chapitres manquants » over « 683, 687 ».
    if (noun == Noun::Chapter)
        //: Words::missingLabel() — « Chapitre manquant » · « Chapitres manquants » — the gaps in the chapters of a series of chapters. The label agrees, and the value below enumerates.
        return count == 1 ? say("Chapitre manquant") : say("Chapitres manquants");
    //: Words::missingLabel() — « Manquant » · « Manquants ». The label agrees, and the value below enumerates.
    return count == 1 ? say("Manquant") : say("Manquants");
}

QString missingVolumes(const QList<double> &numbers, Noun noun)
{
    if (numbers.isEmpty())
        return {};
    QStringList said;
    said.reserve(numbers.size());
    for (const double one : numbers)
        said << number(one);
    if (noun == Noun::Chapter)
        return said.join(u", "_s);
    if (noun == Noun::Album)
        //: Words::missingVolumes() — « Album 7 », « Albums 7, 9, 12 » — the gaps in the albums of a BD, as a list of identifiers and not a sentence.
        return (numbers.size() == 1 ? say("Album %1") : say("Albums %1")).arg(said.join(u", "_s));
    // Commas to the end and no « et »: a list of identifiers is not a sentence.
    //: Words::missingVolumes() — « Tome 7 », « Tomes 7, 9, 12, 18 » — commas to the end and no « et »: this is a list of identifiers, not a sentence, and « 7, 9, 12, 21, 24 et 30 » is a preciosity on a series with holes in it.
    return (numbers.size() == 1 ? say("Tome %1") : say("Tomes %1")).arg(said.join(u", "_s));
}

QString heldLabel(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::heldLabel() — The label of what the library holds of a series made of chapters.
        return say("Chapitres détenus");
    case Album:
        //: Words::heldLabel() — The label of what the library holds of a BD, whose volumes are albums.
        return say("Albums détenus");
    case Item:
        //: Words::heldLabel() — The label of what the library holds of a series of volumes and chapters together.
        return say("Éléments détenus");
    case Volume:
        break;
    }
    return fact(Fact::Held);
}

QString heldOutOf(int owned, int ceiling)
{
    //: Words::heldOutOf() — « 29 sur 30 » — what this library holds of what the edition runs to.
    return ceiling > 0 ? say("%1 sur %2").arg(owned).arg(ceiling) : QString::number(owned);
}

QString inThisLibrary()
{
    //: Words::inThisLibrary() — « Dans cette bibliothèque » — the heading over the only block that speaks about you rather than about the work.
    return say("Dans cette bibliothèque");
}

QString fact(Fact which)
{
    using enum Fact;
    switch (which) {
    case Writers:
        //: Words::fact()
        return say("Scénario");
    case Artists:
        //: Words::fact()
        return say("Dessin");
    case Publisher:
        //: Words::fact()
        return say("Éditeur");
    case Collection:
        //: Words::fact()
        return say("Collection");
    case Language:
        //: Words::fact()
        return say("Langue");
    case Kind:
        //: Words::fact()
        return say("Type");
    case Direction:
        //: Words::fact()
        return say("Lecture", "reading direction");
    case Status:
        //: Words::fact()
        return say("Statut");
    case Age:
        //: Words::fact()
        return say("Âge");
    case Colour:
        //: Words::fact()
        return say("Couleur");
    case Held:
        //: Words::fact()
        return say("Tomes détenus");
    case Read:
        //: Words::fact()
        return say("Lus");
    case FirstReceived:
        //: Words::fact()
        return say("Premier reçu");
    case LastReceived:
        //: Words::fact()
        return say("Dernier reçu");
    }
    return {};
}

QString readingDirection(Api::ReadingDirection value)
{
    using enum Api::ReadingDirection;
    switch (value) {
    case LeftToRight:
        //: Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».
        return say("Gauche à droite");
    case RightToLeft:
        //: Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».
        return say("Droite à gauche");
    case Vertical:
        //: Words::readingDirection() — « Gauche à droite », « Droite à gauche », « Verticale ».
        return say("Verticale");
    }
    return {};
}

QString colour(bool coloured)
{
    // Positive on both sides: « pas en couleur » is a double negative nobody reads twice.
    //: Words::colour() — « Couleur » · « Noir et blanc » — positive form on both sides, never « pas en couleur ».
    return coloured ? say("Couleur") : say("Noir et blanc");
}

QString readEntries(int finished, bool oneOpen, int which)
{
    if (!oneOpen)
        return QString::number(finished);
    // The ordinal is worth the trouble: « le 5 en cours » reads as a quantity.
    //: Words::readEntries() — « 4 · le 5ᵉ en cours » — how many of an edition are finished, and whether one is open. The ordinal is worth the trouble: « le 5 en cours » reads as a quantity.
    return say("%1 · le %2 en cours").arg(finished).arg(ordinal(which));
}

QString arcRange(Api::Arc::Unit unit, double from, double to)
{
    const bool volumes = unit == Api::Arc::Unit::Volume;
    // A range of one is a range all the same — an arc that covers a single volume says so
    // rather than repeating the number twice.
    if (std::abs(to - from) < 0.0001)
        //: Words::arcRange() — What an arc or a reading step covers when it is one volume or one chapter: « tome 7 » or « chapitre 98 ». %1 is the number.
        return volumes ? say("tome %1").arg(number(from)) : say("chapitre %1").arg(number(from));
    //: Words::arcRange() — What an arc or a reading step covers when it is a run of volumes or of chapters: « tomes 7 à 12 » or « chapitres 98 à 110 ». %1 is the first number, %2 the last.
    return volumes ? say("tomes %1 à %2").arg(number(from), number(to))
                   : say("chapitres %1 à %2").arg(number(from), number(to));
}

QString chapterRange(double from, double to)
{
    return arcRange(Api::Arc::Unit::Chapter, from, to);
}

QString fromChapter(double from)
{
    //: Words::fromChapter() — « à partir du chapitre 69 » — the same, for the last volume of an edition, which has no neighbour to give it an upper bound. Open, the way the format writes its ranges open.
    return say("à partir du chapitre %1").arg(number(from));
}

QString stepRange(const Api::ReadingStep &step)
{
    if (!step.from.has_value() || !step.to.has_value())
        return {};
    // A volume step counts in the edition's own word, a chapter step in chapters. The unit is
    // absent for a whole work, and a whole work has no range to write.
    const bool volumes = step.unit == Api::ReadingStep::Unit::Volume;
    return arcRange(volumes ? Api::Arc::Unit::Volume : Api::Arc::Unit::Chapter, *step.from,
                    *step.to);
}

QString viewAsList()
{
    //: Words::viewAsList() — « En liste » and « En grille » — the two ways of looking at the volumes of an edition. Each button says what it *does*, not what it acts on: two buttons side by side both labelled « Tomes » tell a reader nothing about which is which.
    return say("En liste");
}

QString viewAsGrid()
{
    //: Words::viewAsGrid()
    return say("En grille");
}

QString volumesAxis(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::volumesAxis() — « les chapitres » — the same axis when the page holds chapters only.
        return say("les chapitres");
    case Album:
        //: Words::volumesAxis() — « les albums » — the same axis on the page of a BD.
        return say("les albums");
    case Item:
        //: Words::volumesAxis() — « les éléments » — the same axis when the page holds volumes and chapters together.
        return say("les éléments");
    case Volume:
        break;
    }
    //: Words::volumesAxis() — « les tomes » — the axis the field of a series page narrows, handed to `searchWithin` rather than spelled into a sentence of its own. One rule writes « Chercher dans … », and a second copy of it would be a second thing to keep in step.
    return say("les tomes");
}

QString noVolumeByThatName(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::noVolumeByThatName() — « Aucun chapitre ne porte ce nom. » — under an emptied list of chapters.
        return say("Aucun chapitre ne porte ce nom.");
    case Album:
        //: Words::noVolumeByThatName() — « Aucun album ne porte ce nom. » — under an emptied list of the albums of a BD.
        return say("Aucun album ne porte ce nom.");
    case Item:
        //: Words::noVolumeByThatName() — « Aucun élément ne porte ce nom. » — under an emptied list of volumes and chapters together.
        return say("Aucun élément ne porte ce nom.");
    case Volume:
        break;
    }
    //: Words::noVolumeByThatName() — « Aucun tome ne porte ce nom. » — said under an emptied list rather than leaving a blank, the way the shelf says it of a search that found nothing.
    return say("Aucun tome ne porte ce nom.");
}

QString sameWorkOtherwise()
{
    //: Words::sameWorkOtherwise() — « La même œuvre, autrement » and « Dans l'univers » — the two blocks of the last tab, titled apart because they are not the same intention: changing edition is this book in another binding, walking the universe is other books.
    return say("La même œuvre, autrement");
}

QString inTheUniverse()
{
    //: Words::inTheUniverse()
    return say("Dans l’univers");
}

QString universeLine(const QString &name, int others)
{
    if (others <= 0 || name.isEmpty())
        return name;
    //: Words::universeLine() — « Terres d'Arran · 3 autres » — the universe a series belongs to and how many other series it holds, on one line. The count drops with its separator when a way through is walked: that walk names its own steps, and a count beside them would …
    return name + u" · "_s + say("%n autre(s)", nullptr, others);
}

QString outsideTheOrder()
{
    //: Words::outsideTheOrder() — « Hors parcours » and « 2 séries » — what a chosen way through does not name. Under its own heading rather than slipped onto the end, where it would read as the end of the walk.
    return say("Hors parcours");
}

QString seriesCount(int count)
{
    //: Words::seriesCount()
    return count <= 0 ? QString() : say("%n série(s)", nullptr, count);
}

namespace {
/// The three entries that name a file, said of what the file is. Apart from `command` so that
/// the choice of noun is three plain questions and not a switch of nested ternaries.
QString fileCommand(Command which, Noun noun)
{
    using enum Command;
    using enum Noun;
    if (which == ReimportEntry) {
        if (noun == Chapter)
            //: Words::command() — Menu of a file: « Réimporter ce chapitre… ».
            return say("Réimporter ce chapitre…");
        if (noun == Album)
            //: Words::command() — Menu of an album of a BD: « Réimporter cet album… ».
            return say("Réimporter cet album…");
        //: Words::command() — Menu of a file that is neither a volume nor a chapter: « Réimporter cet élément… ».
        return say("Réimporter cet élément…");
    }
    if (which == EraseEntry) {
        if (noun == Chapter)
            //: Words::command() — Menu of a file: « Supprimer le chapitre… ».
            return say("Supprimer le chapitre…");
        if (noun == Album)
            //: Words::command() — Menu of an album of a BD: « Supprimer l’album… ».
            return say("Supprimer l’album…");
        //: Words::command() — Menu of a file that is neither a volume nor a chapter: « Supprimer l’élément… ».
        return say("Supprimer l’élément…");
    }
    if (noun == Chapter)
        //: Words::command() — Menu of a file: « Modifier le chapitre… ».
        return say("Modifier le chapitre…");
    if (noun == Album)
        //: Words::command() — Menu of an album of a BD: « Modifier l’album… ».
        return say("Modifier l’album…");
    //: Words::command() — Menu of a file that is neither a volume nor a chapter: « Modifier l’élément… ».
    return say("Modifier l’élément…");
}
} // namespace

QString command(Command which, Noun noun)
{
    using enum Command;
    // The three entries that name a file, said of what the file is. A volume keeps the
    // sentences it has always had, so that the catalogues already written still apply.
    if (noun != Noun::Volume
        && (which == ReimportEntry || which == EraseEntry || which == EditEntry))
        return fileCommand(which, noun);
    switch (which) {
    case MarkSeriesRead:
        //: Words::command()
        return say("Marquer toute la série comme lue");
    case MarkSeriesUnread:
        //: Words::command()
        return say("Marquer toute la série comme non lue");
    case ReimportSeries:
        //: Words::command()
        return say("Réimporter…");
    case AddEditions:
        //: Words::command()
        return say("Ajouter des éditions…");
    case EraseSeries:
        //: Words::command()
        return say("Supprimer la série…");
    case MarkEntryRead:
        //: Words::command()
        return say("Marquer comme lu");
    case MarkEntryUnread:
        //: Words::command()
        return say("Marquer comme non lu");
    case ReimportEntry:
        //: Words::command()
        return say("Réimporter ce tome…");
    case SaveACopy:
        //: Words::command()
        return say("Enregistrer une copie…");
    case EraseEntry:
        //: Words::command()
        return say("Supprimer le tome…");
    case ShowInfo:
        //: Words::command()
        return say("Informations");
    case ChooseDirection:
        //: Words::command()
        return say("Sens de lecture…");
    case EditSeries:
        //: Words::command()
        return say("Modifier la série…");
    case EditEntry:
        //: Words::command()
        return say("Modifier le tome…");
    case Rescan:
        //: Words::command()
        return say("Actualiser");
    case ReplaceChapter:
        //: Words::command()
        return say("Remplacer un chapitre…");
    case EraseEdition:
        //: Words::command()
        return say("Supprimer l’édition…");
    case EditEdition:
        //: Words::command()
        return say("Modifier l’édition…");
    case Export:
        //: Words::command()
        return say("Exporter…");
    case ExportWork:
        //: Words::command()
        return say("Exporter l’œuvre…");
    case ExportUniverse:
        //: Words::command()
        return say("Exporter l’univers…");
    }
    return {};
}

QString editEntryTitle(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::editEntryTitle() — Window title of the form that edits a file that is a chapter.
        return say("Modifier le chapitre");
    case Album:
        //: Words::editEntryTitle() — Window title of the form that edits an album of a BD.
        return say("Modifier l’album");
    case Item:
        //: Words::editEntryTitle() — Window title of the form that edits a file that is neither a volume nor a chapter.
        return say("Modifier l’élément");
    case Volume:
        break;
    }
    return say("Modifier le tome");
}

QString coverBackTo(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::coverBackTo() — Menu entry that takes back the cover chosen for a series of chapters.
        return say("Revenir au chapitre 1");
    case Album:
        //: Words::coverBackTo() — Menu entry that takes back the cover chosen for a BD.
        return say("Revenir à l’album 1");
    case Item:
        //: Words::coverBackTo() — Menu entry that takes back the cover chosen for a series of volumes and chapters together.
        return say("Revenir au premier élément");
    case Volume:
        break;
    }
    return say("Revenir au tome 1");
}

QString coverIsFirst(Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::coverIsFirst() — Status under the cover of a series of chapters whose cover is its first one.
        return say("Couverture du chapitre 1");
    case Album:
        //: Words::coverIsFirst() — Status under the cover of a BD whose cover is its first album.
        return say("Couverture de l’album 1");
    case Item:
        //: Words::coverIsFirst() — Status under the cover of a series of volumes and chapters together.
        return say("Couverture du premier élément");
    case Volume:
        break;
    }
    return say("Couverture du tome 1");
}

QString selectionCount(int count, bool volumes, Noun noun)
{
    if (volumes && noun != Noun::Volume) {
        switch (noun) {
        case Noun::Chapter:
            //: Words::selectionCount() — What the selection bar says of the chapters ticked in a series of chapters: « 3 chapitres sélectionnés ». %n is the number.
            return say("%n chapitre(s) sélectionné(s)", nullptr, count);
        case Noun::Album:
            //: Words::selectionCount() — What the selection bar says of the albums ticked in the series of a BD: « 3 albums sélectionnés ». %n is the number.
            return say("%n album(s) sélectionné(s)", nullptr, count);
        default:
            //: Words::selectionCount() — What the selection bar says of what is ticked in a series that holds volumes and chapters together: « 3 éléments sélectionnés ». %n is the number.
            return say("%n élément(s) sélectionné(s)", nullptr, count);
        }
    }
    //: Words::selectionCount() — What the selection bar says of the volumes ticked in a series: « 3 tomes sélectionnés ». %n is the number.
    return volumes ? say("%n tome(s) sélectionné(s)", nullptr, count)
                   //: Words::selectionCount() — What the selection bar says of the series ticked on the shelf: « 3 séries sélectionnées ». %n is the number.
                   : say("%n série(s) sélectionnée(s)", nullptr, count);
}

QString markSelection(bool read)
{
    //: Words::markSelection() — « Marquer la sélection comme lue » / « …comme non lue » — one sentence for series and for volumes, since « sélection » is the same word for both and the bar says which it holds.
    return read ? say("Marquer la sélection comme lue") : say("Marquer la sélection comme non lue");
}

QString clearSelection()
{
    //: Words::clearSelection() — « Désélectionner » — empties the selection, and is the word of the bar's last button.
    return say("Désélectionner");
}

QString eraseEntryQuestion(double number_, Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::eraseEntryQuestion() — « Supprimer le chapitre 23 ? » — the question a deletion asks of a chapter.
        return say("Supprimer le chapitre %1 ?").arg(number(number_));
    case Album:
        //: Words::eraseEntryQuestion() — « Supprimer l’album 23 ? » — the question a deletion asks of an album of a BD.
        return say("Supprimer l’album %1 ?").arg(number(number_));
    case Item:
        //: Words::eraseEntryQuestion() — « Supprimer l’élément 23 ? » — the question a deletion asks of a file that is neither.
        return say("Supprimer l’élément %1 ?").arg(number(number_));
    case Volume:
        break;
    }
    //: Words::eraseEntryQuestion() — « Supprimer le tome 23 ? » — the question a deletion asks, naming the one thing that goes.
    return say("Supprimer le tome %1 ?").arg(number(number_));
}

QString eraseSeriesQuestion(const QString &name)
{
    //: Words::eraseSeriesQuestion() — « Supprimer « Elfes » ? » — with its guillemets, because an edition's name is a name and « Supprimer Elfes ? » reads as a sentence about elves.
    return say("Supprimer « %1 » ?").arg(name);
}

QString eraseSeveralSeriesQuestion(int count)
{
    //: Words::eraseSeveralSeriesQuestion() — « Supprimer 3 séries ? » — the question a deletion asks of a selection of editions: %n is how many are picked.
    return say("Supprimer %n série(s) ?", nullptr, count);
}

QString eraseSeveralEntriesQuestion(int count, Noun noun)
{
    using enum Noun;
    switch (noun) {
    case Chapter:
        //: Words::eraseSeveralEntriesQuestion() — « Supprimer 3 chapitres ? » — the question a deletion asks of several chapters picked together: %n is how many.
        return say("Supprimer %n chapitre(s) ?", nullptr, count);
    case Album:
        //: Words::eraseSeveralEntriesQuestion() — « Supprimer 3 albums ? » — the question a deletion asks of several albums of a BD picked together: %n is how many.
        return say("Supprimer %n album(s) ?", nullptr, count);
    case Item:
        //: Words::eraseSeveralEntriesQuestion() — « Supprimer 3 éléments ? » — the question a deletion asks of several files that are neither volumes nor chapters: %n is how many.
        return say("Supprimer %n élément(s) ?", nullptr, count);
    case Volume:
        break;
    }
    //: Words::eraseSeveralEntriesQuestion() — « Supprimer 3 tomes ? » — the question a deletion asks of several volumes picked together: %n is how many.
    return say("Supprimer %n tome(s) ?", nullptr, count);
}

QString whatSeveralTake(int files, qint64 bytes)
{
    return bytes > 0
        //: Words::whatSeveralTake() — « 61 fichiers, 1,4 Gio. » — what a selection takes with it: %n is how many files, %1 what they weigh.
        ? say("%n fichier(s), %1.", nullptr, files).arg(size(bytes))
        //: Words::whatSeveralTake() — « 61 fichiers. » — the same when the weight is not known: %n is how many files.
        : say("%n fichier(s).", nullptr, files);
}

QString eraseSelection()
{
    //: Words::eraseSelection() — « Supprimer… » — the word of the selection bar's button that asks to delete what is picked.
    return say("Supprimer…");
}

QString whatGoes(const QString &title, int pages, qint64 bytes)
{
    const QString weighs = pages > 0
                               //: Words::whatGoes() — « La Dryade — 54 pages, 48,0 Mio » — what goes, and what it weighs. The title stands alone when a volume has none, rather than a dash leading nowhere.
                               ? say("%1 pages, %2").arg(pages).arg(size(bytes))
                               : size(bytes);
    // A volume with no title of its own says what it weighs and nothing else: a dash leading
    // nowhere reads as a title that failed to load.
    return title.isEmpty() ? weighs : u"%1 — %2"_s.arg(title, weighs);
}

QString whichFile(const QString &name)
{
    //: Words::whichFile() — « Fichier : Elfes - Tome 23.cbz » — the name alone. `Entry.file` is « the file name alone, never a path », so the modal says the name and does not invent the place.
    return say("Fichier : %1").arg(name);
}

QString whatWouldRemain(int remaining, std::optional<Api::Medium> medium, double number_,
                        bool between, std::optional<double> nextHeld, Entries kind)
{
    // What remains is counted in its own word: « Il restera 119 tomes » after erasing a
    // chapter of a webtoon was a count in a word nothing in the edition says. A BD says
    // albums, and `nounOf` is the one place that knows it.
    //
    // One whole sentence per noun, with the count inside it as `%n`: the verb that follows
    // « il restera » agrees with the count, and a count handed in as a finished phrase left a
    // language whose verb or article follows the noun nothing to follow.
    //
    // A hole only where there is something either side of it. Erasing the last brings the
    // ceiling down and erasing the first raises the floor, and neither is reported as
    // missing — `store/text.rs::gaps` answers that, and the sentence follows it.
    const QString hole = number(number_);
    QString said;
    switch (nounOf(kind, medium)) {
    case Noun::Chapter:
        said = between
            //: Words::whatWouldRemain() — « Il restera 119 chapitres, et le 98 rejoindra les manquants. » The first sentence when the erased chapter leaves a hole in a series of chapters: %n is how many chapters remain, %1 the number of the erased one.
            ? say("Il restera %n chapitre(s), et le %1 rejoindra les manquants.", nullptr, remaining).arg(hole)
            //: Words::whatWouldRemain() — « Il restera 119 chapitres. » The first sentence when the erased chapter leaves no hole: %n is how many chapters remain.
            : say("Il restera %n chapitre(s).", nullptr, remaining);
        break;
    case Noun::Album:
        said = between
            //: Words::whatWouldRemain() — « Il restera 28 albums, et le 23 rejoindra les manquants. » The first sentence when the erased album of a BD leaves a hole: %n is how many albums remain, %1 the number of the erased one.
            ? say("Il restera %n album(s), et le %1 rejoindra les manquants.", nullptr, remaining).arg(hole)
            //: Words::whatWouldRemain() — « Il restera 28 albums. » The first sentence when the erased album of a BD leaves no hole: %n is how many albums remain.
            : say("Il restera %n album(s).", nullptr, remaining);
        break;
    case Noun::Item:
        said = between
            //: Words::whatWouldRemain() — « Il restera 9 éléments, et le 3 rejoindra les manquants. » The first sentence when the erased file, in a series that holds volumes and chapters together, leaves a hole: %n is how many files remain, %1 the number of the erased one.
            ? say("Il restera %n élément(s), et le %1 rejoindra les manquants.", nullptr, remaining).arg(hole)
            //: Words::whatWouldRemain() — « Il restera 9 éléments. » The first sentence when the erased file, in a series that holds volumes and chapters together, leaves no hole: %n is how many files remain.
            : say("Il restera %n élément(s).", nullptr, remaining);
        break;
    case Noun::Volume:
        said = between
            //: Words::whatWouldRemain() — « Il restera 28 tomes, et le 23 rejoindra les manquants. La numérotation ne bouge pas : le 24 reste le 24. » The sentence changes with the volume, and that is the whole reason it is composed rather than written once: erasing the last or the first leaves no hole. This is its first sentence when the erased volume leaves a hole: %n is how many volumes remain, %1 the number of the erased one.
            ? say("Il restera %n tome(s), et le %1 rejoindra les manquants.", nullptr, remaining).arg(hole)
            //: Words::whatWouldRemain() — « Il restera 28 tomes. » The first sentence when the erased volume leaves no hole: %n is how many volumes remain.
            : say("Il restera %n tome(s).", nullptr, remaining);
        break;
    }
    if (nextHeld.has_value()) {
        //: Words::whatWouldRemain() — The second sentence, when the volume after the erased one keeps its number: « La numérotation ne bouge pas : le 24 reste le 24. » %1 is that number.
        said += u" "_s + say("La numérotation ne bouge pas : le %1 reste le %1.").arg(number(*nextHeld));
    }
    return said;
}

namespace {
/// What a whole edition's deletion loses besides its files, as the four things the sentence
/// depends on. Grouped because the four nouns each say it in their own words and each reads
/// all of them.
struct LostWithEdition {
    QString place;
    int finished;
    bool several;
    bool read;
    bool oneOpen;
};

/// The second sentence of a deletion, for a series of chapters.
QString lostChapters(const LostWithEdition &lost)
{
    const auto &[place, finished, several, read, oneOpen] = lost;
    if (!read)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader's place in an open chapter: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.
        return say("La position dans le %1 sera oubliée avec eux.", "chapter").arg(place);
    if (!several && !oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one chapter that was read: « Le chapitre lu sera oublié avec eux. » « eux » is the files of the first sentence.
        return say("Le chapitre lu sera oublié avec eux.");
    if (!several)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one chapter that was read and the reader's place in an open one: « Le chapitre lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.
        return say("Le chapitre lu et la position dans le %1 seront oubliés avec eux.").arg(place);
    if (!oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several chapters that were read: « Les 4 chapitres lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.
        return say("Les %n chapitres lus seront oubliés avec eux.", nullptr, finished);
    //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several chapters that were read and the reader's place in an open one: « Les 4 chapitres lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of chapters read, %1 the ordinal of the open one.
    return say("Les %n chapitres lus et la position dans le %1 seront oubliés avec eux.", nullptr, finished).arg(place);
}

/// The same, for the albums of a BD.
QString lostAlbums(const LostWithEdition &lost)
{
    const auto &[place, finished, several, read, oneOpen] = lost;
    if (!read)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader's place in an open album of a BD: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.
        return say("La position dans le %1 sera oubliée avec eux.", "album").arg(place);
    if (!several && !oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one album that was read: « L’album lu sera oublié avec eux. » « eux » is the files of the first sentence.
        return say("L’album lu sera oublié avec eux.");
    if (!several)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one album that was read and the reader's place in an open one: « L’album lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.
        return say("L’album lu et la position dans le %1 seront oubliés avec eux.").arg(place);
    if (!oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several albums that were read: « Les 4 albums lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.
        return say("Les %n albums lus seront oubliés avec eux.", nullptr, finished);
    //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several albums that were read and the reader's place in an open one: « Les 4 albums lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of albums read, %1 the ordinal of the open one.
    return say("Les %n albums lus et la position dans le %1 seront oubliés avec eux.", nullptr, finished).arg(place);
}

/// The same, for a series that holds volumes and chapters together.
QString lostItems(const LostWithEdition &lost)
{
    const auto &[place, finished, several, read, oneOpen] = lost;
    if (!read)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses the reader's place in an open file of a series that holds volumes and chapters together: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open one (« 5ᵉ »). « eux » is the files of the first sentence.
        return say("La position dans le %1 sera oubliée avec eux.", "item").arg(place);
    if (!several && !oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one file that was read, in a series that holds volumes and chapters together: « L’élément lu sera oublié avec eux. » « eux » is the files of the first sentence.
        return say("L’élément lu sera oublié avec eux.");
    if (!several)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one file that was read and the reader's place in an open one, in a series that holds volumes and chapters together: « L’élément lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open one.
        return say("L’élément lu et la position dans le %1 seront oubliés avec eux.").arg(place);
    if (!oneOpen)
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several files that were read, in a series that holds volumes and chapters together: « Les 4 éléments lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.
        return say("Les %n éléments lus seront oubliés avec eux.", nullptr, finished);
    //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several files that were read and the reader's place in an open one, in a series that holds volumes and chapters together: « Les 4 éléments lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of files read, %1 the ordinal of the open one.
    return say("Les %n éléments lus et la position dans le %1 seront oubliés avec eux.", nullptr, finished).arg(place);
}

/// The same, for volumes.
QString lostVolumes(const LostWithEdition &lost)
{
    const auto &[place, finished, several, read, oneOpen] = lost;
    if (!read) {
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion also loses the reader's place in an open volume: « La position dans le 5ᵉ sera oubliée avec eux. » %1 is the ordinal of the open volume (« 5ᵉ »). « eux » is the files of the first sentence.
        return say("La position dans le %1 sera oubliée avec eux.").arg(place);
    }
    if (!several && !oneOpen) {
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one volume that was read: « Le tome lu sera oublié avec eux. » « eux » is the files of the first sentence.
        return say("Le tome lu sera oublié avec eux.");
    }
    if (!several) {
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses one volume that was read and the reader's place in an open one: « Le tome lu et la position dans le 5ᵉ seront oubliés avec eux. » %1 is the ordinal of the open volume.
        return say("Le tome lu et la position dans le %1 seront oubliés avec eux.").arg(place);
    }
    if (!oneOpen) {
        //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several volumes that were read: « Les 4 tomes lus seront oubliés avec eux. » %n is their number; « eux » is the files of the first sentence.
        return say("Les %n tomes lus seront oubliés avec eux.", nullptr, finished);
    }
    //: Words::whatAWholeEditionTakes() — The second sentence when a deletion loses several volumes that were read and the reader's place in an open one: « Les 4 tomes lus et la position dans le 5ᵉ seront oubliés avec eux. » %n is the number of volumes read, %1 the ordinal of the open volume.
    return say("Les %n tomes lus et la position dans le %1 seront oubliés avec eux.", nullptr, finished).arg(place);
}

} // namespace

QString whatAWholeEditionTakes(int files, qint64 bytes, int finished, bool oneOpen, int which,
                               Noun noun)
{
    //: Words::whatAWholeEditionTakes() — « 29 fichiers, 1,4 Gio. Les 4 tomes lus et la position dans le 5ᵉ seront oubliés avec eux. » — what a whole edition takes with it. A deletion that speaks only of files hides half of what it carries away. This is the first sentence: %n is the number of files, %1 their size.
    QString said = say("%n fichier(s), %1.", nullptr, files).arg(size(bytes));
    if (finished <= 0 && !oneOpen)
        return said;

    // What a deletion carries away besides the files. Said in the same sentence, because a
    // reader who has to look twice to find it is a reader who finds it afterwards.
    //
    // One whole sentence for each thing that can be lost and for each noun, none of them
    // assembled: the word of the entry (« tome », « chapitre », « album », « élément ») sits
    // inside its sentence, since the article, the participle and the preposition that join
    // it to the rest follow its gender and its case, and no language but French has the same
    // ones for all four. A caller hands in the noun and never the word.
    const LostWithEdition lost{ordinal(which), finished, finished > 1, finished > 0, oneOpen};
    const QString tail = u" "_s;
    using enum Noun;
    switch (noun) {
    case Chapter:
        return said + tail + lostChapters(lost);
    case Album:
        return said + tail + lostAlbums(lost);
    case Item:
        return said + tail + lostItems(lost);
    case Volume:
        break;
    }
    return said + tail + lostVolumes(lost);
}

QString noTrash(bool several)
{
    //: Words::noTrash() — « Le fichier est supprimé du disque. Leaf n’a pas de corbeille — un scan ne le ramènera pas. » Plural when a whole edition goes, because thirty files are not a file.
    return several
        ? say("Les fichiers sont supprimés du disque. Leaf n’a pas de corbeille — un scan ne les ramènera pas.")
        //: Words::noTrash() — The same warning when a single file goes: « Le fichier est supprimé du disque. Leaf n’a pas de corbeille — un scan ne le ramènera pas. »
        : say("Le fichier est supprimé du disque. Leaf n’a pas de corbeille — un scan ne le ramènera pas.");
}

QString otherEditionUntouched(const QString &name)
{
    //: Words::otherEditionUntouched() — « L'édition Intégrale de la même œuvre n'est pas touchée. » — said only when there is one. « Supprimer Elfes » is ambiguous the day two editions carry that name, and that is exactly the day one must not be wrong.
    return say("L’édition %1 de la même œuvre n’est pas touchée.").arg(name);
}

QString typeToConfirm(const QString &word)
{
    //: Words::typeToConfirm() — « Tapez « Supprimer » pour confirmer » — the only protection that works against a reflex, and it is worth its weight on thirty files where it would be ceremony on one. The word is the button's own, so what is typed is what is pressed.
    return say("Tapez « %1 » pour confirmer").arg(word);
}

QString eraseButton()
{
    //: Words::eraseButton() — « Supprimer » — the button that does it, and the one word on the screen painted in the alert colour.
    return say("Supprimer");
}

QString couldNotSend(const QString &subject)
{
    //: Words::couldNotSend() — The headline of each thing that warns. The second line is the work's own words — an import says `whatLanded` and a refusal says what the server said — so only the first line is written here, and it names what happened rather than repeating …
    return subject.isEmpty() ? say("L’envoi n’a pas abouti")
                             //: Words::couldNotSend() — The headline of each thing that warns. The second line is the work's own words — an import says `whatLanded` and a refusal says what the server said — so only the first line is written here, and it names what happened rather than repeating …
                             : say("%1 n’a pas pu être envoyé").arg(subject);
}

QString scanEnded()
{
    //: Words::scanEnded()
    return say("Scan terminé");
}

QString scanStopped()
{
    //: Words::scanStopped()
    return say("Le scan s’est arrêté");
}

QString copyKept()
{
    //: Words::copyKept()
    return say("Copie enregistrée");
}

QString alreadyLinked()
{
    //: Words::alreadyLinked() — « Cet appareil est déjà relié à une bibliothèque : déliez-le d’abord pour en changer. » — what a clicked link is answered when there is already a library, which it never replaces.
    return say("Cet appareil est déjà relié à une bibliothèque : déliez-le d’abord pour en changer.");
}

QString commandRefused()
{
    //: Words::commandRefused()
    return say("L’action n’a pas abouti");
}

QString isbnCopied()
{
    //: Words::isbnCopied() — « ISBN copié » — the one bubble that answers a click rather than reports on something unseen: a copy to the clipboard changes nothing on the screen, so without it the click on the volume's ISBN looked like a click on nothing.
    return say("ISBN copié");
}

QString webpMissing()
{
    //: Words::webpMissing() — « Il manque le module d’images WebP de Qt », and what to install. Said at startup when Qt cannot read WebP: every cover and every resized page is WebP, and without the plugin the desktop showed a shelf of « Format d'image non supporté » …
    return say("Il manque le module d’images WebP de Qt");
}

QString webpMissingRemedy()
{
    //: Words::webpMissingRemedy()
    return say("Installez qt6-image-formats-plugins pour voir les couvertures et les pages.");
}

QString bubbleOffer(Toasts::Offer what)
{
    using enum Toasts::Offer;
    switch (what) {
    case See:
        //: Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.
        return say("Voir");
    case Retry:
        //: Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.
        return say("Réessayer");
    case OpenFolder:
        //: Words::bubbleOffer() — « Voir », « Réessayer », « Ouvrir le dossier » — the one thing a bubble may offer besides its cross. Nothing for the ones with nothing to propose: a button that only closes is the cross with a word written on it.
        return say("Ouvrir le dossier");
    case Reopen:
        return reopen();
    case Nothing:
        break;
    }
    return {};
}

QString moreBubbles(int how)
{
    //: Words::moreBubbles() — « 4 autres » — what is said in place of the fourth bubble and everything after it. Forty volumes that fail do not make forty bubbles.
    return how <= 0 ? QString() : say("%n autre(s)", nullptr, how);
}

QString warns(Preferences::Warns which)
{
    using enum Preferences::Warns;
    switch (which) {
    case Imports:
        //: Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …
        return say("Imports terminés");
    case Scans:
        //: Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …
        return say("Scans terminés");
    case Downloads:
        //: Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …
        return say("Téléchargements");
    case Failures:
        break;
    }
    //: Words::warns() — « Imports terminés » and « un dossier installé, un fichier rangé » — the four families a switch can answer for, and what each one covers. The detail is not decoration: « Scans terminés » off does not silence a scan that *failed*, and a …
    return say("Échecs");
}

QString warnsAbout(Preferences::Warns which)
{
    using enum Preferences::Warns;
    switch (which) {
    case Imports:
        //: Words::warnsAbout()
        return say("un dossier installé, un fichier rangé");
    case Scans:
        //: Words::warnsAbout()
        return say("et ce que le balayage a trouvé");
    case Downloads:
        //: Words::warnsAbout()
        return say("une copie enregistrée sur le disque");
    case Failures:
        break;
    }
    // Said out loud, because it is the one line that crosses the other three: « Scans
    // terminés » off does not silence a scan that stopped, and a reader who is not told finds
    // out by being surprised.
    //: Words::warnsAbout()
    return say("quel qu’en soit le sujet, même si sa ligne est éteinte");
}

QString corner(Preferences::Corner where)
{
    using enum Preferences::Corner;
    switch (where) {
    case TopLeft:
        //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
        return say("En haut à gauche");
    case Top:
        //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
        return say("En haut");
    case TopRight:
        //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
        return say("En haut à droite");
    case BottomLeft:
        //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
        return say("En bas à gauche");
    case Bottom:
        //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
        return say("En bas");
    case BottomRight:
        break;
    }
    //: Words::corner() — « En bas à droite » — where the bubbles are laid. The picture says where; the word is what a screen reader announces and what makes the setting findable by searching for it.
    return say("En bas à droite");
}

QString notificationSettings()
{
    //: Words::notificationSettings() — « Ce qui vous prévient » and « Où les bulles apparaissent » — the two cards of the third section of the settings, and the section's own name.
    return say("Notifications");
}

QString whatWarnsYou()
{
    //: Words::whatWarnsYou()
    return say("Ce qui vous prévient");
}

QString whereBubblesAppear()
{
    //: Words::whereBubblesAppear()
    return say("Où les bulles apparaissent");
}

QString eventColumn()
{
    //: Words::eventColumn() — The three columns of the list: « Événement » over the lines themselves, then « Bulle » and « Bureau » over the two switches. The first was missing, and the two that were there made the column of names look like the one thing that needed no …
    return say("Événement");
}

QString bubbleColumn()
{
    //: Words::bubbleColumn()
    return say("Bulle");
}

QString desktopColumn()
{
    //: Words::desktopColumn()
    return say("Bureau");
}

QString exportFolderTitle()
{
    //: Words::exportFolderTitle() — What an export says, from the question of where to the bubble that ends it. The folder is asked every time, so its title is the whole of what the picker needs to be told.
    return say("Choisir où exporter");
}

QString exportConflictTitle()
{
    //: Words::exportConflictTitle()
    return say("Des éléments existent déjà");
}

QString exportConflict(int count, const QString &example)
{
    //: Words::exportConflict() — Shown before an export that would overwrite: « 3 éléments existent déjà dans ce dossier, par exemple « Blue Period ». » %n is how many, %1 the first of them. French agrees the verb, so a single one is its own sentence.
    return count >= 2 ? say("%n éléments existent déjà dans ce dossier, par exemple « %1 ».", nullptr, count)
                            .arg(example)
                      //: Words::exportConflict() — The same warning when a single item would be overwritten: « 1 élément existe déjà dans ce dossier, par exemple « Blue Period ». » %n is 1, %1 the item.
                      : say("%n élément existe déjà dans ce dossier, par exemple « %1 ».", nullptr, count)
                            .arg(example);
}

QString exportReplace()
{
    //: Words::exportReplace()
    return say("Remplacer");
}

QString exportComplete()
{
    //: Words::exportComplete()
    return say("Compléter");
}

QString exportingNow(const QString &name)
{
    //: Words::exportingNow() — « Export de « Dragon Ball » » — the bar's name for what is on its way.
    return say("Export de « %1 »").arg(name);
}

QString exportOfSeveral(int count)
{
    //: Words::exportOfSeveral() — « 3 séries » — the name of an export of a selection, which has none of its own.
    return say("%n série(s)", nullptr, count);
}

QString exportDone()
{
    //: Words::exportDone() — « Export terminé », and under it the folder's name and the sidecars the disk did not have.
    return say("Export terminé");
}

QString exportDoneDetail(const QString &name, const QStringList &missing)
{
    if (missing.isEmpty())
        return name;
    //: Words::exportDoneDetail() — « Blue Period · 2 fichiers absents du disque : a.cbz, b.cbz » — an export that finished but could not copy some files, because the library lists them and the disk no longer has them. %1 is the name of what was exported, %n the number of missing files, %2 their names.
    return say("%1 · %n fichier(s) absent(s) du disque : %2", nullptr, int(missing.size()))
        .arg(name, missing.join(u", "_s));
}

QString exportStopped()
{
    //: Words::exportStopped()
    return say("L’export s’est arrêté");
}

QString nothingToExport()
{
    //: Words::nothingToExport()
    return say("Il n’y a rien à exporter ici.");
}

QString notEnoughRoom(qint64 needed, qint64 free)
{
    //: Words::notEnoughRoom() — « Il manque 1,2 Gio sur ce disque : 4,1 Gio à écrire, 2,9 Gio libres. »
    return say("Il manque %1 sur ce disque : %2 à écrire, %3 libres.")
        .arg(size(needed - free), size(needed), size(free));
}

QString exportUnsafePath(const QString &path)
{
    //: Words::exportUnsafePath()
    return say("Le serveur a donné un chemin qui sort du dossier choisi : %1").arg(path);
}

QString couldNotMakeFolder(const QString &path)
{
    //: Words::couldNotMakeFolder()
    return say("Le dossier %1 n’a pas pu être créé.").arg(path);
}

QString couldNotWrite(const QString &name)
{
    //: Words::couldNotWrite() — « Tome 5.cbz n'a pas pu être écrit. » — a copy that did not reach the disk. Named by the file it was going to be, because that is the only part of it the reader chose.
    return say("%1 n’a pas pu être écrit.").arg(QFileInfo(name).fileName());
}

QString nothingToErase()
{
    //: Words::nothingToErase() — « Il n'y a rien à supprimer ici. » — said when the modal was opened about nothing at all, which is a client fault and not a server one. It is still said rather than swallowed: a confirmation that comes up empty and does nothing is worse …
    return say("Il n’y a rien à supprimer ici.");
}

QString wouldNotGo(const QList<QString> &refused)
{
    if (refused.isEmpty())
        return {};
    const QString said = QStringList(refused).join(u", "_s);
    return refused.size() == 1
               //: Words::wouldNotGo() — « 2 fichiers n'ont pas pu être supprimés : Tome 4.cbz, Tome 9.cbz » — what the server refused. Named, because « the caller is told exactly which files are still there instead of working it out from a count ».
               ? say("Un fichier n’a pas pu être supprimé : %1").arg(said)
               //: Words::wouldNotGo() — « 2 fichiers n'ont pas pu être supprimés : Tome 4.cbz, Tome 9.cbz » — what the server refused. Named, because « the caller is told exactly which files are still there instead of working it out from a count ».
               : say("%1 fichiers n’ont pas pu être supprimés : %2")
                     .arg(refused.size()).arg(said);
}

QString hereToo(const QString &detail)
{
    //: Words::hereToo() — « 29 albums · ici » — what a tile says under its name, with the mark that it is the one being read. Appended to that line rather than drawn beside it: a tile has one grey line, and a mark floating over a cover would have to be placed again …
    return detail.isEmpty() ? say("ici")
                            //: Words::hereToo() — The same line when the tile already says something: « 29 albums · ici ». %1 is what it already said.
                            : say("%1 · ici").arg(detail);
}

QString whoReads()
{
    //: Words::whoReads() — « Qui lit ? » — the question, and the name of the screen that asks it.
    return say("Qui lit ?");
}

QString wrongCode()
{
    //: Words::wrongCode() — « Ce code n’est pas le bon. » — said by every route that takes the code, and not the server's own « code », which `keyRefused` would turn into a sentence about the key.
    return say("Ce code n’est pas le bon.");
}

QString profileNote(Api::Kind kind, std::optional<int> maxAge)
{
    using enum Api::Kind;
    switch (kind) {
    case Principal:
        //: Words::profileNote() — What stands under a profile's name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.
        return say("Principal");
    case Reader:
        return {};
    case Restricted:
        if (maxAge.has_value())
            //: Words::profileNote() — What stands under a profile's name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.
            return say("Jusqu’à %1").arg(yearsOld(*maxAge));
        break;
    case Other:
        break;
    }
    //: Words::profileNote() — What stands under a profile's name in a list: « Principal » for the first, nothing for a reader, « Jusqu’à 12 ans » for a restricted profile, and a plain « Restreint » when that profile is of a kind this client was not taught or has no age.
    return say("Restreint");
}

QString addOne()
{
    //: Words::addOne() — The button that adds a profile from the « Qui lit ? » screen.
    return say("Ajouter");
}

QString keepOnThisDevice()
{
    //: Words::keepOnThisDevice() — The switch that makes a choice outlast the session: this device opens on that profile next time.
    return say("Retenir sur cet appareil");
}

QString manageProfiles()
{
    //: Words::manageProfiles() — The way from « Qui lit ? » to the screen that edits the profiles.
    return say("Gérer les profils");
}

QString switchNeedsCode()
{
    //: Words::switchNeedsCode() — Under the profile list when a restricted profile is current: leaving it is guarded.
    return say("Changer de profil demande le code.");
}

QString backToShelf()
{
    //: Words::backToShelf() — Leaves « Qui lit ? » without choosing, for a profile that is already current.
    return say("Revenir à l’étagère");
}

QString closeWhoReads()
{
    //: Words::closeWhoReads() — The cross of « Qui lit ? », opened from the bar by a profile free to stay where it is.
    return say("Fermer");
}

QString switchToProfile(const QString &name)
{
    //: Words::switchToProfile() — « Passer à Camille » — the name goes in the string, so a screen never concatenates one.
    return say("Passer à %1").arg(name);
}

QString leaveNeedsCode()
{
    //: Words::leaveNeedsCode() — Said when the current profile is restricted and another is picked.
    return say("Quitter votre profil demande le code.");
}

QString enterCode()
{
    //: Words::enterCode() — Asks for the code, on every screen that takes it.
    return say("Saisissez le code.");
}

QString addAProfile()
{
    //: Words::addAProfile() — Title of the sheet that creates a profile, and its button.
    return say("Ajouter un profil");
}

QString addNeedsCode()
{
    //: Words::addNeedsCode() — Why the code is asked before the form that adds a profile.
    return say("L’ajout d’un profil est protégé par le code.");
}

QString forgotCode()
{
    //: Words::forgotCode() — The link under the code field.
    return say("Code oublié ?");
}

QString resetCodeCommand()
{
    //: Words::resetCodeCommand() — That command, as it is typed on the server: a `sudo` and not a sentence, so it is never translated, and kept here so that the screen does not spell it either.
    return say("sudo leaf-server profile reset-code");
}

QString back()
{
    //: Words::back() — Back out of a sheet, without the destination `goBack` and `backTo` would name.
    return say("Retour");
}

QString confirm()
{
    //: Words::confirm() — Confirms a sheet that asks for the code.
    return say("Valider");
}

QString newProfile()
{
    //: Words::newProfile() — Title of the form, as opposed to the sheet that guards it.
    return say("Nouveau profil");
}

QString yourProfile()
{
    //: Words::yourProfile() — Title of the form when the profile being edited is the current one.
    return say("Votre profil");
}

QString editProfile(const QString &name)
{
    //: Words::editProfile() — Title of the form for another profile: « Modifier Camille ».
    return say("Modifier %1").arg(name);
}

QString profileName()
{
    //: Words::profileName() — Label of the name field.
    return say("Nom");
}

QString profileColour()
{
    //: Words::profileColour() — Label of the colour field.
    return say("Couleur");
}

QString takenColourNote()
{
    //: Words::takenColourNote() — Explains the initial drawn on a taken swatch.
    return say("Une couleur déjà prise porte l’initiale de son profil.");
}

QString whatItMayDo()
{
    //: Words::whatItMayDo() — Heading of the rights block.
    return say("Ce que ce profil peut faire");
}

QString readerRole()
{
    //: Words::readerRole() — The first of the two roles a profile can be given.
    return say("Lecteur", "profile role");
}

QString restrictedRole()
{
    //: Words::restrictedRole() — The second role.
    return say("Restreint");
}

QString mayImport()
{
    //: Words::mayImport() — Right to import.
    return say("Importer");
}

QString mayEdit()
{
    //: Words::mayEdit() — Right to edit.
    return say("Modifier");
}

QString mayErase()
{
    //: Words::mayErase() — Right to delete.
    return say("Supprimer");
}

QString readerExplained()
{
    //: Words::readerExplained() — Under the « Lecteur » role.
    return say("Ce profil lit, et fait en plus ce que vous cochez.");
}

QString restrictedExplained()
{
    //: Words::restrictedExplained() — Under the « Restreint » role.
    return say("Ce profil ne fait que lire, et seulement les séries dont l’âge indiqué ne dépasse pas la limite choisie. Une série sans âge indiqué lui reste cachée.");
}

QString seriesUpTo()
{
    //: Words::seriesUpTo() — Label of the age picker.
    return say("Âge maximal");
}

QString ageLimitNote()
{
    //: Words::ageLimitNote() — Under the birth month: the age is worked out from it, and the profile is let go at eighteen, or later if a series asks more.
    return say("L’âge se met à jour tout seul. Le profil cesse d’être restreint à 18 ans, ou plus tard si une série de la bibliothèque demande un âge plus élevé.");
}

QString yearsOld(int age)
{
    //: Words::yearsOld() — An age, as the age limit of a restricted profile: « 12 ans ». %n is the age.
    return say("%n an(s)", nullptr, age);
}

QString codeToCreate()
{
    //: Words::codeToCreate() — Heading of the block that sets the code.
    return say("Le code, à créer");
}

QString recoveryTitle()
{
    //: Words::recoveryTitle() — « Votre code de secours » — the window that shows it, and the card that draws another.
    return say("Votre code de secours");
}

QString recoveryExplained()
{
    //: Words::recoveryExplained() — What the window says under it: write it down, keep it apart, it is not shown again, and what it is for.
    return say("Notez-le et gardez-le à part, pas sur cet appareil : il ne sera plus montré. Si vous oubliez le code, il permet d’en choisir un nouveau, depuis n’importe quel appareil.");
}

QString recoveryNoted()
{
    //: Words::recoveryNoted() — « J’ai noté mon code de secours » — the one button of that window. Not « OK »: the window cannot be reopened, and the button is where the person says they have it.
    return say("J’ai noté mon code de secours");
}

QString recoveryCardExplained()
{
    //: Words::recoveryCardExplained() — What the card in the profiles tab says it is for, and the button that draws another.
    return say("Si vous oubliez le code, ce code de secours permet d’en choisir un nouveau, depuis n’importe quel appareil, sans passer par le serveur. Il n’est montré qu’une fois.");
}

QString recoveryRedraw()
{
    //: Words::recoveryRedraw()
    return say("Créer un nouveau code de secours");
}

QString recoveryRedrawNote()
{
    //: Words::recoveryRedrawNote() — Under that button: the old one stops working.
    return say("L’ancien cesse de fonctionner tout de suite.");
}

QString recoverExplained()
{
    //: Words::recoverExplained() — In the window of a forgotten code: what to type, and the two fields' placeholders.
    return say("Entrez votre code de secours, puis choisissez un nouveau code.");
}

QString recoveryField()
{
    //: Words::recoveryField()
    return say("Code de secours");
}

QString newCodeField()
{
    //: Words::newCodeField()
    return say("Nouveau code");
}

QString recoveryNotDrawn(const QString &why)
{
    //: Words::recoveryNotDrawn() — Said when a code was saved but its recovery code could not be drawn. %1 is why (a sentence); %2 is the name of the Profiles tab and %3 the name of the button that draws a new recovery code, between quotation marks, both worded elsewhere in the application.
    return say("Le code est enregistré, mais son code de secours n’a pas pu être créé : %1 "
               "Créez-le depuis l’onglet %2, avec « %3 ».")
        .arg(why, profilesTab(), recoveryRedraw());
}

QString currentCode()
{
    //: Words::currentCode() — « Code actuel » — the field that proves the code is known before it is changed or taken off, and the sentence under it. The principal's profile proves nothing of the kind: a device that keeps the principal opens on it with no code.
    return say("Code actuel");
}

QString currentCodeAsked()
{
    //: Words::currentCodeAsked()
    return say("Changer le code, ou le retirer, demande celui qui est en place.");
}

QString replaceCode()
{
    //: Words::replaceCode() — « Remplacer le code » — the button of that window.
    return say("Remplacer le code");
}

QString wrongRecovery()
{
    //: Words::wrongRecovery() — « Ce code de secours n’est pas le bon. »
    return say("Ce code de secours n’est pas le bon.");
}

QString noRecoveryCommand()
{
    //: Words::noRecoveryCommand() — Under the fields: no recovery code, so the terminal is the way, with the command below.
    return say("Pas de code de secours ? Il ne reste que le serveur, avec cette commande :");
}

QString codeFirst()
{
    //: Words::codeFirst() — Label of the confirmation field. The placeholder of the first code field, as « Une seconde fois » is the second's: a field left blank beside one that says what it wants read as the one that was forgotten.
    return say("Le code");
}

QString codeAgain()
{
    //: Words::codeAgain() — The second code field's placeholder.
    return say("Une seconde fois");
}

QString aCode()
{
    //: Words::aCode() — Label of the first field.
    return say("Un code");
}

QString whenCodeAsked()
{
    //: Words::whenCodeAsked() — Heading of the list of moments the code is asked.
    return say("Il est demandé");
}

QString toLeaveRestricted()
{
    //: Words::toLeaveRestricted() — First of those moments.
    return say("Pour quitter un profil restreint");
}

QString alsoToComeBack()
{
    //: Words::alsoToComeBack() — Second of those moments.
    return say("Aussi pour revenir à votre profil");
}

QString principalExplained()
{
    //: Words::principalExplained() — Shown on the principal profile's form, where there are no rights to tick.
    return say("C’est le profil principal : vous gérez les autres profils, les appareils et la bibliothèque.");
}

QString codeHintFree()
{
    //: Words::codeHintFree() — Under the code block while no profile is restricted.
    return say("Le seul code de Leaf, de 4 à 8 caractères. Facultatif tant qu’aucun profil n’est restreint ; il devient obligatoire avec le premier.");
}

QString codeHintHeld(const QString &name)
{
    //: Words::codeHintHeld() — Under the code block once one is: it names that profile.
    return say("Le seul code de Leaf, de 4 à 8 caractères. Il ne peut pas être retiré tant qu’un profil est restreint, ici %1.").arg(name);
}

QString principalKind()
{
    //: Words::principalKind() — Kind line of the principal.
    return say("Profil principal");
}

QString readerKind()
{
    //: Words::readerKind() — Kind line of a reader.
    return say("Profil lecteur");
}

QString restrictedKind()
{
    //: Words::restrictedKind() — Kind line of a restricted profile.
    return say("Profil restreint");
}

QString youMark()
{
    //: Words::youMark() — The mark on the profile that is current here.
    return say("vous");
}

QString retainedHere()
{
    //: Words::retainedHere() — This device opens on this profile.
    return say("retenu sur cet ordinateur");
}

QString retainedOn(const QString &device)
{
    //: Words::retainedOn() — Another device opens on it.
    return say("retenu sur %1").arg(device);
}

QString seriesUpToYears(int age)
{
    //: Words::seriesUpToYears() — Under the age limit of a restricted profile: « séries jusqu’à 12 ans ». %n is the age.
    return say("séries jusqu’à %n an(s)", nullptr, age);
}

QString eraseProfile(const QString &name)
{
    //: Words::eraseProfile() — « Supprimer Camille ? » — the confirmation's title.
    return say("Supprimer %1 ?").arg(name);
}

QString eraseConsequence()
{
    //: Words::eraseConsequence() — What deleting a profile costs.
    return say("Les lectures en cours et les préférences de ce profil seront effacées.");
}

QString eraseLeavesDevices()
{
    //: Words::eraseLeavesDevices() — And what it does not: the devices it sat on ask again, the volumes stay.
    return say("Les appareils qui le retenaient demanderont qui lit. Les tomes de la bibliothèque ne bougent pas.");
}

QString eraseProfileButton(const QString &name)
{
    //: Words::eraseProfileButton() — The confirmation's button: « Supprimer Inès ». The name again, so that the button that cannot be undone says on whom.
    return say("Supprimer %1").arg(name);
}

QString addProfileButton(const QString &name)
{
    //: Words::addProfileButton() — The form's button when it creates: « Ajouter Inès », or « Ajouter » before a name is typed.
    return name.isEmpty() ? addOne() : say("Ajouter %1").arg(name);
}

QString saveProfile()
{
    //: Words::saveProfile() — The form's button when it changes a profile that exists.
    return say("Enregistrer");
}

QString firstCodeHint()
{
    //: Words::firstCodeHint() — Under « Le code, à créer », when the first restricted profile is the reason for the code.
    return say("Il n’y a pas encore de code, et un profil restreint en demande un : c’est lui qui permet d’en sortir. De 4 à 8 caractères, à saisir deux fois. Dans votre profil, vous choisirez s’il protège aussi le retour vers le vôtre.");
}

QString principalManages(const QString &principal)
{
    //: Words::principalManages() — The form a reader opens: what the new profile will be able to do, and who decides the rest.
    return say("Ce profil pourra changer son nom et sa couleur, comme vous. Les droits et les profils restreints, c’est le profil principal, %1, qui les gère.").arg(principal);
}

QString bornIn()
{
    //: Words::bornIn() — Label of the two fields that take a restricted profile's birth month.
    return say("Mois de naissance");
}

QString monthHint()
{
    //: Words::monthHint() — What the month field is waiting for: two digits.
    return say("MM");
}

QString yearHint()
{
    //: Words::yearHint() — What the year field is waiting for: four digits.
    return say("AAAA");
}

QString colourName(const QString &id, const QString &owner)
{
    const QHash<QString, QString> names{
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"emeraude"_s, say("Émeraude")}, {u"sapin"_s, say("Sapin")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"sauge"_s, say("Sauge")},       {u"olive"_s, say("Olive")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"ocre"_s, say("Ocre")},         {u"ambre"_s, say("Ambre")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"corail"_s, say("Corail")},     {u"framboise"_s, say("Framboise")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"rose"_s, say("Rose")},         {u"prune"_s, say("Prune")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"violet"_s, say("Violet")},     {u"indigo"_s, say("Indigo")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"bleu"_s, say("Bleu")},         {u"azur"_s, say("Azur")},
        //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
        {u"ardoise"_s, say("Ardoise")},   {u"terre"_s, say("Terre")}};
    const QString name = names.value(id, id);
    //: Words::colourName() — A swatch, for whoever reads the screen aloud: its palette name from the id `Theme` keeps (`emeraude` → « Émeraude »), and the profile that wears it when it is taken.
    return owner.isEmpty() ? name : say("%1, déjà prise par %2").arg(name, owner);
}

QString profilesTab()
{
    //: Words::profilesTab() — Tab of the settings screen.
    return say("Profils");
}

QString whatEachMayDo()
{
    //: Words::whatEachMayDo() — Heading of the rights summary.
    return say("Ce que chacun peut faire");
}

QString devicesTab()
{
    //: Words::devicesTab() — Tab.
    return say("Appareils");
}

QString aboutTab()
{
    //: Words::aboutTab() — Tab.
    return say("À propos");
}

QString atOpening()
{
    //: Words::atOpening() — Heading of what the application opens on.
    return say("À l’ouverture");
}

QString opensOnThisComputer()
{
    //: Words::opensOnThisComputer() — Lead-in of the choice that follows it.
    return say("Sur cet ordinateur, Leaf s’ouvre sur");
}

QString askWhoReads()
{
    //: Words::askWhoReads() — The choice that makes « Qui lit ? » come first.
    return say("Demander qui lit");
}

QString otherDevices()
{
    //: Words::otherDevices() — Heading of the list of the other devices.
    return say("Les autres appareils");
}

QString deviceSeen(qint64 milliseconds)
{
    const QString when = moment(milliseconds);
    //: Words::deviceSeen() — « Vu le 19 octobre 2026, 14:32 »: when that device last asked the server, to the minute. Absolute, as `moment` — a device left on a shelf for a month is told by its date. Empty until the server has heard from it.
    return when.isEmpty() ? QString() : say("Vu le %1").arg(when);
}

QString opensOn(const QString &name)
{
    //: Words::opensOn() — What one of them opens on.
    return say("S’ouvre sur %1").arg(name);
}

QString removeDevice()
{
    //: Words::removeDevice() — Unlinks it.
    return say("Retirer cet appareil");
}

QString seriesForYou(int count)
{
    //: Words::seriesForYou() — How many series a profile may read, in the list of profiles: « 120 séries pour vous ». %n is the number.
    return say("%n série(s) pour vous", nullptr, count);
}

QString shortcuts()
{
    //: Words::shortcuts() — Heading of the shortcuts list.
    return say("Raccourcis clavier");
}

QString thisClient()
{
    //: Words::thisClient() — About: the application.
    return say("Ce client");
}

QString serverHeading()
{
    //: Words::serverHeading() — About: the server. `theServer` is the reader's name for it, in a sentence about whether it answers.
    return say("Le serveur");
}

QString profileLine(Api::Kind kind, std::optional<int> maxAge, const QStringList &marks)
{
    using enum Api::Kind;
    QStringList parts;
    switch (kind) {
    case Principal:
        parts << principalKind();
        break;
    case Reader:
        parts << readerKind();
        break;
    case Restricted:
    case Other:
        parts << restrictedKind();
        if (kind == Restricted && maxAge.has_value())
            parts << seriesUpToYears(*maxAge);
        break;
    }
    for (const QString &mark : marks) {
        if (!mark.isEmpty())
            parts << mark;
    }
    return parts.join(u" · "_s);
}

QString managedByPrincipal(const QString &principal)
{
    //: Words::managedByPrincipal() — The reader's Profils tab, under their own row: who manages the rest, by name.
    return say("Gérer les autres profils et leurs droits : c’est le rôle du profil principal, %1.").arg(principal);
}

QString onlyReads(const QString &name)
{
    //: Words::onlyReads() — « Ce que chacun peut faire », in place of the boxes, for a restricted profile.
    return say("Le profil de %1, restreint, ne fait que lire, quoi qu’il arrive.").arg(name);
}

QString rightsExplained()
{
    //: Words::rightsExplained() — Under the boxes: what « Modifier » covers, and what a new profile starts with.
    return say("Modifier, c’est changer les informations d’une série ou d’un tome. Vous, profil principal, pouvez tout faire ; un nouveau profil ne fait que lire tant que rien n’est coché.");
}

QString devicesExplained()
{
    //: Words::devicesExplained() — Under the other devices: what removing one does, and who decides what a device opens on.
    return say("Retirer un appareil coupe sa clé tout de suite : une tablette perdue ne lit plus rien. Chacun peut faire retenir son propre profil depuis « Qui lit ? » ; qu’un appareil s’ouvre sur un profil restreint, vous seul le décidez, ici.");
}

QString eraseExplained()
{
    //: Words::eraseExplained() — Under the list of profiles: what deleting one costs, said before anyone reaches the bin.
    return say("Supprimer un profil efface ses lectures en cours et ses préférences ; les appareils qui le retenaient demanderont qui lit.");
}

QString asksWhoReadsThere()
{
    //: Words::asksWhoReadsThere() — Another device that keeps no profile: it asks who reads when it opens.
    return say("Demande qui lit à l’ouverture");
}

QString chooseItsProfile()
{
    //: Words::chooseItsProfile() — The pencil beside another device: it chooses the profile that device keeps.
    return say("Choisir son profil");
}

QString removeDeviceQuestion(const QString &name)
{
    //: Words::removeDeviceQuestion() — The confirmation before a device is removed, and what it costs.
    return say("Retirer %1 ?").arg(name);
}

QString removeDeviceConsequence()
{
    //: Words::removeDeviceConsequence()
    return say("Sa clé cesse de fonctionner tout de suite. Pour qu’il lise de nouveau, il faudra le relier.");
}

QString appShortcut(AppShortcut which)
{
    using enum AppShortcut;
    switch (which) {
    case Search:
        //: Words::appShortcut()
        return say("Chercher");
    case Back:
        //: Words::appShortcut()
        return say("Revenir en arrière");
    case Move:
        //: Words::appShortcut()
        return say("Aller d’un élément à l’autre");
    case Activate:
        //: Words::appShortcut()
        return say("Ouvrir, activer");
    case SeriesMenu:
        //: Words::appShortcut()
        return say("Le menu d’une série");
    case ReaderKeys:
        //: Words::appShortcut()
        return say("Les raccourcis du lecteur, quand un tome est ouvert");
    }
    return {};
}

QString appShortcutsScope()
{
    //: Words::appShortcutsScope() — Above that list: where its keys hold. Not in the reader, whose keys are others — Space and the arrows turn pages there — and whose own list is the last line of this one.
    return say("Ces touches valent partout, sauf dans le lecteur, qui a les siennes.");
}

QString aboutFact(AboutFact which)
{
    using enum AboutFact;
    switch (which) {
    case Version:
        //: Words::aboutFact()
        return say("Version de Leaf");
    case Device:
        //: Words::aboutFact()
        return say("Cet appareil");
    case Qt:
        //: Words::aboutFact()
        return say("Qt, la bibliothèque graphique");
    case System:
        //: Words::aboutFact()
        return say("Système");
    case State:
        //: Words::aboutFact()
        return say("État");
    case Access:
        //: Words::aboutFact()
        return say("Accès");
    case Api:
        //: Words::aboutFact()
        return say("Version de l’API");
    case Format:
        //: Words::aboutFact()
        return say("Version du format");
    case ServerVersion:
        //: Words::aboutFact()
        return say("Version du serveur");
    case Update:
        //: Words::aboutFact()
        return say("Mise à jour");
    }
    return {};
}

QString libraryAccess(bool closed)
{
    // « Accès » is masculine: fermé, ouvert — the lines beside it are not about the library.
    //: Words::libraryAccess() — « Fermé : il faut une clé » / « Ouvert, sur cet ordinateur seulement ».
    return closed ? say("Fermé : il faut une clé")
                  //: Words::libraryAccess() — « Fermé : il faut une clé » / « Ouvert, sur cet ordinateur seulement ».
                  : say("Ouvert, sur cet ordinateur seulement");
}

QString apiExplained()
{
    //: Words::apiExplained() — Under the server's card: what the two numbers are, since neither says so on its own.
    return say("L’API est la langue que parlent le client et le serveur : s’ils n’ont pas la même, ils ne se comprennent pas. Le format est celui des fichiers de la bibliothèque, lus par le serveur.");
}

QString updateAvailable(const QString &version)
{
    //: Words::updateAvailable() — In Settings › About: a later release of Leaf exists. %1 is its version, « 1.1.0 ».
    return say("Leaf %1 est sortie").arg(version);
}

QString updateArrives(bool flatpak)
{
    return flatpak
               //: Words::updateArrives() — Under the application's notice, installed with Flatpak.
               ? say("Elle arrivera avec les mises à jour de Flatpak.")
               //: Words::updateArrives() — Under the application's notice, installed by the system's packages.
               : say("Elle arrivera avec les mises à jour du système.");
}

QString updateFoundDetail(bool windows, bool flatpak)
{
    if (!windows)
        return updateArrives(flatpak);
    //: Words::updateFoundDetail() — Under « Leaf 1.1.0 est sortie » on Windows: where the installer is.
    return say("Elle s’installe depuis Réglages › À propos.");
}

QString serverBehind()
{
    //: Words::serverBehind() — Headline of the bubble said when the server is an older release than this application.
    return say("Le serveur doit être mis à jour");
}

QString serverBehindDetail(const QString &server, const QString &application)
{
    //: Words::serverBehindDetail() — Under the headline: %1 is the server's release, %2 this application's, « 1.1.0 ».
    return say("Il est en %1 et cette application en %2 : ce qu’un autre appareil change n’arrivera pas toujours ici.").arg(server, application);
}

QString serverBehindLine(const QString &application)
{
    //: Words::serverBehindLine() — In Settings › About, on the server's card: it is older than this application (%1, « 1.1.0 »).
    return say("À mettre à jour : cette application est en %1").arg(application);
}

QString checkUpdatesLabel()
{
    //: Words::checkUpdatesLabel() — The switch in Settings › About that lets the application look for a later release.
    return say("Chercher les nouvelles versions");
}

QString checkUpdatesDetail()
{
    //: Words::checkUpdatesDetail() — Under that switch: what is asked of GitHub, and what is not sent.
    return say("Une fois par lancement, Leaf demande à GitHub quelle est la dernière version. Rien sur vous ni sur votre bibliothèque n’est envoyé.");
}

QString serverUpdateHow()
{
    //: Words::serverUpdateHow() — Under the server's notice: how to update it, on the machine it runs on.
    return say("À installer sur la machine du serveur : par les mises à jour du système, par « docker compose pull », ou avec le nouvel installeur sous Windows.");
}

QString installUpdate()
{
    //: Words::installUpdate() — The Windows button that downloads and installs the later release.
    return say("Installer la mise à jour");
}

QString updateFailed(const QString &why)
{
    //: Words::updateFailed() — %1 is the network's own words for what failed, or a file's path.
    return say("La mise à jour n’a pas pu être téléchargée — %1").arg(why);
}

QString updateUnverified()
{
    //: Words::updateUnverified() — The downloaded installer is not the one the release lists: nothing was run.
    return say("Le fichier téléchargé n’est pas celui de la publication : rien n’a été installé.");
}

// ——— Les doutes d'une fiche d'import ————————————————————————————————————————————

QString sameNumberTwice(double number_)
{
    //: Words::sameNumberTwice() — A doubt on a file of the import: another file of the same series has the same number. %1 is that number.
    return say("Un autre fichier porte aussi le numéro %1").arg(number(number_));
}

QString orderRefused(const QString &order, int step, Orders::Refusal why, const QString &target)
{
    using enum Orders::Refusal;
    QString because;
    switch (why) {
    case NamesNothing:
        //: Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order's declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …
        because = say("« %1 » n’est pas un ordre de cet univers").arg(target);
        break;
    case CarriesMore:
        //: Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order's declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …
        because = say("une inclusion ne porte rien d’autre : ni œuvre, ni unité, ni édition, ni plage");
        break;
    case ClosesLoop:
        //: Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order's declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …
        because = say("inclure « %1 » ramène à cet ordre").arg(target);
        break;
    }
    //: Words::orderRefused() — « Ordre « tout », étape 2 : « nowhere » n’est pas un ordre de cet univers » — an inclusion the announcement would refuse, by the order's declared id and the step counted from 1 as a reader counts. `target` is what was named, or the order …
    return say("Ordre « %1 », étape %2 : %3").arg(order).arg(step).arg(because);
}

QString ordersPastTheCeiling()
{
    //: Words::ordersPastTheCeiling() — « Cet univers a plus d’ordres, ou d’étapes, que le serveur n’en lit : le reste est laissé de côté » — under the orders of a universe past the ceilings. A doubt, not a refusal.
    return say("Cet univers a plus d’ordres, ou d’étapes, que le serveur n’en lit : le reste est laissé de côté");
}

QString orderLine(int works, int flat, int copied, bool includes)
{
    //: Words::orderLine() — « 5 séries · 7 étapes, dont 3 recopiées » — the line under an order. `flat` is what it reads once its inclusions are read in place; `copied` is the steps that are not its own to write: read from an included order when it `includes` one (« …
    QString line = say("%n série(s)", nullptr, works) + u" · "_s +
                   //: Words::orderLine() — « 5 séries · 7 étapes, dont 3 recopiées » — the line under an order. `flat` is what it reads once its inclusions are read in place; `copied` is the steps that are not its own to write: read from an included order when it `includes` one (« …
                   say("%n étape(s)", nullptr, flat);
    if (copied > 0) {
        //: Words::orderLine() — The end of the line under an order, when some of its steps are not its own to write: « …, dont 3 incluses » when the order includes another one, « …, dont 3 recopiées » when it copies the steps of one. %n is how many steps.
        line += u", "_s
                + (includes ? say("dont %n incluse(s)", nullptr, copied)
                            //: Words::orderLine() — The same when the steps are copied from an order of the same universe rather than included: « dont 3 recopiées ». %n is how many steps.
                            : say("dont %n recopiée(s)", nullptr, copied));
    }
    return line;
}

QString archiveUnreadable(const QString &why)
{
    // The archive's own sentence first, since it names the cause; then what it costs, which
    // is the « plus faible » the checking step promises to say.
    //: Words::archiveUnreadable() — Over the sheet of an archive that did not open: `why` is the archive's own trouble, and what follows is what it costs — a number from the name, and nothing else.
    const QString cost = say("Son numéro est tiré de son nom, et rien d’autre n’a pu y être lu.");
    return why.isEmpty() ? cost : why + u' ' + cost;
}

QString comicInfoUnreadable()
{
    //: Words::comicInfoUnreadable() — Beside a volume whose ComicInfo.xml could not be read: it stays in the archive, since nothing is removed that was not read.
    return say("Le ComicInfo.xml de cette archive est illisible : il y reste, et rien n’en est repris.");
}

QString oneShotUnreadable()
{
    //: Words::oneShotUnreadable() — Beside an archive whose `oneshot.json` is not a JSON object, or could not be read: it stays in the archive, and the archive is read as the server will read it — not a book.
    return say("Le oneshot.json de cette archive est illisible : il y reste, et elle n’est pas lue comme un livre seul.");
}

QString sidecarUnreadable(const QString &name)
{
    //: Words::sidecarUnreadable() — A metadata file next to an archive holds something other than a JSON object. %1 is the file's name, between quotation marks.
    return say("Le fichier « %1 » n’est pas un objet JSON : il ne peut être ni lu ni complété.")
        .arg(name);
}

} // namespace Words

namespace Words {

// ——— The checking frame —————————————————————————————————————————————————————————————

namespace {

/// Where the values came from, as the line under the title ends. `nothing` differs: once the
/// roles are read from the shape, the line says what is absent by its two names.
QString sourceNamed(Source source, const QString &nothing)
{
    using enum Source;
    switch (source) {
    case Leaf:
        return u"JSON Leaf"_s;
    case ComicInfo:
        return u"ComicInfo.xml"_s;
    case Nothing:
        return nothing;
    case Several:
        //: Words::sourceNamed() — Where the values of an import line came from when several sources said them: the end of the line under the title. The two named sources, « JSON Leaf » and « ComicInfo.xml », are formats and keep their names.
        return say("plusieurs sources");
    }
    return {};
}

} // namespace

QString apportSummary(int universes, int series, int files, Source source)
{
    QStringList parts;
    // Universes are rare, so an absent one says nothing rather than « 0 univers ».
    if (universes > 0)
        //: Words::apportSummary() — « 1 univers · 2 séries · 42 fichiers · JSON Leaf ». No universe is not « 0 univers ».
        parts << say("%n univers", nullptr, universes);
    //: Words::apportSummary() — « 1 univers · 2 séries · 42 fichiers · JSON Leaf ». No universe is not « 0 univers ».
    parts << say("%n série(s)", nullptr, series) << say("%n fichier(s)", nullptr, files);
    //: Words::apportSummary() — The end of the line under the title of a drop, when no source said anything about it: « 3 séries · 40 fichiers · aucune information ».
    parts << sourceNamed(source, say("aucune information"));
    return parts.join(u" · "_s);
}

QString missing()
{
    //: Words::missing() — « Manquant » — what a required field nobody gave reads, and a line lacking several.
    return say("Manquant");
}

QString fieldLabel(const QString &key, Manifest::Level level, Entries entries)
{
    // The same two words on every level and every screen: a series' « Auteurs » beside its
    // volumes' « Scénario » read as two different things for one field.
    Q_UNUSED(level)
    const QHash<QString, QString> Labels{
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"authors"_s, say("Scénario")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"name"_s, say("Nom")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"title"_s, say("Titre")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"artists"_s, say("Dessin")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"genres"_s, say("Genres")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"tags"_s, say("Étiquettes")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"publisher"_s, say("Éditeur")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"language"_s, say("Langue")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"readingDirection"_s, say("Sens de lecture")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"status"_s, say("Statut")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"volumeCount"_s, say("Tomes prévus")},
        // The kind of work — manga, BD, webtoon… — which is what decides whether a series is
        // asked which way it is read.
        {u"medium"_s, say("Type")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"number"_s, say("Numéro")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"publishedOn"_s, say("Parution")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"isbn"_s, say("ISBN")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"summary"_s, say("Résumé")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"chapters"_s, say("Chapitres")},
        //: Words::fieldLabel() — « Titre », « Sens de lecture », « Tomes prévus » — a sheet's field by its JSON key, on the sheet of a `level`: the authors of a volume or a book are its « Scénario » (the drawing is the « Dessin » beside it), and those of a series are the …
        {u"chapterLabel"_s, say("Nom des chapitres")},
    };
    // The same `volumeCount` in the file whatever the series holds: a webtoon says how many
    // chapters it will run to in the field the format has for it, and only the word changes.
    if (key == u"volumeCount"_s && entries == Entries::Chapters)
        //: Words::fieldLabel() — The label of the announced count on a series that holds chapters and no volume: « Chapitres prévus ». The same field as « Tomes prévus ».
        return say("Chapitres prévus");
    return Labels.value(key, key);
}

QString yes()
{
    //: Words::yes() — « oui » — a yes-or-no value of a declaration, said in the middle of a line, in lower case.
    return say("oui");
}

QString no()
{
    //: Words::no() — « non » — a yes-or-no value of a declaration, said in the middle of a line, in lower case.
    return say("non");
}

QString notFilledIn()
{
    //: Words::notFilledIn() — « Non renseigné » — what an empty field shows inside itself, so that a value nobody said is never a blank box that looks like one still loading.
    return say("Non renseigné");
}

QString reviewFilter(Reviewed which)
{
    using enum Reviewed;
    switch (which) {
    case All:
        //: Words::reviewFilter()
        return say("Tout");
    case ToReview:
        //: Words::reviewFilter()
        return say("À revoir");
    case Ready:
        //: Words::reviewFilter()
        return say("Prêtes");
    case Identical:
        //: Words::reviewFilter()
        return say("Identiques");
    }
    return {};
}

QString reviewGroup(Reviewed which, int count)
{
    return u"%1 · %2"_s.arg(reviewFilter(which)).arg(count);
}

QString identicalGroup(int count, qint64 bytes)
{
    // « non renvoyés » agrees with the bytes and not with the count, so it reads the same over
    // one file as over twelve.
    //: Words::identicalGroup() — « Identiques · 12 · 1,2 Gio non renvoyés » — the folded group says how many and what they spare, which is what tells a quick import from one that skipped something.
    return say("%1 · %2 non renvoyés").arg(reviewGroup(Reviewed::Identical, count), size(bytes));
}

QString showIt()
{
    //: Words::showIt()
    return say("Afficher");
}

QString hideIt()
{
    //: Words::hideIt()
    return say("Masquer");
}

QString searchTheDrop()
{
    //: Words::searchTheDrop() — « Chercher une série, un auteur… » — what the search over the frame's list looks in.
    return say("Chercher une série, un auteur…");
}

QString identicalSpared(int count, qint64 bytes)
{
    // « non renvoyés » agrees with the bytes, as on the folded group.
    //: Words::identicalSpared() — « 3 identiques : 340 Mio non renvoyés » — what the folded group of identical items spares the upload. %n is how many items, %1 their size.
    return say("%n identique(s) : %1 non renvoyés", nullptr, count).arg(size(bytes));
}

QString forTicked(int count)
{
    //: Words::forTicked() — The ticks of the frame's list, and what is applied to the series ticked. « cochée » agrees with the count; « Tout » ticks the lines shown, or unticks them all.
    return count == 1 ? say("Pour la série cochée") : say("Pour les %1 cochées").arg(count);
}

QString applyToTicked(int count)
{
    //: Words::applyToTicked()
    return count == 1 ? say("Appliquer à la série") : say("Appliquer aux %1").arg(count);
}

QString leaveUnchanged()
{
    //: Words::leaveUnchanged()
    return say("Ne pas changer");
}

QString groupedActions()
{
    //: Words::groupedActions()
    return say("actions groupées");
}

QString groupedNote()
{
    //: Words::groupedNote()
    return say("Une valeur choisie ici est écrite dans chacune des séries cochées. Les noms et les numéros se règlent une série à la fois : ils ne se copient pas.");
}

QString tickAll()
{
    //: Words::tickAll()
    return say("Tout");
}

QString reviewNext()
{
    //: Words::reviewNext() — « Revoir la suivante » — to the next series that still asks something, in the tree's order.
    return say("Prochain point à vérifier");
}

QString tickedCount(int count)
{
    if (count == 0)
        //: Words::tickedCount() — « 4 séries cochées » — what a tick box says aloud, the number it leaves ticked.
        return say("Aucune série cochée");
    //: Words::tickedCount() — « 3 séries cochées » — how many series are ticked in the checking frame. %n is the number.
    return say("%n série(s) cochée(s)", nullptr, count);
}

QString groupedOutcome(int changed, int alreadyThere, int refused)
{
    QStringList said{changed == 0
                         //: Words::groupedOutcome() — What applying did: how many series changed, how many already held every value given, and how many could no longer be corrected — each said only when there is one.
                         ? say("Aucune série changée")
                         : say("%n série(s) changée(s)", nullptr, changed)};
    if (alreadyThere > 0)
        //: Words::groupedOutcome() — A part of the sentence that says what a grouped edit did: « 2 qui portaient déjà ces valeurs ». French agrees the verb, so one is its own sentence. %n is how many series.
        said << (alreadyThere >= 2 ? say("%n qui portaient déjà ces valeurs", nullptr, alreadyThere)
                                   //: Words::groupedOutcome() — The same for a single series: « 1 qui portait déjà ces valeurs ». %n is 1.
                                   : say("%n qui portait déjà ces valeurs", nullptr, alreadyThere));
    if (refused > 0)
        //: Words::groupedOutcome() — A part of the sentence that says what a grouped edit did: « 2 qui ne peuvent plus être corrigées » — series the server refuses to change any more. French agrees the verb, so one is its own sentence. %n is how many series.
        said << (refused >= 2 ? say("%n qui ne peuvent plus être corrigées", nullptr, refused)
                              //: Words::groupedOutcome() — The same for a single series: « 1 qui ne peut plus être corrigée ». %n is 1.
                              : say("%n qui ne peut plus être corrigée", nullptr, refused));
    return said.join(u", "_s) + u'.';
}

QString failedChip()
{
    //: Words::failedChip() — « Échec » — the chip of a card refused, on its line, in place of how its values were said: a card that will never go has no values worth weighing.
    return say("Échec");
}

QString editInformation()
{
    //: Words::editInformation() — Opens the window that corrects what the library holds of the volume or series aimed at.
    return say("Modifier les informations…");
}

QString removeIt()
{
    //: Words::removeIt() — « Retirer » — what takes a refused card out of the queue, from its sheet.
    return say("Retirer");
}

QString apport()
{
    //: Words::apport() — The tree's caption and its two nodes that are no folder: the whole drop, and the series dropped outside any universe.
    return say("Apport");
}

QString wholeApport()
{
    //: Words::wholeApport()
    return say("Tout l’apport");
}

QString withoutUniverse()
{
    //: Words::withoutUniverse()
    return say("Sans univers");
}

QString seriesOfTheUniverse()
{
    //: Words::seriesOfTheUniverse() — Over the list: « Séries de l’univers », « Tomes de Blue Period ».
    return say("Séries de l’univers");
}

QString volumesOf(const QString &name, Entries kind)
{
    if (kind == Entries::Chapters)
        //: The heading over the list of one series' chapters, « Chapitres de Blue Period » (« d’ » before a vowel). %1 is the series' name.
        return elides(name) ? say("Chapitres d’%1").arg(name) : say("Chapitres de %1").arg(name);
    if (kind == Entries::Mixed)
        //: The heading over the list of one series' volumes and chapters, « Éléments de Blue Period » (« d’ » before a vowel). %1 is the series' name.
        return elides(name) ? say("Éléments d’%1").arg(name) : say("Éléments de %1").arg(name);
    //: The heading over the list of one series' volumes, « Tomes de Blue Period ». %1 is the
    //: series' name. French writes « d’ » before a vowel and « de » before the rest, so the
    //: source has both; a language that does not elide gives them the same translation.
    if (elides(name))
        //: Words::volumesOf()
        return say("Tomes d’%1").arg(name);
    //: The same heading before a name that does not open on a vowel: « Tomes de Blue Period ».
    return say("Tomes de %1").arg(name);
}

QString comicInfoConverted(int files)
{
    //: Words::comicInfoConverted() — Under the tree, when ComicInfo.xml will be converted: how many of the files that travel carry one, and what becomes of it.
    return files >= 2 ? say("Les %1 nouveaux fichiers ont un ComicInfo.xml : il sera converti en entry.json, puis retiré.").arg(files)
                                   //: Words::comicInfoConverted() — Under the tree, when ComicInfo.xml will be converted: how many of the files that travel carry one, and what becomes of it.
                      : say("Le nouveau fichier a un ComicInfo.xml : il sera converti en entry.json, puis retiré.");
}

QString everythingSaid()
{
    //: Words::everythingSaid() — Under the tree, when every value of the drop is said already.
    return say("Univers, séries, éditions et tomes disent déjà ce qu’ils sont.");
}

QString alreadyHeld(const QString &name, int held, int whole)
{
    //: Words::alreadyHeld() — « Blue Period existe déjà : 12 tomes sur 14 » — over the list of a series of which the library already holds some files.
    return say("%1 existe déjà : %n tome(s) sur %2", nullptr, held).arg(name).arg(whole);
}

QString sheetSubtitle(Manifest::Level level, const QString &from, bool guessedFromName)
{
    // The participle agrees with the level: a series and an edition are feminine, the rest
    // are not — « Série · lue », « Tome · lu ».
    const bool feminine = level == Manifest::Level::Work || level == Manifest::Level::Edition;
    QString how;
    if (from.isEmpty())
        //: Words::sheetSubtitle() — Under a sheet's title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.
        how = say("rien n’est dit");
    else if (guessedFromName)
        //: Words::sheetSubtitle() — Under a sheet's title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.
        how = (feminine ? say("devinée d’après son nom") : say("deviné d’après son nom"));
    else
        //: Words::sheetSubtitle() — Under a sheet's title: its level, and where most of its values came from — « Série · lue dans ComicInfo.xml », « Tome · deviné d’après son nom », « Édition · rien n’est dit » when `from` is empty. The participle agrees with the level.
        how = (feminine ? say("lue dans %1") : say("lu dans %1")).arg(from);
    return u"%1 · %2"_s.arg(levelTitle(level), how);
}

QString readingDirectionUnsaid()
{
    //: Words::readingDirectionUnsaid() — The sentence on a sheet whose reading direction nobody said. It blocks, because a series read the wrong way round is not noticed until page forty.
    return say("Le sens de lecture n’est dit nulle part. Il faut le choisir : une série lue à l’envers ne se remarque pas.");
}

QString creditLacking(int volumes_, Entries kind)
{
    QString held = volumes(volumes_, std::nullopt);
    if (kind == Entries::Chapters)
        held = counted(volumes_, Noun::Chapter);
    else if (kind == Entries::Mixed)
        held = counted(volumes_, Noun::Item);
    //: Words::creditLacking() — « Aucun auteur ni dessinateur pour 41 tomes » — on a series some of whose volumes name nobody, neither a writer nor a drawer, neither they nor the series: one of the two is enough, and a name typed here releases them all. %1 is how many, with their word.
    return say("Aucun auteur ni dessinateur pour %1").arg(held);
}

QString notANumber(const QString &typed, bool whole)
{
    //: Words::notANumber() — Under a number field, when what was typed does not read as a number (`whole`: as a whole number). Quoted, so that what was typed is seen as typed.
    return (whole ? say("« %1 » ne se lit pas comme un nombre entier.")
                  //: Words::notANumber() — Under a number field, when what was typed does not read as a number (`whole`: as a whole number). Quoted, so that what was typed is seen as typed.
                  : say("« %1 » ne se lit pas comme un nombre."))
        .arg(typed);
}

QString notAChoice(const QString &typed)
{
    //: Words::notAChoice() — Under a field with a choice (the reading direction, the status), when what was given is none of its values.
    return say("« %1 » n’est pas une des valeurs proposées.").arg(typed);
}

QString lackingValues(int missing_)
{
    if (missing_ <= 0)
        //: Words::lackingValues() — Its first half alone — « Rien ne manque », « 2 valeurs manquent encore » — for the footer that has something else to say after it.
        return say("Rien ne manque");
    //: Words::lackingValues() — Its first half alone — « Rien ne manque », « 2 valeurs manquent encore » — for the footer that has something else to say after it.
    return missing_ == 1 ? say("1 valeur manque encore")
                         //: Words::lackingValues() — Its first half alone — « Rien ne manque », « 2 valeurs manquent encore » — for the footer that has something else to say after it.
                         : say("%1 valeurs manquent encore").arg(missing_);
}

QString reviewFooter(int missing_, int rewritten)
{
    const QString lacking = lackingValues(missing_);
    //: Words::reviewFooter() — The footer: what still stops the step, and how many archives the server will rewrite.
    QString rewriting = say("aucune archive réécrite");
    if (rewritten > 0)
        //: Words::reviewFooter() — The footer: what still stops the step, and how many archives the server will rewrite.
        rewriting = rewritten == 1 ? say("1 archive sera réécrite")
                                   //: Words::reviewFooter() — The footer: what still stops the step, and how many archives the server will rewrite.
                                   : say("%1 archives seront réécrites").arg(rewritten);
    return u"%1 · %2"_s.arg(lacking, rewriting);
}

QString importVolumes(int count)
{
    if (count <= 0)
        //: Words::importVolumes() — « Importer 2 tomes » — the button, counting what will travel. « Importer » alone when no volume travels and something still will be written: a declaration that changed.
        return say("Importer");
    //: Words::importVolumes() — « Importer 2 tomes » — the button, counting what will travel. « Importer » alone when no volume travels and something still will be written: a declaration that changed.
    return say("Importer %n tome(s)", nullptr, count);
}

QString nothingToImport()
{
    //: Words::nothingToImport() — « Rien à importer » — the same button when everything dropped is already there.
    return say("Rien à importer");
}

QString fileTitle(Manifest::Level level, std::optional<double> number_, const QString &fileName)
{
    if (!number_.has_value())
        return fileName;
    return entry(level == Manifest::Level::Chapter ? Api::UpNext::Kind::Chapter
                                                   : Api::UpNext::Kind::Volume,
                 *number_, false);
}

QString importStep(int step)
{
    switch (step) {
    case 1:
        //: Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.
        return say("Choisir");
    case 2:
        //: Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.
        return say("Vérifier");
    case 3:
        //: Words::importStep() — « Choisir », « Vérifier », « Appliquer » — the three numbered steps over the window, from 1.
        return say("Envoyer");
    default:
        return {};
    }
}

QString moveVolume()
{
    //: Words::moveVolume() — The grip of a volume in the list, for a reader who cannot see it: dragging changes its number.
    return say("Déplacer le tome");
}

QString closeIt()
{
    //: Words::closeIt() — « Fermer » — the frame's button when there is nothing left to import.
    return say("Fermer");
}

// ——— What the shape of a folder suggests ————————————————————————————————————————————

namespace {

/// « deux », « trois » — a small count inside a sentence is written out, and a large one is
/// not: « Une série, quarante-deux éditions » reads worse than « 42 éditions ».
QString spelled(int count, bool feminine)
{
    // Said at the call and kept nowhere: a table of them built once would keep the words of
    // the language that was chosen when it was first needed.
    //: A small number written out in words inside a sentence: « zéro ». Said before « univers » or « séries » in the sentence that names a shelf or a series from its shape.
    switch (count) {
    //: A small number written out in words inside a sentence: « zéro ».
    case 0: return say("zéro");
    //: The number one, written out, before a masculine noun: « un univers ». French writes it « un » before « univers » and « une » before « série ».
    case 1: return feminine ? say("une") : say("un");
    //: A small number written out in words inside a sentence: « deux ».
    case 2: return say("deux");
    //: A small number written out in words inside a sentence: « trois ».
    case 3: return say("trois");
    //: A small number written out in words inside a sentence: « quatre ».
    case 4: return say("quatre");
    //: A small number written out in words inside a sentence: « cinq ».
    case 5: return say("cinq");
    //: A small number written out in words inside a sentence: « six ».
    case 6: return say("six");
    //: A small number written out in words inside a sentence: « sept ».
    case 7: return say("sept");
    //: A small number written out in words inside a sentence: « huit ».
    case 8: return say("huit");
    //: A small number written out in words inside a sentence: « neuf ».
    case 9: return say("neuf");
    //: A small number written out in words inside a sentence: « dix ».
    case 10: return say("dix");
    default: return QString::number(count);
    }
}

/// « Elfes et Mages », « A, B, C et 2 autres » — names in a sentence, a few of them at most:
/// a shelf of nine series listed in full is a clue nobody reads to its end.
QString listed(const QStringList &names, qsizetype most)
{
    if (names.size() <= 1)
        return names.value(0);
    if (names.size() <= most) {
        //: A list of two names in a sentence: « Elfes et Mages ». %1 and %2 are the names.
        if (names.size() == 2)
            return say("%1 et %2").arg(names.first(), names.last());
        //: A list of three names in a sentence: « Elfes, Mages et Nains ». %1, %2 and %3 are the names.
        if (names.size() == 3)
            return say("%1, %2 et %3").arg(names.at(0), names.at(1), names.at(2));
        //: A list of four names or more in a sentence: « Elfes, Mages, Nains et Orques ». %1 is the names but the last, already separated by commas; %2 is the last.
        return say("%1 et %2").arg(names.first(names.size() - 1).join(u", "_s), names.last());
    }
    //: A list cut after its first names, in a sentence: « Elfes, Mages, Nains et 2 autres ». %1 is the names shown, already separated by commas; %n is how many were left out.
    return say("%1 et %n autre(s)", nullptr, int(names.size() - most))
        .arg(names.first(most).join(u", "_s));
}

} // namespace

QString role(Shape::Role role)
{
    using enum Shape::Role;

    switch (role) {
    case Shelf:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Étagère");
    case Universe:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Univers");
    case Work:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Série");
    case Edition:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Édition");
    case Volume:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Tome");
    case Book:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Livre");
    case Unread:
        //: Words::role() — « Étagère », « Univers », « Série », « Édition », « Tome », « Livre », « Non lu » — the label on a role's chip, so it begins with its capital.
        return say("Non lu", "folder role");
    }
    return {};
}

QString confidence(Shape::Confidence confidence)
{
    using enum Shape::Confidence;
    switch (confidence) {
    case Certain:
        return {};
    case Likely:
        //: Words::confidence() — « probable », « à confirmer » — and nothing for a certain role, which asks nothing: a folder holding archives is a series whatever it is called, and saying « certain » beside every one would teach somebody to stop reading the word.
        return say("probable");
    case ToConfirm:
        //: Words::confidence() — « probable », « à confirmer » — and nothing for a certain role, which asks nothing: a folder holding archives is a series whatever it is called, and saying « certain » beside every one would teach somebody to stop reading the word.
        return say("à confirmer");
    }
    return {};
}

QString readingSummary(int universes, int works, int editions, qint64 volumes)
{
    QStringList said;
    if (universes > 0)
        //: Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
        said << say("%n univers", nullptr, universes);
    if (works > 0)
        //: Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
        said << say("%n série(s)", nullptr, works);
    if (editions > 0)
        //: Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
        said << say("%n édition(s)", nullptr, editions);
    if (volumes > 0)
        //: Words::readingSummary() — « 1 série · 2 éditions · 84 tomes » — what a reading makes of the drop, in the order of `Shape::Reading`. A count of zero drops out with its separator. The space before « · » does not break.
        said << say("%n tome(s)", nullptr, int(volumes));
    return said.join(QString(Nbsp) + u"· "_s);
}

QString readingName(Shape::Role root, int universes, int works, int editions)
{
    using enum Shape::Role;
    switch (root) {
    case Work:
        //: Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.
        return editions <= 1 ? say("Une série, une seule édition")
                             //: Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.
                             : say("Une série, %1 éditions").arg(spelled(editions, true));
    case Universe:
        //: Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.
        return works <= 1 ? say("Un univers, une seule série")
                          //: Words::readingName() — « Une série, deux éditions », « Un univers, deux séries » — a reading by the role it gives its folder and what that folder then holds. Spelled out to ten, as French writes a small count in a sentence.
                          : say("Un univers, %1 séries").arg(spelled(works, true));
    case Shelf: {
        //: Words::readingName() — What a shelf holds, spelled out: « deux univers ». %1 is the number written in words. « univers » does not change in the plural.
        const QString held = universes > 0 ? say("%1 univers").arg(spelled(universes, false))
                                           : QString();
        //: Words::readingName() — What a shelf holds, spelled out: « une série », « trois séries ». %1 is the number written in words; the number of series decides the plural.
        const QString kept = works > 0 ? say("%1 série(s)", nullptr, works).arg(spelled(works, true))
                                       : QString();
        if (!held.isEmpty() && !kept.isEmpty())
            //: Words::readingName() — A shelf that holds universes and series: « Une étagère, deux univers et trois séries ». %1 is the universes, %2 the series.
            return say("Une étagère, %1 et %2").arg(held, kept);
        if (!held.isEmpty() || !kept.isEmpty())
            //: Words::readingName() — A shelf that holds only one of them: « Une étagère, trois séries ». %1 is what it holds.
            return say("Une étagère, %1").arg(held.isEmpty() ? kept : held);
        //: Words::readingName() — A shelf that holds nothing worth counting: « Une étagère ».
        return say("Une étagère");
    }
    case Edition:
    case Volume:
    case Book:
    case Unread:
        break;
    }
    return role(root);
}

QString clueEditionWords(const QStringList &names)
{
    if (names.size() == 1)
        //: Words::clueEditionWords() — The clues, one sentence each, as « Pourquoi » lists them. « Perfect et Original sont des mots d’édition connus. »
        return say("%1 est un mot d’édition connu.").arg(names.first());
    //: Words::clueEditionWords() — The clues, one sentence each, as « Pourquoi » lists them. « Perfect et Original sont des mots d’édition connus. »
    return say("%1 sont des mots d’édition connus.").arg(listed(names, names.size()));
}

QString clueSameNumbers(int folders, double from, double to)
{
    const QString how = spelled(folders, false);
    //: Words::clueSameNumbers() — « Les deux numérotent leurs tomes de 1 à 42 : probablement la même œuvre en deux présentations. » — the count of folders written out, so three editions are not « les deux ».
    return say("Les %1 numérotent leurs tomes de %2 à %3 : probablement la même œuvre en %1 présentations.")
        .arg(how, number(from), number(to));
}

QString clueOtherNumbers(const QList<int> &counts)
{
    QStringList each;
    for (const int one : counts)
        each << QString::number(one);
    //: Words::clueOtherNumbers() — « Des numérotations différentes, 6 et 2 tomes : plutôt des séries distinctes. » — 1 to 6 beside 7 to 8, which share no number.
    return say("Des numérotations différentes, %1 tomes : plutôt des séries distinctes.")
        .arg(listed(each, each.size()));
}

QString clueProperNames()
{
    //: Words::clueProperNames() — What two series would have and two editions do not: the ✕ under an edition reading.
    return say("Deux séries distinctes auraient plutôt deux noms propres, comme Elfes et Mages.");
}

QString clueDistinctNames(const QStringList &names)
{
    //: Words::clueDistinctNames() — The same fact seen from the other side: proper names and no edition word, the ✓ of a reading that makes them series. Three names at most, then how many others.
    return say("%1 sont des noms propres, sans mot d’édition : plutôt des séries distinctes.")
        .arg(listed(names, 3));
}

QString clueArchivesHere(double from, double to)
{
    //: Words::clueArchivesHere() — Archives sitting in the folder: the scan's own rule for a series. Without numbers when no file name gives one.
    return say("Des fichiers directement dedans, numérotés de %1 à %2 : des tomes d’une même œuvre.")
        .arg(number(from), number(to));
}

QString clueArchivesHere()
{
    //: Words::clueArchivesHere() — Archives sitting in the folder: the scan's own rule for a series. Without numbers when no file name gives one.
    return say("Des fichiers directement dedans : des tomes d’une même œuvre.");
}

QString clueNoSubfolder()
{
    //: Words::clueNoSubfolder()
    return say("Aucun sous-dossier : une seule édition suffit.");
}

QString clueGenericName(const QString &name)
{
    //: Words::clueGenericName() — « « Mangas » ne ressemble pas au titre d’une œuvre. » — a reason for a shelf.
    return say("« %1 » ne ressemble pas au titre d’une œuvre.").arg(name);
}

QString clueNameToGive(const QString &name)
{
    //: Words::clueNameToGive() — The same fact on a series, where it is a fault to mend: « … : il faut en donner un. »
    return say("« %1 » ne ressemble pas au titre d’une œuvre : il faut en donner un.").arg(name);
}

QString clueTooDeep()
{
    //: Words::clueTooDeep() — Archives further down than universe, series and edition go: no role holds them.
    return say("Des fichiers trop profonds : sous un univers, une série et une édition, il n’y a plus de dossier.");
}

QString clueHoldsUniverse(const QString &name)
{
    //: Words::clueHoldsUniverse()
    return say("« %1 » est un univers, et un univers ne se range que sur une étagère.").arg(name);
}

QString clueHoldsAShelf(const QString &name)
{
    //: Words::clueHoldsAShelf() — A folder made a shelf by a click, under a folder of series: a universe holds series only.
    return say("« %1 » est une étagère, et un univers ne range que des séries.").arg(name);
}

QString clueManySeries(int count)
{
    //: Words::clueManySeries()
    return say("%n série(s) : plus qu’un univers n’en range d’habitude.", nullptr, count);
}

QString clueNoUniverseInUniverse()
{
    //: Words::clueNoUniverseInUniverse()
    return say("Pas d’univers dans un univers : dans un univers, un dossier est une série.");
}

QString clueDropped()
{
    //: Words::clueDropped() — The reservation on a universe that would be the dropped folder itself.
    return say("C’est le dossier déposé lui-même : un dossier qui range toutes ses séries ressemble aussi à un univers.");
}

QString clueAllDeclared()
{
    //: Words::clueAllDeclared() — A folder whose every subfolder declares a series or a universe: the scan walks it through.
    return say("Tout ce qu’il contient se déclare déjà : un rangement, pas un univers.");
}

QString clueEditionsDeclared()
{
    //: Words::clueEditionsDeclared() — A folder whose every subfolder declares an edition: it is their series.
    return say("Ce qu’il contient se déclare édition : une édition se range dans une série.");
}

QString roleDetail(Shape::Role role)
{
    using enum Shape::Role;
    switch (role) {
    case Shelf:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Un rangement : la bibliothèque le traverse sans le nommer.");
    case Universe:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Un monde que partagent plusieurs séries.");
    case Work:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Une œuvre, avec une seule édition si rien d’autre n’est dit.");
    case Edition:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Une présentation de la série qui la range.");
    case Volume:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Rangé dans une série, à un numéro.");
    case Book:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Œuvre, édition et tome à la fois.");
    case Unread:
        //: Words::roleDetail() — What a role is, under its name in the menu: « Une œuvre, avec une seule édition si rien d’autre n’est dit. » The line a possible role carries where an impossible one carries its reason, so a menu reads the same way whichever it is.
        return say("Aucun rôle : il ne sera pas lu.");
    }
    return {};
}

QString saidBy(const QString &file)
{
    //: Words::saidBy() — « Dit par work.json : à changer dans le fichier. » — every other role of a folder that declares itself. The import cannot take a sidecar out of the library, and a second one beside the first would be read after it.
    return say("Dit par %1 : à changer dans le fichier.").arg(file);
}

QString impossibleNoSubfolder()
{
    //: Words::impossibleNoSubfolder() — Why a role is greyed where it is, one sentence each, « Impossible : … ».
    return say("Impossible : ce dossier n’a pas de sous-dossier.");
}

QString impossibleHoldsFiles()
{
    //: Words::impossibleHoldsFiles()
    return say("Impossible : ce dossier contient des fichiers.");
}

QString impossibleEditionAlone()
{
    //: Words::impossibleEditionAlone() — An edition anywhere but under a series: making it the edition of a series beside it means moving the folder, which this step does not do.
    return say("Impossible : une édition se range dans une série.");
}

QString impossibleUniverseInUniverse()
{
    //: Words::impossibleUniverseInUniverse()
    return say("Impossible : pas d’univers dans un univers.");
}

QString impossibleFolderInUniverse()
{
    //: Words::impossibleFolderInUniverse()
    return say("Impossible : dans un univers, un dossier est une série.");
}

QString impossibleShelfInSeries()
{
    //: Words::impossibleShelfInSeries()
    return say("Impossible : une série ne range pas d’étagère.");
}

QString impossibleUniverseInSeries()
{
    //: Words::impossibleUniverseInSeries()
    return say("Impossible : une série ne range pas d’univers.");
}

QString impossibleSeriesInSeries()
{
    //: Words::impossibleSeriesInSeries()
    return say("Impossible : une série ne contient pas d’autre série.");
}

QString impossibleInsideAnEdition()
{
    //: Words::impossibleInsideAnEdition() — « Impossible : une édition ne contient que ses fichiers. » — anything declared inside an edition, which the server refuses at the announcement.
    return say("Impossible : une édition ne contient que ses fichiers.");
}

QString impossibleFilesTooDeep()
{
    //: Words::impossibleFilesTooDeep() — A series whose nearest archives are further down than its editions: it would hold nothing the scan reads.
    return say("Impossible : ses fichiers sont plus bas qu’une série et ses éditions.");
}

QString impossibleBeyondTheModel()
{
    //: Words::impossibleBeyondTheModel() — Under an edition, under a folder of a series that holds no archive, or under a universe with no archive within a series and its editions: the scan stops there, and no role reaches what sits below.
    return say("Impossible : rien n’est lu à cette profondeur.");
}

QString roleBeyondTheModel()
{
    //: Words::roleBeyondTheModel() — The same fact as the line of the one role left there, Étagère, which is possible and so says no « Impossible ».
    return say("Hors du modèle : rien n’est lu à cette profondeur.");
}

QString impossibleFilesTooDeepForAUniverse()
{
    //: Words::impossibleFilesTooDeepForAUniverse() — A universe whose nearest archive is deeper than its editions' — `layout::MODEL_DEPTH`.
    return say("Impossible : ses fichiers sont plus bas qu’un univers, une série et une édition.");
}

QString impossibleNotAFolder()
{
    //: Words::impossibleNotAFolder()
    return say("Impossible : ce n’est pas un dossier.");
}

QString impossibleBookIsAnArchive()
{
    //: Words::impossibleBookIsAnArchive()
    return say("Impossible : un livre seul est une archive.");
}

QString impossibleFilingMoves()
{
    //: Words::impossibleFilingMoves() — « Tome d’une série » on an archive at a universe's root: filing it is moving it.
    return say("Impossible ici : ranger ce fichier dans une série, c’est le déplacer dans son dossier.");
}

QString impossibleDeclaredBelow(const QString &name, const QString &file)
{
    //: Words::impossibleDeclaredBelow() — A role above a declared folder that the model cannot hold it under — the server would refuse the whole import for it.
    return say("Impossible : « %1 », plus bas, est dit par %2.").arg(name, file);
}

// ——— The checking frame, once roles are read from the shape ————————————————————————————

namespace {

/// What « · » joins in a line drawn: the space before it never breaks, so a count is never
/// left alone at the start of the next line.
QString dotted(const QStringList &parts)
{
    return parts.join(QString(Nbsp) + u"· "_s);
}

/// « Un univers », « Une série » — a role in a sentence, with its article.
QString withArticle(Shape::Role role)
{
    using enum Shape::Role;
    switch (role) {
    case Shelf:
        //: Words::withArticle() — A shelf with its indefinite article, at the start of a sentence or a chip: « Une étagère ».
        return say("Une étagère");
    case Universe:
        //: Words::withArticle() — A universe with its indefinite article: « Un univers ».
        return say("Un univers");
    case Work:
        //: Words::withArticle() — A series with its indefinite article: « Une série ».
        return say("Une série");
    case Edition:
        //: Words::withArticle() — An edition with its indefinite article: « Une édition ».
        return say("Une édition");
    case Volume:
        //: Words::withArticle() — A volume with its indefinite article: « Un tome ».
        return say("Un tome");
    case Book:
        //: Words::withArticle() — A standalone book with its indefinite article: « Un livre ».
        return say("Un livre");
    case Unread:
        break;
    }
    //: Words::withArticle() — What a folder with no role is called: it will not be read.
    return say("Non lu", "folder role");
}

} // namespace

QString proposedApport()
{
    //: Words::proposedApport() — The heading of the drop in the checking frame: « Apport · rôle proposé ». %1 is « Apport », the word for what was dropped.
    return say("%1 · rôle proposé").arg(apport());
}

QString roleHint()
{
    //: Words::roleHint() — Under the tree, in that case: how a role is changed, and what changing it does below.
    return say("Le rôle d’un dossier se change d’un clic sur son étiquette. Les dossiers qu’il contient se relisent aussitôt.");
}

QString nothingSaid()
{
    //: Words::nothingSaid() — Beside the filters, when no file of the drop says anything and the roles come from the shape of its folders alone.
    return say("Rien n’est dit : tout est lu d’après la forme des dossiers");
}

QString onlyABookAtTheRoot()
{
    //: Words::onlyABookAtTheRoot() — Beside the filters, when an archive sits at a universe's root: the one kind the scan reads there.
    return say("Seul un livre seul peut se poser à la racine d’un univers");
}

QString dropSummary(int folders, int files, Source source)
{
    //: Words::dropSummary() — « 1 dossier · 100 fichiers · ni JSON ni ComicInfo.xml » — the line under the title while the roles are still guesses: counting universes and series would count the guesses as if they were what was dropped.
    return dotted({say("%n dossier(s)", nullptr, folders),
                   //: Words::dropSummary() — « 1 dossier · 100 fichiers · ni JSON ni ComicInfo.xml » — the line under the title while the roles are still guesses: counting universes and series would count the guesses as if they were what was dropped.
                   say("%n fichier(s)", nullptr, files),
                   //: Words::dropSummary() — The end of the line under the title of the drop, when none of its folders says anything about itself: neither a JSON file of Leaf nor a ComicInfo.xml. Both are formats and keep their names.
                   sourceNamed(source, say("ni JSON ni ComicInfo.xml"))});
}

QString rootSummary(int universes, int series, int atRoot)
{
    //: Words::rootSummary() — « 1 univers · 5 séries · 2 archives à leur racine » — the archives at the root of the universes dropped are what that drop is about, and are counted apart from the series. This is the count when several universes were dropped. %n is how many archives.
    const QString where = universes >= 2
        ? say("%n archive(s) à leur racine", nullptr, atRoot)
        //: Words::rootSummary() — The same count when a single universe was dropped: « 1 univers · 5 séries · 2 archives à sa racine ». %n is how many archives.
        : say("%n archive(s) à sa racine", nullptr, atRoot);
    //: Words::rootSummary() — « 1 univers · 5 séries · 2 archives à sa racine » — what an universe holds, in the line under its title: how many universes are dropped. %n is the number.
    return dotted({say("%n univers", nullptr, universes),
                   //: Words::rootSummary() — The series dropped, in the same line. %n is the number.
                   say("%n série(s)", nullptr, series),
                   where});
}

QString readingChip(Shape::Role role, Shape::Confidence confidence_, bool titleMissing)
{
    //: Words::readingChip() — « Un univers · probable », « Une série · à confirmer », « Une série · nom à donner » — a card's line, by the reading it was given. A name still to give is said before the confidence: the reading confirmed, the name is still missing. …
    const QString how = titleMissing ? say("nom à donner") : confidence(confidence_);
    if (how.isEmpty())
        return withArticle(role);
    return dotted({withArticle(role), how});
}

QString foldersHeld(const QList<std::pair<QString, qint64>> &folders, qint64 filesHere)
{
    QStringList parts;
    if (!folders.isEmpty()) {
        QStringList each;
        for (const auto &[name, volumes] : folders)
            // The name goes in last: a folder named `Rayon 100%2` had its own %2 taken for the
            // count when the arguments were chained before it.
            //: Words::foldersHeld() — One folder of the drop and what it holds: « Blue Period (14 tomes) ». %1 is the folder's name, %n the volumes in it.
            each << say("%1 (%n tome(s))", nullptr, int(volumes)).arg(name);
        // Three named, then how many others: a shelf of nine folders listed in full is a line
        // nobody reads to its end.
        constexpr qsizetype Named = 3;
        QString list = each.first(std::min(each.size(), Named)).join(u", "_s);
        if (each.size() > Named)
            //: Words::foldersHeld() — A list of folders cut after the first three: « A (2 tomes), B (3 tomes), C (1 tome) et 2 autres ». %1 is the folders shown, already separated by commas; %n is how many were left out.
            list = say("%1 et %n autre(s)", nullptr, int(each.size() - Named)).arg(list);
        //: Words::foldersHeld() — What a dropped folder holds: « 4 dossiers : A (2 tomes), B (3 tomes), C (1 tome) et 2 autres ». %n is how many folders, %1 the first of them with their volumes.
        parts << say("%n dossier(s) : %1", nullptr, int(folders.size())).arg(list);
    }
    if (filesHere > 0 || folders.isEmpty())
        //: Words::foldersHeld() — The files a dropped folder holds directly, beside its subfolders: « 9 fichiers directement dedans ». %n is the number.
        parts << say("%n fichier(s) directement dedans", nullptr, int(filesHere));
    return dotted(parts);
}

QString mostLikely()
{
    //: Words::mostLikely() — The badge of a reading: the first of two, or one whose series has a name to give.
    return say("Plus probable");
}

QString nameToGive()
{
    //: Words::nameToGive()
    return say("Nom à donner");
}

QString whyTheFirst()
{
    //: Words::whyTheFirst() — Over the clues: « Pourquoi la première » when there are two readings, « Pourquoi » else.
    return say("Pourquoi la première");
}

QString why()
{
    //: Words::why()
    return say("Pourquoi");
}

QString writtenTimes(const QString &name, int count)
{
    return name + Nbsp + u"×"_s + Nbsp + QString::number(count);
}

QString writesNote()
{
    //: Words::writesNote() — Under « Ce qui sera écrit »: why those files, and why it matters that they are written.
    return say("Une fois confirmée, la lecture est écrite dans ces fichiers : la forme du disque n’aura plus à être devinée.");
}

QString greyedRolesHint()
{
    //: Words::greyedRolesHint() — Under the tree while the role menu is open: why some of its lines are greyed.
    return say("Les rôles impossibles à cet endroit sont grisés, avec la raison.");
}

QString roleWaitsForTheCards()
{
    //: Words::roleWaitsForTheCards() — « Pas maintenant : un dossier que ce choix touche est encore lu, ou déjà parti. » — a role the cards it would change cannot take now (`Carrier::correctable`): offered, it was a click that did nothing.
    return say("Pas maintenant : un dossier que ce choix touche est encore lu, ou déjà parti.");
}

QString roleSpoken(const QString &name, const QString &role)
{
    return u"%1, %2"_s.arg(name, role);
}

QString rolesGreyed(const QList<std::pair<QString, QString>> &greyed)
{
    QStringList said;
    for (const auto &[label, reason] : greyed)
        //: Words::rolesGreyed() — Says why a role cannot be chosen at this place, one sentence per greyed role: « Grisé : Édition. Une édition se range dans une série. » %1 is the role, %2 the reason (a sentence).
        said << say("Grisé : %1. %2").arg(label, reason);
    return said.join(u' ');
}

QString readingsPossible(int readings)
{
    QString count = spelled(readings, true);
    count[0] = count[0].toUpper();
    //: Words::readingsPossible() — How many ways a dropped folder can be read, at the start of a line: « Deux lectures possibles ». %1 is the number written out in words, with its capital.
    return say("%1 lectures possibles").arg(count);
}

QString anArchive()
{
    //: Words::anArchive() — « Archive » — under the title of a file at a universe's root that no role reads: what it is, since it is no volume of anything. Its pages are not counted — no archive is opened for that.
    return say("Archive");
}

QString whatWillBeWritten()
{
    //: Words::whatWillBeWritten() — « Ce qui sera écrit » — over the files a reading writes, on its folder's sheet.
    return say("Ce qui sera écrit");
}

QString clueForMark()
{
    return u"✓"_s;
}

QString clueAgainstMark()
{
    return u"✕"_s;
}

QString roleOption(Shape::Role role_)
{
    using enum Shape::Role;
    switch (role_) {
    case Book:
        //: Words::roleOption() — A role as its menu names it: « Livre seul », « Tome d’une série », and the others as their chip does — the menu says what a click makes of it, the chip what it is.
        return say("Livre seul");
    case Volume:
        //: Words::roleOption() — A role as its menu names it: « Livre seul », « Tome d’une série », and the others as their chip does — the menu says what a click makes of it, the chip what it is.
        return say("Tome d’une série");
    case Shelf:
    case Universe:
    case Work:
    case Edition:
    case Unread:
        break;
    }
    return role(role_);
}

QString oneShotUnreadableReason()
{
    //: Words::oneShotUnreadableReason() — « Livre seul » greyed on an archive whose `oneshot.json` does not read: nothing is written over what was not read.
    return say("Impossible : son oneshot.json ne se lit pas, et rien n’est écrit par-dessus.");
}

QString declareABook()
{
    //: Words::declareABook() — The two places offered to an archive at a universe's root, and what the first one does.
    return say("Le déclarer livre seul");
}

QString declareABookDetail()
{
    //: Words::declareABookDetail()
    return say("oneshot.json est écrit dans l’archive ; elle reste à la racine.");
}

QString fileInASeries()
{
    //: Words::fileInASeries()
    return say("Le ranger dans une série");
}

QString unreadAtTheRoot()
{
    //: Words::unreadAtTheRoot() — Over the sheet of an archive at a universe's root that says it is no book.
    return say("Posé à la racine d’un univers sans se déclarer livre : il ne sera pas lu. Il n’apparaîtra nulle part tant qu’il n’a pas de rôle.");
}

QString noRoleNotRead()
{
    //: Words::noRoleNotRead() — « Aucun rôle : il ne sera pas lu » — that archive's line in the list.
    return say("Aucun rôle : il ne sera pas lu");
}

QString atTheRoot(int count)
{
    //: Words::atTheRoot() — A folder at the root of the drop and how many items it holds: « À la racine · 3 ». %1 is the count.
    return say("À la racine · %1").arg(count);
}

QString insideOf(const QString &name)
{
    //: Words::insideOf() — « Dans « BD » » — over the list of a shelf's cards.
    return say("Dans « %1 »").arg(name);
}

QString leftOutCount(int archives)
{
    //: Words::leftOutCount() — « 1 archive sans rôle ne sera pas lue ».
    return archives >= 2 ? say("%1 archives sans rôle ne seront pas lues").arg(archives)
                         //: Words::leftOutCount() — « 1 archive sans rôle ne sera pas lue ».
                         : say("%1 archive sans rôle ne sera pas lue").arg(archives);
}

QString confirmReadings(int readings)
{
    //: Words::confirmReadings() — « Confirmer les 3 lectures » — the button while a reading is left to confirm.
    return readings >= 2 ? say("Confirmer les %1 lectures").arg(readings)
                         //: Words::confirmReadings() — « Confirmer les 3 lectures » — the button while a reading is left to confirm.
                         : say("Confirmer la lecture");
}

QString nothingSentBeforeReadings(int readings)
{
    return readings >= 2
               //: Words::nothingSentBeforeReadings() — « Rien n’est envoyé avant que les 3 lectures soient confirmées. » — the footer then.
               ? say("Rien n’est envoyé avant que les %1 lectures soient confirmées.").arg(readings)
               //: Words::nothingSentBeforeReadings() — « Rien n’est envoyé avant que les 3 lectures soient confirmées. » — the footer then.
               : say("Rien n’est envoyé avant que la lecture soit confirmée.");
}

QString afterLeftOut(int leftOut, const QString &rest)
{
    if (leftOut <= 0)
        return rest;
    return dotted({leftOutCount(leftOut), rest});
}

QString foldersRead(int read, int of)
{
    // Unbreakable around the slash: « 23 / » at the end of a line and « 50 dossiers lus » at
    // the start of the next read as two numbers.
    //: Words::foldersRead() — How far the reading of the drop has come: « 23 / 50 dossiers lus ». %1 is the folders read, %n the folders to read in all; the spaces around the slash do not break.
    return say("%1 / %n dossier(s) lu(s)", nullptr, of).arg(read);
}

QString whileRead(const QString &summary, int read, int of)
{
    return dotted({summary, foldersRead(read, of)});
}

QString waitingSeries(int blocked, int reading, int failed)
{
    const int all = blocked + reading + failed;
    if (all <= 0)
        return {};
    QStringList why;
    if (blocked > 0)
        //: Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.
        why << say("%1 à compléter").arg(blocked);
    if (reading > 0)
        //: Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.
        why << say("%1 encore en lecture").arg(reading);
    if (failed > 0)
        //: Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. Empty when nothing waits.
        why << say("%1 en échec").arg(failed);
    // French agrees the verb, so one series is its own sentence. %n is how many series wait,
    // %1 why, as a list.
    return all >= 2
        //: Words::waitingSeries() — « 3 séries attendent : 2 à compléter, 1 encore en lecture. Elles ne retiennent pas les autres. » — said before the footer, so that what « Importer » leaves behind is not taken for what holds it back. French agrees the verb, so one series is its own sentence. %n is how many series wait, %1 why, as a list.
        ? say("%n séries attendent : %1. Elles ne retiennent pas les autres.", nullptr, all)
              .arg(why.join(u", "_s))
        //: Words::waitingSeries() — The same sentence for a single series: « 1 série attend : 1 à compléter. Elle ne retient pas les autres. » %n is 1, %1 why.
        : say("%n série attend : %1. Elle ne retient pas les autres.", nullptr, all)
              .arg(why.join(u", "_s));
}

QString creditsLine(const QStringList &authors, const QStringList &artists)
{
    // As the series page says them, so one person who writes and draws is one author here too.
    QStringList parts;
    for (const CreditLine &line : creditLines(authors, artists))
        //: Words::creditsLine() — One line of the credits of a series in the checking frame: « Scénario : A, B ». %1 is the role, %2 the names of the people.
        parts << say("%1 : %2").arg(line.label, line.names.join(u", "_s));
    return dotted(parts);
}

QString volumesCredited(const QString &name)
{
    //: Words::volumesCredited() — The heading over the list of one series' volumes when it shows their credits: « Tomes de Blue Period · crédits ». %1 is « Tomes de Blue Period ».
    return say("%1 · crédits").arg(volumesOf(name));
}

QString creditsFooter(int people, int lacking_)
{
    //: Words::creditsFooter() — « 12 auteurs au total » — its footer: the people of the series, each once. With `lacking` values still missing that hold a series back, they come first — « 2 valeurs manquent encore · 12 auteurs au total ». It counted « 1 crédit manque …
    //: Words::creditsFooter() — The foot of the credits list: « 12 auteurs au total ». %n is how many people.
    QStringList parts{say("%n auteur(s) au total", nullptr, people)};
    if (lacking_ > 0)
        parts.prepend(lackingValues(lacking_));
    return dotted(parts);
}

QString creditsListed(const QStringList &people)
{
    return listed(people, 3);
}

QString ordersSummary(int universes, int series, int orders)
{
    QStringList parts;
    if (universes > 0)
        //: Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders.
        parts << say("%n univers", nullptr, universes);
    //: Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders.
    parts << say("%n série(s)", nullptr, series);
    //: Words::ordersSummary() — « 1 univers · 5 séries · universe.json et 2 ordres de lecture » — the line under the title when a universe of the drop declares its reading orders.
    //: Words::ordersSummary() — The end of the line under the title of a drop that holds an universe: « universe.json et 2 ordres de lecture ». universe.json is a file name and keeps it; %n is the number of reading orders.
    parts << say("universe.json et %n ordre(s) de lecture", nullptr, orders);
    return parts.join(u" · "_s);
}

QString ordersCopied(const QString &of, const QString &into)
{
    //: Words::ordersCopied() — « « Tout Aquilon » recopie les étapes de « Terres d’Arran » ; … » — under the orders of a universe one of which writes again every step of another: two places to keep in step.
    return say("« %1 » recopie les étapes de « %2 » ; les inclure à la place laisserait un seul endroit à tenir à jour.")
        .arg(into, of);
}

QString addWord(const QString &key)
{
    if (key == u"tags"_s)
        //: Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.
        return say("+ Étiquette");
    if (key == u"genres"_s)
        //: Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.
        return say("+ Genre");
    //: Words::addWord() — « + Étiquette », « Ajouter un nom », « + Genre » — what an empty list field of a sheet offers to add.
    return say("Ajouter un nom");
}

QString requiredLegend()
{
    //: Words::requiredLegend() — What the green asterisk after a field's name means, at the right of the sheet's bar.
    return say("obligatoire");
}

QString removeWordFrom(const QString &field, const QString &word)
{
    //: Words::removeWordFrom() — The accessible name of the button that removes one value from a list field: « Genres : retirer « Shōnen » ». %1 is the field's label, %2 the value.
    return say("%1 : retirer « %2 »").arg(field, word);
}

QString seriesCredits()
{
    //: Words::seriesCredits() — The section of a series' sheet that says whom it is credited to, and its pieces.
    return say("Auteurs de la série");
}

QString showEveryCredit()
{
    //: Words::showEveryCredit() — The way to see every person of the series, and to fold them back.
    return say("Voir tous les auteurs");
}

QString foldTheCredits()
{
    //: Words::foldTheCredits()
    return say("Replier les auteurs");
}

QString arcsSection()
{
    //: Words::arcsSection() — The arcs of a series on its sheet: the section, its button (« Éditer les arcs · 2 », or the invitation when there are none), the window and its columns.
    return say("Arcs");
}

QString arcsEdit(int count)
{
    if (count <= 0)
        //: Words::arcsEdit()
        return say("Ajouter des arcs");
    //: Words::arcsEdit() — The button that opens the arcs editor when the series has some: « Éditer les arcs · 4 ». %1 is how many arcs.
    return say("Éditer les arcs · %1").arg(count);
}

QString arcsWindowTitle()
{
    //: Words::arcsWindowTitle()
    return say("Arcs de la série");
}

QString arcsAdd()
{
    //: Words::arcsAdd()
    return say("+ Un arc");
}

QString arcsFallsInChapters(const QString &fromVolume, std::optional<int> fromPage, double toChapter,
                            const QString &toVolume, std::optional<int> toPage)
{
    const auto at = [](const QString &volume, std::optional<int> page) {
        //: Words::arcsFallsInChapters() — A volume and the page in it: « Tome 3, p. 12 ». %1 is the volume, %2 the page.
        return page ? say("%1, p. %2").arg(volume).arg(*page) : volume;
    };
    //: Words::arcsFallsInChapters() — Where an arc of the series falls in the chapters of a volume: « Tome 3, p. 12 → chapitre 20, Tome 4, p. 3 ». %1 and %3 are the volume, and the page in it, where the arc starts and ends; %2 is the chapter number.
    return say("%1 → chapitre %2, %3").arg(at(fromVolume, fromPage), number(toChapter),
                                          at(toVolume, toPage));
}

QString arcsFallsInVolumes(int from, int to)
{
    if (from == to)
        //: Words::arcsFallsInVolumes() — Where an arc falls when it fits in one volume: « tome 3 ». %1 is its number.
        return say("tome %1").arg(from);
    //: Words::arcsFallsInVolumes() — Where an arc falls when it spans volumes: « tomes 3 à 5 ». %1 and %2 are the first and the last.
    return say("tomes %1 à %2").arg(from).arg(to);
}

QString chaptersSection()
{
    //: Words::chaptersSection() — The chapters of a volume, as the sheet and the window that edits them say them.
    return say("Chapitres");
}

QString chaptersEdit(int count)
{
    if (count <= 0)
        //: Words::chaptersEdit()
        return say("Ajouter des chapitres");
    //: Words::chaptersEdit() — The button that opens the chapters editor when the volume has some: « Éditer les chapitres · 12 ». %1 is how many chapters.
    return say("Éditer les chapitres · %1").arg(count);
}

QString chaptersWindowTitle(const QString &volume)
{
    // « Chapitres du tome 2 », as drawn: « de tome 2 » was the article left out.
    //: Words::chaptersWindowTitle() — Title of the window that edits the chapters of a volume, when the volume is named by its number: « Chapitres du tome 2 ». %1 is the volume, in lowercase.
    if (volume.startsWith(say("Tome %1").arg(QString())))
        //: Words::chaptersWindowTitle() — « Chapitres du tome 2 ». %1 is the volume, in lowercase.
        return say("Chapitres du %1").arg(volume.toLower());
    //: Words::chaptersWindowTitle()
    return say("Chapitres de « %1 »").arg(volume);
}

QString chaptersAdd()
{
    //: Words::chaptersAdd()
    return say("+ Chapitre");
}

QString chaptersCount(int chapters, int pages)
{
    //: Words::chaptersCount() — « 12 chapitres · 188 pages » — beside the title of a volume's chapters window; the pages left out when the file was not counted (-1).
    const QString count = say("%n chapitre(s)", nullptr, chapters);
    if (pages < 0)
        return count;
    //: Words::chaptersCount() — « 12 chapitres · 188 pages » — beside the title of a volume's chapters window; the pages left out when the file was not counted (-1).
    return count + Nbsp + u"· "_s + say("%n page(s)", nullptr, pages);
}

QString chaptersArcRuns(double from, double to, int volumes)
{
    //: Words::chaptersArcRuns() — What an arc covers in the chapters of the edition: « chapitres 12 à 30, sur 3 tomes ». %1 and %2 are the first and the last chapter, %n is how many volumes the arc runs over.
    return say("chapitres %1 à %2, sur %n tome(s)", nullptr, volumes).arg(number(from), number(to));
}

QString chaptersArcStarts(double chapter, std::optional<int> page)
{
    //: Words::chaptersArcStarts() — Where an arc starts: « chapitre 12 », or « chapitre 12, page 4 » when the page is known. %1 is the chapter number, %2 the page.
    return page ? say("chapitre %1, page %2").arg(number(chapter)).arg(*page)
                : say("chapitre %1").arg(number(chapter));
}

QString chaptersArcState(bool starts)
{
    //: Words::chaptersArcState() — « commence ici » or « se poursuit », after the arc's name.
    return starts ? say("commence ici") : say("se poursuit");
}

QString chaptersArcsNote()
{
    //: Words::chaptersArcsNote() — Under the chapters: the arcs are shown there and changed on the series.
    return say("Les arcs courent d’un tome à l’autre et peuvent s’arrêter au milieu de celui-ci : ils sont montrés ici, et se modifient dans la série.");
}

QString chaptersArcsEdit()
{
    //: Words::chaptersArcsEdit()
    return say("Modifier les arcs");
}

QString chaptersArcLabel()
{
    //: Words::chaptersArcLabel()
    return say("Arc");
}

QString defaultChapterLabel()
{
    //: Words::defaultChapterLabel() — « Chap. {n} » — what a series' chapters are called when its `work.json` says nothing: the server's `DEFAULT_CHAPTER_LABEL`, shown greyed in the empty box.
    return say("Chap. {n}");
}

QString chapterLabelHint()
{
    //: Words::chapterLabelHint() — Under a series' chapter label, in grey: how a form is written — `{n}`, its zeros, and the number that follows a form without it (the server's `compose`).
    return say("{n} est le numéro, {n:000} le complète de zéros (Chap.007) ; sans {n}, le numéro suit le nom.");
}

QString chaptersNumberFrom()
{
    //: Words::chaptersNumberFrom()
    return say("Numéroter à partir de");
}

QString chaptersKeep()
{
    //: Words::chaptersKeep()
    return say("Garder les chapitres");
}

QString chaptersColumn(const QString &which)
{
    //: Words::chaptersColumn() — The header of the column that holds the number of each chapter: « N° ».
    const QHash<QString, QString> words{{u"number"_s, say("N°")},
                                               //: Words::chaptersColumn()
                                               {u"title"_s, say("Titre")},
                                               //: Words::chaptersColumn()
                                               {u"page"_s, say("Début")}};
    return words.value(which);
}

QString chaptersRefused()
{
    //: Words::chaptersRefused()
    return say("Un numéro chacun, écrit en chiffres, et une page de début qui est un nombre entier.");
}

QString arcsAddSaga()
{
    //: Words::arcsAddSaga()
    return say("+ Une saga");
}

QString arcsAddNone()
{
    return u"+"_s + Nbsp + arcsNoSaga();
}

QString arcsKind(const QString &kind)
{
    //: Words::arcsKind() — « Arc » / « Saga » — what a line is, said before its name.
    return kind == u"saga"_s ? say("Saga") : say("Arc");
}

QString arcsCount(int sagas, int arcs)
{
    QStringList parts;
    if (sagas > 0)
        //: Words::arcsCount() — « 3 sagas · 9 arcs » beside the window's title; the sagas left out when there are none.
        parts << say("%n saga(s)", nullptr, sagas);
    if (arcs > 0)
        //: Words::arcsCount() — « 3 sagas · 9 arcs » beside the window's title; the sagas left out when there are none.
        parts << say("%n arc(s)", nullptr, arcs);
    return parts.join(Nbsp + u"· "_s);
}

QString arcsSagaSpan(int count, const QString &unit, int from, int to)
{
    if (count <= 0)
        return {};
    //: Words::arcsSagaSpan() — « 3 arcs · chapitres 2 à 194 » — a saga's line, its range that of the arcs under it.
    return say("%n arc(s) · %1", nullptr, count)
        .arg(arcRange(unit == u"VOLUME"_s ? Api::Arc::Unit::Volume : Api::Arc::Unit::Chapter,
                      from, to));
}

QString arcsGap(int from, int to)
{
    //: Words::arcsGap() — A stretch of chapters that no arc covers: « chapitres 12 à 30 · aucun arc ». %1 is the stretch.
    return say("%1 · aucun arc").arg(arcRange(Api::Arc::Unit::Chapter, from, to));
}

QString arcsNoSaga()
{
    //: Words::arcsNoSaga() — « Aucune saga » — the separator's name, which nobody types.
    return say("Aucune saga");
}

QString arcsStartAt()
{
    //: Words::arcsStartAt() — « Commencer à l’arc… » — the menu that places the chosen separator before an arc.
    return say("Commencer à l’arc…");
}

QString arcsEditionPick()
{
    //: Words::arcsEditionPick() — « Pages et tomes de » before the edition whose pages the window gives, and the column's head.
    return say("Pages et tomes de");
}

QString arcsInEdition()
{
    //: Words::arcsInEdition()
    return say("Dans cette édition");
}

QString arcsMoveHint()
{
    //: Words::arcsMoveHint() — « Séparateur choisi : ↑ ↓ pour le déplacer, ou » — said while a separator is chosen.
    return say("Séparateur choisi : ↑ ↓ pour le déplacer, ou");
}

QString arcsKeep()
{
    //: Words::arcsKeep()
    return say("Garder les arcs");
}

QString arcsRemove()
{
    //: Words::arcsRemove()
    return say("Retirer");
}

QString arcsColumn(const QString &which)
{
    //: Words::arcsColumn()
    const QHash<QString, QString> words{{u"name"_s, say("Nom")},
                                               //: Words::arcsColumn()
                                               {u"parent"_s, say("Dans la saga")},
                                               //: Words::arcsColumn()
                                               {u"unit"_s, say("Compté en")},
                                               //: Words::arcsColumn()
                                               {u"from"_s, say("De")},
                                               {u"to"_s, say("À")}};
    return words.value(which);
}

QString arcsUnit(const QString &unit)
{
    //: Words::arcsUnit()
    return unit == u"VOLUME"_s ? say("Tomes") : say("Chapitres");
}

QString arcsNote()
{
    //: Words::arcsNote()
    return say("Les arcs se rangent seuls par leur premier chapitre ; on ne les déplace pas. Une saga est un séparateur : un arc appartient au séparateur au-dessus de lui, et la saga couvre les chapitres de ses arcs. Glisser un séparateur (ou ↑ ↓) déplace sa frontière ; « Aucune saga » arrête la précédente. Retirer une saga rend ses arcs à celle d’avant.");
}

QString arcsRefused()
{
    //: Words::arcsRefused()
    return say("Un nom chacun, un début et une fin écrits en chiffres, une fin qui ne précède pas le début, et des sagas qui ne mêlent pas chapitres et tomes.");
}

QString readingOrders()
{
    //: Words::readingOrders() — « Ordres de lecture » — the section of a universe's sheet listing them.
    return say("Ordres de lecture");
}

QString defaultOrder()
{
    //: Words::defaultOrder() — The badge of the order read when none is chosen, and of one another order holds.
    return say("Par défaut");
}

QString subsetOrder()
{
    //: Words::subsetOrder()
    return say("Sous-ensemble");
}

QString orderFooter(int written, int flat)
{
    //: Words::orderFooter() — « 5 étapes écrites · 7 une fois aplati » — under the steps of the order being written: what it says itself, and what the reader reads once its inclusions are read in place.
    return say("%n étape(s) écrite(s) · %1 une fois aplati", nullptr, written).arg(flat);
}

QString saveOrders(int orders)
{
    //: Words::saveOrders() — « Enregistrer l’ordre », « Enregistrer les ordres » — by the orders a save would write.
    return orders >= 2 ? say("Enregistrer les ordres") : say("Enregistrer l’ordre");
}

QString includeWouldLoop(const QString &of, const QString &through)
{
    //: Words::includeWouldLoop() — « Dans « Terres d’Arran », inclure « Tout Aquilon » ramènerait à « Terres d’Arran ». » — why an order is greyed among those `of` may include: `through` already reads `of`.
    return say("Dans « %1 », inclure « %2 » ramènerait à « %1 ».").arg(of, through);
}

QString inheritedFrom(const QString &order)
{
    //: Words::inheritedFrom() — « Lu dans « Terres d’Arran » · se modifie là-bas » — under the steps an inclusion reads.
    return say("Lu dans « %1 » · se modifie là-bas").arg(order);
}

QString includeStep(const QString &order)
{
    //: Words::includeStep() — « Inclure « Terres d’Arran » » — the line of a step that reads another order.
    return say("Inclure « %1 »").arg(order);
}

QString orderUnit(const QString &unit)
{
    if (unit == u"VOLUME"_s)
        //: Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step's unit, "", "VOLUME" or "CHAPTER".
        return say("Tomes");
    if (unit == u"CHAPTER"_s)
        //: Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step's unit, "", "VOLUME" or "CHAPTER".
        return say("Chapitres");
    //: Words::orderUnit() — « Œuvre entière », « Tomes », « Chapitres » — a step's unit, "", "VOLUME" or "CHAPTER".
    return say("Œuvre entière");
}

QString rangeBackwards()
{
    //: Words::rangeBackwards() — A range whose first number is past its last: the scan leaves such a step out.
    return say("La plage va à rebours : son premier numéro passe le dernier.");
}

QString rangeNeedsEdition(const QString &work)
{
    //: Words::rangeNeedsEdition() — A range of volumes on a work of several editions, which does not say which one it counts.
    return say("« %1 » a plusieurs éditions, et leurs tomes ne se comptent pas de la même façon : choisissez laquelle.")
        .arg(work);
}

QString chapterRangeNamesNoEdition()
{
    //: Words::chapterRangeNamesNoEdition() — A range of chapters that names an edition: the server refuses one.
    return say("Un chapitre est le même dans chaque édition : une plage de chapitres n’en nomme aucune.");
}

QString orderPastTheCeiling()
{
    //: Words::orderPastTheCeiling() — A change that would take the orders past what the server reads of a universe.
    return say("Le serveur ne lirait pas cet ordre en entier : il dépasserait ce qu’un univers peut tenir une fois aplati.");
}

QString orderDragHint()
{
    //: Words::orderDragHint() — The order editor's own words, over its tabs, its table, its sheet and its rail.
    return say("Glisser une étape pour la déplacer");
}

QString orderStepColumn()
{
    //: Words::orderStepColumn()
    return say("Étape");
}

QString orderUnitColumn()
{
    //: Words::orderUnitColumn()
    return say("Unité");
}

QString orderFromColumn()
{
    //: Words::orderFromColumn()
    return say("De");
}

QString orderToColumn()
{
    //: Words::orderToColumn() — The header of the column that holds the last number of a range of steps in a reading order, opposite « De ».
    return say("À");
}

QString proposedStep()
{
    //: Words::proposedStep() — « Proposé » — an inclusion offered in place of the steps it would read, not yet kept.
    return say("Proposé");
}

QString addWorkStep()
{
    //: Words::addWorkStep()
    return say("+ Une œuvre");
}

QString addIncludeStep()
{
    //: Words::addIncludeStep()
    return say("+ Inclure un ordre");
}

QString universeHeading()
{
    //: Words::universeHeading()
    return say("Univers");
}

QString ordersHeading()
{
    //: Words::ordersHeading()
    return say("Ordres");
}

QString seriesHeading()
{
    //: Words::seriesHeading()
    return say("Séries");
}

QString stepNumbered(int step)
{
    //: Words::stepNumbered() — « Étape 2 », over the sheet of the step selected, counted from 1 as a reader counts.
    return say("Étape %1").arg(step);
}

QString includeAnother()
{
    //: Words::includeAnother()
    return say("Inclure un autre ordre");
}

QString includeInstead()
{
    //: Words::includeInstead()
    return say("Inclure au lieu de recopier.");
}

QString includeExplained()
{
    //: Words::includeExplained() — « L’étape nomme un ordre du même univers ; … » — what an inclusion is, under the heading.
    return say("L’étape nomme un ordre du même univers ; ses étapes sont lues à sa place, à jour.");
}

QString includedOrder()
{
    //: Words::includedOrder()
    return say("Ordre inclus");
}

QString inheritedSteps()
{
    //: Words::inheritedSteps()
    return say("Étapes héritées");
}

QString flatOrder()
{
    //: Words::flatOrder()
    return say("Ordre aplati");
}

QString flatSteps(int steps)
{
    //: Words::flatSteps() — « 7 étapes », « 1 étape » — an order once flattened.
    return say("%n étape(s)", nullptr, steps);
}

QString followsIt(const QString &included, const QString &order)
{
    //: Words::followsIt() — « Si « Terres d’Arran » change, « Tout Aquilon » suit. »
    return say("Si « %1 » change, « %2 » suit.").arg(included, order);
}

QString nothingCopied()
{
    //: Words::nothingCopied()
    return say("Rien n’est recopié : il n’y a qu’un endroit à tenir à jour.");
}

QString loopRefused()
{
    //: Words::loopRefused()
    return say("Une boucle est refusée");
}

QString loopExplained()
{
    //: Words::loopExplained()
    return say("Un ordre ne peut pas s’inclure lui-même, même par un autre.");
}

QString orderDisregarded(const QString &order)
{
    //: Words::orderDisregarded() — An order bearing the id of one written before it, which the scan disregards.
    return say("« %1 » porte l’identifiant d’un ordre écrit avant lui : le serveur ne le lit pas, et rien ne peut l’inclure.").arg(order);
}

QString noEdition()
{
    //: Words::noEdition() — « Aucune » — the edition of a step that names none.
    return say("Aucune");
}

QString chooseIncludedOrder()
{
    //: Words::chooseIncludedOrder() — What « Ordre inclus » says while the inclusion names no order it can read.
    return say("Choisir l’ordre à inclure");
}

QString keepInclusion()
{
    //: Words::keepInclusion() — « Garder l’inclusion » — the proposal kept as it is, without saving yet.
    return say("Garder l’inclusion");
}

QString stepWork()
{
    //: Words::stepWork()
    return say("Œuvre");
}

QString stepEdition()
{
    //: Words::stepEdition()
    return say("Édition");
}

QString absentFromDrop()
{
    //: Words::absentFromDrop() — A step whose work this drop does not hold, and why it is kept.
    return say("Absente de ce dépôt : l’étape est gardée, l’œuvre est peut-être déjà sur le serveur.");
}

QString removeStep(const QString &step)
{
    //: Words::removeStep() — « Retirer « Elfes » » — the × of a step, as a screen reader names it.
    return say("Retirer « %1 »").arg(step);
}

QString stepKeys()
{
    //: Words::stepKeys() — How a step is moved and removed from the keys, said with the step.
    return say("Ctrl+Haut et Ctrl+Bas la déplacent, Suppr la retire");
}

// ——— Réimporter : le cadre d'un tome ou d'une série visés ——————————————————————————————

namespace {
/// The word of a file that is not a volume, lowercase and alone, for looking for it in a name.
QString fileWord(Noun noun)
{
    using enum Noun;
    if (noun == Chapter)
        return say("chapitre");
    if (noun == Album)
        return say("album");
    return say("élément");
}
} // namespace

QString reimportVolume(const QString &number, Noun noun)
{
    using enum Noun;
    if (noun != Volume) {
        // A name that already says the word is shown as it is, as `called` does for a volume.
        if (number.contains(fileWord(noun), Qt::CaseInsensitive))
            return say("Réimporter %1").arg(number);
        if (noun == Chapter)
            //: Words::reimportVolume() — « Réimporter le chapitre 98 » — over the frame of a reimport aimed at a chapter file. %1 is the number or the name the files gave it.
            return say("Réimporter le chapitre %1").arg(number);
        if (noun == Album)
            //: Words::reimportVolume() — « Réimporter l’album 2 » — aimed at an album of a BD. %1 is the number or the name the files gave it.
            return say("Réimporter l’album %1").arg(number);
        //: Words::reimportVolume() — « Réimporter l’élément 2 » — aimed at a file that is neither. %1 is the number or the name the files gave it.
        return say("Réimporter l’élément %1").arg(number);
    }
    //: Words::reimportVolume() — « Réimporter le tome 2 » — over the frame of a reimport aimed at a volume.
    return say("Réimporter le %1").arg(called(number));
}

QString reimportTitle(const QString &name)
{
    //: Words::reimportTitle() — « Réimporter Blue Period » — aimed at anything else.
    return say("Réimporter %1").arg(name);
}

QString reimportVolumeUnder(const QString &work, const QString &edition)
{
    return u"%1 · %2"_s.arg(work, edition);
}

QString addEditionsTitle(const QString &name)
{
    //: Words::addEditionsTitle() — The title of the import that adds editions to the series `name`, and the line under it saying what a file dropped there becomes: an edition, never a volume of the one already held.
    return say("Ajouter des éditions à %1").arg(name);
}

QString editionNameHelp()
{
    //: Words::editionNameHelp() — The line under the name field of an edition an import adds, what the edition holds meanwhile, and the sentences that say what is wrong with a name.
    return say("Ses tomes iront dans un dossier à ce nom et seront renommés. La lecture en cours est conservée.");
}

QString unnamedEdition()
{
    //: Words::unnamedEdition()
    return say("Édition sans nom");
}

QString currentEdition()
{
    //: Words::currentEdition()
    return say("Édition actuelle");
}

QString editionNameMissing()
{
    //: Words::editionNameMissing()
    return say("Un nom est nécessaire");
}

QString editionNameTaken(const QString &with)
{
    //: Words::editionNameTaken()
    return say("Ce nom est déjà celui de « %1 »").arg(with);
}

QString addEditionsSubtitle()
{
    //: Words::addEditionsSubtitle()
    return say("Chaque dossier déposé devient une nouvelle édition de la série");
}

QString reimportSeriesHolds(const QString &edition, int volumes)
{
    //: Words::reimportSeriesHolds() — « Série · Édition française · 12 tomes dans la bibliothèque » — the series aimed at. %1 is the name of the edition, %n the volumes the library holds of it.
    return say("Série · %1 · %n tome(s) dans la bibliothèque", nullptr, volumes).arg(edition);
}

QString reimportHolds(int volumes)
{
    //: Words::reimportHolds() — « Série · 12 tomes dans la bibliothèque » — the series aimed at, when it has a single edition. %n is the volumes the library holds of it.
    return say("Série · %n tome(s) dans la bibliothèque", nullptr, volumes);
}

QString aimedRail()
{
    //: Words::aimedRail() — « Cible » — over the way down to what is aimed at.
    return say("Cible");
}

QString aimedRailNoteVolume()
{
    //: Words::aimedRailNoteVolume() — Under that way down, for a volume and for a series.
    return say("La cible est tenue : l’arbre montre où l’on se trouve, et le reste de la bibliothèque n’est pas touché.");
}

QString aimedRailNoteSeries()
{
    //: Words::aimedRailNoteSeries()
    return say("Aucune progression de lecture n’est touchée.");
}

QString aimedVolumeNote(const QString &number)
{
    //: Words::aimedVolumeNote() — « Cible : le tome 2 » — over the toolbar, for a volume aimed at.
    return say("Cible : le %1").arg(called(number));
}

QString aimedChanges(int added, int replaced, int absent)
{
    QStringList parts;
    if (added > 0)
        //: Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.
        parts << say("%n ajouté(s)", nullptr, added);
    if (replaced > 0)
        //: Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.
        parts << say("%n remplacé(s)", nullptr, replaced);
    if (absent > 0)
        //: Words::aimedChanges() — « 2 ajoutés · 2 remplacés · 1 absent » — a part left out where it is nought.
        parts << say("%n absent(s)", nullptr, absent);
    return parts.join(u" · "_s);
}

QString aimedListVolume()
{
    //: Words::aimedListVolume() — « Ce que vous apportez » and « Tomes qui changent » — over the list.
    return say("Ce que vous apportez");
}

QString aimedListSeries()
{
    //: Words::aimedListSeries()
    return say("Tomes qui changent");
}

QString volumeNumbered(const QString &number)
{
    return called(number, true);
}

QString chapterNamed(double number)
{
    //: Words::chapterNamed() — A chapter named by its number, as a tile's caption: « Chapitre 98 ». %1 is the number.
    return say("Chapitre %1").arg(Words::number(number));
}

QString tileCaption(const Api::Entry &file)
{
    const QString title = file.title.value_or(QString()).trimmed();
    const std::optional<double> shown = Api::numberOf(file);
    if (!shown.has_value())
        return title.isEmpty() ? file.file : title;
    const QString number = Words::number(*shown);
    // « Tome 3 » titled « Tome 3 » is untitled; « 3 · Tome 3 » was the same word twice.
    if (const QString named = file.kind == Api::Entry::Kind::Chapter ? chapterNamed(*shown)
                                                                     : volumeNumbered(number);
        title.isEmpty() || titled(named, title) == named)
        return named;
    return titled(number, title);
}

QString coverWord(Api::Entry::Kind kind)
{
    //: Words::coverWord() — The word over the number a borrowed cover carries, in an edition that mixes volumes and chapters: « TOME », « CHAPITRE ». Written in capitals and not raised by a `toUpper`, for the reason the header gives: a word is spelled here, once.
    return kind == Api::Entry::Kind::Chapter ? say("CHAPITRE") : say("TOME");
}

QString percentRead(double fraction)
{
    return percentSent(fraction);
}

QString aimChip(Aim which)
{
    using enum Aim;
    switch (which) {
    case Replace:
        //: Words::aimChip()
        return say("Remplacer");
    case Update:
        //: Words::aimChip()
        return say("Mettre à jour");
    case Add:
        //: Words::aimChip()
        return say("Ajouter");
    case Keep:
        //: Words::aimChip()
        return say("Garder");
    case OtherNumber:
        //: Words::aimChip()
        return say("Autre tome");
    case OtherSeries:
        //: Words::aimChip()
        return say("Autre série");
    case Unnumbered:
        //: Words::aimChip()
        return say("Sans numéro");
    case Twice:
        //: Words::aimChip()
        return say("Deux fois");
    case Same:
        break;
    }
    //: Words::aimChip()
    return say("Identique");
}

QString pagesGoFromTo(int before, int after, bool placeKept)
{
    //: Words::pagesGoFromTo() — « 196 → 200 pages · progression gardée » and its parts.
    return placeKept ? say("%1 → %2 pages · progression gardée").arg(before).arg(after)
                     //: Words::pagesGoFromTo() — How many pages a volume had and has, when the reader's place is lost: « 180 → 192 pages ». %1 and %2 are the page counts.
                     : say("%1 → %2 pages").arg(before).arg(after);
}

QString titleAdded(const QString &title)
{
    //: Words::titleAdded()
    return say("titre ajouté « %1 »").arg(title);
}

QString titleChanged(const QString &title)
{
    //: Words::titleChanged()
    return say("titre changé « %1 »").arg(title);
}

QString chaptersChanged()
{
    //: Words::chaptersChanged()
    return say("chapitres changés");
}

QString newVolume(int pages)
{
    //: Words::newVolume()
    return pages > 0 ? say("nouveau · %1 pages").arg(pages) : say("nouveau");
}

QString absentFromTheDrop()
{
    //: Words::absentFromTheDrop()
    return say("absent de l’apport");
}

QString sameAsHeld()
{
    //: Words::sameAsHeld()
    return say("identique à la bibliothèque");
}

QString comicInfoSays(const QString &number, int pages)
{
    //: Words::comicInfoSays()
    return say("ComicInfo : %1 · %2 p.").arg(called(number, true)).arg(pages);
}

QString saysItBelongsTo(const QString &series)
{
    //: Words::saysItBelongsTo()
    return say("dit appartenir à « %1 »").arg(series);
}

QString withoutNumber()
{
    //: Words::withoutNumber()
    return say("aucun numéro lu");
}

QString numberTwice()
{
    //: Words::numberTwice()
    return say("même numéro qu’un autre fichier");
}

QString heldSide()
{
    //: Words::heldSide() — « Bibliothèque » and « Apport », the two sides of a comparison, and its row labels.
    return say("Bibliothèque");
}

QString arrivingSide()
{
    //: Words::arrivingSide()
    return say("Apport");
}

QString pagesLabel()
{
    //: Words::pagesLabel()
    return say("Pages");
}

QString chaptersLabel()
{
    //: Words::chaptersLabel()
    return say("Chapitres");
}

QString progressLabel()
{
    //: Words::progressLabel()
    return say("Progression");
}

QString comicInfoLabel()
{
    //: Words::comicInfoLabel()
    return say("ComicInfo");
}

QString chaptersSpan(int count, const QString &first, const QString &last)
{
    if (count <= 0)
        return u"0"_s;
    //: Words::chaptersSpan() — How many chapters a volume has, and the first and the last of them: « 12 (1 à 12) ». %1 is the count, %2 and %3 the first and the last chapter.
    return say("%1 (%2 à %3)").arg(count).arg(first, last);
}

QString pageNumbered(int page)
{
    //: Words::pageNumbered()
    return say("page %1").arg(page);
}

QString comicInfoRemoved()
{
    //: Words::comicInfoRemoved()
    return say("sera retiré");
}

QString fileIsAnotherVolume(const QString &own, const QString &aimed)
{
    //: Words::fileIsAnotherVolume() — « Ce fichier est le tome 5, pas le tome 2. » and what goes under it.
    return say("Ce fichier est le %1, pas le %2.").arg(called(own),
                                                     called(aimed));
}

QString nothingWasModified()
{
    //: Words::nothingWasModified()
    return say("Son ComicInfo et son nom le disent. Rien n’a été modifié.");
}

QString fileBelongsToAnotherSeries(const QString &series)
{
    //: Words::fileBelongsToAnotherSeries()
    return say("Ce fichier dit appartenir à « %1 ».").arg(series);
}

QString filePutAtVolume(const QString &number)
{
    //: Words::filePutAtVolume() — The two ways out of a file that is another volume.
    return say("Ranger au %1").arg(called(number));
}

QString recommended()
{
    //: Words::recommended()
    return say("Conseillé");
}

QString volumeIsAdded(const QString &number, const QString &aimed)
{
    //: Words::volumeIsAdded()
    return say("Le %1 n’existe pas : il est ajouté. Le %2 reste intact.").arg(
        called(number), called(aimed));
}

QString volumeIsReplaced(const QString &number, const QString &aimed)
{
    //: Words::volumeIsReplaced()
    return say("Le %1 est remplacé. Le %2 reste intact.").arg(called(number),
                                                            called(aimed));
}

QString replaceAnyway(const QString &aimed)
{
    //: Words::replaceAnyway()
    return say("Remplacer quand même le %1").arg(called(aimed));
}

QString pagesGoFromToSentence(int before, int after)
{
    //: Words::pagesGoFromToSentence()
    return say("Les pages passent de %1 à %2.").arg(before).arg(after);
}

QString progressStays(const QString &number)
{
    //: Words::progressStays() — « Votre progression appartient au tome 2 : elle ne bouge pas. » and the question put when the pages change by much.
    return say("Votre progression appartient au %1 : elle ne bouge pas.").arg(
        called(number));
}

QString keepProgress()
{
    //: Words::keepProgress()
    return say("Garder la progression");
}

QString resetProgress()
{
    //: Words::resetProgress()
    return say("La remettre à zéro");
}

QString volumeNotInTheDrop(const QString &number)
{
    //: Words::volumeNotInTheDrop() — A volume the drop does not bring: it stays.
    return say("Le %1 n’est pas dans l’apport.").arg(called(number));
}

QString volumeStaysInTheLibrary()
{
    //: Words::volumeStaysInTheLibrary()
    return say("Il reste dans la bibliothèque : une série ne perd jamais un tome sans que vous le demandiez.");
}

QString notDeclared()
{
    //: Words::notDeclared() — « Non renseigné » — a value the library's declaration does not carry.
    return say("Non renseigné");
}

QString infosChanged(int count)
{
    //: Words::infosChanged() — « 4 infos modifiées » — over the sheet of the series aimed at. %n is how many pieces of information.
    return say("%n info(s) modifiée(s)", nullptr, count);
}

QString aimedFooter()
{
    //: Words::aimedFooter() — The footer, and « Appliquer 8 changements ».
    return say("Les interrupteurs choisissent ce qui est appliqué.");
}

QString applyChanges(int count)
{
    //: Words::applyChanges() — The button that applies what the switches chose: « Appliquer 4 changements ». %n is how many changes.
    return say("Appliquer %n changement(s)", nullptr, count);
}

QString aimedDrop(const QString &kind)
{
    if (kind == u"SERIES"_s)
        //: Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.
        return say("Un dossier de série");
    if (kind == u"UNIVERSE"_s)
        //: Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.
        return say("Un dossier d’univers");
    if (kind == u"SERIES_NEW_EDITIONS"_s)
        //: Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.
        return say("Un dossier par édition");
    //: Words::aimedDrop() — What the drop zone of a reimport expects, by what it is aimed at.
    return say("Un fichier");
}

QString anotherFile()
{
    //: Words::anotherFile() — « Autre fichier » — back to the drop zone, aimed at the same place.
    return say("Autre fichier");
}

QString newValue()
{
    //: Words::newValue() — « Nouveau » — the chip of the value the drop brings, beside « Garder ».
    return say("Nouveau");
}

QString reimportAsked(const QString &kind, const QString &name)
{
    if (kind == u"ENTRY"_s || kind == u"CHAPTER"_s)
        return reimportVolume(name);
    if (kind == u"SERIES_NEW_EDITIONS"_s)
        return addEditionsTitle(name);
    return reimportTitle(name);
}

QString joinDetails(const QStringList &parts)
{
    return parts.join(u" · "_s);
}

QString identicalNothingToDo(int count)
{
    //: Words::identicalNothingToDo()
    return say("Identiques · %1 · rien à faire").arg(count);
}

// ——— Remplacer un chapitre ———————————————————————————————————————————————————————————

QString replaceChapterTitle(const QString &volume)
{
    //: Words::replaceChapterTitle() — « Remplacer un chapitre du tome 2 » — over the frame of a chapter aimed at.
    return say("Remplacer un chapitre du %1").arg(called(volume));
}

QString chaptersOfVolume(const QString &volume)
{
    //: Words::chaptersOfVolume() — « Chapitres du tome 2 » — over the list of the chapters of the volume.
    return say("Chapitres du %1").arg(called(volume));
}

QString chapterListed(const QString &number, const QString &title)
{
    if (number.isEmpty())
        return title;
    return title.isEmpty() ? number : u"%1 · %2"_s.arg(number, title);
}

QString pagesRange(int from, int to)
{
    //: Words::pagesRange() — « pages 63 à 121 » — pages counted from 1, as a reader counts them.
    return say("pages %1 à %2").arg(from).arg(to);
}

QString pagesRangeChange(int from, int to, int becomesFrom, int becomesTo)
{
    //: Words::pagesRangeChange() — « pages 63 à 121 → 63 à 124 ».
    return say("pages %1 à %2 → %3 à %4").arg(from).arg(to).arg(becomesFrom).arg(becomesTo);
}

QString chapterReplaced()
{
    //: Words::chapterReplaced()
    return say("Remplacer");
}

QString chapterKept()
{
    //: Words::chapterKept()
    return say("Garder");
}

QString chapterShifted(int by)
{
    //: Words::chapterShifted()
    return say("Décalé de %1").arg(by);
}

QString spliceExtra(int delta)
{
    if (delta == 0)
        //: Words::spliceExtra() — « 3 pages en plus », « 2 pages en moins », « Même longueur ».
        return say("Même longueur");
    //: Words::spliceExtra() — What replacing a chapter does to a volume's length: « 12 pages en plus ». %n is the number of pages.
    return delta > 0 ? say("%n page(s) en plus", nullptr, delta)
                     //: Words::spliceExtra() — What replacing a chapter does to a volume's length: « 12 pages en moins ». %n is the number of pages.
                     : say("%n page(s) en moins", nullptr, -delta);
}

QString spliceVolumeNote(const QString &volume, int before, int after)
{
    if (before == after)
        //: Words::spliceVolumeNote() — « Le tome 2 passe de 188 à 191 pages ; les chapitres suivants sont décalés. »
        return say("Le %1 garde ses %2 pages.").arg(called(volume)).arg(before);
    //: Words::spliceVolumeNote() — What replacing a chapter does to the volume when its page count changes: « Le tome 2 passe de 180 à 192 pages ; les chapitres suivants sont décalés. » %1 is the volume, %2 and %3 its page count before and after.
    return say("Le %1 passe de %2 à %3 pages ; les chapitres suivants sont décalés.")
        .arg(called(volume))
        .arg(before)
        .arg(after);
}

QString spliceProgressKept(int page, const QString &chapter)
{
    //: Words::spliceProgressKept() — The reader's place survives the replacement of a chapter: « Votre progression, page 40, reste dans le chapitre 5 : elle est gardée. » %1 is the page, %2 the chapter.
    return say("Votre progression, page %1, reste dans le chapitre %2 : elle est gardée.")
        .arg(page)
        .arg(chapter);
}

QString spliceProgressBrought(int page, int becomes)
{
    //: Words::spliceProgressBrought() — « Votre progression, page 112, est ramenée à la page 124. »
    return say("Votre progression, page %1, est ramenée à la page %2.").arg(page).arg(becomes);
}

QString spliceSource(const QString &file)
{
    //: Words::spliceSource() — « Source : blue_period_t02_v2.cbz ».
    return say("Source : %1").arg(file);
}

QString spliceFooter(const QString &volume)
{
    //: Words::spliceFooter() — « L’archive du tome 2 est réécrite une fois. »
    return say("L’archive du %1 est réécrite une fois.").arg(called(volume));
}

QString replaceChapterLabel()
{
    //: Words::replaceChapterLabel() — « Remplacer le chapitre ».
    return say("Remplacer le chapitre");
}

QString spliceFromLabel()
{
    //: Words::spliceFromLabel() — The two ends of the range, « De » and « à », and the two sides, « Actuel » and « Source ».
    return say("De");
}

QString spliceToLabel()
{
    //: Words::spliceToLabel() — The word between the two page numbers of a range, opposite « De »: « De 12 à 18 ».
    return say("à");
}

QString spliceCurrentSide()
{
    //: Words::spliceCurrentSide()
    return say("Actuel");
}

QString spliceSourceSide()
{
    //: Words::spliceSourceSide()
    return say("Source");
}

// ——— Un univers visé, et une série déjà là ——————————————————————————————————————————

QString reimportUniverse(const QString &name)
{
    //: Words::reimportUniverse() — « Réimporter l’univers « Dragon Ball »… » — the entry of a series header's menu.
    return say("Réimporter l’univers « %1 »…").arg(name);
}

QString universeSubtitle(int held, int arriving)
{
    //: Words::universeSubtitle() — « Univers · 3 séries dans la bibliothèque · 4 dans l’apport ». %n is how many series the library holds of the universe, %1 how many the drop holds.
    return say("Univers · %n série(s) dans la bibliothèque · %1 dans l’apport", nullptr, held)
        .arg(arriving);
}

QString moveDetail(const QString &from, int held, int arriving)
{
    //: Words::moveDetail() — « à la racine, 18 → 20 tomes dans l’univers », or « dans « BD », … ».
    const QString where = from.isEmpty() ? say("à la racine") : say("dans « %1 »").arg(from);
    //: Words::moveDetail() — « à la racine, 18 → 20 tomes dans l’univers », or « dans « BD », … ».
    return say("%1, %2 → %3 tomes dans l’univers").arg(where).arg(held).arg(arriving);
}

QString newSeriesDetail(int volumes)
{
    //: Words::newSeriesDetail() — « nouvelle série · 26 tomes ». %n is how many volumes.
    return say("nouvelle série · %n tome(s)", nullptr, volumes);
}

QString absentSeriesDetail(int volumes)
{
    //: Words::absentSeriesDetail() — « absente de l’apport · 3 tomes ». %n is how many volumes.
    return say("absente de l’apport · %n tome(s)", nullptr, volumes);
}

QString changedSeriesDetail(int changed, int added)
{
    QStringList parts;
    if (changed > 0)
        //: Words::changedSeriesDetail() — A series of an universe drop whose volumes changed: « 3 tomes modifiés ». %n is the number.
        parts << say("%n tome(s) modifié(s)", nullptr, changed);
    if (added > 0)
        //: Words::changedSeriesDetail() — A series of an universe drop that gains volumes: « 2 tomes ajoutés ». %n is the number.
        parts << say("%n tome(s) ajouté(s)", nullptr, added);
    return parts.join(u" · "_s);
}

QString identicalSeriesDetail(int volumes)
{
    //: Words::identicalSeriesDetail() — A series of an universe drop whose volumes are all identical: « 12 tomes identiques ». %n is the number.
    return say("%n tome(s) identique(s)", nullptr, volumes);
}

QString seriesMoveChip()
{
    //: Words::seriesMoveChip()
    return say("Déplacer");
}

QString seriesNewChip()
{
    //: Words::seriesNewChip()
    return say("Ajouter");
}

QString seriesKeepChip()
{
    //: Words::seriesKeepChip()
    return say("Garder");
}

QString seriesChangedChip()
{
    //: Words::seriesChangedChip()
    return say("Modifier");
}

QString seriesIdenticalChip()
{
    //: Words::seriesIdenticalChip()
    return say("Identique");
}

QString seriesExistsChip()
{
    //: Words::seriesExistsChip()
    return say("Existe déjà");
}

QString aimedListUniverse()
{
    //: Words::aimedListUniverse() — « Séries », over the lines of an universe.
    return say("Séries");
}

QString universeRailNote()
{
    //: Words::universeRailNote()
    return say("Aucune série n’est retirée de l’univers sans que vous le demandiez.");
}

QString universeFooter()
{
    //: Words::universeFooter()
    return say("Les séries identiques ne sont ni lues ni renvoyées.");
}

QString universeOrdersNote()
{
    //: Words::universeOrdersNote() — « Univers + ordre nommé ajouté ».
    return say("Univers + ordre nommé ajouté");
}

QString existsAlreadyAt(const QString &from)
{
    //: Words::existsAlreadyAt() — « Elle existe déjà, à la racine. » / « … dans « BD ». »
    return from.isEmpty() ? say("Elle existe déjà, à la racine.")
                          //: Words::existsAlreadyAt() — « Elle existe déjà, à la racine. » / « … dans « BD ». »
                          : say("Elle existe déjà, dans « %1 ».").arg(from);
}

QString moveItWithReadings()
{
    //: Words::moveItWithReadings()
    return say("On la déplace dedans avec ses lectures, au lieu d’en créer une seconde.");
}

QString moveIntoUniverse()
{
    //: Words::moveIntoUniverse()
    return say("Déplacer dans l’univers");
}

QString moveKeepsDetail(int kept, int added)
{
    //: Words::moveKeepsDetail() — What moving a series into an universe does to its volumes: « 3 tomes gardent leur progression ; 1 est ajouté. » The first half is about the volumes the library already holds, the second about those the drop adds. French agrees the verb, so one volume and several are separate halves; the verb of each half is chosen by its own count.
    const QString keeps = kept >= 2 ? say("%n tomes gardent leur progression", nullptr, kept)
                                    //: Words::moveKeepsDetail() — The first half when a single volume keeps its progress: « 1 tome garde sa progression ». %n is 1.
                                    : say("%n tome garde sa progression", nullptr, kept);
    //: Words::moveKeepsDetail() — The second half when several volumes are added: « 3 sont ajoutés ». %n is the number.
    const QString adds = added >= 2 ? say("%n sont ajoutés", nullptr, added)
                                    //: Words::moveKeepsDetail() — The second half when a single volume is added: « 1 est ajouté ». %n is 1.
                                    : say("%n est ajouté", nullptr, added);
    //: Words::moveKeepsDetail() — The two halves of the sentence, joined: « 3 tomes gardent leur progression ; 1 est ajouté. » %1 is the first half, %2 the second.
    return say("%1 ; %2.").arg(keeps, adds);
}

QString createSecondSeries()
{
    //: Words::createSecondSeries()
    return say("Créer une seconde série");
}

QString existingStaysPut()
{
    //: Words::existingStaysPut()
    return say("L’existante ne bouge pas.");
}

QString alreadyInLibrary(const QString &name)
{
    //: Words::alreadyInLibrary() — « « Blue Period » est déjà dans la bibliothèque. »
    return say("« %1 » est déjà dans la bibliothèque.").arg(name);
}

QString reimportOnto(const QString &name)
{
    //: Words::reimportOnto() — « Réimporter sur « Blue Period » ».
    return say("Réimporter sur « %1 »").arg(name);
}

QString newEditionOf(const QString &name)
{
    //: Words::newEditionOf() — « Nouvelle édition de « Blue Period » » and what it does, beside « Réimporter sur… ».
    return say("Nouvelle édition de « %1 »").arg(name);
}

QString newEditionDetail()
{
    //: Words::newEditionDetail()
    return say("Le dossier devient une édition de plus de la série, qui garde les siennes");
}

QString filedUnder(const QString &folder)
{
    //: Words::filedUnder() — « Sera rangé sous Blue Period › Originale » — the folder as the server says it.
    return say("Sera rangé sous %1").arg(folder);
}

QString reshelved(int count, const QString &edition)
{
    //: Words::reshelved() — « 42 tomes → passent dans Blue Period › Originale et prennent ce nom, lecture conservée ». %1 is how many volumes, %2 the edition they move into.
    return (count == 1 ? say("%1 tome → passe dans %2 et prend ce nom, lecture conservée")
                       //: Words::reshelved() — The same sentence for one volume: « 1 tome → passe dans Blue Period › Originale et prend ce nom, lecture conservée ». %1 is 1, %2 the edition it moves into.
                       : say("%1 tomes → passent dans %2 et prennent ce nom, lecture conservée"))
        .arg(count)
        .arg(edition);
}

QString renamedExample(const QString &was, const QString &now)
{
    return u"%1 → %2"_s.arg(was, now);
}

QString namesMeet(const QString &first, const QString &second)
{
    //: Words::namesMeet() — Two files of the import would end up with the same name once renamed. %1 and %2 are their names.
    return say("Deux fichiers prendraient le même nom : %1 et %2.").arg(first, second);
}

} // namespace Words

namespace Words {

namespace {
/// The catalogue in force and the language it speaks. Behind a function rather than two
/// globals: both change when a language is chosen, and neither can be `const`.
struct Speaking {
    QPointer<QTranslator> chosen;
    QString spoken = u"fr"_s;
};

Speaking &speaking()
{
    static Speaking now;
    return now;
}

/// « pt-br », « PT_br » and « pt_BR » are one request, and the catalogue is named the way
/// Qt writes a locale: the language in lower case, the region in upper. Lower-casing the
/// whole of it, as this once did, asked for `leaf_pt_br.qm` and found nothing on a file
/// system that tells the two apart.
QString normalised(const QString &code)
{
    QString wanted = code.trimmed().replace(u'-', u'_');
    if (const qsizetype cut = wanted.indexOf(u'_'); cut >= 0)
        return wanted.left(cut).toLower() + u'_' + wanted.mid(cut + 1).toUpper();
    return wanted.toLower();
}

/// The region asked for, then the language alone, then — for a language that has two
/// catalogues and was asked for with no region — the one with the most readers. A desktop
/// set to « pt » alone is far likelier Brazilian than European. Said once, because the
/// language a catalogue is loaded for and the language the settings name for the system
/// must be the same one.
QStringList candidatesFor(const QString &wanted)
{
    QStringList candidates{wanted};
    if (const qsizetype cut = wanted.indexOf(u'_'); cut >= 0)
        candidates << wanted.left(cut);
    if (wanted == u"pt"_s || wanted.startsWith(u"pt_"_s))
        candidates << u"pt_BR"_s;
    return candidates;
}
} // namespace

const QList<Language> &languages()
{
    // Each language under its own name, and never translated: someone who landed in a
    // language they cannot read must still find theirs in the list. French first, being the
    // source, then the order the catalogues were written in.
    static const QList<Language> all{
        {u"fr"_s, u"Français"_s},   {u"en"_s, u"English"_s},
        {u"es"_s, u"Español"_s},    {u"de"_s, u"Deutsch"_s},
        {u"it"_s, u"Italiano"_s},   {u"nl"_s, u"Nederlands"_s},
        {u"pt_BR"_s, u"Português (Brasil)"_s}, {u"pt_PT"_s, u"Português (Portugal)"_s},
        {u"ja"_s, u"日本語"_s},
    };
    return all;
}

QString knownLanguage(const QString &code)
{
    const QString wanted = normalised(code);
    for (const Language &one : languages()) {
        if (one.code == wanted)
            return one.code;
    }
    return {};
}

QString languageNamed(const QString &code)
{
    const QString known = knownLanguage(code);
    for (const Language &one : languages()) {
        if (one.code == known)
            return one.name;
    }
    return {};
}

QString systemLanguage(const QString &localeName)
{
    const QString wanted = normalised(localeName);
    // « C » and « POSIX » are what a bare terminal answers: nobody's language, so the one
    // everybody has a little of.
    if (wanted.isEmpty() || wanted == u"c"_s || wanted == u"posix"_s)
        return u"en"_s;
    for (const QString &name : candidatesFor(wanted)) {
        if (const QString known = knownLanguage(name); !known.isEmpty())
            return known;
    }
    // Any French — « fr_CA », « fr_BE » — is the source, which the catalogues never name.
    if (wanted == u"fr"_s || wanted.startsWith(u"fr_"_s))
        return u"fr"_s;
    // A language the application does not speak is read in English, not in the author's:
    // a reader of Russian or Chinese finds English far more often than French.
    return u"en"_s;
}

bool chooseLanguage(const QString &code, const QString &folder)
{
    QCoreApplication *const application = QCoreApplication::instance();
    if (!application)
        return false;

    const QString wanted = normalised(code);
    Speaking &now = speaking();
    if (now.chosen) {
        QCoreApplication::removeTranslator(now.chosen);
        now.chosen->deleteLater();
        now.chosen.clear();
    }
    now.spoken = u"fr"_s;
    // French is the source: it has no catalogue, and asking for it is how to go back to it.
    if (wanted.isEmpty() || wanted == u"fr"_s || wanted.startsWith(u"fr_"_s))
        return true;

    for (const QString &name : candidatesFor(wanted)) {
        // Owned until it is installed: a catalogue that does not load is dropped with the scope,
        // and one that does is left to its parent, the application.
        auto catalogue = std::make_unique<QTranslator>(application);
        if (!catalogue->load(u"leaf_"_s + name, folder, QString(), u".qm"_s))
            continue;
        QCoreApplication::installTranslator(catalogue.get());
        now.chosen = catalogue.release();
        // The file's name and not the request's: Qt itself drops a « _JP » it cannot find and
        // loads `leaf_ja`, and saying « ja_JP » for it would name a catalogue that does not exist.
        now.spoken = QFileInfo(now.chosen->filePath()).completeBaseName().mid(5);
        return true;
    }
    return false;
}

QString spokenLanguage()
{
    return speaking().spoken;
}

QString languageTitle()
{
    //: Words::languageTitle() — The heading of the settings card that holds the language, and the name a screen reader gives its list.
    return say("Langue");
}

QString languageOfTheSystem(const QString &name)
{
    //: Words::languageOfTheSystem() — « Système (English) » — the first choice of the language list: follow the system, and say which language that is, written in that language. %1 is its own name, which is never translated.
    return say("Système (%1)").arg(name);
}

QString languageTakesEffectAtNextStart()
{
    //: Words::languageTakesEffectAtNextStart() — Under the language list, once a language has been chosen: the sentences already drawn are not rewritten, so it applies when Leaf is started again.
    return say("Prend effet au prochain démarrage.");
}

QString languageImposed()
{
    //: Words::languageImposed() — Under the language list when the environment variable LEAF_LANGUAGE is set, which wins over the list: the list is shown as it stands and says that it does not act.
    return say("Langue imposée par LEAF_LANGUAGE : ce choix n’agit pas tant qu’elle est définie.");
}

// ---------------------------------------------------------------------------------------
// The libraries: the common one sealed or opening, and the personal one.

QString libraryClosed()
{
    //: Words::libraryClosed() — Said in place of an answer when a request that reads a library is not sent because the library is closed (sealed and not yet opened).
    return say("La bibliothèque est fermée.");
}

QString libraryOpening()
{
    //: Words::libraryOpening() — Said in place of an answer when a request that reads the common library is not sent because the server is still building its index.
    return say("La bibliothèque s’ouvre. Un instant.");
}

QString wrongPassword()
{
    //: Words::wrongPassword() — Under the password field of the personal library when the server refused it.
    return say("Ce mot de passe n’est pas le bon.");
}

QString notARecoveryKey()
{
    //: Words::notARecoveryKey() — Under a recovery key field when what was typed cannot be a key at all: nothing is sent to the server.
    return say("Ce n’est pas une clé de secours : elle compte treize groupes de quatre caractères.");
}

QString recoveryKeyRefused()
{
    //: Words::recoveryKeyRefused() — Under a recovery key field when the server did not accept it for this library.
    return say("Cette clé n’ouvre pas cette bibliothèque.");
}

QString alreadyHasAPersonalLibrary()
{
    //: Words::alreadyHasAPersonalLibrary() — The server refused to make a second personal library for the same profile.
    return say("Vous avez déjà une bibliothèque perso.");
}

QString tryAgainIn(int seconds)
{
    //: Words::tryAgainIn() — Under a field the server has put a brake on after wrong guesses. %n is the seconds left, counted down.
    return say("Trop d’essais ratés. Réessayez dans %n seconde(s).", nullptr, seconds);
}

QString sealedTitle()
{
    //: Words::sealedTitle() — The title of the page that stands in place of the common library while it is sealed and closed.
    return say("La bibliothèque commune est fermée");
}

QString sealedForThePrincipal()
{
    //: Words::sealedForThePrincipal() — Under the title, to the principal, who can open the common library with its recovery key.
    return say("Saisissez la clé de secours pour l’ouvrir. Ensuite, cet appareil l’ouvrira seul.");
}

QString sealedForAReader()
{
    //: Words::sealedForAReader() — Under the title, to a profile that cannot open the common library: nothing to type, only to wait for the principal.
    return say("Le principal doit l’ouvrir avec la clé de secours. Elle apparaîtra ici dès qu’elle sera ouverte.");
}

QString recoveryKeyField()
{
    //: Words::recoveryKeyField() — The label of the field where the recovery key is typed.
    return say("Clé de secours");
}

QString recoveryKeyHint()
{
    //: Words::recoveryKeyHint() — The example shown in the empty recovery key field: groups of four letters and digits.
    return say("7KM2-Q9X4-TW6Z-3DNC-…");
}

QString openTheLibrary()
{
    //: Words::openTheLibrary() — The button that sends the recovery key and opens the common library.
    return say("Ouvrir");
}

QString openingTitle()
{
    //: Words::openingTitle() — The title of the page shown while the server builds the index of the common library.
    return say("Ouverture…");
}

QString openingBody()
{
    //: Words::openingBody() — Under « Ouverture… »: what is happening and how long it may take.
    return say("La bibliothèque commune se prépare. Cela peut prendre une quinzaine de secondes pour une grande bibliothèque.");
}

QString openingPersonalBody()
{
    //: Words::openingPersonalBody() — Under « Ouverture… » once the personal library's password was accepted: it is being prepared.
    return say("Mot de passe accepté. La bibliothèque perso se prépare, ce qui prend quelques secondes, et plus longtemps la toute première fois pour une très grande bibliothèque.");
}

QString personalLabel()
{
    //: Words::personalLabel() — The name of the personal library: the settings card, the lock button's accessible name.
    return say("Ma bibliothèque perso");
}

QString personalTip()
{
    //: Words::personalTip() — The tooltip of the bar's padlock: the personal library and the keys that open or leave it.
    return say("Ma bibliothèque perso (Ctrl+Maj+L)");
}

QString personalPasswordTitle()
{
    //: Words::personalPasswordTitle() — Title of the window that asks the password of the personal library.
    return say("Ouvrir votre bibliothèque perso");
}

QString personalPasswordBody()
{
    //: Words::personalPasswordBody() — What the password window says under its title.
    return say("Saisissez votre mot de passe. La bibliothèque se verrouille seule après 30 minutes d’inactivité.");
}

QString passwordField()
{
    //: Words::passwordField() — Label of a password field.
    return say("Mot de passe");
}

QString passwordAgainField()
{
    //: Words::passwordAgainField() — Label of the field where the new password is typed a second time.
    return say("Confirmer le mot de passe");
}

QString passwordsDiffer()
{
    //: Words::passwordsDiffer() — Said under the fields when the two passwords typed differ.
    return say("Les deux mots de passe ne sont pas identiques.");
}

QString forgotPassword()
{
    //: Words::forgotPassword() — The link to the recovery window, under the password field.
    return say("Mot de passe oublié ?");
}

QString createTitle()
{
    //: Words::createTitle() — Title of the window that creates the personal library.
    return say("Créer votre bibliothèque perso");
}

QString createBody()
{
    //: Words::createBody() — What the creation window says under its title.
    return say("Elle est chiffrée et reste invisible des autres profils. Choisissez un mot de passe et une couleur.");
}

QString colourHeading()
{
    //: Words::colourHeading() — Heading of the row of colours the personal library may wear.
    return say("Couleur");
}

QString createAction()
{
    //: Words::createAction() — The button that creates the personal library.
    return say("Créer");
}

QString keyTitle()
{
    //: Words::keyTitle() — Title of the window that shows the recovery key, once.
    return say("Votre clé de secours");
}

QString keyBody()
{
    //: Words::keyBody() — What the recovery key window says: shown once, and the only way back from a forgotten password.
    return say("Notez-la maintenant : elle ne sera plus affichée. Sans elle, un mot de passe oublié ne peut pas être remplacé.");
}

QString keyNoted()
{
    //: Words::keyNoted() — The box that must be ticked before the recovery key window can be closed.
    return say("Je l’ai notée");
}

QString keyCopy()
{
    //: Words::keyCopy() — The button that copies the recovery key.
    return say("Copier");
}

QString keyDone()
{
    //: Words::keyDone() — The button that closes the recovery key window.
    return say("Terminer");
}

QString recoverTitle()
{
    //: Words::recoverTitle() — Title of the window that replaces a forgotten password with the recovery key.
    return say("Retrouver l’accès");
}

QString recoverBody()
{
    //: Words::recoverBody() — What the recovery window says under its title.
    return say("Saisissez la clé de secours de votre bibliothèque perso, puis choisissez un nouveau mot de passe.");
}

QString newPasswordField()
{
    //: Words::newPasswordField() — Label of the field for the password that replaces the old one.
    return say("Nouveau mot de passe");
}

QString currentPasswordField()
{
    //: Words::currentPasswordField() — Label of the field for the password in force.
    return say("Mot de passe actuel");
}

QString changePasswordTitle()
{
    //: Words::changePasswordTitle() — Title of the window and the command that change the password of the personal library.
    return say("Changer le mot de passe");
}

QString changeAction()
{
    //: Words::changeAction() — The button that changes the password.
    return say("Changer");
}

QString deleteTitle()
{
    //: Words::deleteTitle() — Title of the confirmation before the personal library is erased.
    return say("Supprimer votre bibliothèque perso ?");
}

QString deleteBody()
{
    //: Words::deleteBody() — What erasing the personal library does.
    return say("Tout ce qu’elle contient sera effacé, sans retour possible.");
}

QString deleteAction()
{
    //: Words::deleteAction() — The button that erases the personal library.
    return say("Supprimer");
}

QString deletePersonal()
{
    //: Words::deletePersonal() — The settings command that asks to erase the personal library.
    return say("Supprimer ma bibliothèque perso");
}

QString createPersonal()
{
    //: Words::createPersonal() — The settings command that creates the personal library.
    return say("Créer ma bibliothèque perso");
}

QString cancelAction()
{
    //: Words::cancelAction() — The button that closes a window without doing what it asked.
    return say("Annuler");
}

QString stateOpen()
{
    //: Words::stateOpen() — The personal library is open.
    return say("Ouverte");
}

QString stateLocked()
{
    //: Words::stateLocked() — The personal library is locked.
    return say("Verrouillée");
}

QString stateAbsent()
{
    //: Words::stateAbsent() — The personal library does not exist yet.
    return say("Pas encore créée");
}

QString lockAfterIdle()
{
    //: Words::lockAfterIdle() — What the settings say about the idle lock of the personal library.
    return say("Se verrouille seule après 30 minutes d’inactivité.");
}

QString lockNow()
{
    //: Words::lockNow() — The settings command that locks the personal library.
    return say("Verrouiller maintenant");
}

QString leaveTitle()
{
    //: Words::leaveTitle() — Title of the confirmation asked in the personal library before another profile reads.
    return say("Changer de profil ?");
}

QString leaveBody()
{
    //: Words::leaveBody() — What changing profile does to an open personal library.
    return say("Votre bibliothèque perso va être verrouillée avant de changer de profil.");
}

QString leaveStay()
{
    //: Words::leaveStay() — The button that stays in the personal library.
    return say("Rester");
}

QString leaveGo()
{
    //: Words::leaveGo() — The button that locks the personal library and asks who reads.
    return say("Changer de profil");
}

QString importIntoCommon()
{
    //: Words::importIntoCommon() — The pill of the import window when it files into the common library.
    return say("Bibliothèque commune");
}

QString importIntoPersonal()
{
    //: Words::importIntoPersonal() — The pill of the import window when it files into the personal library.
    return say("Bibliothèque perso");
}

QString emptyPersonalTitle()
{
    //: Words::emptyPersonalTitle() — Title of the home of a personal library with nothing in it.
    return say("Votre bibliothèque perso est vide");
}

QString emptyPersonalBody()
{
    //: Words::emptyPersonalBody() — What the empty personal home says under its title.
    return say("Importez vos premiers tomes pour les retrouver ici.");
}

QString emptyPersonalAction()
{
    //: Words::emptyPersonalAction() — The button of the empty personal home.
    return say("Importer des fichiers");
}

QString personalCreated()
{
    //: Words::personalCreated() — Headline of the bubble that follows the creation of the personal library.
    return say("Bibliothèque perso créée");
}

QString personalCreatedDetail()
{
    //: Words::personalCreatedDetail() — Detail of the bubble that follows the creation of the personal library.
    return say("Elle est ouverte et se verrouillera seule après 30 minutes d’inactivité.");
}

QString personalLockedIdle()
{
    //: Words::personalLockedIdle() — Headline of the bubble said when the server locked the personal library for inactivity.
    return say("Bibliothèque perso verrouillée");
}

QString personalLockedIdleDetail()
{
    //: Words::personalLockedIdleDetail() — Detail of the idle-lock bubble.
    return say("Après 30 minutes d’inactivité.");
}

QString reopen()
{
    //: Words::reopen() — The one thing the idle-lock bubble offers: ask the password again.
    return say("Rouvrir");
}

QString personalShortcut()
{
    //: Words::personalShortcut() — What the shortcut Ctrl+Maj+L does, in the guide of commands.
    return say("Ouvrir ou quitter la bibliothèque perso");
}

} // namespace Words
