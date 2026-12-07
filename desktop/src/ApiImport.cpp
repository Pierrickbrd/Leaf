#include "Api.h"

#include "ApiRead.h"

#include <QJsonArray>
#include <QJsonValue>

#include <functional>
#include <initializer_list>

using ApiRead::Fields;
using ApiRead::refused;
using Qt::Literals::StringLiterals::operator""_s;

namespace Api {

// ——— L'import ———————————————————————————————————————————————————————————————

namespace {

/// What a file said about itself. Absent everywhere, because the file may say nothing —
/// and a file that says nothing is an ordinary file from elsewhere, not a broken answer.
FileReading readingIn(const QJsonObject &from)
{
    Fields field(from);
    FileReading said;
    said.work = field.maybeText(u"work"_s);
    said.edition = field.maybeText(u"edition"_s);
    said.kind = field.maybeText(u"type"_s);
    said.number = field.maybeReal(u"number"_s);
    said.title = field.maybeText(u"title"_s);
    said.chapterCount = field.maybeWhole(u"chapterCount"_s).value_or(0);
    return said;
}

Proposal::Confidence confidenceOf(const QString &word)
{
    using enum Proposal::Confidence;

    if (word == u"CERTAIN"_s)
        return Certain;
    if (word == u"REPLACEMENT"_s)
        return Replacement;
    if (word == u"AMBIGUOUS"_s)
        return Ambiguous;
    if (word == u"UNKNOWN"_s)
        return Unknown;
    // Vocabulary is loose, structure is strict: the item stands and is shown by its
    // reason. A file that vanished from a list for being described too well would be the
    // worse answer.
    return Other;
}

} // namespace

Read<Proposal> proposal(const QJsonObject &from)
{
    Fields field(from);
    Proposal said;

    said.received = field.text(u"received"_s);
    said.name = field.text(u"name"_s);
    said.size = field.maybeBig(u"size"_s).value_or(-1);
    said.confidence = confidenceOf(field.text(u"confidence"_s));
    said.reason = field.text(u"reason"_s);
    if (said.size < 0)
        return refused<Proposal>(QStringLiteral("proposal"), QStringLiteral("size is missing"));
    if (!field.has(u"read"_s))
        return refused<Proposal>(QStringLiteral("proposal"), QStringLiteral("read is missing"));
    if (field.broken())
        return refused<Proposal>(QStringLiteral("proposal"), field.trouble());

    said.read = readingIn(field.object(u"read"_s));
    for (const QJsonValue &value : from.value(u"candidates"_s).toArray()) {
        Fields one(value.toObject());
        Candidate candidate;
        candidate.seriesId = one.text(u"seriesId"_s);
        candidate.name = one.text(u"name"_s);
        if (one.broken())
            return refused<Proposal>(QStringLiteral("proposal"), one.trouble());
        said.candidates << candidate;
    }
    said.replaces = field.maybeText(u"replaces"_s);
    said.concerns = field.words(u"concerns"_s);
    return {said, {}};
}

Read<Reserved> reserved(const QJsonObject &from)
{
    Fields field(from);
    Reserved said;

    said.id = field.text(u"id"_s);
    if (field.broken())
        return refused<Reserved>(QStringLiteral("reserved"), field.trouble());
    if (!field.has(u"proposal"_s)) {
        return refused<Reserved>(QStringLiteral("reserved"),
                                 QStringLiteral("proposal is missing"));
    }

    const Read<Proposal> inside = proposal(field.object(u"proposal"_s));
    if (!inside.ok())
        return refused<Reserved>(QStringLiteral("reserved"), inside.trouble);
    said.proposal = *inside.value;
    return {said, {}};
}

Read<Staged> staged(const QJsonObject &from)
{
    Fields field(from);
    Staged said;

    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    said.size = field.maybeBig(u"size"_s).value_or(-1);
    said.received = field.maybeBig(u"received"_s).value_or(-1);
    if (said.size < 0 || said.received < 0) {
        return refused<Staged>(QStringLiteral("staged"),
                               QStringLiteral("size and received are both required"));
    }
    if (field.broken())
        return refused<Staged>(QStringLiteral("staged"), field.trouble());
    return {said, {}};
}

Read<Waiting> waiting(const QJsonObject &from)
{
    Fields field(from);
    Waiting said;

    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    said.origin = field.text(u"origin"_s);
    said.size = field.maybeBig(u"size"_s).value_or(-1);
    said.lastTouchedAt = field.maybeBig(u"lastTouchedAt"_s).value_or(-1);
    said.received = field.maybeBig(u"received"_s).value_or(-1);
    const std::optional<bool> only = field.maybeBool(u"onlyCopy"_s);
    if (said.size < 0 || said.lastTouchedAt < 0 || said.received < 0 || !only.has_value()) {
        return refused<Waiting>(QStringLiteral("waiting"),
                                QStringLiteral("a required field is missing"));
    }
    if (field.broken())
        return refused<Waiting>(QStringLiteral("waiting"), field.trouble());
    said.onlyCopy = *only;
    return {said, {}};
}

Read<Filed> filed(const QJsonObject &from)
{
    Fields field(from);
    Filed said;

    said.entryId = field.text(u"entryId"_s);
    said.path = field.text(u"path"_s);
    const std::optional<bool> over = field.maybeBool(u"replacement"_s);
    if (!over.has_value()) {
        return refused<Filed>(QStringLiteral("filed"),
                              QStringLiteral("replacement is missing"));
    }
    if (field.broken())
        return refused<Filed>(QStringLiteral("filed"), field.trouble());

    said.replacement = *over;
    // Defaulted in the contract, so a server that leaves it out means false.
    said.renamed = field.maybeBool(u"renamed"_s).value_or(false);
    said.note = field.maybeText(u"note"_s);
    return {said, {}};
}

Read<Collision> collision(const QJsonObject &from)
{
    Fields field(from);
    Collision said;

    said.path = field.text(u"path"_s);
    said.wouldBecome = field.text(u"wouldBecome"_s);
    const std::optional<bool> same = field.maybeBool(u"sameVolume"_s);
    const std::optional<bool> identical = field.maybeBool(u"identical"_s);
    if (!same.has_value() || !identical.has_value() || !field.has(u"occupies"_s)
        || !field.has(u"arriving"_s)) {
        return refused<Collision>(QStringLiteral("collision"),
                                  QStringLiteral("a required field is missing"));
    }
    if (field.broken())
        return refused<Collision>(QStringLiteral("collision"), field.trouble());

    said.entryId = field.maybeText(u"entryId"_s);
    said.occupies = readingIn(field.object(u"occupies"_s));
    said.arriving = readingIn(field.object(u"arriving"_s));
    said.sameVolume = *same;
    said.agrees = field.words(u"agrees"_s);
    said.identical = *identical;
    return {said, {}};
}

namespace {

Outcome outcomeOf(const QString &word)
{
    using enum Outcome;

    if (word == u"SAME"_s)
        return Same;
    if (word == u"REPLACE"_s)
        return Replace;
    if (word == u"UPDATE"_s)
        return Update;
    if (word == u"ADD"_s)
        return Add;
    if (word == u"OTHER_NUMBER"_s)
        return OtherNumber;
    if (word == u"OTHER_SERIES"_s)
        return OtherSeries;
    if (word == u"UNNUMBERED"_s)
        return Unnumbered;
    if (word == u"TWICE"_s)
        return Twice;
    // Vocabulary is loose, structure is strict: a file the client cannot name is still a file
    // the server compared, and it keeps its volume and its path on screen.
    return Other;
}

Read<TrailStep> trailStep(const QJsonObject &from)
{
    Fields field(from);
    TrailStep said;
    said.kind = field.text(u"kind"_s);
    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    said.count = field.whole(u"count"_s);
    if (field.broken())
        return refused<TrailStep>(QStringLiteral("trailStep"), field.trouble());
    return {said, {}};
}

Read<TargetPlace> targetPlace(const QJsonObject &from)
{
    Fields field(from);
    TargetPlace said;
    said.kind = field.text(u"kind"_s);
    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    const QJsonArray trail = field.array(u"trail"_s);
    if (field.broken())
        return refused<TargetPlace>(QStringLiteral("target"), field.trouble());
    for (const QJsonValue &value : trail) {
        const Read<TrailStep> step = trailStep(value.toObject());
        if (!step.ok())
            return refused<TargetPlace>(QStringLiteral("target"), step.trouble);
        said.trail << *step.value;
    }
    return {said, {}};
}

Read<HeldVolume> heldVolume(const QJsonObject &from)
{
    Fields field(from);
    HeldVolume said;
    said.entryId = field.text(u"entryId"_s);
    said.number = field.maybeReal(u"number"_s);
    said.title = field.maybeText(u"title"_s).value_or(QString());
    said.file = field.text(u"file"_s);
    said.size = field.big(u"size"_s);
    said.pages = field.whole(u"pages"_s);
    said.chapters = field.reals(u"chapters"_s);
    said.page = field.maybeWhole(u"page"_s);
    said.finished = field.flag(u"finished"_s);
    said.others = field.whole(u"others"_s);
    if (field.broken())
        return refused<HeldVolume>(QStringLiteral("heldVolume"), field.trouble());
    return {said, {}};
}

Arriving arriving(const QJsonObject &from)
{
    Fields field(from);
    Arriving said;
    said.pages = field.maybeWhole(u"pages"_s);
    said.title = field.maybeText(u"title"_s);
    said.chapters = field.reals(u"chapters"_s);
    return said;
}

Read<VolumeMatch> volumeMatch(const QJsonObject &from)
{
    Fields field(from);
    VolumeMatch said;
    said.path = field.text(u"path"_s);
    said.lands = field.maybeText(u"lands"_s).value_or(QString());
    said.outcome = outcomeOf(field.text(u"outcome"_s));
    said.number = field.maybeReal(u"number"_s);
    said.entryId = field.maybeText(u"entryId"_s).value_or(QString());
    said.wanted = field.maybeText(u"wanted"_s).value_or(QString());
    said.arriving = arriving(field.object(u"arriving"_s));
    said.differs = field.words(u"differs"_s);
    if (field.has(u"present"_s)) {
        const Read<HeldVolume> held = heldVolume(field.object(u"present"_s));
        if (!held.ok())
            return refused<VolumeMatch>(QStringLiteral("volumeMatch"), held.trouble);
        said.present = *held.value;
    }
    if (field.broken())
        return refused<VolumeMatch>(QStringLiteral("volumeMatch"), field.trouble());
    return {said, {}};
}

Read<AbsentSeries> absentSeries(const QJsonObject &from)
{
    Fields field(from);
    AbsentSeries said;
    said.workId = field.text(u"workId"_s);
    said.seriesId = field.text(u"seriesId"_s);
    said.name = field.text(u"name"_s);
    said.volumes = field.whole(u"volumes"_s);
    if (field.broken())
        return refused<AbsentSeries>(QStringLiteral("absentSeries"), field.trouble());
    return {said, {}};
}

Read<Resemblance> resemblance(const QJsonObject &from)
{
    Fields field(from);
    Resemblance said;
    said.at = field.text(u"at"_s);
    said.seriesId = field.text(u"seriesId"_s);
    said.name = field.text(u"name"_s);
    said.from = field.text(u"from"_s);
    if (field.broken())
        return refused<Resemblance>(QStringLiteral("resemblance"), field.trouble());
    return {said, {}};
}

Read<Landing> landing(const QJsonObject &from)
{
    Fields field(from);
    Landing said;
    said.path = field.text(u"path"_s);
    said.folder = field.text(u"folder"_s);
    said.file = field.text(u"file"_s);
    said.wasCalled = field.text(u"wasCalled"_s);
    if (field.broken())
        return refused<Landing>(QStringLiteral("landing"), field.trouble());
    return {said, {}};
}

Read<NamesMeet> namesMeet(const QJsonObject &from)
{
    Fields field(from);
    NamesMeet said;
    said.path = field.text(u"path"_s);
    said.with = field.text(u"with"_s);
    if (field.broken())
        return refused<NamesMeet>(QStringLiteral("namesMeet"), field.trouble());
    return {said, {}};
}

Read<NeedsAName> needsAName(const QJsonObject &from)
{
    Fields field(from);
    NeedsAName said;
    said.path = field.text(u"path"_s);
    said.current = field.flag(u"current"_s);
    if (field.broken())
        return refused<NeedsAName>(QStringLiteral("needsAName"), field.trouble());
    return {said, {}};
}

Read<NameProblem> nameProblem(const QJsonObject &from)
{
    Fields field(from);
    NameProblem said;
    said.path = field.text(u"path"_s);
    said.kind = field.text(u"kind"_s);
    said.with = from.value(u"with"_s).toString();
    if (field.broken())
        return refused<NameProblem>(QStringLiteral("nameProblem"), field.trouble());
    return {said, {}};
}

Read<Reshelved> reshelved(const QJsonObject &from)
{
    Fields field(from);
    Reshelved said;
    said.edition = field.text(u"edition"_s);
    said.count = field.whole(u"count"_s);
    if (field.broken())
        return refused<Reshelved>(QStringLiteral("reshelved"), field.trouble());
    return {said, {}};
}

Read<ChapterSplice> chapterSplice(const QJsonObject &from)
{
    Fields field(from);
    ChapterSplice said;
    said.id = field.text(u"id"_s);
    // `number` and `title` are nullable and required: a chapter with neither is a chapter.
    said.number = field.maybeReal(u"number"_s);
    said.title = field.maybeText(u"title"_s);
    said.from = field.whole(u"from"_s);
    said.to = field.whole(u"to"_s);
    said.becomesFrom = field.whole(u"becomesFrom"_s);
    said.becomesTo = field.whole(u"becomesTo"_s);
    said.outcome = field.text(u"outcome"_s);
    if (field.broken())
        return refused<ChapterSplice>(QStringLiteral("chapterSplice"), field.trouble());
    return {said, {}};
}

Read<SpliceOutcome> spliceOutcome(const QJsonObject &from)
{
    Fields field(from);
    SpliceOutcome said;
    said.pagesBefore = field.whole(u"pagesBefore"_s);
    said.pagesAfter = field.whole(u"pagesAfter"_s);
    said.page = field.maybeWhole(u"page"_s);
    said.pageBecomes = field.maybeWhole(u"pageBecomes"_s);
    const QJsonArray chapters = field.array(u"chapters"_s);
    if (field.broken())
        return refused<SpliceOutcome>(QStringLiteral("splice"), field.trouble());
    for (const QJsonValue &value : chapters) {
        const Read<ChapterSplice> chapter = chapterSplice(value.toObject());
        if (!chapter.ok())
            return refused<SpliceOutcome>(QStringLiteral("splice"), chapter.trouble);
        said.chapters << *chapter.value;
    }
    return {said, {}};
}

Read<ReplacedFile> replacedFile(const QJsonObject &from)
{
    Fields field(from);
    ReplacedFile said;
    said.path = field.text(u"path"_s);
    said.entryId = field.maybeText(u"entryId"_s).value_or(QString());
    said.keptAt = field.text(u"keptAt"_s);
    if (field.broken())
        return refused<ReplacedFile>(QStringLiteral("replacedFile"), field.trouble());
    return {said, {}};
}

// The four below answer with the bare trouble, not through `refused`: `opened` names itself
// in front of it, as it did when these were loops inside it.
Read<Creation> creation(const QJsonObject &one)
{
    Fields made(one);
    Creation said;
    said.kind = made.text(u"kind"_s);
    said.name = made.text(u"name"_s);
    said.at = made.text(u"at"_s);
    if (made.broken())
        return {std::nullopt, made.trouble()};
    return {said, {}};
}

Read<Relocation> relocation(const QJsonObject &one)
{
    Fields filed(one);
    Relocation said;
    said.workId = filed.text(u"workId"_s);
    said.name = filed.text(u"name"_s);
    said.from = filed.text(u"from"_s);
    said.at = filed.text(u"at"_s);
    said.matched = filed.text(u"matched"_s);
    if (filed.broken())
        return {std::nullopt, filed.trouble()};
    return {said, {}};
}

Read<Replacement> replacement(const QJsonObject &one)
{
    Fields held(one);
    Replacement said;
    said.path = held.text(u"path"_s);
    said.size = held.big(u"size"_s);
    said.presentSize = held.big(u"presentSize"_s);
    said.presentTitle = one.value(u"presentTitle"_s).toString();
    if (one.value(u"presentNumber"_s).isDouble())
        said.presentNumber = one.value(u"presentNumber"_s).toDouble();
    said.presentRead = held.flag(u"presentRead"_s);
    if (held.broken())
        return {std::nullopt, held.trouble()};
    return {said, {}};
}

Read<Declaration> declaration(const QJsonObject &one)
{
    Fields field(one);
    Declaration said;
    said.path = field.text(u"path"_s);
    said.presentName = one.value(u"presentName"_s).toString();
    said.differs = field.words(u"differs"_s);
    said.present = field.object(u"present"_s);
    if (field.broken())
        return {std::nullopt, field.trouble()};
    return {said, {}};
}

/// Every row of `rows` read by `read` into `into`, or the trouble of the first that fails:
/// empty when all of them stood, since a refusal always says something.
template <typename T, typename Reader>
QString readEach(const QJsonArray &rows, Reader read, QList<T> &into)
{
    for (const QJsonValue &value : rows) {
        const Read<T> one = read(value.toObject());
        if (!one.ok())
            return one.trouble;
        into << *one.value;
    }
    return {};
}

} // namespace

Read<Opened> opened(const QJsonObject &from)
{
    Fields field(from);
    Opened said;

    said.id = field.text(u"id"_s);
    said.root = field.text(u"root"_s);
    said.bytesToSend = field.maybeBig(u"bytesToSend"_s).value_or(-1);
    if (said.bytesToSend < 0) {
        return refused<Opened>(QStringLiteral("opened"),
                               QStringLiteral("bytesToSend is missing"));
    }
    if (field.broken())
        return refused<Opened>(QStringLiteral("opened"), field.trouble());

    // `toSend`, said missing and not read as empty: absent, it was « nothing to send » with no
    // word of explanation, and an import that went through with none of its files. The other
    // lists the contract requires stay lenient here: absent, each reads as « none », which says
    // what it means, and the tests' many partial openings would have to carry all of them.
    if (!from.value(u"toSend"_s).isArray())
        return refused<Opened>(QStringLiteral("opened"), QStringLiteral("toSend is missing"));
    const auto list = [&from](const QString &name) { return from.value(name).toArray(); };
    // Each list in turn, the first that does not read being the trouble said. Written once, in
    // a table, where it was eleven copies of the same four lines.
    const std::initializer_list<std::function<QString()>> reads{
        [&list, &said] { return readEach(list(u"creates"_s), creation, said.creates); },
        [&list, &said] { return readEach(list(u"moves"_s), relocation, said.moves); },
        [&list, &said] { return readEach(list(u"replaces"_s), replacement, said.replaces); },
        [&list, &said] { return readEach(list(u"declarations"_s), declaration, said.declarations); },
        [&list, &said] { return readEach(list(u"volumes"_s), volumeMatch, said.volumes); },
        [&list, &said] { return readEach(list(u"absent"_s), heldVolume, said.absent); },
        [&list, &said] { return readEach(list(u"absentSeries"_s), absentSeries, said.absentSeries); },
        [&list, &said] { return readEach(list(u"resembles"_s), resemblance, said.resembles); },
        [&list, &said] { return readEach(list(u"landsAs"_s), landing, said.landsAs); },
        [&list, &said] { return readEach(list(u"collisions"_s), namesMeet, said.collisions); },
        [&list, &said] { return readEach(list(u"reshelved"_s), reshelved, said.reshelved); },
        [&list, &said] {
            return readEach(list(u"editionsNeedingAName"_s), needsAName,
                            said.editionsNeedingAName);
        },
        [&list, &said] { return readEach(list(u"problems"_s), nameProblem, said.problems); },
    };
    for (const auto &read : reads) {
        if (const QString trouble = read(); !trouble.isEmpty())
            return refused<Opened>(QStringLiteral("opened"), trouble);
    }
    if (field.has(u"target"_s)) {
        const Read<TargetPlace> place = targetPlace(field.object(u"target"_s));
        if (!place.ok())
            return refused<Opened>(QStringLiteral("opened"), place.trouble);
        said.target = *place.value;
    }
    if (field.has(u"splice"_s)) {
        const Read<SpliceOutcome> spliced = spliceOutcome(field.object(u"splice"_s));
        if (!spliced.ok())
            return refused<Opened>(QStringLiteral("opened"), spliced.trouble);
        said.splice = *spliced.value;
    }
    said.toSend = field.words(u"toSend"_s);
    said.alreadyThere = field.words(u"alreadyThere"_s);
    return {said, {}};
}

Read<Received> received(const QJsonObject &from)
{
    Fields field(from);
    Received said;

    said.path = field.text(u"path"_s);
    said.received = field.maybeBig(u"received"_s).value_or(-1);
    if (said.received < 0) {
        return refused<Received>(QStringLiteral("received"),
                                 QStringLiteral("received is missing"));
    }
    if (field.broken())
        return refused<Received>(QStringLiteral("received"), field.trouble());
    return {said, {}};
}

Read<BadOffset> badOffset(const QJsonObject &from)
{
    Fields field(from);
    BadOffset said;

    said.error = field.text(u"error"_s);
    said.received = field.maybeBig(u"received"_s).value_or(-1);
    if (said.received < 0) {
        return refused<BadOffset>(QStringLiteral("badOffset"),
                                  QStringLiteral("received is missing"));
    }
    if (field.broken())
        return refused<BadOffset>(QStringLiteral("badOffset"), field.trouble());
    return {said, {}};
}

Read<Session> session(const QJsonObject &from)
{
    Fields field(from);
    Session said;

    said.id = field.text(u"id"_s);
    said.root = field.text(u"root"_s);
    if (!field.has(u"received"_s)) {
        return refused<Session>(QStringLiteral("session"),
                                QStringLiteral("received is missing"));
    }
    if (field.broken())
        return refused<Session>(QStringLiteral("session"), field.trouble());

    const QJsonObject held = field.object(u"received"_s);
    for (auto one = held.constBegin(); one != held.constEnd(); ++one) {
        // A count that is not a number is not a count. Read as zero it would send a whole
        // volume again; refused, it says which path the server described badly.
        if (!one.value().isDouble()) {
            return refused<Session>(QStringLiteral("session"),
                                    one.key() + QStringLiteral(" is not a number"));
        }
        said.received.insert(one.key(), one.value().toInteger());
    }
    said.missing = field.words(u"missing"_s);
    return {said, {}};
}

Read<Installed> installed(const QJsonObject &from)
{
    Fields field(from);
    Installed said;

    said.root = field.text(u"root"_s);
    said.installed = field.whole(u"installed"_s);
    // Required by the contract: a server that leaves it out is not saying the session closed.
    said.open = field.flag(u"open"_s);
    if (!field.has(u"orphans"_s)) {
        return refused<Installed>(QStringLiteral("installed"),
                                  QStringLiteral("orphans is missing"));
    }
    if (field.broken())
        return refused<Installed>(QStringLiteral("installed"), field.trouble());

    said.orphans = field.words(u"orphans"_s);
    said.corrupt = field.words(u"corrupt"_s);
    said.pending = field.words(u"pending"_s);
    said.moved = field.words(u"moved"_s);
    for (const QJsonValue &value : from.value(u"replaced"_s).toArray()) {
        const Read<ReplacedFile> kept = replacedFile(value.toObject());
        if (!kept.ok())
            return refused<Installed>(QStringLiteral("installed"), kept.trouble);
        said.replaced << *kept.value;
    }
    return {said, {}};
}

} // namespace Api
