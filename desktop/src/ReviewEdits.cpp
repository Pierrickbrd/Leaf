#include "Review.h"
#include "ReviewInternals.h"

#include "Aimed.h"
#include "Api.h"
#include "Card.h"
#include "Carrier.h"
#include "Facts.h"
#include "Fold.h"
#include "Imports.h"
#include "Orders.h"
#include "Sagas.h"
#include "Words.h"

#include <QDebug>
#include <QFileInfo>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <unordered_map>
#include <utility>

using namespace Qt::StringLiterals;


using namespace Qt::StringLiterals;


ReviewEdits::ReviewEdits(Review *review, Review::Frame *frame)
    : QObject(review)
    , m_review(review)
    , m_frame(frame)
{
}

bool ReviewEdits::choose(const QString &id, const QString &choice)
{
    const Card *card = m_frame->aimed();
    if (!card && m_frame->imports) {
        // A series the library already holds a look-alike of, met without a target: reimport
        // onto the one held, or create a second.
        const Item item = itemOf(cardsOf(m_frame->imports), id);
        const Api::Resemblance *like = item.sheet ? resemblanceAt(*item.card, item.sheet->at)
                                                  : nullptr;
        if (!like)
            return false;
        if (choice == u"onto"_s)
            return m_frame->imports->retarget(item.card->token, like->at, u"SERIES"_s,
                                              like->seriesId);
        if (choice == u"edition"_s)
            return m_frame->imports->retarget(item.card->token, like->at, u"SERIES_NEW_EDITIONS"_s,
                                       like->seriesId);
        if (choice != u"second"_s || !m_frame->imports->chooseSecond(item.card->token, like->at))
            return false;
        emit m_review->changed();
        return true;
    }
    if (!card || !m_frame->imports)
        return false;
    if (const QString work = Aimed::moveWorkId(*card, id); !work.isEmpty()) {
        if (choice != u"move"_s && choice != u"second"_s)
            return false;
        m_frame->imports->setFiling(int(card - &m_frame->imports->cards().constFirst()), work,
                             choice == u"move"_s);
        emit m_review->changed();
        return true;
    }
    std::optional<double> number;
    if (choice == u"aimed"_s)
        number = Aimed::aimedNumber(*card);
    else if (choice == u"own"_s)
        number = Aimed::ownNumber(*card, id);
    return number && m_frame->imports->edit(card->token, id, u"number"_s, *number);
}

bool ReviewEdits::setSwitch(const QString &id, bool on)
{
    const Card *card = m_frame->aimed();
    if (!card || !m_frame->imports)
        return false;
    m_frame->imports->setReplacing(int(card - &m_frame->imports->cards().constFirst()), id, on);
    emit m_review->changed();
    return true;
}

bool ReviewEdits::setSplice(const QString &id, int from, int to)
{
    const Card *card = m_frame->aimed();
    if (!card || !m_frame->imports)
        return false;
    Q_UNUSED(id)
    // Pages as the screen counts them, one more than the contract.
    const quint64 token = card->token;
    return m_frame->imports->setSplice(token, from - 1, to - 1)
           && m_frame->imports->askAgain(token);
}

bool ReviewEdits::setReset(const QString &id, bool reset)
{
    if (const Card *card = m_frame->aimed();
        !card || !m_frame->imports || !m_frame->imports->setResetting(card->token, id, reset))
        return false;
    emit m_review->changed();
    return true;
}

bool ReviewEdits::setKeep(const QString &id, const QString &key, bool keep)
{
    const Card *card = m_frame->aimed();
    return card && m_frame->imports && m_frame->imports->keep(card->token, id, key, keep);
}

bool ReviewEdits::setCover(const QString &at, const QString &fileUrl)
{
    const Card *card = m_frame->aimed();
    if (!card)
        card = itemOf(cardsOf(m_frame->imports), m_frame->focus).card;
    return card && m_frame->imports
           && m_frame->imports->setCover(card->token, at, QUrl(fileUrl).toLocalFile());
}

bool ReviewEdits::setEditionName(const QString &path, const QString &name)
{
    const Card *card = m_frame->aimed();
    return card && m_frame->imports && m_frame->imports->setEditionName(card->token, path, name);
}

bool ReviewEdits::renumber(const QStringList &ids)
{
    if (!m_frame->imports || ids.size() < 2)
        return false;
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    QList<Item> volumes;
    QList<double> numbers;
    for (const QString &id : ids) {
        const Item item = itemOf(cards, id);
        const Field *number = item.sheet ? fieldIn(*item.sheet, u"number"_s) : nullptr;
        if (!item.sheet || !isFile(item.sheet->level) || !Carrier::correctable(*item.card)
            || !item.sheet->trouble.isEmpty() || !number
            || number->origin == Facts::Origin::Missing || !number->value.isDouble())
            return false;
        volumes << item;
        numbers << number->value.toDouble();
    }
    std::ranges::sort(numbers);
    QList<Imports::Edit> edits;
    for (qsizetype at = 0; at < volumes.size(); ++at) {
        const Field *held = fieldIn(*volumes.at(at).sheet, u"number"_s);
        if (held->value.toDouble() != numbers.at(at))
            edits.append({volumes.at(at).card->token, volumes.at(at).sheet->at, u"number"_s,
                          numbers.at(at)});
    }
    if (edits.isEmpty() || m_frame->imports->edit(edits) == 0)
        emit m_review->changed();
    return !edits.isEmpty();
}

bool ReviewEdits::remove(const QString &id)
{
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.card || item.card->stage != Card::Stage::Failed)
        return false;
    const quint64 token = item.card->token;
    const auto row = std::ranges::find(m_frame->imports->cards(), token, &Card::token);
    // Back to the whole drop first: the card's own node and sheet name nothing once it goes.
    m_frame->node = WholeNode;
    m_frame->focus = WholeNode;
    m_frame->imports->abandon(int(row - m_frame->imports->cards().cbegin()));
    emit m_review->changed();
    return true;
}

namespace {

/// The volumes of `item`'s folder that have a number, in its order, as `ReviewEdits::renumber`
/// takes them once `item` is moved to the place of the one numbered `number` — nothing when
/// no other volume holds that number.
std::optional<QStringList> movedTo(const Item &item, double number)
{
    const QString folder = parentOf(item.sheet->at);
    QList<std::pair<double, const Facts::Sheet *>> run;
    for (const Facts::Sheet &sheet : item.card->road.sheets) {
        const Field *held = fieldIn(sheet, u"number"_s);
        if (isFile(sheet.level) && parentOf(sheet.at) == folder && held
            && held->origin != Facts::Origin::Missing && held->value.isDouble())
            run.append({held->value.toDouble(), &sheet});
    }
    std::ranges::stable_sort(run, {}, &std::pair<double, const Facts::Sheet *>::first);
    const auto mine = std::ranges::find(run, item.sheet, &std::pair<double, const Facts::Sheet *>::second);
    const auto there = std::ranges::find(run, number,
                                         &std::pair<double, const Facts::Sheet *>::first);
    if (mine == run.end() || there == run.end() || there == mine)
        return std::nullopt;
    QStringList ids;
    for (const auto &[held, sheet] : run)
        ids << QString::number(item.card->token) + u'/' + sheet->at;
    const QString moved = ids.takeAt(int(mine - run.begin()));
    ids.insert(int(there - run.begin()), moved);
    return ids;
}

} // namespace

bool ReviewEdits::edit(const QString &id, const QString &key, const QString &text)
{
    if (!m_frame->imports)
        return false;
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.sheet)
        return false;
    const QString trimmed = text.trimmed();
    const QString doubtKey = id + u'\n' + key;
    QJsonValue value;

    const auto refuse = [&](bool whole) {
        m_frame->doubts.insert(doubtKey, Words::notANumber(trimmed, whole));
        emit m_review->changed();
        return false;
    };

    // A list is given as words (`editWords`): cut on commas, « Dupont, Jean » was two people.
    if (isListKey(key))
        return false;
    if (key == u"chapters"_s) {
        // The chapter editor is a later step: a line of text is not a list of chapters, and
        // taking it as one would write `"chapters": "…"` into an `entry.json`.
        return false;
    }
    if (trimmed.isEmpty()) {
        value = QJsonValue();
    } else if (key == u"number"_s) {
        // A comma is how a French reader writes a half; `toDouble` reads only a point.
        bool ok = false;
        const double number = QString(trimmed).replace(u',', u'.').toDouble(&ok);
        if (!ok || !std::isfinite(number))
            return refuse(false);
        value = number;
    } else if (key == u"volumeCount"_s) {
        bool ok = false;
        const int count = trimmed.toInt(&ok);
        if (!ok || count < 0)
            return refuse(true);
        value = count;
    } else if (const QVariantList choices = choicesOf(key); !choices.isEmpty()) {
        // A choice is one of its values, and nothing typed: « droite » written into a
        // `work.json` is a direction the server does not read.
        if (std::ranges::none_of(choices, [&trimmed](const QVariant &one) {
                return one.toMap().value(u"value"_s).toString() == trimmed;
            })) {
            m_frame->doubts.insert(doubtKey, Words::notAChoice(trimmed));
            emit m_review->changed();
            return false;
        }
        value = trimmed;
    } else {
        value = trimmed;
    }

    // A number another volume of the edition already holds is a move, as a drag is: the volume
    // takes the place of that one and every volume between slides by one. « Un autre tome a le
    // numéro 5 » refused what a reader plainly meant, and swapping the two was a third thing
    // that neither the drag nor the arrows did.
    if (key == u"number"_s && value.isDouble() && isFile(item.sheet->level)
        && Carrier::correctable(*item.card) && item.sheet->trouble.isEmpty()) {
        if (const std::optional<QStringList> ids = movedTo(item, value.toDouble())) {
            m_frame->doubts.remove(doubtKey);
            return renumber(*ids);
        }
    }

    const bool hadDoubt = m_frame->doubts.remove(doubtKey);
    const bool went = m_frame->imports->edit(item.card->token, item.sheet->at, key, value);
    if (hadDoubt && !went)
        emit m_review->changed();
    return went;
}

bool ReviewEdits::editWords(const QString &id, const QString &key, const QStringList &words)
{
    if (!m_frame->imports || !isListKey(key))
        return false;
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.sheet)
        return false;
    // Once each, as the server keeps a list: « arleston » beside « Arleston » is one person,
    // and the first spelling stays.
    QJsonArray list;
    QSet<QString> held;
    for (const QString &word : words) {
        const QString trimmed = word.trimmed();
        if (!trimmed.isEmpty() && !held.contains(Fold::searchKey(trimmed))) {
            held.insert(Fold::searchKey(trimmed));
            list << trimmed;
        }
    }
    const bool hadDoubt = m_frame->doubts.remove(id + u'\n' + key);
    const bool went = m_frame->imports->edit(item.card->token, item.sheet->at, key,
                                      list.isEmpty() ? QJsonValue() : QJsonValue(list));
    if (hadDoubt && !went)
        emit m_review->changed();
    return went;
}

QVariantList ReviewEdits::chaptersNumbered(const QVariantList &rows, const QString &first) const
{
    bool isNumber = false;
    const double from = QString(first).trimmed().replace(u',', u'.').toDouble(&isNumber);
    if (!isNumber)
        return rows;
    QVariantList out;
    for (const QVariant &one : rows) {
        QVariantMap row = one.toMap();
        row.insert(u"number"_s, Words::number(from + double(out.size())));
        out << row;
    }
    return out;
}

int ReviewEdits::chapterPlace(const QVariantList &rows, int at) const
{
    const auto pageOf = [&rows](qsizetype line) {
        bool isPage = false;
        const int page = rows.at(line).toMap().value(u"page"_s).toString().trimmed().toInt(&isPage);
        return isPage ? std::optional(page) : std::nullopt;
    };
    if (at < 0 || at >= rows.size() || !pageOf(at).has_value())
        return at;
    const int page = *pageOf(at);
    // Already between the nearest pages on either side: it stays, and does not jump over a
    // line still without a page for nothing.
    std::optional<int> before;
    std::optional<int> after;
    for (qsizetype line = at - 1; line >= 0; --line) {
        before = pageOf(line);
        if (before.has_value())
            break;
    }
    for (qsizetype line = at + 1; line < rows.size(); ++line) {
        after = pageOf(line);
        if (after.has_value())
            break;
    }
    if ((!before || *before <= page) && (!after || *after >= page))
        return at;
    // Counted among the other lines, as the list stands once the line is taken out of it.
    int place = 0;
    int others = 0;
    for (qsizetype line = 0; line < rows.size(); ++line) {
        if (line == at)
            continue;
        if (const std::optional<int> other = pageOf(line)) {
            if (*other > page)
                return others;
            place = others + 1;
        }
        ++others;
    }
    return place;
}

bool ReviewEdits::setChapters(const QString &id, const QVariantList &rows)
{
    if (!m_frame->imports)
        return false;
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.sheet || item.sheet->level != Level::Volume)
        return false;
    const Field *held = fieldIn(*item.sheet, u"chapters"_s);
    if (!held)
        return false;
    const QJsonArray before = held->origin == Facts::Origin::Missing ? QJsonArray()
                                                                     : held->value.toArray();
    QJsonArray list;
    QSet<double> numbers;
    for (const QVariant &one : rows) {
        const QVariantMap row = one.toMap();
        bool isNumber = false;
        const double number = row.value(u"number"_s).toString().trimmed().replace(u',', u'.')
                                  .toDouble(&isNumber);
        if (!isNumber || number < 0 || numbers.contains(number))
            return false;
        numbers.insert(number);
        const QString typedPage = row.value(u"page"_s).toString().trimmed();
        bool isPage = typedPage.isEmpty();
        const int page = typedPage.toInt(&isPage);
        if (!typedPage.isEmpty() && (!isPage || page < 0))
            return false;
        const int source = row.value(u"source"_s, -1).toInt();
        QJsonObject chapter = source >= 0 && source < before.size() ? before.at(source).toObject()
                                                                    : QJsonObject();
        chapter.insert(u"number"_s, number);
        if (const QString title = row.value(u"title"_s).toString().trimmed(); title.isEmpty())
            chapter.remove(u"title"_s);
        else
            chapter.insert(u"title"_s, title);
        if (typedPage.isEmpty())
            chapter.remove(u"startPage"_s);
        else
            chapter.insert(u"startPage"_s, page);
        list << chapter;
    }
    return m_frame->imports->edit(item.card->token, item.sheet->at, u"chapters"_s,
                           list.isEmpty() ? QJsonValue() : QJsonValue(list));
}

namespace {

/// The rows with what each says beside its boxes: a saga its arcs' count and span, a gap the
/// chapters it leaves. Worded here so that the window only draws them.
QVariantList worded(const QVariantList &rows)
{
    QVariantList out;
    for (const QVariant &one : rows) {
        QVariantMap row = one.toMap();
        if (const QString kind = row.value(u"kind"_s).toString(); kind == u"saga"_s)
            row.insert(u"said"_s, Words::arcsSagaSpan(row.value(u"count"_s).toInt(),
                                                      row.value(u"unit"_s).toString(),
                                                      row.value(u"from"_s).toInt(),
                                                      row.value(u"to"_s).toInt()));
        else if (kind == u"gap"_s)
            row.insert(u"said"_s, Words::arcsGap(row.value(u"from"_s).toInt(),
                                                 row.value(u"to"_s).toInt()));
        out << row;
    }
    return out;
}

} // namespace

QVariantList ReviewEdits::arcRows(const QVariantList &arcs) const
{
    return worded(Sagas::rowsOf(arcs));
}

QVariantList ReviewEdits::arcsFromRows(const QVariantList &rows) const
{
    return Sagas::arcsOf(rows);
}

QVariantList ReviewEdits::arcRowsEdited(const QVariantList &rows, const QString &how, int at,
                                   int arg) const
{
    if (how == u"move"_s)
        return worded(Sagas::moved(rows, at, arg));
    if (how == u"start"_s)
        return worded(Sagas::startedAt(rows, at, arg));
    if (how == u"remove"_s)
        return worded(Sagas::removed(rows, at));
    if (how == u"regap"_s)
        return worded(Sagas::regapped(rows));
    return rows;
}

bool ReviewEdits::setArcs(const QString &id, const QVariantList &arcs)
{
    if (!m_frame->imports)
        return false;
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.sheet || item.sheet->level != Level::Work)
        return false;
    // What the format refuses is refused here, before a card that could not be sent: a name
    // each, a range that runs forwards, and a saga that is a top-level arc of the same list
    // (the sidecar nests one level and the client draws one).
    QSet<QString> names;
    for (const QVariant &one : arcs) {
        const QString name = one.toMap().value(u"name"_s).toString().trimmed();
        if (name.isEmpty() || names.contains(name))
            return false;
        names.insert(name);
    }
    QJsonArray list;
    for (const QVariant &one : arcs) {
        const QVariantMap arc = one.toMap();
        const QString unit = arc.value(u"unit"_s).toString();
        const QString parent = arc.value(u"parent"_s).toString().trimmed();
        const int from = arc.value(u"from"_s).toInt();
        const int to = arc.value(u"to"_s).toInt();
        if ((unit != u"CHAPTER"_s && unit != u"VOLUME"_s) || from < 0 || to < from
            || (!parent.isEmpty() && !names.contains(parent))
            || parent == arc.value(u"name"_s).toString().trimmed())
            return false;
        QJsonObject object{{u"name"_s, arc.value(u"name"_s).toString().trimmed()},
                           {u"unit"_s, unit}, {u"from"_s, from}, {u"to"_s, to}};
        if (!parent.isEmpty())
            object.insert(u"parent"_s, parent);
        list << object;
    }
    return m_frame->imports->edit(item.card->token, item.sheet->at, u"arcs"_s,
                           list.isEmpty() ? QJsonValue() : QJsonValue(list));
}

namespace {

/// The drop and the place in it an id names, and the sheet when it is a card's.
struct Where {
    const Shape::Drop *drop = nullptr;
    quint64 token = 0;
    QString at;
    Item item;
};

Where whereOf(const Imports *imports, const QString &id)
{
    Where where;
    if (!imports)
        return where;
    if (const auto shelf = shelfOf(id)) {
        where.drop = imports->dropOf(shelf->first);
        where.token = shelf->first;
        where.at = shelf->second;
        return where;
    }
    where.item = itemOf(cardsOf(imports), id);
    if (!where.item.sheet)
        return where;
    where.drop = dropOfCard(imports, *where.item.card);
    where.token = where.item.card->road.drop;
    where.at = inTheDrop(where.item.card->road.within, where.item.sheet->at);
    return where;
}

} // namespace

QVariantList ReviewEdits::roleOptions(const QString &id) const
{
    const Where where = whereOf(m_frame->imports, id);
    if (!where.drop)
        return {};
    return waiting(optionsAt(*where.drop, where.at, where.item.sheet), m_frame->imports,
                   where.token, where.at);
}

bool ReviewEdits::setRole(const QString &id, int role)
{
    using enum Shape::Role;
    if (!m_frame->imports || role < std::to_underlying(Shelf) || role > std::to_underlying(Unread))
        return false;
    const Where where = whereOf(m_frame->imports, id);
    if (!where.drop)
        return false;
    if (Shape::Role(role) == Book && where.item.sheet
        && !bookRefused(*where.item.sheet).isEmpty())
        return false;
    // Copied: the change may forget the card the item points into.
    const quint64 token = where.token;
    const QString at = where.at;
    if (!m_frame->imports->setRole(token, at, Shape::Role(role)))
        return false;
    if (m_frame->refocus(token, at))
        emit m_review->changed();
    return true;
}

bool ReviewEdits::chooseReading(const QString &id, int index)
{
    if (!m_frame->imports)
        return false;
    const Where where = whereOf(m_frame->imports, id);
    if (!where.drop)
        return false;
    const quint64 token = where.token;
    const QString at = where.at;
    if (!m_frame->imports->setReading(token, at, index))
        return false;
    if (m_frame->refocus(token, at))
        emit m_review->changed();
    return true;
}

void ReviewEdits::setLibraryWords(const QVariantMap &words)
{
    if (words == m_frame->libraryWords)
        return;
    m_frame->libraryWords = words;
    emit m_review->changed();
}
