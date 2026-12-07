// What the parser does with what the server actually sends.
//
// The interesting cases are not the happy one. They are: a required field the server forgot,
// a `null` that must not become an empty string, and a word this client has never heard of.
// The first two must fail loudly, the third must not fail at all — and the difference between
// those two reactions is the whole design.
//
// Fixtures are built as QJsonObject rather than parsed from text, because moc cannot read a
// raw string literal and escaped JSON is unreadable. It also means a typo in a field name is
// a typo in one place.

#include "Api.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QTest>

using Qt::Literals::StringLiterals::operator""_s;

namespace {

QJsonObject aSeries()
{
    return QJsonObject{
        {u"id"_s, u"ed-1"_s},
        {u"workId"_s, u"wk-1"_s},
        {u"name"_s, u"Assassination Classroom"_s},
        {u"work"_s, u"Assassination Classroom"_s},
        {u"entryCount"_s, 21},
        {u"chapterCount"_s, 180},
        {u"arcCount"_s, 0},
        {u"universe"_s, QJsonValue::Null},
        {u"edition"_s, QJsonValue::Null},
        {u"author"_s, u"Yūsei Matsui"_s},
        {u"authors"_s, QJsonArray{u"Yūsei Matsui"_s}},
        {u"artists"_s, QJsonArray{u"Yūsei Matsui"_s}},
        {u"medium"_s, u"manga"_s},
        {u"readingDirection"_s, u"RIGHT_TO_LEFT"_s},
        {u"status"_s, u"completed"_s},
        {u"readStatus"_s, u"IN_PROGRESS"_s},
        {u"declaredVolumes"_s, 21},
        {u"ownedVolumes"_s, 21},
        {u"missingVolumes"_s, QJsonArray{}},
        {u"missingChapters"_s, QJsonArray{3.5}},
        {u"genres"_s, QJsonArray{u"Action"_s, u"Comédie"_s}},
        {u"tags"_s, QJsonArray{u"École"_s}},
        {u"ageRating"_s, u"12+"_s},
        {u"publisher"_s, u"Kana"_s},
        {u"collection"_s, QJsonValue::Null},
        {u"colour"_s, true},
        {u"coverVolume"_s, 2.5},
        {u"language"_s, u"fr"_s},
        {u"addedAt"_s, 1750000000},
        {u"lastAddedAt"_s, 1755000000},
    };
}

QJsonObject anEntry()
{
    return QJsonObject{
        {u"id"_s, u"en-12"_s},
        {u"type"_s, u"VOLUME"_s},
        {u"number"_s, 12},
        {u"title"_s, QJsonValue::Null},
        {u"pageCount"_s, 190},
        {u"chapterCount"_s, 4},
        {u"file"_s, u"Tome 12.cbz"_s},
        {u"size"_s, 61234567},
    };
}

} // namespace

class ReadsTheContract : public QObject
{
    Q_OBJECT

private slots:
    void anyScriptSurvives();

    // ——— L'import ———————————————————————————————————————————————————————————

    /// The shape a file crosses the seam in, three times over: proposed, sent, filed.
    void a_proposal_arrives_with_everything_it_has_to_ask()
    {
        const QJsonObject body{
            {u"received"_s, u"rcv_1"_s},
            {u"name"_s, u"Tome 7.cbz"_s},
            {u"size"_s, 134217728},
            {u"read"_s,
             QJsonObject{{u"work"_s, u"Death Note"_s},
                         {u"edition"_s, u"Black Edition"_s},
                         {u"type"_s, u"VOLUME"_s},
                         {u"number"_s, 7},
                         {u"title"_s, u"Le pari"_s},
                         {u"chapterCount"_s, 12}}},
            {u"confidence"_s, u"AMBIGUOUS"_s},
            {u"reason"_s, u"deux séries portent ce nom"_s},
            {u"candidates"_s,
             QJsonArray{QJsonObject{{u"seriesId"_s, u"ed-1"_s}, {u"name"_s, u"Death Note"_s}},
                        QJsonObject{{u"seriesId"_s, u"ed-2"_s},
                                    {u"name"_s, u"Death Note · Black Edition"_s}}}},
            {u"replaces"_s, QJsonValue()},
            {u"concerns"_s, QJsonArray{u"un marqueur commence après la dernière page"_s}},
        };

        const Api::Read<Api::Proposal> got = Api::proposal(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        const Api::Proposal &said = *got.value;

        QCOMPARE(said.received, u"rcv_1"_s);
        QCOMPARE(said.size, 134217728LL);
        QCOMPARE(said.confidence, Api::Proposal::Confidence::Ambiguous);
        QCOMPARE(said.read.work, std::optional<QString>(u"Death Note"_s));
        QCOMPARE(said.read.number, std::optional<double>(7));
        QCOMPARE(said.read.chapterCount, 12);
        QCOMPARE(said.candidates.size(), 2);
        QCOMPARE(said.candidates.at(1).name, u"Death Note · Black Edition"_s);
        // A JSON null is the contract's way of saying "not recorded", and it is not a
        // string this client should ever show.
        QVERIFY(!said.replaces.has_value());
        QCOMPARE(said.concerns.size(), 1);
    }

    /// A file that says nothing about itself is an ordinary file from somewhere else. It
    /// is offered anyway, and every field of its reading is simply absent.
    void a_file_that_declares_nothing_is_read_without_complaint()
    {
        const QJsonObject body{
            {u"received"_s, u"rcv_2"_s}, {u"name"_s, u"scan.cbz"_s},
            {u"size"_s, 12},             {u"read"_s, QJsonObject{}},
            {u"confidence"_s, u"UNKNOWN"_s}, {u"reason"_s, u"rien à quoi le rattacher"_s},
        };

        const Api::Read<Api::Proposal> got = Api::proposal(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QVERIFY(!got.value->read.work.has_value());
        QCOMPARE(got.value->read.chapterCount, 0);
        QVERIFY(got.value->candidates.isEmpty());
        QVERIFY(got.value->concerns.isEmpty());
    }

    /// Structure is strict: a proposal without its reading is not a weaker proposal, it is
    /// an answer this client cannot act on, and it says which field was missing.
    void a_proposal_without_its_reading_is_refused_and_names_the_field()
    {
        const QJsonObject body{
            {u"received"_s, u"rcv_3"_s},     {u"name"_s, u"x.cbz"_s},
            {u"size"_s, 12},                 {u"confidence"_s, u"CERTAIN"_s},
            {u"reason"_s, u"une seule série"_s},
        };

        const Api::Read<Api::Proposal> got = Api::proposal(body);
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"read"_s), qPrintable(got.trouble));
    }

    /// Vocabulary is loose. A confidence this client has not learned leaves the item
    /// standing, shown by the sentence the server wrote — the server may grow a word
    /// before the client does, and a file vanishing from a list for being described too
    /// well is the worse answer.
    void a_confidence_this_client_never_heard_of_leaves_the_file_standing()
    {
        const QJsonObject body{
            {u"received"_s, u"rcv_4"_s},  {u"name"_s, u"x.cbz"_s},
            {u"size"_s, 12},              {u"read"_s, QJsonObject{}},
            {u"confidence"_s, u"PERPLEXED"_s}, {u"reason"_s, u"quelque chose de neuf"_s},
        };

        const Api::Read<Api::Proposal> got = Api::proposal(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->confidence, Api::Proposal::Confidence::Other);
        QCOMPARE(got.value->reason, u"quelque chose de neuf"_s);
    }

    /// The place held for a file, and the proposal inside it. A broken proposal breaks the
    /// reservation: there is nothing to do with an id whose answer cannot be read.
    void a_reservation_carries_its_proposal_and_falls_with_it()
    {
        const QJsonObject inside{
            {u"received"_s, u"rcv_5"_s},  {u"name"_s, u"Tome 1.cbz"_s},
            {u"size"_s, 40},              {u"read"_s, QJsonObject{}},
            {u"confidence"_s, u"CERTAIN"_s}, {u"reason"_s, u"une seule série"_s},
        };
        const Api::Read<Api::Reserved> got =
            Api::reserved(QJsonObject{{u"id"_s, u"rcv_5"_s}, {u"proposal"_s, inside}});
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->id, u"rcv_5"_s);
        QCOMPARE(got.value->proposal.confidence, Api::Proposal::Confidence::Certain);

        QJsonObject broken = inside;
        broken.remove(u"read"_s);
        const Api::Read<Api::Reserved> fell =
            Api::reserved(QJsonObject{{u"id"_s, u"rcv_5"_s}, {u"proposal"_s, broken}});
        QVERIFY(!fell.ok());
    }

    /// Where to resume. Both counts are required and neither may be guessed: a `received`
    /// read as zero because it was absent would send a whole volume again.
    void what_the_server_holds_is_read_as_a_number_and_never_guessed()
    {
        const Api::Read<Api::Staged> got = Api::staged(QJsonObject{
            {u"id"_s, u"rcv_6"_s},
            {u"name"_s, u"Tome 2.cbz"_s},
            {u"size"_s, 134217728},
            {u"received"_s, 104857600},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->size, 134217728LL);
        QCOMPARE(got.value->received, 104857600LL);

        const Api::Read<Api::Staged> without = Api::staged(QJsonObject{
            {u"id"_s, u"rcv_6"_s}, {u"name"_s, u"Tome 2.cbz"_s}, {u"size"_s, 134217728}});
        QVERIFY(!without.ok());
    }

    /// A file waiting for a decision, or for its bytes. `received` is what tells the two
    /// apart, so it cannot be optional here either.
    void a_waiting_file_says_how_much_of_it_is_actually_there()
    {
        const Api::Read<Api::Waiting> got = Api::waiting(QJsonObject{
            {u"id"_s, u"rcv_7"_s},
            {u"name"_s, u"Tome 3.cbz"_s},
            {u"size"_s, 900},
            {u"lastTouchedAt"_s, 1788463365455LL},
            {u"origin"_s, u"DROP"_s},
            {u"onlyCopy"_s, true},
            {u"received"_s, 0},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->lastTouchedAt, 1788463365455LL);
        QVERIFY(got.value->onlyCopy);
        QCOMPARE(got.value->received, 0LL);
    }

    /// Where it went. `renamed` is defaulted in the contract, so a server that leaves it
    /// out means false rather than nothing.
    void a_filed_volume_says_where_it_went_and_what_it_cost()
    {
        const Api::Read<Api::Filed> got = Api::filed(QJsonObject{
            {u"entryId"_s, u"en-9"_s},
            {u"path"_s, u"Death Note/Tome 7.cbz"_s},
            {u"replacement"_s, true},
            {u"note"_s, u"le compte déclaré est passé à 7"_s},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QVERIFY(got.value->replacement);
        QVERIFY(!got.value->renamed);
        QCOMPARE(got.value->note, std::optional<QString>(u"le compte déclaré est passé à 7"_s));
    }

    /// The question is about the volumes, never about the file names — which is why all of
    /// this crosses the wire rather than just the path.
    void a_collision_carries_what_each_of_the_two_says_about_itself()
    {
        const Api::Read<Api::Collision> got = Api::collision(QJsonObject{
            {u"path"_s, u"Death Note/Tome 7.cbz"_s},
            {u"entryId"_s, QJsonValue()},
            {u"occupies"_s, QJsonObject{{u"work"_s, u"Death Note"_s}, {u"number"_s, 7}}},
            {u"arriving"_s,
             QJsonObject{{u"work"_s, u"Death Note"_s},
                         {u"number"_s, 7},
                         {u"title"_s, u"Le pari"_s}}},
            {u"sameVolume"_s, true},
            {u"agrees"_s, QJsonArray{u"work"_s, u"number"_s}},
            {u"identical"_s, false},
            {u"wouldBecome"_s, u"Tome 7 (2).cbz"_s},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QVERIFY(got.value->sameVolume);
        QVERIFY(!got.value->identical);
        // Absent for a file dropped into the folder and not yet scanned.
        QVERIFY(!got.value->entryId.has_value());
        QCOMPARE(got.value->occupies.number, std::optional<double>(7));
        QCOMPARE(got.value->arriving.title, std::optional<QString>(u"Le pari"_s));
        QCOMPARE(got.value->agrees, QList<QString>({u"work"_s, u"number"_s}));
        QCOMPARE(got.value->wouldBecome, u"Tome 7 (2).cbz"_s);
    }

    /// What a folder would make. The sentence the dialog writes from is here and nowhere
    /// else: a reader cannot undo « it created a second universe » by deleting a file.
    void an_opened_folder_says_what_it_would_create()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"Terres d’Arran"_s},
            {u"creates"_s,
             QJsonArray{QJsonObject{{u"kind"_s, u"UNIVERSE"_s},
                                    {u"name"_s, u"Terres d’Arran"_s},
                                    {u"at"_s, u""_s}},
                        QJsonObject{{u"kind"_s, u"WORK"_s},
                                    {u"name"_s, u"Elfes"_s},
                                    {u"at"_s, u"Elfes"_s}}}},
            {u"toSend"_s, QJsonArray{u"Elfes/Tome 1.cbz"_s}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 134217728},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->creates.size(), 2);
        QCOMPARE(got.value->creates.constFirst().kind, u"UNIVERSE"_s);
        QCOMPARE(got.value->creates.constLast().at, u"Elfes"_s);
        QCOMPARE(got.value->bytesToSend, 134217728LL);
        QCOMPARE(got.value->toSend, QList<QString>({u"Elfes/Tome 1.cbz"_s}));
    }

    /// Every field of the new schemas, so a field the client stops reading is a test that
    /// fails and not a screen that quietly shows less than the server knew.
    void a_reimport_answer_is_read_whole()
    {
        const QJsonObject held{
            {u"entryId"_s, u"en-1"_s},   {u"number"_s, 2.5},        {u"title"_s, u"Ciel"_s},
            {u"file"_s, u"Tome 2.cbz"_s}, {u"size"_s, 4096},        {u"pages"_s, 180},
            {u"chapters"_s, QJsonArray{1, 2}}, {u"page"_s, 40},     {u"finished"_s, false},
            {u"others"_s, 2}};
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"Blue Period"_s},
            {u"bytesToSend"_s, 10},
            {u"target"_s,
             QJsonObject{{u"kind"_s, u"CHAPTER"_s},
                         {u"id"_s, u"ch-1"_s},
                         {u"name"_s, u"Chapitre 4"_s},
                         {u"trail"_s,
                          QJsonArray{QJsonObject{{u"kind"_s, u"SERIES"_s},
                                                 {u"id"_s, u"ed-1"_s},
                                                 {u"name"_s, u"Blue Period"_s},
                                                 {u"count"_s, 12}}}}}},
            {u"volumes"_s,
             QJsonArray{QJsonObject{
                 {u"path"_s, u"Tome 2.cbz"_s},
                 {u"lands"_s, u"Tome 2.cbz"_s},
                 {u"outcome"_s, u"REPLACE"_s},
                 {u"number"_s, 2.5},
                 {u"entryId"_s, u"en-1"_s},
                 {u"wanted"_s, u"en-9"_s},
                 {u"present"_s, held},
                 {u"arriving"_s, QJsonObject{{u"pages"_s, 190},
                                             {u"title"_s, u"Ciel"_s},
                                             {u"chapters"_s, QJsonArray{1, 2, 3}}}},
                 {u"differs"_s, QJsonArray{u"pages"_s}}}}},
            {u"absent"_s, QJsonArray{held}},
            {u"splice"_s,
             QJsonObject{{u"pagesBefore"_s, 180},
                         {u"pagesAfter"_s, 190},
                         {u"page"_s, 40},
                         {u"pageBecomes"_s, 45},
                         {u"chapters"_s,
                          QJsonArray{QJsonObject{{u"id"_s, u"ch-1"_s},
                                                 {u"number"_s, 4},
                                                 {u"title"_s, QJsonValue::Null},
                                                 {u"from"_s, 30},
                                                 {u"to"_s, 59},
                                                 {u"becomesFrom"_s, 30},
                                                 {u"becomesTo"_s, 69},
                                                 {u"outcome"_s, u"REPLACE"_s}}}}}},
            {u"absentSeries"_s, QJsonArray{QJsonObject{{u"workId"_s, u"wk-2"_s},
                                                       {u"seriesId"_s, u"ed-2"_s},
                                                       {u"name"_s, u"Elfes"_s},
                                                       {u"volumes"_s, 7}}}},
            {u"resembles"_s, QJsonArray{QJsonObject{{u"at"_s, u"blue period"_s},
                                                    {u"seriesId"_s, u"ed-1"_s},
                                                    {u"name"_s, u"Blue Period"_s},
                                                    {u"from"_s, u"BD"_s}}}},
            {u"toSend"_s, QJsonArray{u"Tome 2.cbz"_s}},
            {u"alreadyThere"_s, QJsonArray{}},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));

        QCOMPARE(got.value->target->kind, u"CHAPTER"_s);
        QCOMPARE(got.value->target->name, u"Chapitre 4"_s);
        QCOMPARE(got.value->target->trail.constFirst().count, 12);
        const Api::VolumeMatch &match = got.value->volumes.constFirst();
        QCOMPARE(match.path, u"Tome 2.cbz"_s);
        QCOMPARE(match.lands, u"Tome 2.cbz"_s);
        QCOMPARE(match.outcome, Api::Outcome::Replace);
        QCOMPARE(match.number, std::optional<double>(2.5));
        QCOMPARE(match.entryId, u"en-1"_s);
        QCOMPARE(match.wanted, u"en-9"_s);
        QCOMPARE(match.arriving.pages, std::optional<int>(190));
        QCOMPARE(match.arriving.title, std::optional<QString>(u"Ciel"_s));
        QCOMPARE(match.arriving.chapters, QList<double>({1, 2, 3}));
        QCOMPARE(match.differs, QList<QString>({u"pages"_s}));
        QVERIFY(match.present);
        QCOMPARE(match.present->file, u"Tome 2.cbz"_s);
        QCOMPARE(match.present->size, 4096LL);
        QCOMPARE(match.present->pages, 180);
        QCOMPARE(match.present->chapters, QList<double>({1, 2}));
        QCOMPARE(match.present->page, std::optional<int>(40));
        QCOMPARE(match.present->others, 2);
        QVERIFY(!match.present->finished);
        QCOMPARE(got.value->absent.constFirst().entryId, u"en-1"_s);
        QCOMPARE(got.value->splice->pagesAfter, 190);
        QCOMPARE(got.value->splice->pageBecomes, std::optional<int>(45));
        QCOMPARE(got.value->splice->chapters.constFirst().outcome, u"REPLACE"_s);
        QCOMPARE(got.value->splice->chapters.constFirst().becomesTo, 69);
        QVERIFY(!got.value->splice->chapters.constFirst().title);
        QCOMPARE(got.value->absentSeries.constFirst().volumes, 7);
        QCOMPARE(got.value->resembles.constFirst().from, u"BD"_s);

        const Api::Read<Api::Installed> done = Api::installed(QJsonObject{
            {u"root"_s, u"Blue Period"_s},
            {u"installed"_s, 1},
            {u"open"_s, false},
            {u"orphans"_s, QJsonArray{}},
            {u"replaced"_s,
             QJsonArray{QJsonObject{{u"path"_s, u"Tome 2.cbz"_s},
                                    {u"entryId"_s, u"en-1"_s},
                                    {u"keptAt"_s, u"replaced/imp_1/Tome 2.cbz"_s}}}},
        });
        QVERIFY2(done.ok(), qPrintable(done.trouble));
        QCOMPARE(done.value->replaced.constFirst().keptAt, u"replaced/imp_1/Tome 2.cbz"_s);
        QCOMPARE(done.value->replaced.constFirst().entryId, u"en-1"_s);
    }

    /// The announcement says where each file will be filed, under what name, and which
    /// files would meet. An older server says none of it, and the import goes on without.
    void an_announcement_is_read_with_the_names_the_server_gives()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"Dragon Ball"_s},
            {u"creates"_s, QJsonArray{}},
            {u"replaces"_s, QJsonArray{}},
            {u"declarations"_s, QJsonArray{}},
            {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 0},
            {u"landsAs"_s,
             QJsonArray{QJsonObject{{u"path"_s, u"Perfect/DB 01.cbz"_s},
                                    {u"folder"_s, u"Dragon Ball › Perfect"_s},
                                    {u"file"_s, u"dragon-ball_tome_001.cbz"_s},
                                    {u"wasCalled"_s, u"DB 01.cbz"_s}}}},
            {u"collisions"_s, QJsonArray{QJsonObject{{u"path"_s, u"a.cbz"_s},
                                                     {u"with"_s, u"b.cbz"_s}}}},
            {u"reshelved"_s, QJsonArray{QJsonObject{{u"edition"_s, u"Dragon Ball › Originale"_s},
                                                    {u"count"_s, 42}}}},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->landsAs.constFirst().folder, u"Dragon Ball › Perfect"_s);
        QCOMPARE(got.value->landsAs.constFirst().file, u"dragon-ball_tome_001.cbz"_s);
        QCOMPARE(got.value->landsAs.constFirst().wasCalled, u"DB 01.cbz"_s);
        QCOMPARE(got.value->collisions.constFirst().with, u"b.cbz"_s);
        QCOMPARE(got.value->reshelved.constFirst().count, 42);

        const Api::Read<Api::Opened> named = Api::opened(QJsonObject{
            {u"id"_s, u"imp_2"_s},
            {u"root"_s, u"Ajout"_s},
            {u"creates"_s, QJsonArray{}},
            {u"replaces"_s, QJsonArray{}},
            {u"declarations"_s, QJsonArray{}},
            {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 0},
            {u"editionsNeedingAName"_s,
             QJsonArray{QJsonObject{{u"path"_s, u"@current"_s}, {u"current"_s, true}}}},
            {u"problems"_s, QJsonArray{QJsonObject{{u"path"_s, u"B"_s},
                                                    {u"kind"_s, u"DUPLICATE"_s},
                                                    {u"with"_s, u"Originale"_s}}}},
        });
        QVERIFY2(named.ok(), qPrintable(named.trouble));
        QVERIFY(named.value->editionsNeedingAName.constFirst().current);
        QCOMPARE(named.value->problems.constFirst().with, u"Originale"_s);

        const Api::Read<Api::Opened> older = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"Dragon Ball"_s},
            {u"creates"_s, QJsonArray{}},
            {u"replaces"_s, QJsonArray{}},
            {u"declarations"_s, QJsonArray{}},
            {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 0},
        });
        QVERIFY2(older.ok(), qPrintable(older.trouble));
        QVERIFY(older.value->landsAs.isEmpty());
    }

    /// The server may learn a word before the client does: the file stays on screen, by its
    /// path and its volume, as « Other » rather than vanishing for being described too well.
    void an_outcome_the_client_does_not_know_keeps_its_volume()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"S"_s},
            {u"bytesToSend"_s, 0},
            {u"toSend"_s, QJsonArray{}},
            {u"volumes"_s,
             QJsonArray{QJsonObject{{u"path"_s, u"Tome 1.cbz"_s},
                                    {u"outcome"_s, u"MERGE"_s},
                                    {u"entryId"_s, u"en-1"_s},
                                    {u"arriving"_s, QJsonObject{}}}}},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->volumes.constFirst().outcome, Api::Outcome::Other);
        QCOMPARE(got.value->volumes.constFirst().entryId, u"en-1"_s);
    }

    /// Structure is strict: a comparison that does not say which file it is about names
    /// nothing, and is refused with the field.
    void a_volume_match_without_its_path_is_refused_and_named()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"S"_s},
            {u"bytesToSend"_s, 0},
            {u"toSend"_s, QJsonArray{}},
            {u"volumes"_s, QJsonArray{QJsonObject{{u"outcome"_s, u"SAME"_s},
                                                  {u"arriving"_s, QJsonObject{}}}}},
        });
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"path"_s), qPrintable(got.trouble));
    }

    /// « éditeur » says something differs and « Pika » says what a rewrite would lose, which
    /// is what a reader decides on.
    void the_present_values_of_a_declaration_are_read()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s},
            {u"root"_s, u"S"_s},
            {u"bytesToSend"_s, 0},
            {u"toSend"_s, QJsonArray{}},
            {u"declarations"_s,
             QJsonArray{QJsonObject{{u"path"_s, u"work.json"_s},
                                    {u"differs"_s, QJsonArray{u"publisher"_s}},
                                    {u"present"_s,
                                     QJsonObject{{u"publisher"_s, u"Pika"_s}}}}}},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->declarations.constFirst().present.value(u"publisher"_s).toString(),
                 u"Pika"_s);
    }

    /// And what it would *move*: a series the library already holds, that this folder
    /// declares somewhere else. It is not a creation and the dialog must not word it as one
    /// — the two are told apart only because a folder's identity travels in its sidecar.
    void an_opened_folder_says_what_it_would_move()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_5"_s},
            {u"root"_s, u"Terres d’Arran"_s},
            {u"creates"_s, QJsonArray{}},
            {u"moves"_s,
             QJsonArray{QJsonObject{{u"workId"_s, u"w-1"_s},
                                    {u"name"_s, u"Elfes"_s},
                                    {u"from"_s, u"/srv/leaf/library/Mangas/Elfes"_s},
                                    {u"at"_s, u"Elfes"_s},
                                    {u"matched"_s, u"TITLE"_s}}}},
            {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 0},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->moves.size(), 1);
        QCOMPARE(got.value->moves.constFirst().workId, u"w-1"_s);
        QCOMPARE(got.value->moves.constFirst().name, u"Elfes"_s);
        QCOMPARE(got.value->moves.constFirst().from, u"/srv/leaf/library/Mangas/Elfes"_s);
        QCOMPARE(got.value->moves.constFirst().at, u"Elfes"_s);
        QCOMPARE(got.value->moves.constFirst().matched, u"TITLE"_s);

        // A line missing what a move is aimed with is refused by name: without the identity
        // the box would be there to tick and would file nothing.
        const Api::Read<Api::Opened> half = Api::opened(QJsonObject{
            {u"id"_s, u"imp_6"_s},
            {u"root"_s, u"Terres d’Arran"_s},
            {u"creates"_s, QJsonArray{}},
            {u"moves"_s, QJsonArray{QJsonObject{{u"name"_s, u"Elfes"_s}}}},
            {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{}},
            {u"bytesToSend"_s, 0},
        });
        QVERIFY(!half.ok());
        QVERIFY2(half.trouble.contains(u"workId"_s), qPrintable(half.trouble));
    }

    /// Nothing to create is an ordinary answer — everything announced is already there
    /// under a name the library knows.
    void a_folder_that_creates_nothing_reads_fine()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_2"_s},   {u"root"_s, u"Bleach"_s},
            {u"creates"_s, QJsonArray{}}, {u"toSend"_s, QJsonArray{}},
            {u"alreadyThere"_s, QJsonArray{u"Tome 1.cbz"_s}},
            {u"bytesToSend"_s, 0},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QVERIFY(got.value->creates.isEmpty());
        QCOMPARE(got.value->bytesToSend, 0LL);
    }

    /// Where to resume, per file. The one map that crosses this seam, and a count in it
    /// that is not a number would send a whole volume again.
    void a_session_says_how_much_of_each_file_is_there()
    {
        const Api::Read<Api::Session> got = Api::session(QJsonObject{
            {u"id"_s, u"imp_3"_s},
            {u"root"_s, u"Bleach"_s},
            {u"received"_s,
             QJsonObject{{u"Tome 1.cbz"_s, 104857600}, {u"Tome 2.cbz"_s, 0}}},
            {u"missing"_s, QJsonArray{u"Tome 3.cbz"_s}},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->received.value(u"Tome 1.cbz"_s), 104857600LL);
        QCOMPARE(got.value->received.value(u"Tome 2.cbz"_s), 0LL);
        QCOMPARE(got.value->missing, QList<QString>({u"Tome 3.cbz"_s}));

        const Api::Read<Api::Session> lying = Api::session(QJsonObject{
            {u"id"_s, u"imp_4"_s},
            {u"root"_s, u"Bleach"_s},
            {u"received"_s, QJsonObject{{u"Tome 1.cbz"_s, u"beaucoup"_s}}},
        });
        QVERIFY(!lying.ok());
        QVERIFY2(lying.trouble.contains(u"Tome 1.cbz"_s), qPrintable(lying.trouble));
    }

    /// A commit that could not install everything is not a failure: it says what landed,
    /// what is still coming, what travelled wrong, and what it found that nobody named.
    /// `open` says whether the folder is still open for corrections: absent, it read as closed.
    void an_installed_answer_without_its_open_flag_is_refused_and_names_it()
    {
        const Api::Read<Api::Installed> got = Api::installed(QJsonObject{
            {u"root"_s, u"Bleach"_s}, {u"installed"_s, 1}, {u"orphans"_s, QJsonArray{}}});
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"open"_s), qPrintable(got.trouble));
    }

    /// The list of what to send is the one list whose absence changes the meaning of an
    /// opening: « nothing to send », with no word of explanation, and an import that went
    /// through with none of its files.
    void an_opening_without_its_list_of_files_to_send_is_refused_and_names_it()
    {
        const Api::Read<Api::Opened> got = Api::opened(QJsonObject{
            {u"id"_s, u"imp_1"_s}, {u"root"_s, u"S"_s}, {u"bytesToSend"_s, 0}});
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"toSend"_s), qPrintable(got.trouble));
    }

    void a_commit_says_what_landed_and_what_did_not()
    {
        const Api::Read<Api::Installed> got = Api::installed(QJsonObject{
            {u"root"_s, u"Bleach"_s},
            {u"installed"_s, 38},
            {u"orphans"_s, QJsonArray{u"Tome 99.cbz"_s}},
            {u"corrupt"_s, QJsonArray{u"Tome 12.cbz"_s}},
            {u"pending"_s, QJsonArray{u"Tome 40.cbz"_s, u"Tome 41.cbz"_s}},
            {u"open"_s, true},
        });
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->installed, 38);
        QCOMPARE(got.value->orphans.size(), 1);
        QCOMPARE(got.value->pending.size(), 2);
        QVERIFY(got.value->open);
        QVERIFY(got.value->moved.isEmpty());

        // And what it filed under the folder it installed, when it was asked to.
        const Api::Read<Api::Installed> filed = Api::installed(QJsonObject{
            {u"root"_s, u"Terres d’Arran"_s},
            {u"installed"_s, 0},
            {u"open"_s, false},
            {u"orphans"_s, QJsonArray{}},
            {u"moved"_s, QJsonArray{u"w-1"_s}},
        });
        QVERIFY2(filed.ok(), qPrintable(filed.trouble));
        QCOMPARE(filed.value->moved, QList<QString>({u"w-1"_s}));

        // `open` is defaulted in the contract: a server that leaves it out closed it.
        const Api::Read<Api::Installed> closed = Api::installed(QJsonObject{
            {u"root"_s, u"Bleach"_s}, {u"installed"_s, 1}, {u"open"_s, false},
            {u"orphans"_s, QJsonArray{}}});
        QVERIFY2(closed.ok(), qPrintable(closed.trouble));
        QVERIFY(!closed.value->open);
    }

    /// Where a chunk landed, and where the next one goes.
    void what_the_server_now_holds_of_one_file_is_a_number()
    {
        const Api::Read<Api::Received> got = Api::received(
            QJsonObject{{u"path"_s, u"Tome 1.cbz"_s}, {u"received"_s, 104857600}});
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->received, 104857600LL);

        const Api::Read<Api::BadOffset> refused = Api::badOffset(QJsonObject{
            {u"error"_s, u"impossible offset"_s}, {u"received"_s, 40000}});
        QVERIFY2(refused.ok(), qPrintable(refused.trouble));
        QCOMPARE(refused.value->received, 40000LL);

        // Without the count there is nothing to resume from, and guessing zero would send
        // the file again from its first byte.
        QVERIFY(!Api::badOffset(QJsonObject{{u"error"_s, u"x"_s}}).ok());
    }

    /// `sameVolume` and `identical` decide which answer a screen offers, so neither may be
    /// read as false for having been left out.
    void a_collision_missing_what_decides_it_is_refused()
    {
        const Api::Read<Api::Collision> got = Api::collision(QJsonObject{
            {u"path"_s, u"x.cbz"_s},
            {u"occupies"_s, QJsonObject{}},
            {u"arriving"_s, QJsonObject{}},
            {u"identical"_s, false},
            {u"wouldBecome"_s, u"x (2).cbz"_s},
        });
        QVERIFY(!got.ok());
    }

    /// What a deletion took. `refused` is the field this answer exists for: a client reading
    /// the two counts and not the list would report a clean deletion over a library that
    /// still holds the file.
    void a_deletion_says_what_went_and_what_would_not()
    {
        const Api::Read<Api::Erased> clean =
            Api::erased({{u"files"_s, 29}, {u"bytes"_s, 1503238553}});
        QVERIFY(clean.ok());
        QCOMPARE(clean.value->files, 29);
        // A count of bytes past two gigabytes is not an `int`: an edition of forty volumes
        // passes that, and `toInt` would answer nought — a deletion that took nothing.
        QCOMPARE(Api::erased({{u"files"_s, 40}, {u"bytes"_s, qint64(4294967296)}})
                     .value->bytes,
                 qint64(4294967296));
        // Absent when every one of them went, which is the ordinary answer.
        QVERIFY(clean.value->refused.isEmpty());

        const Api::Read<Api::Erased> partly =
            Api::erased({{u"files"_s, 1},
                         {u"bytes"_s, 48000000},
                         {u"refused"_s, QJsonArray{u"Tome 4.cbz"_s, u"Tome 9.cbz"_s}}});
        QVERIFY(partly.ok()); // a parser that regressed fails here, and does not take the binary down
        QCOMPARE(partly.value->refused.size(), 2);
        QCOMPARE(partly.value->refused.at(1), u"Tome 9.cbz"_s);

        // Both counts are required, and an answer missing one is not an answer about what
        // went — it is an answer about nothing, and saying nothing went would be worse.
        QVERIFY(!Api::erased({{u"files"_s, 1}}).ok());
    }

    /// A range, with the unit its bounds are counted in. An unfamiliar unit makes a chapter
    /// range — the format's ordinary one — and the arc still stands: a word this client has
    /// not been taught is no reason to drop a stretch of the story.
    void an_arc_is_a_range_and_keeps_its_place_when_its_unit_is_unfamiliar()
    {
        const QJsonObject range{{u"id"_s, u"a1"_s},      {u"name"_s, u"Baratié"_s},
                                {u"unit"_s, u"VOLUME"_s}, {u"from"_s, 42.0},
                                {u"to"_s, 68.5},          {u"position"_s, 1}};
        const Api::Read<Api::Arc> got = Api::arc(range);
        QVERIFY(got.ok());
        QCOMPARE(got.value->name, u"Baratié"_s);
        QCOMPARE(got.value->unit, Api::Arc::Unit::Volume);
        QCOMPARE(got.value->to, 68.5);
        QVERIFY(!got.value->parentId.has_value());

        QJsonObject odd = range;
        odd[u"unit"_s] = u"SAISON"_s;
        QCOMPARE(Api::arc(odd).value->unit, Api::Arc::Unit::Chapter);

        QJsonObject held = range;
        held[u"parentId"_s] = u"east-blue"_s;
        QCOMPARE(Api::arc(held).value->parentId, std::optional<QString>(u"east-blue"_s));

        QJsonObject boundless = range;
        boundless.remove(u"to"_s);
        QVERIFY(!Api::arc(boundless).ok());
    }

    /// A step is a stretch of one work. `seriesId` is on a volume range and never on a
    /// chapter one, because "volumes 1 to 7" is different content in two editions while a
    /// chapter number identifies the same story in both.
    void a_step_of_a_reading_order_names_the_work_and_sometimes_the_edition()
    {
        const QJsonObject whole{{u"workId"_s, u"elfes"_s}, {u"work"_s, u"Elfes"_s}};
        const Api::Read<Api::ReadingStep> plain = Api::readingStep(whole);
        QVERIFY(plain.ok());
        QCOMPARE(plain.value->work, u"Elfes"_s);
        // Absent for the whole work, which the contract calls the common case.
        QVERIFY(!plain.value->unit.has_value());
        QVERIFY(!plain.value->from.has_value());

        QJsonObject part = whole;
        part[u"unit"_s] = u"VOLUME"_s;
        part[u"seriesId"_s] = u"albums"_s;
        part[u"series"_s] = u"Albums"_s;
        part[u"from"_s] = 1.0;
        part[u"to"_s] = 7.0;
        const Api::Read<Api::ReadingStep> ranged = Api::readingStep(part);
        QVERIFY(ranged.ok()); // a parser that regressed fails here, and does not take the binary down
        QCOMPARE(ranged.value->unit, std::optional<Api::ReadingStep::Unit>(
                                         Api::ReadingStep::Unit::Volume));
        QCOMPARE(ranged.value->seriesId, std::optional<QString>(u"albums"_s));
        QCOMPARE(ranged.value->to, std::optional<double>(7.0));

        QVERIFY(!Api::readingStep(QJsonObject{{u"work"_s, u"Elfes"_s}}).ok());
    }

    /// An order with no steps is not a way through anything, so an absent list is a refusal
    /// and not an empty one — which is the opposite of how genres are read.
    void an_order_is_its_steps_and_refuses_to_be_read_without_them()
    {
        const QJsonObject order{
            {u"id"_s, u"chrono"_s},
            {u"name"_s, u"Chronologique"_s},
            {u"default"_s, true},
            {u"steps"_s, QJsonArray{QJsonObject{{u"workId"_s, u"nains"_s},
                                                {u"work"_s, u"Nains"_s}}}},
        };
        const Api::Read<Api::ReadingOrder> got = Api::readingOrder(order);
        QVERIFY(got.ok());
        QVERIFY(got.value->isDefault);
        QCOMPARE(got.value->steps.size(), 1);
        QCOMPARE(got.value->steps.constFirst().work, u"Nains"_s);

        QJsonObject stepless = order;
        stepless.remove(u"steps"_s);
        QVERIFY(!Api::readingOrder(stepless).ok());

        QJsonObject odd = order;
        odd[u"steps"_s] = QJsonArray{42};
        QVERIFY(!Api::readingOrder(odd).ok());

        QJsonObject broken = order;
        broken[u"steps"_s] = QJsonArray{QJsonObject{{u"work"_s, u"Nains"_s}}};
        QVERIFY(!Api::readingOrder(broken).ok());
    }

    /// `orderCount` is the guard: a screen knows before it asks whether there is anything to
    /// ask for. Usually nought.
    void a_universe_says_how_many_ways_through_it_it_declares()
    {
        const Api::Read<Api::Universe> got = Api::universe(
            QJsonObject{{u"id"_s, u"u-arran"_s}, {u"name"_s, u"Terres d'Arran"_s},
                        {u"orderCount"_s, 2}});
        QVERIFY(got.ok());
        QCOMPARE(got.value->orderCount, 2);
        QVERIFY(!Api::universe(QJsonObject{{u"id"_s, u"u"_s}}).ok());
    }

    /// The client had never read a file. `UpNext` carried a few entry fields inline, so a
    /// list of volumes had no type to be made of.
    void an_entry_is_a_file_and_a_kind_it_does_not_have_to_know()
    {
        const QJsonObject file{
            {u"id"_s, u"v5"_s},         {u"type"_s, u"VOLUME"_s},
            {u"number"_s, 5.0},         {u"title"_s, u"La Dryade"_s},
            {u"pageCount"_s, 54},       {u"chapterCount"_s, 0},
            {u"file"_s, u"Tome 5.cbz"_s}, {u"size"_s, 48000000},
            {u"sortKey"_s, 5.0},
        };
        const Api::Read<Api::Entry> got = Api::entry(file);
        QVERIFY(got.ok());
        QCOMPARE(got.value->id, u"v5"_s);
        QCOMPARE(got.value->kind, Api::Entry::Kind::Volume);
        QCOMPARE(got.value->number, std::optional<double>(5.0));
        QCOMPARE(got.value->pageCount, 54);
        QCOMPARE(got.value->file, u"Tome 5.cbz"_s);
        QCOMPARE(got.value->size, qint64(48000000));

        // A word this client has not been taught makes a volume rather than refusing the
        // file: the server may learn a kind before the client does.
        QJsonObject odd = file;
        odd[u"type"_s] = u"OMNIBUS"_s;
        QCOMPARE(Api::entry(odd).value->kind, Api::Entry::Kind::Volume);
        odd[u"type"_s] = u"CHAPTER"_s;
        QCOMPARE(Api::entry(odd).value->kind, Api::Entry::Kind::Chapter);
    }

    void an_entry_without_an_identifier_is_refused_by_name()
    {
        QJsonObject broken{{u"type"_s, u"VOLUME"_s}, {u"pageCount"_s, 54},
                           {u"chapterCount"_s, 0}, {u"file"_s, u"x.cbz"_s}};
        const Api::Read<Api::Entry> got = Api::entry(broken);
        QVERIFY(!got.ok());
        QVERIFY(got.trouble.startsWith(u"entry"_s));
    }

    /// `finished` says where the reader stands now; `timesFinished` says whether they ever
    /// reached the end, and it is absent at nought like every other count in these answers.
    void a_record_says_where_the_reader_stands_and_how_often_they_finished()
    {
        const QJsonObject where{{u"entryId"_s, u"v5"_s},
                                {u"page"_s, 12},
                                {u"pageCount"_s, 54},
                                {u"finished"_s, false},
                                {u"timesFinished"_s, 6}};
        const Api::Read<Api::Progress> got = Api::progress(where);
        QVERIFY(got.ok());
        QCOMPARE(got.value->entryId, u"v5"_s);
        QCOMPARE(got.value->page, 12);
        QVERIFY(!got.value->finished);
        QCOMPARE(got.value->timesFinished, 6);

        QJsonObject fresh = where;
        fresh.remove(u"timesFinished"_s);
        QCOMPARE(Api::progress(fresh).value->timesFinished, 0);

        // `finished` is required: absent, it read as « not finished », and a record that had
        // reached the end was drawn as one still going.
        QJsonObject unsaid = where;
        unsaid.remove(u"finished"_s);
        const Api::Read<Api::Progress> refused = Api::progress(unsaid);
        QVERIFY(!refused.ok());
        QVERIFY2(refused.trouble.contains(u"finished"_s), qPrintable(refused.trouble));
    }

    /// The reader fits a spread to the screen's width and a single page to its height, and
    /// it cannot tell them apart from a file name: only the server measured them.
    void a_page_says_whether_it_is_a_spread()
    {
        const QJsonObject spread{{u"number"_s, 3},         {u"name"_s, u"003.jpg"_s},
                                 {u"mediaType"_s, u"image/jpeg"_s}, {u"width"_s, 2800},
                                 {u"height"_s, 1980},      {u"spread"_s, true}};
        const Api::Read<Api::PageInfo> got = Api::pageInfo(spread);
        QVERIFY(got.ok());
        QVERIFY(got.value->spread);
        QCOMPARE(got.value->width, std::optional<int>(2800));
        QCOMPARE(got.value->height, std::optional<int>(1980));
        QCOMPARE(got.value->number, 3);

        // Unmeasured is not nought: a page of width 0 would be fitted to nothing.
        const Api::Read<Api::PageInfo> bare = Api::pageInfo(
            {{u"number"_s, 4}, {u"name"_s, u"004.jpg"_s}, {u"mediaType"_s, u"image/jpeg"_s}});
        QVERIFY(bare.ok());
        QVERIFY(!bare.value->spread);
        QVERIFY(!bare.value->width);
        QVERIFY(!bare.value->size);
    }

    void a_page_missing_its_name_is_refused_and_named()
    {
        const Api::Read<Api::PageInfo> got =
            Api::pageInfo({{u"number"_s, 3}, {u"mediaType"_s, u"image/jpeg"_s}});
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"name"_s), qPrintable(got.trouble));
    }

    void a_series_carries_the_direction_chosen_for_it()
    {
        QJsonObject chosen = aSeries();
        chosen[u"readingDirectionChosen"_s] = u"VERTICAL"_s;
        QCOMPARE(Api::series(chosen).value->reading.chosen,
                 std::optional<Api::ReadingDirection>(Api::ReadingDirection::Vertical));

        // Null is « par défaut », and is not the direction the files say: the two are read
        // side by side so that a screen can show which one is in force.
        chosen[u"readingDirectionChosen"_s] = QJsonValue::Null;
        QVERIFY(!Api::series(chosen).value->reading.chosen);
        chosen.remove(u"readingDirectionChosen"_s);
        QVERIFY(!Api::series(chosen).value->reading.chosen);
    }

    void a_chapter_with_no_start_page_does_not_start_at_nought()
    {
        const QJsonObject marker{{u"id"_s, u"c1"_s},       {u"raw"_s, u"ch1"_s},
                                 {u"label"_s, u"Chapitre 1"_s}, {u"number"_s, 1.0},
                                 {u"kind"_s, u"CHAPTER"_s}, {u"position"_s, 0},
                                 {u"startPage"_s, QJsonValue::Null}, {u"entryId"_s, u"v1"_s}};
        const Api::Read<Api::Chapter> got = Api::chapter(marker);
        QVERIFY(got.ok());
        QCOMPARE(got.value->label, u"Chapitre 1"_s);
        QCOMPARE(got.value->kind, Api::Chapter::Kind::Chapter);
        QVERIFY(!got.value->startPage);

        QJsonObject placed = marker;
        placed[u"startPage"_s] = 12;
        placed[u"kind"_s] = u"BONUS"_s;
        placed[u"number"_s] = QJsonValue::Null;
        const Api::Read<Api::Chapter> bonus = Api::chapter(placed);
        QVERIFY(bonus.ok()); // a parser that regressed fails here, and does not take the binary down
        QCOMPARE(bonus.value->startPage, std::optional<int>(12));
        QCOMPARE(bonus.value->kind, Api::Chapter::Kind::Bonus);
        QVERIFY(!bonus.value->number);

        // A kind the server learns first leaves the marker standing.
        placed[u"kind"_s] = u"EXTRA"_s;
        QVERIFY(Api::chapter(placed).ok());

        QJsonObject nameless = marker;
        nameless.remove(u"label"_s);
        const Api::Read<Api::Chapter> refused = Api::chapter(nameless);
        QVERIFY(!refused.ok());
        QVERIFY2(refused.trouble.contains(u"label"_s), qPrintable(refused.trouble));
    }

    void an_entry_carries_the_isbn_date_and_summary_a_side_panel_shows()
    {
        QJsonObject file{{u"id"_s, u"v5"_s},      {u"type"_s, u"VOLUME"_s},
                         {u"pageCount"_s, 54},    {u"chapterCount"_s, 0},
                         {u"file"_s, u"Tome 5.cbz"_s}, {u"size"_s, 1}};
        const Api::Read<Api::Entry> bare = Api::entry(file);
        QVERIFY(bare.ok()); // a parser that regressed fails here, and does not take the binary down
        QVERIFY(!bare.value->isbn);
        QVERIFY(!bare.value->publishedOn);
        QVERIFY(!bare.value->summary);

        file[u"isbn"_s] = u"9782723456789"_s;
        file[u"publishedOn"_s] = u"2011-03-04"_s;
        file[u"summary"_s] = u"Une dryade."_s;
        const Api::Read<Api::Entry> full = Api::entry(file);
        QVERIFY(full.ok()); // a parser that regressed fails here, and does not take the binary down
        QCOMPARE(full.value->isbn, std::optional<QString>(u"9782723456789"_s));
        QCOMPARE(full.value->publishedOn, std::optional<QString>(u"2011-03-04"_s));
        QCOMPARE(full.value->summary, std::optional<QString>(u"Une dryade."_s));
    }

    /// A volume that names its own cover says which page, counted from 0; one that does not says
    /// nothing, which is not page 0 — the cover is then a file beside the archive.
    void an_entry_that_chose_its_cover_page_says_which()
    {
        QJsonObject file{{u"id"_s, u"v5"_s},      {u"type"_s, u"VOLUME"_s},
                         {u"pageCount"_s, 54},    {u"chapterCount"_s, 0},
                         {u"file"_s, u"Tome 5.cbz"_s}, {u"size"_s, 1}};
        QVERIFY(!Api::entry(file).value->coverPage);
        file[u"coverPage"_s] = 3;
        QCOMPARE(Api::entry(file).value->coverPage, std::optional<int>(3));
    }

    /// Whether an image was chosen from the reader's disk, and not merely placed by hand: absent
    /// is false, on a series and on a volume.
    void a_chosen_cover_image_is_read_on_a_series_and_on_a_volume()
    {
        QJsonObject one = aSeries();
        QVERIFY(!Api::series(one).value->cover.image);
        one[u"coverImage"_s] = true;
        QVERIFY(Api::series(one).value->cover.image);

        QJsonObject file{{u"id"_s, u"v5"_s},      {u"type"_s, u"VOLUME"_s},
                         {u"pageCount"_s, 54},    {u"chapterCount"_s, 0},
                         {u"file"_s, u"Tome 5.cbz"_s}, {u"size"_s, 1}};
        QVERIFY(!Api::entry(file).value->coverImage);
        file[u"coverImage"_s] = true;
        QVERIFY(Api::entry(file).value->coverImage);
    }

    /// A volume answered with nothing about who made it, so neither the card nor the reader could
    /// say who drew volume 2. Absent is nobody, and not inherited.
    void an_entry_reads_its_credits_and_where_they_came_from()
    {
        QJsonObject file{{u"id"_s, u"v2"_s},      {u"type"_s, u"VOLUME"_s},
                         {u"pageCount"_s, 54},    {u"chapterCount"_s, 0},
                         {u"file"_s, u"Tome 2.cbz"_s}, {u"size"_s, 1}};
        const Api::Entry bare = *Api::entry(file).value;
        QVERIFY(bare.credits.authors.isEmpty());
        QVERIFY(!bare.authorsInherited);

        file[u"authors"_s] = QJsonArray{u"Jul"_s};
        file[u"artists"_s] = QJsonArray{u"Morris"_s};
        file[u"authorsInherited"_s] = false;
        file[u"artistsInherited"_s] = true;
        const Api::Entry one = *Api::entry(file).value;
        QCOMPARE(one.credits.authors, QList<QString>({u"Jul"_s}));
        QCOMPARE(one.credits.artists, QList<QString>({u"Morris"_s}));
        QVERIFY(!one.authorsInherited);
        QVERIFY(one.artistsInherited);
    }

    /// « Modifier la série » was filled with everybody the series is credited with, and saving
    /// froze that union into `work.json`. The default is read apart from it.
    void a_series_reads_its_declared_default()
    {
        QJsonObject one = aSeries();
        QVERIFY(Api::series(one).value->declared.authors.isEmpty());
        one[u"authors"_s] = QJsonArray{u"René Goscinny"_s, u"Jul"_s};
        one[u"declaredAuthors"_s] = QJsonArray{u"René Goscinny"_s};
        one[u"declaredArtists"_s] = QJsonArray{u"Morris"_s};
        const Api::Series read = *Api::series(one).value;
        QCOMPARE(read.declared.authors, QList<QString>({u"René Goscinny"_s}));
        QCOMPARE(read.declared.artists, QList<QString>({u"Morris"_s}));
        QCOMPARE(read.credits.authors.size(), 2);
    }

    void a_whole_series_arrives_intact()
    {
        const Api::Read<Api::Series> got = Api::series(aSeries());
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        const Api::Series &one = *got.value;

        QCOMPARE(one.id, u"ed-1"_s);
        QCOMPARE(one.name, u"Assassination Classroom"_s);
        QCOMPARE(one.counts.entries, 21);
        QCOMPARE(one.counts.chapters, 180);
        QCOMPARE(one.holding.ownedVolumes, 21);
        QCOMPARE(one.publication.declaredVolumes, std::optional<int>(21));
        QCOMPARE(one.credits.author, std::optional<QString>(u"Yūsei Matsui"_s));
        QCOMPARE(one.credits.authors, QList<QString>({u"Yūsei Matsui"_s}));
        QCOMPARE(one.credits.artists, QList<QString>({u"Yūsei Matsui"_s}));
        QCOMPARE(one.medium, std::optional<Api::Medium>(Api::Medium::Manga));
        QCOMPARE(one.reading.files,
                 std::optional<Api::ReadingDirection>(Api::ReadingDirection::RightToLeft));
        QCOMPARE(one.run, std::optional<Api::Run>(Api::Run::Completed));
        QCOMPARE(one.holding.readStatus, std::optional<Api::ReadStatus>(Api::ReadStatus::InProgress));
        QCOMPARE(one.classification.genres, QList<QString>({u"Action"_s, u"Comédie"_s}));
        QCOMPARE(one.classification.tags, QList<QString>({u"École"_s}));
        QCOMPARE(one.classification.ageRating, std::optional<QString>(u"12+"_s));
        QVERIFY(!one.publication.collection.has_value());
        QCOMPARE(one.classification.colour, std::optional<bool>(true));
        QCOMPARE(one.cover.volume, std::optional<double>(2.5));
        QCOMPARE(one.holding.missingChapters, QList<double>({3.5}));
        QVERIFY(one.holding.missingVolumes.isEmpty());
        QCOMPARE(one.holding.lastAddedAt, std::optional<qint64>(1755000000));
    }

    /// Null is how the contract says "not recorded". An empty string would say "recorded as
    /// nothing", and the shelf would print an empty line where it should print nothing.
    void null_is_absent_and_not_an_empty_string()
    {
        const Api::Read<Api::Series> got = Api::series(aSeries());
        QVERIFY(got.ok());
        QVERIFY(!got.value->universe.has_value());
        QVERIFY(!got.value->edition.has_value());
    }

    /// A field the contract marks required is the server's promise. Breaking it is worth a
    /// sentence naming the field, not a series with a blank name.
    void a_missing_required_field_refuses_and_says_which()
    {
        QJsonObject without = aSeries();
        without.remove(u"name"_s);

        const Api::Read<Api::Series> got = Api::series(without);
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"name"_s), qPrintable(got.trouble));
        QVERIFY2(got.trouble.contains(u"missing"_s), qPrintable(got.trouble));
    }

    void a_required_field_set_to_null_refuses_too()
    {
        QJsonObject nulled = aSeries();
        nulled[u"work"_s] = QJsonValue::Null;

        const Api::Read<Api::Series> got = Api::series(nulled);
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"work"_s), qPrintable(got.trouble));
    }

    /// The other half of the rule: the server may learn a word before this client does, and a
    /// shelf that emptied itself over one would be worse than a shelf with one odd tile.
    void a_word_the_client_never_heard_keeps_the_row()
    {
        QJsonObject odd = aSeries();
        odd[u"medium"_s] = u"lianhuanhua"_s;

        const Api::Read<Api::Series> got = Api::series(odd);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->medium, std::optional<Api::Medium>(Api::Medium::Other));
        QCOMPARE(got.value->name, u"Assassination Classroom"_s);
    }

    /// `medium` has a bucket for what this client has not been taught — `Other` — and these
    /// two have none. A word outside the three became Unread, and a word outside the two
    /// became Ongoing: a series that had stopped, shown as still running, and a collection
    /// read to the end, shown as untouched. Nothing is a fact this client can hold; a wrong
    /// value is not.
    void a_word_the_client_never_heard_is_absent_and_never_the_wrong_one()
    {
        QJsonObject odd = aSeries();
        odd[u"status"_s] = u"paused"_s;
        odd[u"readStatus"_s] = u"ARCHIVED"_s;

        const Api::Read<Api::Series> got = Api::series(odd);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->run, std::optional<Api::Run>());
        QCOMPARE(got.value->holding.readStatus, std::optional<Api::ReadStatus>());
        QCOMPARE(got.value->name, u"Assassination Classroom"_s);
    }

    void a_page_says_where_the_broken_item_is()
    {
        QJsonObject broken = aSeries();
        broken.remove(u"arcCount"_s);

        const QJsonObject body{
            {u"total"_s, 3},
            {u"page"_s, 0},
            {u"size"_s, 100},
            {u"items"_s, QJsonArray{aSeries(), broken, aSeries()}},
        };

        const Api::Read<Api::Page> got = Api::page(body);
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"items[1]"_s), qPrintable(got.trouble));
        QVERIFY2(got.trouble.contains(u"arcCount"_s), qPrintable(got.trouble));
    }

    void a_good_page_keeps_its_counts()
    {
        const QJsonObject body{
            {u"total"_s, 337},
            {u"page"_s, 2},
            {u"size"_s, 100},
            {u"items"_s, QJsonArray{aSeries(), aSeries()}},
        };

        const Api::Read<Api::Page> got = Api::page(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->total, 337);
        QCOMPARE(got.value->page, 2);
        QCOMPARE(got.value->items.size(), 2);
    }

    /// "Tome 12 · Page 47/190 · Chapitre 98" — three facts from three places. The chapter's
    /// wording is the server's, so the band and the reader cannot disagree about it.
    void the_band_reads_where_you_stopped()
    {
        const QJsonObject body{
            {u"seriesId"_s, u"ed-1"_s},
            {u"seriesName"_s, u"Assassination Classroom"_s},
            {u"reason"_s, u"IN_PROGRESS"_s},
            {u"entry"_s, anEntry()},
            {u"progress"_s,
             QJsonObject{
                 {u"entryId"_s, u"en-12"_s},
                 {u"page"_s, 47},
                 {u"pageCount"_s, 190},
                 {u"finished"_s, false},
                 {u"updatedAt"_s, 1755000000},
                 {u"chapter"_s, QJsonObject{{u"id"_s, u"ch-98"_s},
                                            {u"raw"_s, u"098"_s},
                                            {u"label"_s, u"Chapitre 98"_s},
                                            {u"kind"_s, u"CHAPTER"_s},
                                            {u"position"_s, 2},
                                            {u"entryId"_s, u"en-12"_s}}},
             }},
        };

        const Api::Read<Api::UpNext> got = Api::upNext(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->reason, Api::UpNext::Reason::InProgress);
        QCOMPARE(got.value->entryKind, Api::UpNext::Kind::Volume);
        QCOMPARE(got.value->entryNumber, std::optional<double>(12));
        QCOMPARE(got.value->page, std::optional<int>(47));
        QCOMPARE(got.value->pageCount, 190);
        QCOMPARE(got.value->chapterLabel, std::optional<QString>(u"Chapitre 98"_s));
    }

    /// Nothing started is not a fault, and the band words it differently. Absent progress must
    /// therefore parse, and must leave `page` empty rather than sitting it at zero.
    void nothing_started_parses_with_no_page()
    {
        const QJsonObject body{
            {u"seriesId"_s, u"ed-1"_s},
            {u"seriesName"_s, u"Berserk"_s},
            {u"reason"_s, u"NEXT_UP"_s},
            {u"entry"_s, anEntry()},
            {u"progress"_s, QJsonValue::Null},
        };

        const Api::Read<Api::UpNext> got = Api::upNext(body);
        QVERIFY2(got.ok(), qPrintable(got.trouble));
        QCOMPARE(got.value->reason, Api::UpNext::Reason::NextUp);
        QVERIFY(!got.value->page.has_value());
        QVERIFY(!got.value->chapterLabel.has_value());
        QCOMPARE(got.value->pageCount, 190);
    }

    /// The medium of the series rides on every card: a webtoon's is read from it, a word this
    /// client has never met is `Other` and the card stands, and none at all leaves it unsaid.
    void a_band_card_says_the_medium_of_its_series_when_it_knows_it()
    {
        const auto card = [this](const QJsonValue &medium) {
            QJsonObject body{
                {u"seriesId"_s, u"ed-1"_s},
                {u"seriesName"_s, u"Tower"_s},
                {u"reason"_s, u"NEXT_UP"_s},
                {u"entry"_s, anEntry()},
            };
            if (!medium.isUndefined())
                body.insert(u"seriesMedium"_s, medium);
            return Api::upNext(body);
        };
        const auto webtoon = card(u"webtoon"_s);
        QVERIFY2(webtoon.ok(), qPrintable(webtoon.trouble));
        QCOMPARE(webtoon.value->medium, std::optional<Api::Medium>(Api::Medium::Webtoon));
        const auto unheard = card(u"hologram"_s);
        QVERIFY(unheard.ok());
        QCOMPARE(unheard.value->medium, std::optional<Api::Medium>(Api::Medium::Other));
        const auto unsaid = card(QJsonValue::Undefined);
        QVERIFY(unsaid.ok());
        QVERIFY(!unsaid.value->medium.has_value());
    }

    /// What /changes says is a token and one counter per domain; one missing is a refusal that
    /// names it, never a loop that would take the absent counter for a still one.
    void an_answer_of_changes_without_its_token_or_a_counter_is_refused()
    {
        QJsonObject counters{{u"catalogue"_s, 1}, {u"progress"_s, 2}, {u"profiles"_s, 3},
                             {u"devices"_s, 4},   {u"libraries"_s, 5}, {u"scan"_s, 6}};
        const auto whole = Api::changes({{u"token"_s, u"a.b"_s}, {u"counters"_s, counters}});
        QVERIFY2(whole.ok(), qPrintable(whole.trouble));
        QCOMPARE(whole.value->scan, qint64(6));

        QVERIFY(!Api::changes({{u"counters"_s, counters}}).ok());
        counters.remove(u"scan"_s);
        const auto lacking = Api::changes({{u"token"_s, u"a.b"_s}, {u"counters"_s, counters}});
        QVERIFY(!lacking.ok());
        QVERIFY2(lacking.trouble.contains(u"scan"_s), qPrintable(lacking.trouble));
    }

    void a_band_card_with_no_entry_refuses()
    {
        const QJsonObject body{
            {u"seriesId"_s, u"ed-1"_s},
            {u"seriesName"_s, u"Berserk"_s},
            {u"reason"_s, u"NEXT_UP"_s},
        };

        const Api::Read<Api::UpNext> got = Api::upNext(body);
        QVERIFY(!got.ok());
        QVERIFY2(got.trouble.contains(u"entry"_s), qPrintable(got.trouble));
    }

    /// The panel exists to show what you own, so a facet with no count is not a facet.
    void facets_keep_their_counts_and_drop_what_has_none()
    {
        const QJsonObject body{
            {u"media"_s, QJsonArray{QJsonObject{{u"value"_s, u"manga"_s}, {u"count"_s, 41}},
                                    QJsonObject{{u"value"_s, u"bd"_s}, {u"count"_s, 12}},
                                    QJsonObject{{u"value"_s, u"comics"_s}}}},
            {u"readStatuses"_s,
             QJsonArray{QJsonObject{{u"value"_s, u"UNREAD"_s}, {u"count"_s, 12}}}},
        };

        const Api::Read<Api::Facets> got = Api::facets(body);
        QVERIFY(got.ok());
        QCOMPARE(got.value->media.size(), 2);
        QCOMPARE(got.value->media.at(0).value, u"manga"_s);
        QCOMPARE(got.value->media.at(0).count, 41);
        QCOMPARE(got.value->readStatuses.size(), 1);
        QVERIFY(got.value->genres.isEmpty());
    }

    /// What the search found, and the three fields the contract insists on.
    void a_hit_carries_what_it_takes_to_open_it()
    {
        const Api::Read<Api::Hit> read = Api::hit(QJsonObject{
            {u"kind"_s, u"ENTRY"_s},
            {u"id"_s, u"volume-1"_s},
            {u"label"_s, u"Assassinat"_s},
            {u"seriesId"_s, u"ac"_s},
            {u"seriesName"_s, u"Assassination Classroom"_s},
            {u"entryId"_s, u"volume-1"_s},
        });
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->kind, Api::Hit::Kind::Entry);
        QCOMPARE(read.value->label, u"Assassinat"_s);
        QCOMPARE(read.value->seriesName.value_or(QString()), u"Assassination Classroom"_s);
        // Absent is not approximate: an older server sending no such field would otherwise
        // have every one of its exact hits marked as a guess.
        QVERIFY(!read.value->approximate);
    }

    /// A chapter found inside a volume carries both levels: its own number and title, and
    /// the file it lives in. « Chapitre 98 » alone does not say what opening it opens.
    void a_chapter_hit_carries_the_file_it_lives_in()
    {
        const Api::Read<Api::Hit> read = Api::hit(QJsonObject{
            {u"kind"_s, u"CHAPTER"_s},
            {u"id"_s, u"ac-v12-c98"_s},
            {u"label"_s, u"Leçon 099"_s},
            {u"seriesId"_s, u"ac"_s},
            {u"entryId"_s, u"ac-v12"_s},
            {u"entryKind"_s, u"VOLUME"_s},
            {u"entryNumber"_s, 12.0},
            {u"entryTitle"_s, u"Shinigami"_s},
            {u"entryPageCount"_s, 189},
            {u"chapterNumber"_s, 99.0},
            {u"chapterTitle"_s, u"Cadeau (2e leçon)"_s},
            {u"chapterLabel"_s, u"Chap. 99"_s},
        });
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->entryKind, Api::UpNext::Kind::Volume);
        QCOMPARE(read.value->entryNumber.value_or(0), 12.0);
        QCOMPARE(read.value->entryTitle.value_or(QString()), u"Shinigami"_s);
        QCOMPARE(read.value->entryPageCount.value_or(0), 189);
        QCOMPARE(read.value->chapterNumber.value_or(0), 99.0);
        QCOMPARE(read.value->chapterTitle.value_or(QString()), u"Cadeau (2e leçon)"_s);
        QCOMPARE(read.value->chapterLabel.value_or(QString()), u"Chap. 99"_s);
    }

    /// And an edition carries none of them: it is not inside anything.
    void an_edition_hit_lives_in_no_file()
    {
        const Api::Read<Api::Hit> read = Api::hit(QJsonObject{
            {u"kind"_s, u"EDITION"_s},
            {u"id"_s, u"ac"_s},
            {u"label"_s, u"Assassination Classroom"_s},
        });
        QVERIFY(read.ok());
        QVERIFY(!read.value->entryKind.has_value());
        QVERIFY(!read.value->entryPageCount.has_value());
        QVERIFY(!read.value->chapterTitle.has_value());
        QVERIFY(!read.value->chapterLabel.has_value());
    }

    /// The envelope, when a page was asked for: the counts a heading needs come with it.
    void a_page_of_hits_carries_what_a_heading_must_say()
    {
        const Api::Read<Api::Hits> read = Api::hits(QJsonDocument(QJsonObject{
            {u"items"_s,
             QJsonArray{QJsonObject{{u"kind"_s, u"ENTRY"_s},
                                    {u"id"_s, u"v1"_s},
                                    {u"label"_s, u"Tome 1"_s}}}},
            {u"total"_s, 63},
            {u"fileTotal"_s, 60},
            {u"page"_s, 0},
            {u"size"_s, 40},
        }));
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->items.size(), 1);
        QCOMPARE(read.value->total, 63);
        QCOMPARE(read.value->fileTotal, 60);
        QCOMPARE(read.value->size, 40);
    }

    /// And the bare list a server that predates the envelope answers: what is in hand is all
    /// there is known to be, counted here rather than invented larger.
    void a_bare_list_counts_itself()
    {
        const Api::Read<Api::Hits> read = Api::hits(QJsonDocument(QJsonArray{
            QJsonObject{{u"kind"_s, u"EDITION"_s}, {u"id"_s, u"ac"_s}, {u"label"_s, u"AC"_s}},
            QJsonObject{{u"kind"_s, u"ENTRY"_s}, {u"id"_s, u"v1"_s}, {u"label"_s, u"Tome 1"_s}},
            QJsonObject{{u"kind"_s, u"CHAPTER"_s}, {u"id"_s, u"c1"_s}, {u"label"_s, u"Ch. 1"_s}},
        }));
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->total, 3);
        // Two of the three are files; an edition is a shelf tile and is counted apart.
        QCOMPARE(read.value->fileTotal, 2);
    }

    void a_broken_hit_refuses_the_whole_page_by_its_place()
    {
        const Api::Read<Api::Hits> read = Api::hits(QJsonDocument(QJsonArray{
            QJsonObject{{u"kind"_s, u"ENTRY"_s}, {u"id"_s, u"v1"_s}, {u"label"_s, u"Tome 1"_s}},
            QJsonObject{{u"kind"_s, u"ENTRY"_s}, {u"id"_s, u"v2"_s}},
        }));
        QVERIFY(!read.ok());
        QVERIFY2(read.trouble.contains(u"hits[1]"_s), qPrintable(read.trouble));
        QVERIFY2(read.trouble.contains(u"label"_s), qPrintable(read.trouble));
    }

    /// A kind this client has never heard of leaves the hit standing — the screen decides not
    /// to draw what it cannot place, which is not the same as refusing the whole answer.
    void a_kind_nobody_knows_leaves_the_hit_standing()
    {
        const Api::Read<Api::Hit> read = Api::hit(QJsonObject{
            {u"kind"_s, u"UNIVERSE"_s},
            {u"id"_s, u"parasite"_s},
            {u"label"_s, u"Parasite"_s},
        });
        QVERIFY(read.ok());
        QCOMPARE(read.value->kind, Api::Hit::Kind::Other);
    }

    /// And a hit without what it takes to be opened is refused, by the name of what is missing.
    void a_hit_without_a_label_is_refused_by_name()
    {
        const Api::Read<Api::Hit> read = Api::hit(QJsonObject{
            {u"kind"_s, u"EDITION"_s},
            {u"id"_s, u"ac"_s},
        });
        QVERIFY(!read.ok());
        QVERIFY2(read.trouble.contains(u"label"_s), qPrintable(read.trouble));
    }

    /// Walked rather than trusted: every spelling the contract lists must survive going in and
    /// coming back out. A switch that forgot a case would show up here and nowhere else.
    void the_contract_spellings_survive_the_round_trip()
    {
        for (const QString &word : {u"manga"_s, u"bd"_s, u"comics"_s, u"manhwa"_s, u"manhua"_s,
                                    u"webtoon"_s, u"artbook"_s, u"other"_s})
            QCOMPARE(Api::spell(Api::medium(word)), word);

        for (const QString &word : {u"name"_s, u"added"_s, u"volumes"_s, u"read"_s})
            QCOMPARE(Api::spell(Api::sort(word)), word);

        for (const QString &word : {u"EDITION"_s, u"ENTRY"_s, u"CHAPTER"_s})
            QCOMPARE(Api::spell(Api::hitKind(word)), word);

        // Asked before it is opened: a rename in `Api.cpp` that stopped one of these being
        // recognised would make this a dereference of an empty optional, and ctest would
        // report a segfault where it should report which word came back as nothing.
        for (const QString &word : {u"UNREAD"_s, u"IN_PROGRESS"_s, u"READ"_s}) {
            const std::optional<Api::ReadStatus> read = Api::readStatus(word);
            QVERIFY2(read.has_value(), qPrintable(word));
            QCOMPARE(Api::spell(*read), word);
        }
    }

    /// A report as the server sends one: counts, and one kind of finding with more behind
    /// it than it lists.
    static QJsonObject aReport()
    {
        return QJsonObject{
            {u"counts"_s,
             QJsonObject{{u"universes"_s, 1},
                         {u"works"_s, 5},
                         {u"editions"_s, 6},
                         {u"entries"_s, 59},
                         {u"chapters"_s, 546},
                         {u"pages"_s, 0},
                         {u"reanalysed"_s, 2}}},
            {u"chaptersWithoutStartPage"_s, 3},
            {u"findings"_s,
             QJsonArray{QJsonObject{
                 {u"kind"_s, u"DISREGARDED"_s},
                 {u"total"_s, 40},
                 {u"items"_s, QJsonArray{u"Akira/Tome 1.cbz — sans numéro"_s,
                                         u"Akira/Tome 2.cbz — sans numéro"_s}}}}},
        };
    }

    /// What the server is. Read rather than assumed: a client that guesses its server's
    /// version is one that will read a field the other end stopped sending.
    void what_the_server_says_it_is_is_read_in_full()
    {
        const QJsonObject said{{u"status"_s, u"ok"_s}, {u"api"_s, 1},
                               {u"format"_s, 1},       {u"library"_s, 6},
                               {u"localDrop"_s, true}, {u"linked"_s, false}};
        const Api::Read<Api::Health> read = Api::health(said);
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->status, u"ok"_s);
        QCOMPARE(read.value->api, 1);
        QCOMPARE(read.value->format, 1);
        QCOMPARE(read.value->library, 6);
        QVERIFY(read.value->localDrop);
        QVERIFY(!read.value->linked);

        QJsonObject keyed = said;
        keyed.insert(u"relay"_s, false);
        const Api::Read<Api::Health> told = Api::health(keyed);
        QVERIFY2(told.ok(), qPrintable(told.trouble));
        QVERIFY(!told.value->relay);
        // Said only to a key the server recognises: nothing said is an empty string, never a
        // version made up.
        QVERIFY(read.value->version.isEmpty());

        keyed.insert(u"version"_s, u"0.1.0"_s);
        QCOMPARE(Api::health(keyed).value->version, u"0.1.0"_s);

        // A later release, said to the principal alone: absent is none, not a broken answer.
        QVERIFY(Api::health(keyed).value->update.isEmpty());
        keyed.insert(u"update"_s, u"0.2.0"_s);
        QCOMPARE(Api::health(keyed).value->update, u"0.2.0"_s);
    }

    /// No shared folder is the ordinary case for a server on another machine, not a
    /// malformed answer.
    void a_server_with_no_shared_folder_is_not_a_broken_answer()
    {
        const QJsonObject said{
            {u"status"_s, u"ok"_s}, {u"api"_s, 1}, {u"format"_s, 1}, {u"library"_s, 0}};
        const Api::Read<Api::Health> read = Api::health(said);
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QVERIFY(!read.value->localDrop);
        // A library of zero is a fact, not an absence: a server answering perfectly over an
        // unmounted disk answers exactly this.
        QCOMPARE(read.value->library, 0);
        // A server older than linking does not say whether it is closed: taken for closed.
        QVERIFY(read.value->linked);
        // Said only to a key it recognises, and not by an older server: nothing said is
        // nothing taken away from the screen.
        QVERIFY(read.value->relay);
    }

    void a_code_made_for_another_device_is_read_in_full()
    {
        const QString link = u"leaf://192.0.2.10:8081/lier/K7QF2MXP"_s;
        const QJsonObject said{{u"id"_s, u"c-1"_s},
                               {u"code"_s, u"K7QF-2MXP"_s},
                               {u"expiresAt"_s, 1792700000000LL},
                               {u"link"_s, link},
                               {u"localNetwork"_s, true}};
        const Api::Read<Api::IssuedCode> read = Api::issuedCode(said);
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->id, u"c-1"_s);
        QCOMPARE(read.value->code, u"K7QF-2MXP"_s);
        QCOMPARE(read.value->expiresAt, 1792700000000LL);
        QCOMPARE(read.value->link, link);
        QVERIFY(read.value->localNetwork);

        // The link is the server's to build: without it, the client has none to show.
        QJsonObject linkless = said;
        linkless.remove(u"link"_s);
        const Api::Read<Api::IssuedCode> refused = Api::issuedCode(linkless);
        QVERIFY(!refused.ok());
        QVERIFY(!refused.trouble.contains(u"K7QF"_s));

        const Api::Read<Api::IssuedCode> empty = Api::issuedCode(
            QJsonObject{{u"id"_s, u"c-1"_s}, {u"code"_s, u""_s}, {u"expiresAt"_s, 1}});
        QVERIFY(!empty.ok());
        // The refusal names what was wrong, never what the code was.
        QVERIFY(!empty.trouble.contains(u"K7QF"_s));
    }

    void a_code_says_whether_it_was_used_and_by_whom()
    {
        using enum Api::CodeState::State;
        const Api::Read<Api::CodeState> waiting =
            Api::codeState(QJsonObject{{u"state"_s, u"waiting"_s}});
        QVERIFY2(waiting.ok(), qPrintable(waiting.trouble));
        QCOMPARE(waiting.value->state, Waiting);

        const Api::Read<Api::CodeState> served = Api::codeState(
            QJsonObject{{u"state"_s, u"served"_s}, {u"name"_s, u"PC du salon"_s}});
        QVERIFY2(served.ok(), qPrintable(served.trouble));
        QCOMPARE(served.value->state, Served);
        QCOMPARE(served.value->name, u"PC du salon"_s);

        QVERIFY(!Api::codeState(QJsonObject{{u"state"_s, u"served"_s}}).ok());
        QVERIFY(!Api::codeState(QJsonObject{{u"state"_s, u"lost"_s}}).ok());
    }

    void a_health_without_its_version_is_refused_by_name()
    {
        const Api::Read<Api::Health> read =
            Api::health(QJsonObject{{u"status"_s, u"ok"_s}, {u"format"_s, 1}});
        QVERIFY(!read.ok());
        QVERIFY2(read.trouble.contains(u"api"_s), qPrintable(read.trouble));
    }

    void the_scan_says_where_it_is_and_what_the_last_one_found()
    {
        using enum Api::ScanStatus::State;
        const QJsonObject said{{u"state"_s, u"DONE"_s},
                               {u"startedAt"_s, 1788463365455LL},
                               {u"finishedAt"_s, 1788463370000LL},
                               {u"report"_s, aReport()}};
        const Api::Read<Api::ScanStatus> read = Api::scanStatus(said);
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->state, Done);
        // Milliseconds, and past what an int holds: read as a small number, a scan from
        // last week becomes one from 1970.
        QCOMPARE(read.value->startedAt.value_or(0), 1788463365455LL);

        QVERIFY(read.value->report.has_value());
        QCOMPARE(read.value->report->counts.editions, 6);
        QCOMPARE(read.value->report->counts.chapters, 546);
        QCOMPARE(read.value->report->chaptersWithoutStartPage, 3);
        QCOMPARE(read.value->report->findings.size(), 1);
        // How many there are is not how many are listed: a library with four hundred of one
        // mistake sends sixteen lines and the number.
        QCOMPARE(read.value->report->findings.constFirst().kind, u"DISREGARDED"_s);
        QCOMPARE(read.value->report->findings.constFirst().total, 40);
        QCOMPARE(read.value->report->findings.constFirst().items.size(), 2);
    }

    /// Two counts that are nought on every scan but one: the reading positions a scan
    /// carried onto a new identity, and those it could not.
    ///
    /// Read as absent rather than required, and both halves are worth a test. A server that
    /// sends them must be read; a server that does not must not have its whole answer
    /// refused over a number that is nought almost always — the settings screen would then
    /// say nothing at all about a library it can otherwise describe in full.
    void the_places_a_scan_carried_are_read_and_their_absence_is_not_a_fault()
    {
        QJsonObject report = aReport();
        QJsonObject counts = report.value(u"counts"_s).toObject();
        counts.insert(u"progressCarried"_s, 42);
        counts.insert(u"progressLost"_s, 1);
        report.insert(u"counts"_s, counts);

        auto read = Api::scanStatus({{u"state"_s, u"DONE"_s}, {u"report"_s, report}});
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->report->counts.progressCarried, 42);
        QCOMPARE(read.value->report->counts.progressLost, 1);

        read = Api::scanStatus({{u"state"_s, u"DONE"_s}, {u"report"_s, aReport()}});
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->report->counts.progressCarried, 0);
        QCOMPARE(read.value->report->counts.editions, 6);
    }

    /// A scan that has never run carries neither a date nor a report, and that is an answer
    /// rather than a gap.
    void a_scan_that_never_ran_says_so_without_dates()
    {
        using enum Api::ScanStatus::State;
        const Api::Read<Api::ScanStatus> read =
            Api::scanStatus(QJsonObject{{u"state"_s, u"IDLE"_s}});
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->state, Idle);
        QVERIFY(!read.value->startedAt.has_value());
        QVERIFY(!read.value->report.has_value());
    }

    /// A state this client has not been taught leaves the screen able to say when the last
    /// scan ran, which is more use than refusing the whole answer.
    void a_state_nobody_knows_does_not_refuse_the_answer()
    {
        using enum Api::ScanStatus::State;
        const Api::Read<Api::ScanStatus> read = Api::scanStatus(
            QJsonObject{{u"state"_s, u"PAUSED"_s}, {u"finishedAt"_s, 1788463370000LL}});
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->state, Other);
        QCOMPARE(read.value->finishedAt.value_or(0), 1788463370000LL);
    }

    void malformed_nested_scan_fields_are_refused_by_name()
    {
        QJsonObject report = aReport();
        report.insert(u"counts"_s, QJsonObject{});
        auto read = Api::scanStatus({{u"state"_s, u"DONE"_s}, {u"report"_s, report}});
        QVERIFY(!read.ok());
        QVERIFY(read.trouble.contains(u"universes"_s));
        report = aReport();
        report.insert(u"findings"_s, QJsonArray{QJsonObject{{u"kind"_s, u"ERRORS"_s}}});
        read = Api::scanStatus({{u"state"_s, u"DONE"_s}, {u"report"_s, report}});
        QVERIFY(!read.ok());
        QVERIFY(read.trouble.contains(u"total"_s));
    }

    void a_scan_without_its_state_is_refused_by_name()
    {
        const Api::Read<Api::ScanStatus> read = Api::scanStatus(QJsonObject{});
        QVERIFY(!read.ok());
        QVERIFY2(read.trouble.contains(u"state"_s), qPrintable(read.trouble));
    }

    /// Every answer of the import road, refused when a field it cannot do without is gone.
    ///
    /// `Api.h`'s rule is that structure is strict: a missing required field refuses the
    /// item and names it. The shelf's readers are held to that one at a time above; the
    /// eleven between a pre-flight and a commit were not held to it at all. Each has two
    /// ways to refuse — the field it checks by hand, and the text fields `Fields` gathers
    /// — and a reader that stopped doing either would hand back a default-constructed
    /// answer: a commit reading « 0 tome envoyé » over an import that did happen, or a
    /// session whose `received` is empty, which sends every volume of a folder again.
    void the_libraries_are_read_and_a_state_nobody_knows_opens_nothing()
    {
        const auto said = QJsonDocument::fromJson(
            R"({"libraries":[
                 {"id":"common","kind":"common","state":"open"},
                 {"id":"personal:p1","kind":"personal","state":"locked","color":"corail"},
                 {"id":"personal:p2","kind":"personal","state":"sealed"}]})");
        const auto read = Api::libraries(said.object());
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->size(), 3);
        QCOMPARE(read.value->at(0).kind, Api::LibraryKind::Common);
        QCOMPARE(read.value->at(0).state, Api::LibraryState::Open);
        QVERIFY(!read.value->at(0).color.has_value());
        QCOMPARE(read.value->at(1).state, Api::LibraryState::Locked);
        QCOMPARE(*read.value->at(1).color, u"corail"_s);
        // The word this client was not taught: the narrowest reading, and never Open.
        QCOMPARE(read.value->at(2).state, Api::LibraryState::Other);
        QCOMPARE(Api::libraryState(u"absent"_s), Api::LibraryState::Absent);
        QCOMPARE(Api::libraryState(u"suspended"_s), Api::LibraryState::Suspended);
    }

    /// A sealed library being opened is a state of its own, and read as one: taken for `Other` it
    /// was the narrowest reading, a closed door, over a library that was a few seconds from open.
    void a_common_library_being_opened_says_so()
    {
        QCOMPARE(Api::libraryState(u"opening"_s), Api::LibraryState::Opening);
    }

    /// The server writes a key in groups of four and reads one in any case, with or without the
    /// dashes, `O` for 0 and `I` or `L` for 1. A client that insisted on the written form would
    /// refuse a key somebody copied into a message and had mangled; one that accepted anything
    /// would spend a guess of the brake on a slip of the hand.
    void a_recovery_key_typed_any_how_is_the_key_the_server_shows()
    {
        const QString shown = u"7KM2-Q9X4-TW6Z-3DNC-F5JV-218B-Q4RG-TX9M-3KE7-HNP2-WCVD-6SZQ-F000"_s;
        QCOMPARE(*Api::typedKey(shown), shown);
        QCOMPARE(*Api::typedKey(shown.toLower()), shown);
        QCOMPARE(*Api::typedKey(QString(shown).remove(u'-')), shown);
        QCOMPARE(*Api::typedKey(QString(shown).replace(u'-', u' ')), shown);
        QCOMPARE(*Api::typedKey(QString(shown).replace(u'0', u'O').replace(u'1', u'l')), shown);
        QCOMPARE(Api::groupedKey(QString(shown).remove(u'-').toLower()), shown);
    }

    void a_text_that_cannot_be_a_recovery_key_is_not_one()
    {
        const QString shown = u"7KM2-Q9X4-TW6Z-3DNC-F5JV-218B-Q4RG-TX9M-3KE7-HNP2-WCVD-6SZQ-F000"_s;
        QVERIFY(!Api::typedKey({}).has_value());
        QVERIFY(!Api::typedKey(shown.left(shown.size() - 1)).has_value());
        QVERIFY(!Api::typedKey(shown + u"0"_s).has_value());
        // U is in no symbol of the alphabet.
        QVERIFY(!Api::typedKey(QString(shown).replace(0, 1, u'U')).has_value());
        // 260 bits for a key of 256: a last symbol with bits in the four that are zeros is a
        // key the server would refuse as not one.
        QVERIFY(!Api::typedKey(shown.left(shown.size() - 1) + u"1"_s).has_value());
        QVERIFY(Api::typedKey(shown.left(shown.size() - 1) + u"G"_s).has_value());
    }

    void a_library_without_its_state_is_refused_by_name_and_names_its_place()
    {
        const auto one = QJsonDocument::fromJson(R"({"id":"common","kind":"common"})");
        const auto alone = Api::library(one.object());
        QVERIFY(!alone.ok());
        QVERIFY(alone.trouble.contains(u"state"_s));

        const auto many = QJsonDocument::fromJson(
            R"({"libraries":[{"id":"common","kind":"common","state":"open"},{"id":"x"}]})");
        const auto read = Api::libraries(many.object());
        QVERIFY(!read.ok());
        QVERIFY(read.trouble.contains(u"libraries[1]"_s));
    }

    void the_recovery_key_is_read_and_its_absence_is_refused()
    {
        const auto given = Api::recoveryKey(
            QJsonDocument::fromJson(R"({"recoveryKey":"K7QM-2XWD-HP9T-C4VN"})").object());
        QVERIFY(given.ok());
        QCOMPARE(*given.value, u"K7QM-2XWD-HP9T-C4VN"_s);
        QVERIFY(!Api::recoveryKey(QJsonObject{}).ok());
    }

    void every_answer_of_the_import_road_refuses_what_it_cannot_read()
    {
        const auto refuses = []<typename T>(const Api::Read<T> &read, const char *what) {
            QVERIFY2(!read.ok(), what);
            QVERIFY2(!read.trouble.isEmpty(), what);
        };

        refuses(Api::proposal({}), "a proposal with no size");
        refuses(Api::proposal({{u"size"_s, 9}, {u"read"_s, QJsonObject{}}}),
                "a proposal with no name and no confidence");
        refuses(Api::proposal({{u"size"_s, 9},
                               {u"read"_s, QJsonObject{}},
                               {u"received"_s, u"rcv_1"_s},
                               {u"name"_s, u"Tome 1.cbz"_s},
                               {u"confidence"_s, u"CERTAIN"_s},
                               {u"reason"_s, u"une seule série"_s},
                               {u"candidates"_s, QJsonArray{QJsonObject{}}}}),
                "a proposal whose candidate names nothing");

        refuses(Api::reserved({}), "a reservation with no id");
        refuses(Api::staged({{u"size"_s, 1}, {u"received"_s, 0}}), "a staged file with no id");

        refuses(Api::waiting({}), "a waiting file with none of its numbers");
        refuses(Api::waiting({{u"size"_s, 1},
                              {u"lastTouchedAt"_s, 1},
                              {u"received"_s, 0},
                              {u"onlyCopy"_s, true}}),
                "a waiting file with no id and no origin");

        refuses(Api::filed({}), "a filing that does not say whether it replaced anything");
        refuses(Api::filed({{u"replacement"_s, false}}), "a filing with no entry and no path");

        refuses(Api::collision({{u"sameVolume"_s, true},
                                {u"identical"_s, false},
                                {u"occupies"_s, QJsonObject{}},
                                {u"arriving"_s, QJsonObject{}}}),
                "a collision with no path");

        refuses(Api::opened({}), "an opened import with no weight to send");
        refuses(Api::opened({{u"bytesToSend"_s, 0}}), "an opened import with no id");
        const QJsonObject open{{u"id"_s, u"imp_1"_s},
                               {u"root"_s, u"Koro"_s},
                               {u"bytesToSend"_s, 0}};
        QJsonObject broken = open;
        broken.insert(u"creates"_s, QJsonArray{QJsonObject{}});
        refuses(Api::opened(broken), "an opened import whose creation names nothing");
        broken = open;
        // A number where the volume it would land on is named: the one field of a
        // replacement that is read and then still refused for the path beside it.
        broken.insert(u"replaces"_s, QJsonArray{QJsonObject{{u"presentNumber"_s, 3.0}}});
        refuses(Api::opened(broken), "an opened import whose replacement has no path");
        broken = open;
        broken.insert(u"declarations"_s, QJsonArray{QJsonObject{}});
        refuses(Api::opened(broken), "an opened import whose declaration has no path");

        refuses(Api::received({}), "a chunk answer that does not say how much arrived");
        refuses(Api::received({{u"received"_s, 0}}), "a chunk answer with no path");

        refuses(Api::badOffset({{u"error"_s, u"x"_s}}),
                "a refused offset that does not say what the server holds");
        refuses(Api::badOffset({{u"received"_s, 0}}), "a refused offset with no sentence");

        refuses(Api::session({}), "a session that does not say what it received");
        refuses(Api::session({{u"received"_s, QJsonObject{}}}), "a session with no id");

        refuses(Api::installed({}), "a commit that does not list its orphans");
        refuses(Api::installed({{u"orphans"_s, QJsonArray{}}}), "a commit with no root");
    }

    // ——— Ce que le client refuse de lire, et la façon de le dire ———————————————————

    /// An answer with nothing in it is no answer to any question: each reader says so, and says
    /// of what. Not one of them is read as « nothing to show », which would be the same screen
    /// as a library that is empty.
    void an_empty_answer_is_refused_by_every_reader_that_has_something_required()
    {
        const QJsonObject nothing;
        const auto says = [](const auto &read, const QString &of) {
            QVERIFY2(!read.ok(), qPrintable(of));
            QVERIFY2(read.trouble.startsWith(of), qPrintable(read.trouble));
        };
        says(Api::linked(nothing), u"linked"_s);
        says(Api::issuedCode(nothing), u"issued code"_s);
        says(Api::codeState(nothing), u"code state"_s);
        says(Api::deviceSeat(nothing), u"device"_s);
        says(Api::deviceSeats(nothing), u"devices"_s);
        says(Api::recoveryCode(nothing), u"recovery code"_s);
        says(Api::progress(nothing), u"progress"_s);
        says(Api::exportedFolder(nothing), u"folder"_s);
        says(Api::exportedFile(nothing), u"file"_s);
        says(Api::tree(nothing), u"tree"_s);
        says(Api::upNext(nothing), u"upNext"_s);
    }

    /// A device link whose key is empty would be stored, sent, and refused on the first request
    /// by a sentence about a key nobody chose: it is refused where the answer is still at hand.
    void a_link_with_an_empty_key_or_a_broken_device_is_refused()
    {
        const QJsonObject device{{u"id"_s, u"d1"_s}, {u"name"_s, u"Salon"_s}};
        const Api::Read<Api::Linked> good =
            Api::linked(QJsonObject{{u"key"_s, u"k"_s}, {u"device"_s, device}});
        QVERIFY2(good.ok(), qPrintable(good.trouble));
        QCOMPARE(good.value->device.name, u"Salon"_s);

        const Api::Read<Api::Linked> empty =
            Api::linked(QJsonObject{{u"key"_s, u""_s}, {u"device"_s, device}});
        QVERIFY(!empty.ok());
        QVERIFY2(empty.trouble.contains(u"key is empty"_s), qPrintable(empty.trouble));

        const Api::Read<Api::Linked> nameless = Api::linked(
            QJsonObject{{u"key"_s, u"k"_s}, {u"device"_s, QJsonObject{{u"id"_s, u"d1"_s}}}});
        QVERIFY(!nameless.ok());
        QVERIFY2(nameless.trouble.startsWith(u"linked"_s), qPrintable(nameless.trouble));
    }

    /// A code the server issued needs everything to be shown to the other device, and whether it
    /// is reachable from there at all; none of it may be empty.
    void an_issued_code_missing_what_it_is_shown_with_is_refused()
    {
        QJsonObject code{{u"id"_s, u"c1"_s}, {u"code"_s, u"ABCD-EFGH"_s}, {u"expiresAt"_s, 5},
                         {u"link"_s, u"leaf://x/lier/ABCD-EFGH"_s}, {u"localNetwork"_s, true}};
        QVERIFY(Api::issuedCode(code).ok());

        QJsonObject noNetwork = code;
        noNetwork.remove(u"localNetwork"_s);
        const Api::Read<Api::IssuedCode> unknown = Api::issuedCode(noNetwork);
        QVERIFY(!unknown.ok());
        QVERIFY2(unknown.trouble.contains(u"localNetwork"_s), qPrintable(unknown.trouble));

        QJsonObject blank = code;
        blank[u"link"_s] = u""_s;
        const Api::Read<Api::IssuedCode> empty = Api::issuedCode(blank);
        QVERIFY(!empty.ok());
        QVERIFY2(empty.trouble.contains(u"empty"_s), qPrintable(empty.trouble));
    }

    /// One broken device in the list refuses the list, by its place in it; one broken folder or
    /// file of an export refuses the tree, by which of the two it was.
    void a_broken_element_refuses_the_list_it_stands_in_and_says_where()
    {
        const QJsonObject seat{{u"id"_s, u"d1"_s}, {u"name"_s, u"Salon"_s},
                               {u"profile"_s, u"p1"_s}, {u"kept"_s, true}, {u"here"_s, false}};
        const Api::Read<QList<Api::DeviceSeat>> good =
            Api::deviceSeats(QJsonObject{{u"devices"_s, QJsonArray{seat}}});
        QVERIFY2(good.ok(), qPrintable(good.trouble));
        QCOMPARE(good.value->size(), 1);

        const Api::Read<QList<Api::DeviceSeat>> bad = Api::deviceSeats(
            QJsonObject{{u"devices"_s, QJsonArray{seat, QJsonObject{}}}});
        QVERIFY(!bad.ok());
        QVERIFY2(bad.trouble.startsWith(u"devices[1]"_s), qPrintable(bad.trouble));

        const QJsonObject folder{{u"path"_s, u"A"_s}, {u"level"_s, u"series"_s}};
        const QJsonObject file{{u"path"_s, u"A/1.cbz"_s}, {u"kind"_s, u"volume"_s}, {u"size"_s, 3}};
        QVERIFY(Api::tree(QJsonObject{{u"folders"_s, QJsonArray{folder}},
                                      {u"files"_s, QJsonArray{file}}}).ok());
        const Api::Read<Api::Tree> badFolder = Api::tree(
            QJsonObject{{u"folders"_s, QJsonArray{QJsonObject{}}}, {u"files"_s, QJsonArray{}}});
        QVERIFY2(badFolder.trouble.startsWith(u"tree.folders"_s), qPrintable(badFolder.trouble));
        const Api::Read<Api::Tree> badFile = Api::tree(
            QJsonObject{{u"folders"_s, QJsonArray{}}, {u"files"_s, QJsonArray{QJsonObject{}}}});
        QVERIFY2(badFile.trouble.startsWith(u"tree.files"_s), qPrintable(badFile.trouble));
    }

    /// A card on the home whose volume has no identifier or no length cannot be opened: refused by
    /// the part of it that is wrong, so the answer can be found in the server's own output.
    void a_card_whose_volume_cannot_be_opened_is_refused_by_the_volume()
    {
        const Api::Read<Api::UpNext> read = Api::upNext(QJsonObject{
            {u"seriesId"_s, u"s1"_s}, {u"seriesName"_s, u"Dune"_s}, {u"reason"_s, u"NEXT_UP"_s},
            {u"entry"_s, QJsonObject{{u"id"_s, u"e1"_s}}}});
        QVERIFY(!read.ok());
        QVERIFY2(read.trouble.startsWith(u"upNext.entry"_s), qPrintable(read.trouble));
    }

};

// Any script, from the start.
//
// A library is not French. A work is named in the language it was published in, and the
// client has no say in which: Japanese, Chinese, Arabic, Cyrillic, or a Latin name with a
// macron on it. This asserts that what the server sends is what the client holds — the
// reason every literal here is UTF-16 rather than judged ASCII one at a time.
void ReadsTheContract::anyScriptSurvives()
{
    const QList<QString> names = {
        u"ハイキュー!!"_s,          // Japanese
        u"进击的巨人"_s,             // Chinese
        u"هجوم العمالقة"_s,          // Arabic, right to left
        u"Атака титанов"_s,         // Cyrillic
        u"Haikyū — l'été"_s,        // Latin, macron and an apostrophe
    };

    for (const QString &name : names) {
        QJsonObject one = aSeries();
        one[u"name"_s] = name;
        one[u"work"_s] = name;

        const Api::Read<Api::Series> read = Api::series(one);
        QVERIFY2(read.ok(), qPrintable(read.trouble));
        QCOMPARE(read.value->name, name);
        QCOMPARE(read.value->work, name);
    }

}

QTEST_APPLESS_MAIN(ReadsTheContract)
#include "reads_the_contract.moc"
