#include "Api.h"

#include "ApiRead.h"

#include <QJsonArray>
#include <QJsonValue>

using Qt::Literals::StringLiterals::operator""_s;

using ApiRead::Fields;
using ApiRead::refused;

namespace {

QList<Api::Facet> facetsUnder(const QJsonObject &from, QStringView name)
{
    QList<Api::Facet> all;
    for (const QJsonValue &value : from.value(name).toArray()) {
        const QJsonObject one = value.toObject();
        const QJsonValue count = one.value(u"count"_s);
        if (one.value(u"value"_s).isString() && count.isDouble())
            all.append({one.value(u"value"_s).toString(), count.toInt()});
    }
    return all;
}

} // namespace

namespace Api {

Medium medium(const QString &word)
{
    using enum Medium;

    const QString plain = word.toLower();
    if (plain == u"manga"_s)
        return Manga;
    if (plain == u"bd"_s)
        return Bd;
    if (plain == u"comics"_s)
        return Comics;
    if (plain == u"manhwa"_s)
        return Manhwa;
    if (plain == u"manhua"_s)
        return Manhua;
    if (plain == u"webtoon"_s)
        return Webtoon;
    if (plain == u"artbook"_s)
        return Artbook;
    return Other;
}

QString spell(Medium value)
{
    using enum Medium;

    switch (value) {
    case Manga:
        return QStringLiteral("manga");
    case Bd:
        return QStringLiteral("bd");
    case Comics:
        return QStringLiteral("comics");
    case Manhwa:
        return QStringLiteral("manhwa");
    case Manhua:
        return QStringLiteral("manhua");
    case Webtoon:
        return QStringLiteral("webtoon");
    case Artbook:
        return QStringLiteral("artbook");
    case Other:
        return QStringLiteral("other");
    }
    return QStringLiteral("other");
}

std::optional<ReadStatus> readStatus(const QString &word)
{
    using enum ReadStatus;

    if (word == u"IN_PROGRESS"_s)
        return InProgress;
    if (word == u"READ"_s)
        return Read;
    if (word == u"UNREAD"_s)
        return Unread;
    // A fourth word is not one of the three. Reported as Unread it became a claim about a
    // collection — a series read to the end, shown as untouched — where nothing was known.
    return std::nullopt;
}

Hit::Kind hitKind(const QString &word)
{
    using enum Hit::Kind;

    const QString plain = word.toUpper();
    if (plain == u"EDITION"_s)
        return Edition;
    if (plain == u"ENTRY"_s)
        return Entry;
    if (plain == u"CHAPTER"_s)
        return Chapter;
    return Other;
}

QString spell(Hit::Kind value)
{
    using enum Hit::Kind;

    switch (value) {
    case Edition:
        return QStringLiteral("EDITION");
    case Entry:
        return QStringLiteral("ENTRY");
    case Chapter:
        return QStringLiteral("CHAPTER");
    case Other:
        return {};
    }
    return {};
}

Sort sort(const QString &word)
{
    using enum Sort;

    const QString plain = word.toLower();
    if (plain == u"added"_s)
        return Added;
    if (plain == u"volumes"_s)
        return Volumes;
    if (plain == u"read"_s)
        return Read;
    return Name;
}

QString spell(ReadingDirection value)
{
    using enum ReadingDirection;

    switch (value) {
    case RightToLeft:
        return QStringLiteral("RIGHT_TO_LEFT");
    case Vertical:
        return QStringLiteral("VERTICAL");
    case LeftToRight:
        break;
    }
    return QStringLiteral("LEFT_TO_RIGHT");
}

QString spell(Sort value)
{
    using enum Sort;

    switch (value) {
    case Added:
        return QStringLiteral("added");
    case Volumes:
        return QStringLiteral("volumes");
    case Read:
        return QStringLiteral("read");
    case Name:
        return QStringLiteral("name");
    }
    return QStringLiteral("name");
}

QString spell(ReadStatus value)
{
    using enum ReadStatus;

    switch (value) {
    case InProgress:
        return QStringLiteral("IN_PROGRESS");
    case Read:
        return QStringLiteral("READ");
    case Unread:
        return QStringLiteral("UNREAD");
    }
    return QStringLiteral("UNREAD");
}

double howFarRead(const Series &one)
{
    const int whole = one.counts.entries;
    if (whole <= 0)
        return 0.0;
    // The finished volumes **and** the page somebody stopped on in the one they are in:
    // « tome 12, page 156 » is eleven whole and 0.82 of a twelfth. Counting only the whole
    // ones made the bar jump a volume at a time and sit still in between, which on a
    // twenty-one volume series is most of the time.
    const double read = one.holding.readEntries + one.holding.partRead;
    return qBound(0.0, read / whole, 1.0);
}

namespace {
/// One ladder for the two directions a series carries — what its files say and what somebody
/// chose — so that a fourth word is taught in one place and not forgotten in the other.
std::optional<ReadingDirection> directionNamed(const std::optional<QString> &word)
{
    if (!word)
        return std::nullopt;
    using enum ReadingDirection;
    if (*word == u"RIGHT_TO_LEFT"_s)
        return RightToLeft;
    if (*word == u"VERTICAL"_s)
        return Vertical;
    if (*word == u"LEFT_TO_RIGHT"_s)
        return LeftToRight;
    return std::nullopt;
}
} // namespace

Read<Series> series(const QJsonObject &from)
{
    Fields field(from);
    Series one;

    one.id = field.text(u"id"_s);
    one.workId = field.text(u"workId"_s);
    one.name = field.text(u"name"_s);
    one.work = field.text(u"work"_s);
    one.counts.entries = field.whole(u"entryCount"_s);
    one.counts.chapters = field.whole(u"chapterCount"_s);
    one.counts.arcs = field.whole(u"arcCount"_s);
    if (field.broken())
        return refused<Series>(QStringLiteral("series"), field.trouble());

    one.universe = field.maybeText(u"universe"_s);
    one.universeId = field.maybeText(u"universeId"_s);
    one.oneShotEntry = field.maybeText(u"oneShotEntry"_s);
    one.prose.summary = field.maybeText(u"summary"_s);
    one.prose.own = field.maybeText(u"ownSummary"_s);
    one.edition = field.maybeText(u"edition"_s);
    one.credits.author = field.maybeText(u"author"_s);
    one.credits.authors = field.words(u"authors"_s);
    one.credits.artists = field.words(u"artists"_s);
    one.declared.authors = field.words(u"declaredAuthors"_s);
    one.declared.artists = field.words(u"declaredArtists"_s);
    one.publication.publisher = field.maybeText(u"publisher"_s);
    one.publication.collection = field.maybeText(u"collection"_s);
    one.publication.language = field.maybeText(u"language"_s);
    one.publication.declaredVolumes = field.maybeWhole(u"declaredVolumes"_s);
    one.classification.genres = field.words(u"genres"_s);
    one.classification.tags = field.words(u"tags"_s);
    one.classification.ageRating = field.maybeText(u"ageRating"_s);
    one.classification.colour = field.maybeBool(u"colour"_s);
    one.cover.volume = field.maybeReal(u"coverVolume"_s);

    one.holding.addedAt = field.maybeBig(u"addedAt"_s);
    one.holding.lastAddedAt = field.maybeBig(u"lastAddedAt"_s);
    one.holding.ownedVolumes = field.maybeWhole(u"ownedVolumes"_s).value_or(0);
    one.holding.readEntries = field.maybeWhole(u"readEntries"_s).value_or(0);
    one.holding.partRead = field.maybeReal(u"partRead"_s).value_or(0.0);
    one.holding.missingVolumes = field.reals(u"missingVolumes"_s);
    one.holding.missingChapters = field.reals(u"missingChapters"_s);

    // Vocabulary the client may not know yet never refuses a row — see the note in Api.h.
    if (const auto word = field.maybeText(u"medium"_s))
        one.medium = medium(*word);
    one.reading.files = directionNamed(field.maybeText(u"readingDirection"_s));
    // Null is « par défaut »; an unfamiliar word is left absent too, because guessing a
    // direction would draw the book the wrong way round.
    one.reading.chosen = directionNamed(field.maybeText(u"readingDirectionChosen"_s));
    one.cover.image = field.maybeBool(u"coverImage"_s).value_or(false);
    if (const auto word = field.maybeText(u"status"_s)) {
        // Two words today; a third — hiatus, cancelled — is a thing the server may learn
        // first. Everything that was not "completed" used to come out as Ongoing, so a
        // series that had stopped was shown as still running. Left absent instead, like the
        // reading direction two lines up.
        using enum Run;
        if (*word == u"completed"_s)
            one.run = Completed;
        else if (*word == u"ongoing"_s)
            one.run = Ongoing;
        else if (*word == u"hiatus"_s)
            one.run = Hiatus;
        else if (*word == u"cancelled"_s)
            one.run = Cancelled;
    }
    if (const auto word = field.maybeText(u"readStatus"_s))
        one.holding.readStatus = readStatus(*word);

    return {one, {}};
}

Read<Page> page(const QJsonObject &from)
{
    Fields field(from);
    Page some;
    some.total = field.whole(u"total"_s);
    some.page = field.whole(u"page"_s);
    some.size = field.whole(u"size"_s);
    if (field.broken())
        return refused<Page>(QStringLiteral("page"), field.trouble());

    const QJsonValue items = from.value(u"items"_s);
    if (!items.isArray())
        return refused<Page>(QStringLiteral("page"), QStringLiteral("items is not a list"));

    const QJsonArray all = items.toArray();
    for (int i = 0; i < all.size(); ++i) {
        const Read<Series> one = series(all.at(i).toObject());
        if (!one.ok())
            return refused<Page>(QStringLiteral("items[%1]").arg(i), one.trouble);
        some.items.append(*one.value);
    }
    return {some, {}};
}

Read<Erased> erased(const QJsonObject &from)
{
    Fields field(from);
    Erased gone;
    gone.files = field.whole(u"files"_s);
    gone.bytes = field.big(u"bytes"_s);
    if (field.broken())
        return refused<Erased>(QStringLiteral("erased"), field.trouble());

    // Absent when every one of them went, which is the ordinary answer.
    gone.refused = field.words(u"refused"_s);
    return {gone, {}};
}

Read<Hit> hit(const QJsonObject &from)
{
    Fields field(from);
    Hit found;
    found.id = field.text(u"id"_s);
    found.label = field.text(u"label"_s);
    const QString kind = field.text(u"kind"_s);
    if (field.broken())
        return refused<Hit>(QStringLiteral("hit"), field.trouble());

    found.kind = hitKind(kind);
    found.seriesId = field.maybeText(u"seriesId"_s);
    found.seriesName = field.maybeText(u"seriesName"_s);
    found.entryId = field.maybeText(u"entryId"_s);
    if (const std::optional<QString> kindOfEntry = field.maybeText(u"entryKind"_s)) {
        found.entryKind = (*kindOfEntry == u"CHAPTER"_s) ? UpNext::Kind::Chapter
                                                         : UpNext::Kind::Volume;
    }
    found.entryNumber = field.maybeReal(u"entryNumber"_s);
    found.entryTitle = field.maybeText(u"entryTitle"_s);
    found.entryPageCount = field.maybeWhole(u"entryPageCount"_s);
    found.chapterNumber = field.maybeReal(u"chapterNumber"_s);
    found.chapterTitle = field.maybeText(u"chapterTitle"_s);
    found.chapterLabel = field.maybeText(u"chapterLabel"_s);
    // Absent is not approximate: the contract's default is false, and a client reading a
    // missing field as "maybe" would put a guess mark on every exact hit an older server sent.
    found.approximate = field.maybeBool(u"approximate"_s).value_or(false);

    return {found, {}};
}

namespace {

/// A file is an entry or a chapter. An edition is a shelf tile and is counted apart, which is
/// why a heading over the lines cannot simply say how many hits there were.
bool isFile(const Hit &one)
{
    return !one.approximate
        && (one.kind == Hit::Kind::Entry || one.kind == Hit::Kind::Chapter);
}

Read<Hits> fromRows(const QJsonArray &rows, Hits page)
{
    for (int i = 0; i < rows.size(); ++i) {
        const Read<Hit> read = hit(rows.at(i).toObject());
        if (!read.ok())
            return refused<Hits>(QStringLiteral("hits[%1]").arg(i), read.trouble);
        page.items << *read.value;
    }
    return {page, {}};
}

} // namespace

Read<Hits> hits(const QJsonDocument &from)
{
    Hits page;

    if (from.isArray()) {
        const QJsonArray rows = from.array();
        page.size = int(rows.size());
        const Read<Hits> read = fromRows(rows, page);
        if (!read.ok())
            return read;
        // Nothing else said how many there are, so what is in hand is all there is known to
        // be. A count invented larger than the list would put a "see the others" under lines
        // that are already all of them.
        Hits counted = *read.value;
        counted.total = int(counted.items.size());
        for (const Hit &one : counted.items) {
            if (isFile(one))
                ++counted.fileTotal;
        }
        return {counted, {}};
    }

    if (!from.isObject())
        return refused<Hits>(QStringLiteral("hits"), QStringLiteral("expected a list"));

    const QJsonObject envelope = from.object();
    Fields field(envelope);
    page.total = field.whole(u"total"_s);
    page.fileTotal = field.whole(u"fileTotal"_s);
    page.page = field.whole(u"page"_s);
    page.size = field.whole(u"size"_s);
    if (field.broken())
        return refused<Hits>(QStringLiteral("hits"), field.trouble());

    const QJsonValue items = envelope.value(u"items"_s);
    if (!items.isArray())
        return refused<Hits>(QStringLiteral("hits"), QStringLiteral("items: expected a list"));

    return fromRows(items.toArray(), page);
}

Read<Health> health(const QJsonObject &from)
{
    Fields field(from);
    Health said;

    said.status = field.text(u"status"_s);
    said.api = field.whole(u"api"_s);
    said.format = field.whole(u"format"_s);
    said.library = field.whole(u"library"_s);
    if (field.broken())
        return refused<Health>(QStringLiteral("health"), field.trouble());

    // Absent means no shared folder, which is the ordinary case for a server on another
    // machine — not a malformed answer.
    said.localDrop = field.maybeBool(u"localDrop"_s).value_or(false);
    said.linked = field.maybeBool(u"linked"_s).value_or(true);
    said.relay = field.maybeBool(u"relay"_s).value_or(true);
    said.version = field.maybeText(u"version"_s).value_or(QString());
    said.update = field.maybeText(u"update"_s).value_or(QString());
    return {said, {}};
}

Read<Changes> changes(const QJsonObject &from)
{
    Fields field(from);
    Changes said;

    said.token = field.text(u"token"_s);
    const QJsonObject counters = field.object(u"counters"_s);
    if (field.broken())
        return refused<Changes>(QStringLiteral("changes"), field.trouble());

    Fields count(counters);
    said.catalogue = count.big(u"catalogue"_s);
    said.progress = count.big(u"progress"_s);
    said.profiles = count.big(u"profiles"_s);
    said.devices = count.big(u"devices"_s);
    said.libraries = count.big(u"libraries"_s);
    said.scan = count.big(u"scan"_s);
    if (count.broken())
        return refused<Changes>(QStringLiteral("changes"), count.trouble());
    return {said, {}};
}

Read<Device> device(const QJsonObject &from)
{
    Fields its(from);
    Device said;

    said.id = its.text(u"id"_s);
    said.name = its.text(u"name"_s);
    said.kind = its.maybeText(u"kind"_s).value_or(u"desktop"_s);
    if (its.broken())
        return refused<Device>(QStringLiteral("device"), its.trouble());
    return {said, {}};
}

Read<Linked> linked(const QJsonObject &from)
{
    Fields field(from);
    Linked said;

    said.key = field.text(u"key"_s);
    const QJsonObject inside = field.object(u"device"_s);
    if (field.broken())
        return refused<Linked>(QStringLiteral("linked"), field.trouble());

    // Read where a rename's answer is read, so the two cannot come to disagree on a device.
    const Read<Device> its = device(inside);
    if (!its.ok())
        return refused<Linked>(QStringLiteral("linked"), its.trouble);
    said.device = *its.value;
    // An empty key would be stored, sent, and refused on the first request with a sentence
    // about a key nobody chose: refused here instead, where the answer is still at hand.
    if (said.key.isEmpty())
        return refused<Linked>(QStringLiteral("linked"), QStringLiteral("key is empty"));
    return {said, {}};
}

Read<IssuedCode> issuedCode(const QJsonObject &from)
{
    Fields field(from);
    IssuedCode said;

    said.id = field.text(u"id"_s);
    said.code = field.text(u"code"_s);
    said.expiresAt = field.big(u"expiresAt"_s);
    said.link = field.text(u"link"_s);
    const std::optional<bool> local = field.maybeBool(u"localNetwork"_s);
    if (field.broken())
        return refused<IssuedCode>(QStringLiteral("issued code"), field.trouble());
    if (!local.has_value())
        return refused<IssuedCode>(QStringLiteral("issued code"),
                                   QStringLiteral("localNetwork is missing"));
    said.localNetwork = *local;
    // None may be empty: an empty id follows nothing, a link with an empty code is a link
    // the other device is told is not one, and without the link there is nothing to show.
    if (said.id.isEmpty() || said.code.isEmpty() || said.link.isEmpty())
        return refused<IssuedCode>(QStringLiteral("issued code"),
                                   QStringLiteral("id, code or link is empty"));
    return {said, {}};
}

Read<CodeState> codeState(const QJsonObject &from)
{
    Fields field(from);
    CodeState said;

    const QString state = field.text(u"state"_s);
    if (field.broken())
        return refused<CodeState>(QStringLiteral("code state"), field.trouble());
    if (state == u"waiting"_s)
        return {said, {}};
    // A third word is refused rather than read as waiting: the panel would go on asking a
    // question whose answer it cannot read, in silence, for ten minutes.
    if (state != u"served"_s)
        return refused<CodeState>(QStringLiteral("code state"),
                                  QStringLiteral("state is unknown"));
    said.state = CodeState::State::Served;
    said.name = field.text(u"name"_s);
    if (field.broken())
        return refused<CodeState>(QStringLiteral("code state"), field.trouble());
    return {said, {}};
}

Kind kind(const QString &word)
{
    using enum Kind;

    if (word == u"principal"_s)
        return Principal;
    if (word == u"reader"_s)
        return Reader;
    if (word == u"restricted"_s)
        return Restricted;
    return Other;
}

CodeScope codeScope(const QString &word)
{
    using enum CodeScope;
    if (word == u"restricted"_s)
        return Restricted;
    if (word == u"everything"_s)
        return Everything;
    // `none` and any word not taught: no code is the one reading that asks nothing of a
    // reader, and a server that grew a fourth scope is still guarding with it.
    return None;
}

QString spell(CodeScope value)
{
    using enum CodeScope;
    switch (value) {
    case Restricted:
        return QStringLiteral("restricted");
    case Everything:
        return QStringLiteral("everything");
    case None:
        break;
    }
    return QStringLiteral("none");
}

Read<ProfileRights> rights(const QJsonObject &from)
{
    Fields field(from);
    ProfileRights said;

    said.imports = field.flag(u"import"_s);
    said.edit = field.flag(u"edit"_s);
    said.erase = field.flag(u"delete"_s);
    if (field.broken())
        return refused<ProfileRights>(QStringLiteral("rights"), field.trouble());
    return {said, {}};
}

Read<Profile> profile(const QJsonObject &from)
{
    Fields field(from);
    Profile said;

    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    said.color = field.text(u"color"_s);
    const QString word = field.text(u"kind"_s);
    const QJsonObject inside = field.object(u"rights"_s);
    if (field.broken())
        return refused<Profile>(QStringLiteral("profile"), field.trouble());

    said.kind = kind(word);
    said.maxAge = field.maybeWhole(u"maxAge"_s);
    said.born = field.maybeText(u"born"_s);
    const Read<ProfileRights> its = rights(inside);
    if (!its.ok())
        return refused<Profile>(QStringLiteral("profile"), its.trouble);
    said.rights = *its.value;
    return {said, {}};
}

Read<Seating> seating(const QJsonObject &from)
{
    Fields field(from);
    Seating said;

    const QJsonArray all = field.array(u"profiles"_s);
    said.active = field.text(u"active"_s);
    said.kept = field.flag(u"kept"_s);
    said.choosing = field.flag(u"choosing"_s);
    said.held = field.flag(u"held"_s);
    const QString scope = field.text(u"code"_s);
    if (field.broken())
        return refused<Seating>(QStringLiteral("profiles"), field.trouble());

    said.code = codeScope(scope);
    for (int i = 0; i < all.size(); ++i) {
        const Read<Profile> one = profile(all.at(i).toObject());
        if (!one.ok())
            return refused<Seating>(QStringLiteral("profiles[%1]").arg(i), one.trouble);
        said.profiles.append(*one.value);
    }
    return {said, {}};
}

Read<DeviceSeat> deviceSeat(const QJsonObject &from)
{
    Fields field(from);
    DeviceSeat said;

    said.id = field.text(u"id"_s);
    said.name = field.text(u"name"_s);
    said.profile = field.text(u"profile"_s);
    said.kept = field.flag(u"kept"_s);
    said.here = field.flag(u"here"_s);
    if (field.broken())
        return refused<DeviceSeat>(QStringLiteral("device"), field.trouble());

    said.seenAt = field.maybeBig(u"seenAt"_s);
    return {said, {}};
}

Read<QList<DeviceSeat>> deviceSeats(const QJsonObject &from)
{
    Fields field(from);
    const QJsonArray all = field.array(u"devices"_s);
    if (field.broken())
        return refused<QList<DeviceSeat>>(QStringLiteral("devices"), field.trouble());

    QList<DeviceSeat> said;
    for (int i = 0; i < all.size(); ++i) {
        const Read<DeviceSeat> one = deviceSeat(all.at(i).toObject());
        if (!one.ok())
            return refused<QList<DeviceSeat>>(QStringLiteral("devices[%1]").arg(i),
                                              one.trouble);
        said.append(*one.value);
    }
    return {said, {}};
}

Read<QString> recoveryCode(const QJsonObject &from)
{
    Fields field(from);
    const QString code = field.text(u"recoveryCode"_s);
    if (field.broken())
        return refused<QString>(QStringLiteral("recovery code"), field.trouble());
    return {code, {}};
}

LibraryKind libraryKind(const QString &word)
{
    using enum LibraryKind;
    if (word == u"common"_s)
        return Common;
    if (word == u"personal"_s)
        return Personal;
    return Other;
}

LibraryState libraryState(const QString &word)
{
    using enum LibraryState;
    if (word == u"open"_s)
        return Open;
    if (word == u"locked"_s)
        return Locked;
    if (word == u"opening"_s)
        return Opening;
    if (word == u"absent"_s)
        return Absent;
    if (word == u"suspended"_s)
        return Suspended;
    return Other;
}

Read<Library> library(const QJsonObject &from)
{
    Fields field(from);
    Library said;

    said.id = field.text(u"id"_s);
    const QString word = field.text(u"kind"_s);
    const QString condition = field.text(u"state"_s);
    said.color = field.maybeText(u"color"_s);
    if (field.broken())
        return refused<Library>(QStringLiteral("library"), field.trouble());

    said.kind = libraryKind(word);
    said.state = libraryState(condition);
    return {said, {}};
}

Read<QList<Library>> libraries(const QJsonObject &from)
{
    Fields field(from);
    const QJsonArray all = field.array(u"libraries"_s);
    if (field.broken())
        return refused<QList<Library>>(QStringLiteral("libraries"), field.trouble());

    QList<Library> said;
    for (int i = 0; i < all.size(); ++i) {
        const Read<Library> one = library(all.at(i).toObject());
        if (!one.ok())
            return refused<QList<Library>>(QStringLiteral("libraries[%1]").arg(i), one.trouble);
        said.append(*one.value);
    }
    return {said, {}};
}

QString groupedKey(const QString &key)
{
    QString bare;
    for (const QChar c : key) {
        if (c != u'-' && !c.isSpace())
            bare += c.toUpper();
    }
    QString grouped;
    for (qsizetype i = 0; i < bare.size(); i += 4) {
        if (i > 0)
            grouped += u'-';
        grouped += bare.mid(i, 4);
    }
    return grouped;
}

std::optional<QString> typedKey(const QString &typed)
{
    // Crockford's alphabet, as the server's: no letter that reads as a digit.
    static const auto symbols = QStringLiteral("0123456789ABCDEFGHJKMNPQRSTVWXYZ");
    QString bare;
    for (const QChar c : typed) {
        if (c == u'-' || c.isSpace())
            continue;
        QChar up = c.toUpper();
        if (up == u'O')
            up = u'0';
        else if (up == u'I' || up == u'L')
            up = u'1';
        if (!symbols.contains(up))
            return std::nullopt;
        bare += up;
    }
    // 52 symbols carry 260 bits for a key of 256: the last four are zeros, and the only two
    // symbols whose low four bits are zero are 0 and G.
    if (bare.size() != 52 || (symbols.indexOf(bare.back()) & 0xF) != 0)
        return std::nullopt;
    return groupedKey(bare);
}

Read<QString> recoveryKey(const QJsonObject &from)
{
    Fields field(from);
    const QString key = field.text(u"recoveryKey"_s);
    if (field.broken())
        return refused<QString>(QStringLiteral("recovery key"), field.trouble());
    return {key, {}};
}

Read<ScanStatus> scanStatus(const QJsonObject &from)
{
    Fields field(from);
    ScanStatus said;

    const QString state = field.text(u"state"_s);
    if (field.broken())
        return refused<ScanStatus>(QStringLiteral("scan"), field.trouble());

    // A word this client has not been taught leaves the state `Other` rather than refusing
    // the answer: the server may grow a fourth, and a screen that cannot name it can still
    // say when the last scan ran.
    using enum ScanStatus::State;
    if (state == u"IDLE"_s)
        said.state = Idle;
    else if (state == u"RUNNING"_s)
        said.state = Running;
    else if (state == u"DONE"_s)
        said.state = Done;

    said.startedAt = field.maybeBig(u"startedAt"_s);
    said.finishedAt = field.maybeBig(u"finishedAt"_s);

    if (field.has(u"report"_s)) {
        const QJsonObject wrote = from.value(u"report"_s).toObject();
        ScanFindings found;
        const QJsonObject counted = wrote.value(u"counts"_s).toObject();
        Fields count(counted);
        found.counts.universes = count.whole(u"universes"_s);
        found.counts.works = count.whole(u"works"_s);
        found.counts.editions = count.whole(u"editions"_s);
        found.counts.entries = count.whole(u"entries"_s);
        found.counts.chapters = count.whole(u"chapters"_s);
        found.counts.pages = count.whole(u"pages"_s);
        found.counts.reanalysed = count.whole(u"reanalysed"_s);
        found.counts.progressCarried = count.maybeWhole(u"progressCarried"_s).value_or(0);
        found.counts.progressLost = count.maybeWhole(u"progressLost"_s).value_or(0);
        if (count.broken())
            return refused<ScanStatus>(QStringLiteral("scan"), count.trouble());

        Fields outer(wrote);
        found.chaptersWithoutStartPage =
            outer.maybeWhole(u"chaptersWithoutStartPage"_s).value_or(0);
        found.failure = outer.maybeText(u"failure"_s).value_or(QString());

        const QJsonArray listed = wrote.value(u"findings"_s).toArray();
        for (const QJsonValue &one : listed) {
            const QJsonObject each = one.toObject();
            Fields at(each);
            Finding finding;
            finding.kind = at.text(u"kind"_s);
            finding.total = at.whole(u"total"_s);
            if (at.broken())
                return refused<ScanStatus>(QStringLiteral("scan"), at.trouble());
            finding.items = at.words(u"items"_s);
            found.findings.append(finding);
        }
        said.report = found;
    }
    return {said, {}};
}

Read<Facets> facets(const QJsonObject &from)
{
    Facets all;
    all.readStatuses = facetsUnder(from, u"readStatuses"_s);
    all.universes = facetsUnder(from, u"universes"_s);
    all.authors = facetsUnder(from, u"authors"_s);
    all.genres = facetsUnder(from, u"genres"_s);
    all.media = facetsUnder(from, u"media"_s);
    all.statuses = facetsUnder(from, u"statuses"_s);
    all.languages = facetsUnder(from, u"languages"_s);
    all.publishers = facetsUnder(from, u"publishers"_s);
    all.tags = facetsUnder(from, u"tags"_s);
    all.artists = facetsUnder(from, u"artists"_s);
    all.collections = facetsUnder(from, u"collections"_s);
    return {all, {}};
}

Read<UpNext> upNext(const QJsonObject &from)
{
    Fields field(from);
    UpNext card;
    card.seriesId = field.text(u"seriesId"_s);
    card.seriesName = field.text(u"seriesName"_s);
    if (const auto word = field.maybeText(u"seriesMedium"_s))
        card.medium = medium(*word);
    const QString reason = field.text(u"reason"_s);
    const QJsonObject entry = field.object(u"entry"_s);
    if (field.broken())
        return refused<UpNext>(QStringLiteral("upNext"), field.trouble());

    card.reason = (reason == u"IN_PROGRESS"_s) ? UpNext::Reason::InProgress : UpNext::Reason::NextUp;

    Fields inside(entry);
    card.entryId = inside.text(u"id"_s);
    card.pageCount = inside.whole(u"pageCount"_s);
    const QString kind = inside.text(u"type"_s);
    if (inside.broken())
        return refused<UpNext>(QStringLiteral("upNext.entry"), inside.trouble());

    card.entryKind = (kind == u"CHAPTER"_s) ? UpNext::Kind::Chapter : UpNext::Kind::Volume;
    card.entryNumber = inside.maybeReal(u"number"_s);
    card.entryTitle = inside.maybeText(u"title"_s);

    // Absent progress is not a fault: it is what "you have not started this one" looks like.
    if (const QJsonValue progress = from.value(u"progress"_s); progress.isObject()) {
        const QJsonObject where = progress.toObject();
        Fields at(where);
        card.page = at.maybeWhole(u"page"_s);
        if (const auto pages = at.maybeWhole(u"pageCount"_s); pages && *pages > 0)
            card.pageCount = *pages;
        const QJsonValue chapter = where.value(u"chapter"_s);
        if (chapter.isObject()) {
            // Named once, and read through `Fields`, which holds its own (shared) copy of it.
            const QJsonObject inChapter = chapter.toObject();
            Fields within(inChapter);
            card.chapterLabel = within.maybeText(u"label"_s);
            card.chapterTitle = within.maybeText(u"title"_s);
        }
    }

    return {card, {}};
}

Read<Entry> entry(const QJsonObject &from)
{
    Fields field(from);
    Entry one;
    one.id = field.text(u"id"_s);
    one.pageCount = field.whole(u"pageCount"_s);
    one.chapterCount = field.whole(u"chapterCount"_s);
    one.file = field.text(u"file"_s);
    const QString kind = field.text(u"type"_s);
    if (field.broken())
        return refused<Entry>(QStringLiteral("entry"), field.trouble());

    // An unfamiliar word makes a volume rather than refusing the file: the server may learn
    // a kind before this client does, and a volume is what all but loose chapters are.
    one.kind = (kind == u"CHAPTER"_s) ? Entry::Kind::Chapter : Entry::Kind::Volume;
    one.number = field.maybeReal(u"number"_s);
    one.title = field.maybeText(u"title"_s);
    one.sortKey = field.maybeReal(u"sortKey"_s);
    one.downloadName = field.maybeText(u"downloadName"_s).value_or(QString());
    // `qint64`, as the server writes it: `toInt` answers 0 past two gigabytes, and `Entries` then
    // dropped the size of the largest volumes without a word.
    one.size = field.maybeBig(u"size"_s).value_or(0);
    one.isbn = field.maybeText(u"isbn"_s);
    one.publishedOn = field.maybeText(u"publishedOn"_s);
    one.summary = field.maybeText(u"summary"_s);
    one.addedAt = field.maybeBig(u"addedAt"_s);
    one.coverPage = field.maybeWhole(u"coverPage"_s);
    one.coverImage = field.maybeBool(u"coverImage"_s).value_or(false);
    one.borrowedCover = field.maybeBool(u"borrowedCover"_s).value_or(false);
    one.credits.authors = field.words(u"authors"_s);
    one.credits.artists = field.words(u"artists"_s);
    one.authorsInherited = field.maybeBool(u"authorsInherited"_s).value_or(false);
    one.artistsInherited = field.maybeBool(u"artistsInherited"_s).value_or(false);
    return {one, {}};
}

Read<PageInfo> pageInfo(const QJsonObject &from)
{
    Fields field(from);
    PageInfo one;
    one.number = field.whole(u"number"_s);
    one.name = field.text(u"name"_s);
    one.mediaType = field.text(u"mediaType"_s);
    if (field.broken())
        return refused<PageInfo>(QStringLiteral("page"), field.trouble());

    one.width = field.maybeWhole(u"width"_s);
    one.height = field.maybeWhole(u"height"_s);
    one.size = field.maybeBig(u"size"_s);
    one.spread = field.maybeBool(u"spread"_s).value_or(false);
    return {one, {}};
}

Read<Chapter> chapter(const QJsonObject &from)
{
    Fields field(from);
    Chapter one;
    one.id = field.text(u"id"_s);
    one.label = field.text(u"label"_s);
    const QString kind = field.text(u"kind"_s);
    one.entryId = field.text(u"entryId"_s);
    if (field.broken())
        return refused<Chapter>(QStringLiteral("chapter"), field.trouble());

    // An unfamiliar word leaves a chapter standing: the server may learn a kind first.
    one.kind = (kind == u"BONUS"_s) ? Chapter::Kind::Bonus : Chapter::Kind::Chapter;
    one.number = field.maybeReal(u"number"_s);
    one.title = field.maybeText(u"title"_s);
    one.startPage = field.maybeWhole(u"startPage"_s);
    return {one, {}};
}

Read<Progress> progress(const QJsonObject &from)
{
    Fields field(from);
    Progress where;
    where.entryId = field.text(u"entryId"_s);
    where.page = field.whole(u"page"_s);
    where.pageCount = field.whole(u"pageCount"_s);
    // Required by the contract: read as « not finished » when absent, a server that forgot it
    // was a reader's finished volume shown as begun.
    where.finished = field.flag(u"finished"_s);
    if (field.broken())
        return refused<Progress>(QStringLiteral("progress"), field.trouble());

    // Absent at nought, like every other count in these answers.
    where.timesFinished = field.maybeWhole(u"timesFinished"_s).value_or(0);
    return {where, {}};
}

Read<Arc> arc(const QJsonObject &from)
{
    Fields field(from);
    Arc one;
    one.id = field.text(u"id"_s);
    one.name = field.text(u"name"_s);
    one.from = field.real(u"from"_s);
    one.to = field.real(u"to"_s);
    one.position = field.whole(u"position"_s);
    const QString unit = field.text(u"unit"_s);
    if (field.broken())
        return refused<Arc>(QStringLiteral("arc"), field.trouble());

    // An unfamiliar unit makes a chapter range, which is what the format calls the ordinary
    // one. The arc still stands: a word this client has not been taught is not a reason to
    // drop a stretch of the story.
    one.unit = (unit == u"VOLUME"_s) ? Arc::Unit::Volume : Arc::Unit::Chapter;
    one.parentId = field.maybeText(u"parentId"_s);
    return {one, {}};
}

Read<ReadingStep> readingStep(const QJsonObject &from)
{
    Fields field(from);
    ReadingStep step;
    step.workId = field.text(u"workId"_s);
    step.work = field.text(u"work"_s);
    if (field.broken())
        return refused<ReadingStep>(QStringLiteral("readingStep"), field.trouble());

    if (const auto unit = field.maybeText(u"unit"_s); unit.has_value())
        step.unit = (*unit == u"VOLUME"_s) ? ReadingStep::Unit::Volume
                                           : ReadingStep::Unit::Chapter;
    step.seriesId = field.maybeText(u"seriesId"_s);
    step.series = field.maybeText(u"series"_s);
    step.from = field.maybeReal(u"from"_s);
    step.to = field.maybeReal(u"to"_s);
    return {step, {}};
}

Read<ReadingOrder> readingOrder(const QJsonObject &from)
{
    Fields field(from);
    ReadingOrder order;
    order.id = field.text(u"id"_s);
    order.name = field.text(u"name"_s);
    const QJsonArray steps = field.array(u"steps"_s);
    if (field.broken())
        return refused<ReadingOrder>(QStringLiteral("readingOrder"), field.trouble());

    order.isDefault = from.value(u"default"_s).toBool(false);
    for (const QJsonValue &one : steps) {
        if (!one.isObject())
            return refused<ReadingOrder>(QStringLiteral("readingOrder.steps"),
                                         QStringLiteral("expected an object"));
        const Read<ReadingStep> step = readingStep(one.toObject());
        if (!step.ok())
            return refused<ReadingOrder>(QStringLiteral("readingOrder.steps"), step.trouble);
        order.steps.append(*step.value);
    }
    return {order, {}};
}

Read<Universe> universe(const QJsonObject &from)
{
    Fields field(from);
    Universe one;
    one.id = field.text(u"id"_s);
    one.name = field.text(u"name"_s);
    one.orderCount = field.whole(u"orderCount"_s);
    if (field.broken())
        return refused<Universe>(QStringLiteral("universe"), field.trouble());
    return {one, {}};
}

Read<ExportedFolder> exportedFolder(const QJsonObject &from)
{
    Fields field(from);
    ExportedFolder one;
    one.path = field.text(u"path"_s);
    one.level = field.text(u"level"_s);
    if (field.broken())
        return refused<ExportedFolder>(QStringLiteral("folder"), field.trouble());
    one.sidecar = field.maybeText(u"sidecar"_s);
    one.content = field.maybeText(u"content"_s);
    return {one, {}};
}

Read<ExportedFile> exportedFile(const QJsonObject &from)
{
    Fields field(from);
    ExportedFile one;
    one.path = field.text(u"path"_s);
    const QString kind = field.text(u"kind"_s);
    one.size = field.big(u"size"_s);
    if (field.broken())
        return refused<ExportedFile>(QStringLiteral("file"), field.trouble());
    one.kind = kind;
    one.entryId = field.maybeText(u"entryId"_s);
    return {one, {}};
}

Read<Tree> tree(const QJsonObject &from)
{
    Fields field(from);
    const QJsonArray folders = field.array(u"folders"_s);
    const QJsonArray files = field.array(u"files"_s);
    if (field.broken())
        return refused<Tree>(QStringLiteral("tree"), field.trouble());

    Tree out;
    for (const QJsonValue &one : folders) {
        const Read<ExportedFolder> read = exportedFolder(one.toObject());
        if (!read.ok())
            return refused<Tree>(QStringLiteral("tree.folders"), read.trouble);
        out.folders.append(*read.value);
    }
    for (const QJsonValue &one : files) {
        const Read<ExportedFile> read = exportedFile(one.toObject());
        if (!read.ok())
            return refused<Tree>(QStringLiteral("tree.files"), read.trouble);
        out.files.append(*read.value);
    }
    return {out, {}};
}

} // namespace Api
