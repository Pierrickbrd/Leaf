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


ReviewTicks::ReviewTicks(Review *review, Review::Frame *frame)
    : QObject(review)
    , m_review(review)
    , m_frame(frame)
{
}

int ReviewTicks::ticked() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    return int(std::ranges::count_if(
        m_frame->ticked, [&cards](const QString &id) { return tickable(itemOf(cards, id)); }));
}

int ReviewTicks::tickState() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const int count = ticked(); count == 0)
        return 0;
    // Under the filter too, as « Tout » ticks: under « À revoir », every line ticked was
    // said to be some of them, for the ready series the filter hides.
    const QList<Item> shown = shownIn(*m_frame);
    const bool all = std::ranges::all_of(shown, [this](const Item &one) {
        return (m_frame->filter != Filter::All && groupOf(one) != m_frame->filter) || !tickable(one)
               || m_frame->ticked.contains(idOf(one));
    });
    return all ? 2 : 1;
}

QString ReviewTicks::tickedLabel() const
{
    return Words::tickedCount(ticked());
}

void ReviewTicks::tick(const QString &id, bool ticked)
{
    // One reading of each card for the whole of this, and not one per series asked about. Held
    // across the `changed` below, which is sound only because no sheet is written here: only
    // `ticked` and `grouped` move, and the readings of the cards stay true.
    const Pass pass;
    if (ticked && !tickable(itemOf(cardsOf(m_frame->imports), id)))
        return;
    const bool moved = ticked ? !m_frame->ticked.contains(id) : m_frame->ticked.contains(id);
    if (ticked)
        m_frame->ticked.insert(id);
    else
        m_frame->ticked.remove(id);
    if (!moved && m_frame->grouped == ticked)
        return;
    m_frame->grouped = ticked || !m_frame->ticked.isEmpty();
    m_frame->outcome.clear();
    emit m_review->changed();
}

void ReviewTicks::tickShown(bool ticked)
{
    // One reading of each card for the whole of this, and not one per series asked about. As
    // in `tick`, no sheet is written here, so the pass may outlive the `changed` it ends on.
    const Pass pass;
    m_frame->untickAll();
    if (ticked) {
        // The lines the list shows, and no other: those of the filter, and of the search.
        for (const Item &one : shownIn(*m_frame)) {
            if ((m_frame->filter == Filter::All || groupOf(one) == m_frame->filter) && tickable(one))
                m_frame->ticked.insert(idOf(one));
        }
        m_frame->grouped = !m_frame->ticked.isEmpty();
    }
    emit m_review->changed();
}

int ReviewTicks::tickRange(const QString &from, const QString &to)
{
    // In the order the list draws its lines, groups and all, which is the order Maj and an
    // arrow walk: in the order of the drop, a range would run across lines nobody passed.
    const QVariantList lines = m_review->rows();
    qsizetype first = -1;
    qsizetype last = -1;
    for (qsizetype at = 0; at < lines.size(); ++at) {
        const QString id = lines.at(at).toMap().value(u"id"_s).toString();
        if (!id.isEmpty() && (id == from || id == to)) {
            first = first < 0 ? at : first;
            last = at;
        }
    }
    int added = 0;
    for (qsizetype at = first; first >= 0 && at <= last; ++at) {
        const QVariantMap line = lines.at(at).toMap();
        const QString id = line.value(u"id"_s).toString();
        if (line.value(u"checkable"_s).toBool() && !m_frame->ticked.contains(id)) {
            m_frame->ticked.insert(id);
            ++added;
        }
    }
    if (added == 0)
        return 0;
    m_frame->grouped = true;
    m_frame->outcome.clear();
    emit m_review->changed();
    return added;
}

namespace {

/// What is applied to series together: what one series shares with the next. A title or a
/// number given to twenty series at once makes twenty series of one name.
const QStringList GroupedKeys{u"readingDirection"_s, u"language"_s, u"status"_s};

/// The languages offered: those the drop already says, in the order met, then the three
/// most read. Every tag there is would be a wall; the three alone left a series in German
/// no way to be ticked into German.
QStringList languagesOf(const QList<const Card *> &cards)
{
    QStringList out;
    for (const Card *card : cards) {
        for (const Sheet &sheet : card->road.sheets) {
            ++spent().vocabulary;
            const Field *field = fieldIn(sheet, u"language"_s);
            if (!field || field->origin == Facts::Origin::Missing)
                continue;
            if (const QString tag = field->value.toString().trimmed();
                !tag.isEmpty() && !out.contains(tag))
                out << tag;
        }
    }
    for (const QString &tag : {u"fr"_s, u"en"_s, u"ja"_s}) {
        if (!out.contains(tag))
            out << tag;
    }
    return out;
}

/// Appends to `edits` what writing `given` into the ticked `series` changes; whether it does.
bool editsOf(const Item &series, const QList<std::pair<QString, QString>> &given,
             QList<Imports::Edit> &edits)
{
    bool changes = false;
    // The series and what it holds that carries the field: its own sheet, or its
    // declared editions, each of which says its own direction.
    for (const Sheet &sheet : series.card->road.sheets) {
        ++spent().grouped;
        if (isFile(sheet.level) || !under(sheet.at, series.sheet->at))
            continue;
        for (const auto &[key, text] : given) {
            const Field *field = fieldIn(sheet, key);
            if (!field)
                continue;
            if (field->origin != Facts::Origin::Guessed && field->value.toString() == text)
                continue;
            edits.append({series.card->token, sheet.at, key, text});
            changes = true;
        }
    }
    return changes;
}

} // namespace

QVariantMap ReviewTicks::grouped() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    const int count = ticked();
    QVariantList fields;
    for (const QString &key : GroupedKeys) {
        QVariantList choices{QVariantMap{{u"value"_s, QVariant()},
                                         {u"label"_s, Words::leaveUnchanged()}}};
        if (key == u"language"_s) {
            for (const QString &tag : languagesOf(cardsOf(m_frame->imports)))
                choices << QVariantMap{{u"value"_s, tag}, {u"label"_s, Words::language(tag)}};
        } else {
            choices << choicesOf(key);
        }
        fields << QVariantMap{{u"key"_s, key},
                              {u"label"_s, Words::fieldLabel(key, Level::Work)},
                              {u"choices"_s, choices}};
    }
    return {{u"title"_s, Words::forTicked(count)},
            {u"aside"_s, Words::groupedActions()},
            {u"fields"_s, fields},
            {u"applyLabel"_s, Words::applyToTicked(count)},
            {u"note"_s, Words::groupedNote()},
            {u"outcome"_s, m_frame->outcome}};
}

int ReviewTicks::applyToTicked(const QVariantMap &values)
{
    if (!m_frame->imports)
        return 0;
    QList<Imports::Edit> edits;
    int changedSeries = 0;
    {
        // One reading of each card for the whole of the weighing, and not one per series asked
        // about — and closed before the edit: `Imports::edit` says `changed` as it writes, and
        // a list or a count read by whoever hears it found this pass still alive and answered
        // from the cards as they were before, the groups the series had left.
        const Pass pass;
        // The values given, as given: a key nobody offers, an empty one or a choice that is
        // none of the offered ones is no value to write.
        QList<std::pair<QString, QString>> given;
        for (const QString &key : GroupedKeys) {
            const QVariant value = values.value(key);
            const QString text = value.isNull() ? QString() : value.toString().trimmed();
            if (text.isEmpty())
                continue;
            if (const QVariantList choices = choicesOf(key);
                !choices.isEmpty() && std::ranges::none_of(choices, [&text](const QVariant &one) {
                    return one.toMap().value(u"value"_s).toString() == text;
                }))
                continue;
            given.append({key, text});
        }
        if (given.isEmpty())
            return 0;

        const QList<const Card *> cards = cardsOf(m_frame->imports);
        int same = 0;
        int refused = 0;
        QStringList ids(m_frame->ticked.cbegin(), m_frame->ticked.cend());
        ids.sort();
        for (const QString &id : std::as_const(ids)) {
            const Item series = itemOf(cards, id);
            if (!tickable(series)) {
                ++refused;
                continue;
            }
            editsOf(series, given, edits) ? ++changedSeries : ++same;
        }
        m_frame->outcome = Words::groupedOutcome(changedSeries, same, refused);
    }
    // One batch: the frame hears of it once, not once per series.
    if (edits.isEmpty() || m_frame->imports->edit(edits) == 0)
        emit m_review->changed();
    return changedSeries;
}
