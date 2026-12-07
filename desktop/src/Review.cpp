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


Review::Cost Review::cost()
{
    return spent();
}

Review *Review::create(QQmlEngine *engine, QJSEngine *)
{
    auto *imports = engine->singletonInstance<Imports *>(qmlTypeId("Leaf", 1, 0, "Imports"));
    if (!imports) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Imports singleton — the checking frame will "
                              "show nothing");
    }
    return new Review(imports);
}

Review::Review(Imports *imports, QObject *parent)
    : QObject(parent)
    , m_view(new ReviewView(this, m_frame.get()))
    , m_ticks(new ReviewTicks(this, m_frame.get()))
    , m_edits(new ReviewEdits(this, m_frame.get()))
{
    m_frame->imports = imports;
    // First, so that whatever answers `changed` after it reads the frame anew — the parts
    // included, which say it after the frame has forgotten what it read.
    connect(this, &Review::changed, this, [this] {
        m_frame->stateCache.reset();
        m_frame->creditsCache.clear();
    });
    connect(this, &Review::changed, m_view, &ReviewView::changed);
    connect(this, &Review::changed, m_ticks, &ReviewTicks::changed);
    // Recomputed on both: `changed` is the queue's, and `dataChanged` is what a card alone
    // emits when one of its values moves without the queue's counts moving with it.
    if (!imports)
        return;
    connect(imports, &Imports::changed, this, [this] {
        // A doubt typed against a card that is gone would never be read again — a card
        // redropped has a new token — and would only grow the table.
        QSet<QString> alive;
        for (const Card &card : m_frame->imports->cards())
            alive.insert(QString::number(card.token));
        m_frame->doubts.removeIf([&alive](const auto &one) {
            return !alive.contains(one.key().section(u'/', 0, 0));
        });
        m_frame->ticked.removeIf(
            [&alive](const QString &id) { return !alive.contains(id.section(u'/', 0, 0)); });
        emit changed();
    });
    // Only the roles the frame reads. A chunk landing says `Sent` (two thousand times for a
    // 7.9 GiB folder), the hash tick `Checking`, the retry countdown `RetryIn` each second,
    // a finished file `Nodes`, the count of a line `Progress`: answered by rebuilding the tree, the list and a composition of
    // every card each time, the frame would have redone all of it per chunk. No roles means
    // every role.
    connect(imports, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
                using enum Imports::Role;
                static const QSet Unread{std::to_underlying(Sent), std::to_underlying(Checking),
                                         std::to_underlying(RetryIn), std::to_underlying(Progress),
                                         std::to_underlying(Nodes)};
                if (roles.isEmpty() || std::ranges::any_of(roles, [](int role) {
                        return !Unread.contains(role);
                    }))
                    emit changed();
            });
}

const Review::Frame::State &Review::Frame::state() const
{
    if (!stateCache) {
        ++spent().proposals;
        const QList<const Card *> cards = cardsOf(imports);
        State now;
        now.foldersProposed = anyProposed(cards, imports, true);
        now.anyProposed = now.foldersProposed || anyProposed(cards, imports, false);
        now.readings = imports ? imports->readings() : 0;
        for (const Card *card : cards) {
            if (!isUniverseCard(*card))
                continue;
            if (const auto orders = ordersOf(card->road.sheets.constFirst()))
                now.orders += int(orders->orders.size());
        }
        stateCache = now;
    }
    return *stateCache;
}

Facts::Composed Review::Frame::composedOf(const Card &card) const
{
    state();
    auto found = stateCache->composed.find(card.token);
    if (found == stateCache->composed.end()) {
        ++spent().composes;
        found = stateCache->composed.insert(card.token,
                                         Facts::compose(card.road.sheets, card.road.tree.sidecars));
    }
    return *found;
}

namespace {

/// The series a file at `path` is credited to: the nearest of `works` above it, or the card's
/// root.
QString ownerOf(const QSet<QString> &works, const QString &path)
{
    for (QString above = parentOf(path);; above = parentOf(above)) {
        if (works.contains(above) || above.isEmpty())
            return above;
    }
}

/// The authors and the artists `volume` credits, folded; each name `met` for the first time
/// joins `all`, as it is spelt there.
std::pair<QSet<QString>, QSet<QString>> creditedBy(const Sheet &volume, QSet<QString> &met,
                                                   QStringList &all)
{
    std::pair<QSet<QString>, QSet<QString>> said;
    for (const QString &which : {u"authors"_s, u"artists"_s}) {
        QSet<QString> &into = which == u"authors"_s ? said.first : said.second;
        for (const QString &name : Facts::creditedWith(volume, which)) {
            const QString folded = Fold::searchKey(name);
            into.insert(folded);
            if (!met.contains(folded)) {
                met.insert(folded);
                all << name;
            }
        }
    }
    return said;
}

} // namespace

Review::Frame::Credits Review::Frame::creditsOf(quint64 token, const QString &at) const
{
    const QString key = QString::number(token) + u'/' + at;
    if (const auto found = creditsCache.constFind(key); found != creditsCache.cend())
        return *found;
    Credits credits;
    const QList<const Card *> cards = cardsOf(imports);
    const auto card = std::ranges::find(cards, token, &Card::token);
    const Sheet *series = nullptr;
    if (card != cards.cend()) {
        const auto found = std::ranges::find((*card)->road.sheets, at, &Sheet::at);
        if (found != (*card)->road.sheets.cend() && found->level == Level::Work)
            series = std::to_address(found);
    }
    if (!series
        || (series->credits.credited.authors.isEmpty()
            && series->credits.credited.artists.isEmpty()))
        return *creditsCache.insert(key, credits);
    // `Facts::weighCredits`' rules: a volume or a chapter that is read, credited to the
    // nearest series above it.
    QSet<QString> works;
    for (const Sheet &one : (*card)->road.sheets) {
        if (one.level == Level::Work)
            works.insert(one.at);
    }
    QList<const Sheet *> volumes;
    for (const Sheet &one : (*card)->road.sheets) {
        ++spent().credits;
        if ((one.level == Level::Volume || one.level == Level::Chapter)
            && one.role != Shape::Role::Unread && ownerOf(works, one.at) == at)
            volumes << &one;
    }
    // In the server's order, so that a person named two ways keeps the spelling it keeps.
    std::ranges::stable_sort(volumes, [&at](const Sheet *one, const Sheet *other) {
        return Facts::readBefore(at, one->at, other->at);
    });
    QSet<QString> met;
    std::optional<std::pair<QSet<QString>, QSet<QString>>> first;
    for (const Sheet *volume : std::as_const(volumes)) {
        ++credits.volumes;
        const std::pair<QSet<QString>, QSet<QString>> said = creditedBy(*volume, met, credits.all);
        if (!first)
            first = said;
        else if (*first != said)
            credits.alike = false;
    }
    return *creditsCache.insert(key, credits);
}

std::optional<Review::Frame::Credits> Review::Frame::creditsShown() const
{
    const Item item = itemOf(cardsOf(imports), node);
    if (!item.sheet || item.sheet->level != Level::Work)
        return std::nullopt;
    Credits credits = creditsOf(item.card->token, item.sheet->at);
    if (credits.all.isEmpty() || credits.alike)
        return std::nullopt;
    return credits;
}

const Card *Review::Frame::aimed() const
{
    const QList<const Card *> cards = cardsOf(imports);
    return cards.size() == 1 && cards.constFirst()->road.target ? cards.constFirst() : nullptr;
}

void Review::Frame::untickAll()
{
    ticked.clear();
    grouped = false;
    outcome.clear();
}

bool Review::Frame::refocus(quint64 drop, const QString &at)
{
    // A shelf turned universe abandons its cards and reads a new one, under a new token: the
    // node and the sheet that showed them would show nothing at all.
    const bool focusGone = !resolves(imports, focus);
    const bool nodeGone = !resolves(imports, node);
    if (!focusGone && !nodeGone)
        return false;
    if (focusGone)
        focus = idAt(imports, drop, at);
    if (nodeGone) {
        const Item item = itemOf(cardsOf(imports), focus);
        node = shelfOf(focus) || inTheRail(item) ? focus : WholeNode;
    }
    return true;
}
