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
using namespace ReviewInternals;




ReviewView::ReviewView(Review *review, Review::Frame *frame)
    : QObject(review)
    , m_review(review)
    , m_frame(frame)
{
}

QString Review::title() const
{
    const Card *card = m_frame->aimed();
    return card ? Aimed::title(*card) : QString();
}

QString Review::subtitle() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const Card *card = m_frame->aimed())
        return Aimed::subtitle(*card);
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    if (cards.isEmpty())
        return {};
    int universes = 0;
    int series = 0;
    int files = 0;
    int atRoot = 0;
    QSet<quint64> drops;
    for (const Card *card : cards) {
        universes += isUniverseCard(*card) ? 1 : 0;
        series += int(seriesOf(*card).size());
        files += int(card->road.tree.files.size());
        atRoot += int(rootArchivesOf(*card).size());
        // A card of no drop is a folder of its own.
        drops.insert(card->road.drop != 0 ? card->road.drop : ~card->token);
    }
    const Words::Source source = sourceOf(cards);
    const QString summary = [&] {
        // While a folder's role is a guess, its universes and series are guesses too: the
        // line counts what was dropped, and leaves the rest to the tree.
        if (m_frame->state().foldersProposed)
            return Words::dropSummary(int(drops.size()), files, source);
        if (atRoot > 0)
            return Words::rootSummary(universes, series, atRoot);
        if (m_frame->state().orders > 0)
            return Words::ordersSummary(universes, series, m_frame->state().orders);
        return Words::apportSummary(universes, series, files, source);
    }();
    // Opened while fifty folders are walked, the frame says how far the walk has come; once
    // it is over, the count would answer a question nobody asks any more.
    if (const int toRead = m_frame->imports->foldersToRead(); toRead > 0) {
        const int read = m_frame->imports->foldersRead();
        return Words::whileRead(summary, read, read + toRead);
    }
    return summary;
}

namespace {

/// A node of the tree. `level` is the sign of the node's level, or -1 for what is no level of
/// the model: the whole drop, « Sans univers », a shelf.
struct RailNode {
    QString id;
    int level = -1;
    QString name;
    int depth = 0;
    qsizetype count = 0;
    bool expandable = false;
};

/// One line of the tree. `changeable`: whether another role can be chosen there, asked here
/// once per line rather than by each chip of the screen on every rebuild of the tree.
QVariantMap railLine(const RailNode &node, bool expanded, bool selected, const RoleSaid &role,
                     const RoleChange &change)
{
    return QVariantMap{{u"id"_s, node.id},
                       {u"level"_s, node.level},
                       {u"name"_s, node.name},
                       {u"depth"_s, node.depth},
                       {u"count"_s, int(node.count)},
                       // A folder of the drop that no file declares anything of — « Webtoon » —
                       // says so beside its count, so that it is not taken for a universe.
                       {u"countSaid"_s, node.id.startsWith(ShelfIds) ? Words::folderCount(int(node.count))
                                                                      : QString::number(node.count)},
                       {u"expandable"_s, node.expandable},
                       {u"expanded"_s, expanded},
                       {u"selected"_s, selected},
                       {u"role"_s, role.role},
                       {u"roleLabel"_s, role.label},
                       {u"roleTone"_s, std::to_underlying(role.tone)},
                       {u"changeable"_s, change.changeable},
                       {u"rolesGreyed"_s, change.greyed},
                       {u"roleSpoken"_s, role.label.isEmpty()
                                             ? QString()
                                             : Words::roleSpoken(node.name, role.label)},
                       // Drawn in the alert's tokens, as its chip: the scan will not read it.
                       {u"unread"_s, role.role == std::to_underlying(Shape::Role::Unread)}};
}

/// What the chip of a card's node says of its roles.
RoleChange changeAt(const Imports *imports, const Item &item)
{
    const Shape::Drop *drop = dropOfCard(imports, *item.card);
    if (!drop)
        return {};
    // Any role chosen inside a card changes that card: one that cannot be corrected
    // now takes none, which its menu says role by role (`waiting`) — and its chip
    // says the same, tried only then, since every other card takes them all.
    const QString at = inTheDrop(item.card->road.within, item.sheet->at);
    const QVariantList options = optionsAt(*drop, at, item.sheet);
    return changeOf(Carrier::correctable(*item.card)
                        ? options
                        : waiting(options, imports, item.card->road.drop, at));
}

/// The drops whose cards hang under a shelf, in the order of their cards.
QList<quint64> shelvedDrops(const Imports *imports, const QList<const Card *> &cards)
{
    QList<quint64> drops;
    for (const Card *card : cards) {
        if (shelved(imports, *card) && !drops.contains(shelfDropOf(*card)))
            drops << shelfDropOf(*card);
    }
    return drops;
}

/// The cards of the drop `token` that sit under a shelf of it, by their place in it.
QHash<QString, const Card *> cardsWithin(const QList<const Card *> &cards, quint64 token)
{
    QHash<QString, const Card *> byWithin;
    for (const Card *card : cards) {
        if (shelfDropOf(*card) == token && !card->road.within.isEmpty())
            byWithin.insert(card->road.within, card);
    }
    return byWithin;
}

/// Each card's series counted once, up its shelves: each shelf walking every card of the
/// drop was a hundred shelves reading a thousand cards a hundred times.
QHash<QString, int> seriesUnderShelves(const QHash<QString, const Card *> &byWithin)
{
    QHash<QString, int> seriesUnder;
    for (auto it = byWithin.cbegin(); it != byWithin.cend(); ++it) {
        const auto series = int(seriesOf(**it).size());
        for (QString at = parentOf(it.key());; at = parentOf(at)) {
            ++spent().looks;
            seriesUnder[at] += series;
            if (at.isEmpty())
                break;
        }
    }
    return seriesUnder;
}

/// The shelves of one drop, as the tree draws them.
struct Shelves {
    quint64 token = 0;
    const Shape::Drop *drop = nullptr;
    QSet<QString> at;
    QHash<QString, const Card *> byWithin;
    QHash<QString, int> seriesUnder;
    /// Whether a role can wait at all: with every card of the drop correctable, none does,
    /// and no shelf asks `roleWaits` of each of its roles.
    bool settled = false;
};

/// The tree as `Review::rail` draws it, line by line.
class Rail
{
public:
    Rail(const Imports *imports, const QSet<QString> &folded, const QString &node)
        : m_imports(imports)
        , m_folded(folded)
        , m_node(node)
    {
    }

    const QVariantList &lines() const { return m_out; }

    bool unfolded(const QString &id) const { return !m_folded.contains(id); }

    void line(const RailNode &node, const RoleSaid &role, const RoleChange &change = {})
    {
        m_out << railLine(node, node.expandable && !m_folded.contains(node.id), node.id == m_node,
                        role, change);
    }

    void addSeries(const Item &series, int depth)
    {
        const QList<Item> editions = editionsOf(series);
        addItem(series, depth, filesOf(series).size(), !editions.isEmpty());
        if (!unfolded(idOf(series)))
            return;
        for (const Item &edition : editions)
            addItem(edition, depth + 1, filesOf(edition).size(), false);
    }

    /// Its archives at its root first, as its list puts them: they are what it asks about.
    void addUniverse(const Card *card, int depth)
    {
        const Item universe{card, &card->road.sheets.constFirst()};
        const QList<Item> series = seriesOf(*card);
        const QList<Item> atRoot = rootArchivesOf(*card);
        addItem(universe, depth, series.size(), !series.isEmpty() || !atRoot.isEmpty());
        if (!unfolded(idOf(universe)))
            return;
        for (const Item &one : atRoot)
            addItem(one, depth + 1, 0, false);
        for (const Item &one : series)
            addSeries(one, depth + 1);
    }

    /// A card dropped inside a shelf hangs under it, in the order of the folders on disk,
    /// rather than under « Sans univers »: the shelf is where its role is read from.
    void addShelves(const QList<const Card *> &cards, quint64 token)
    {
        Shelves shelves{token, m_imports->dropOf(token), shelvesOf(cards, token),
                        cardsWithin(cards, token), {}, false};
        shelves.seriesUnder = seriesUnderShelves(shelves.byWithin);
        shelves.settled = std::ranges::all_of(m_imports->cards(), [token](const Card &one) {
            return !one.folder || one.road.drop != token || Carrier::correctable(one);
        });
        addShelf(shelves, shelves.drop->whole, 1);
    }

private:
    void addItem(const Item &item, int depth, qsizetype count, bool expandable)
    {
        line({idOf(item), std::to_underlying(item.sheet->level), nameOf(*item.sheet), depth, count,
              expandable},
             roleOfSheet(m_imports, *item.card, *item.sheet), changeAt(m_imports, item));
    }

    void addCard(const Card *card, int depth)
    {
        if (isUniverseCard(*card))
            addUniverse(card, depth);
        else
            addSeries(Item{card, &card->road.sheets.constFirst()}, depth);
    }

    void addShelf(const Shelves &shelves, const Manifest::Node &folder, int depth)
    {
        const QString id = shelfIdOf(shelves.token, folder.at);
        const QVariantList options = optionsAt(*shelves.drop, folder.at, nullptr);
        line({id, -1, folder.name, depth, shelves.seriesUnder.value(folder.at), true},
             roleOfShelf(*shelves.drop, folder.at),
             changeOf(shelves.settled ? options
                                      : waiting(options, m_imports, shelves.token, folder.at)));
        if (!unfolded(id))
            return;
        for (const Manifest::Node &child : folder.children) {
            if (const Card *card = shelves.byWithin.value(child.at))
                addCard(card, depth + 1);
            else if (shelves.at.contains(child.at))
                addShelf(shelves, child, depth + 1);
        }
    }

    const Imports *m_imports;
    QSet<QString> m_folded;
    QString m_node;
    QVariantList m_out;
};

} // namespace

QVariantList Review::rail() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const Card *card = m_frame->aimed())
        return Aimed::rail(*card);
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    if (cards.isEmpty())
        return {};
    Rail tree(m_frame->imports, m_frame->folded, m_frame->node);

    int allSeries = 0;
    for (const Card *card : cards)
        allSeries += int(seriesOf(*card).size());
    tree.line({WholeNode, -1, Words::wholeApport(), 0, allSeries, true}, {});
    if (!tree.unfolded(WholeNode))
        return tree.lines();

    for (const quint64 token : shelvedDrops(m_frame->imports, cards))
        tree.addShelves(cards, token);

    QList<const Card *> loose;
    for (const Card *card : cards) {
        if (shelved(m_frame->imports, *card))
            continue;
        if (isUniverseCard(*card))
            tree.addUniverse(card, 1);
        else
            loose << card;
    }
    if (loose.isEmpty())
        return tree.lines();
    tree.line({Loose, -1, Words::withoutUniverse(), 1, loose.size(), true}, {});
    if (!tree.unfolded(Loose))
        return tree.lines();
    for (const Card *card : loose)
        tree.addSeries(Item{card, &card->road.sheets.constFirst()}, 2);
    return tree.lines();
}

namespace {

/// One line of the list, for `item` in `group`: `credits` when the series shown credits its
/// volumes apart, `checked` and `selected` as the frame has them.
QVariantMap listLine(const Imports *imports, const Item &item, Filter group, Weights &weights,
                     bool credits, bool checked, bool selected)
{
    auto [chip, said] = chipOf(*item.sheet);
    auto origin = std::to_underlying(said);
    QString detail;
    // A detail that says a file will not be read is said in the alert's ink: in the
    // quiet one of every other line, nothing told it from a size.
    bool alarming = false;
    const RoleSaid role = roleOfSheet(imports, *item.card, *item.sheet);
    if (item.card->stage == Card::Stage::Failed) {
        // Its values go nowhere: what the line says is why the card stays.
        chip = Words::failedChip();
        origin = std::to_underlying(Review::Origin::Missing);
        detail = item.card->trouble;
        alarming = true;
    } else if (item.sheet->role == Shape::Role::Unread) {
        // Its values are questions about a file the library will never show: what it is
        // asked is its role, and the line says so instead.
        chip = Words::role(Shape::Role::Unread);
        origin = std::to_underlying(Review::Origin::Missing);
        detail = Words::noRoleNotRead();
        alarming = true;
    } else if (item.sheet->at.isEmpty() && !isFile(item.sheet->level)
               && asksItsReading(role)) {
        chip = Words::readingChip(item.sheet->role,
                                  role.asked.value_or(Shape::Confidence::Certain),
                                  role.nameMissing);
        origin = std::to_underlying(role.tone);
        detail = heldBy(*item.card);
    } else if (const Api::Resemblance *like = resemblanceAt(*item.card, item.sheet->at)) {
        // A look-alike of a series held: asked about before anything is created.
        chip = Words::seriesExistsChip();
        origin = std::to_underlying(Review::Origin::Missing);
        detail = Words::alreadyInLibrary(like->name);
        alarming = true;
    } else if (item.sheet->level == Level::Work && !editionsOf(item).isEmpty()) {
        // How many editions the series has before how many volumes: 76 volumes read as one
        // long edition when they are two.
        detail = Words::seriesHolds(editionsOf(item).size(), filesOf(item).size(), weights.of(item),
                                    entriesOfFiles(filesOf(item)));
    } else if (const QStringList authors = wordsOf(fieldIn(*item.sheet, u"authors"_s)),
               artists = wordsOf(fieldIn(*item.sheet, u"artists"_s));
               credits && isFile(item.sheet->level)
               && (!authors.isEmpty() || !artists.isEmpty())) {
        detail = Words::creditsLine(authors, artists);
    } else {
        detail = isFile(item.sheet->level)
            ? Words::fileDetail(item.sheet->name, weights.of(item))
            : Words::nodeHolds(filesOf(item).size(), weights.of(item),
                               entriesOfFiles(filesOf(item)));
    }
    return QVariantMap{{u"header"_s, false},
                       {u"id"_s, idOf(item)},
                       {u"name"_s, nameOf(*item.sheet)},
                       {u"detail"_s, detail},
                       {u"alarming"_s, alarming},
                       {u"chip"_s, chip},
                       {u"origin"_s, origin},
                       {u"group"_s, std::to_underlying(group)},
                       // A volume with a number that can be corrected is dragged to a place:
                       // its number follows.
                       {u"draggable"_s,
                        isFile(item.sheet->level) && Carrier::correctable(*item.card)
                            && item.sheet->trouble.isEmpty()
                            && [&] {
                                   const Field *n = fieldIn(*item.sheet, u"number"_s);
                                   return n && n->origin != Facts::Origin::Missing
                                          && n->value.isDouble();
                               }()},
                       // A card refused is taken away, never ticked to go.
                       {u"checkable"_s, tickable(item)},
                       {u"checked"_s, checked},
                       // The line whose sheet is shown, lit as the tree's node is.
                       {u"selected"_s, selected}};
}

/// The lines of `items` that fall in `group`, but a universe's archives at its root, which
/// stand in a group of their own.
QList<Item> inGroupOf(const QList<Item> &items, const QList<Filter> &groups, Filter group)
{
    QList<Item> inGroup;
    for (qsizetype at = 0; at < items.size(); ++at) {
        if (groups.at(at) == group && !atAUniverseRoot(items.at(at)))
            inGroup << items.at(at);
    }
    return inGroup;
}

/// The header over the `inGroup` lines of `group`, under the filter `filter`.
QVariantMap groupHeader(Filter group, const QList<Item> &inGroup, Filter filter,
                        bool showIdentical, Weights &weights)
{
    const auto which = Words::Reviewed(std::to_underlying(group));
    QVariantMap header{{u"header"_s, true}, {u"group"_s, std::to_underlying(group)}};
    if (group == Filter::Identical) {
        qint64 spared = 0;
        for (const Item &item : inGroup)
            spared += weights.of(item);
        header.insert(u"text"_s, Words::identicalGroup(int(inGroup.size()), spared));
        QString action;
        if (filter != Filter::Identical)
            action = showIdentical ? Words::hideIt() : Words::showIt();
        header.insert(u"action"_s, action);
    } else {
        header.insert(u"text"_s, Words::reviewGroup(which, int(inGroup.size())));
        header.insert(u"action"_s, QString());
    }
    return header;
}

/// A file's number, as the list sorts its volumes by; nothing for a container, or a file
/// without one.
std::optional<double> volumeNumberOf(const Item &item)
{
    if (!isFile(item.sheet->level))
        return std::nullopt;
    const Field *field = fieldIn(*item.sheet, u"number"_s);
    if (!field || field->origin == Facts::Origin::Missing || !field->value.isDouble())
        return std::nullopt;
    return field->value.toDouble();
}

/// Volumes are read in the order of their numbers: renumbered by a drag, they must stand
/// where the drag put them, and not where their files happen to sort. A file with no number
/// keeps its place after those that have one.
void sortByNumber(QList<Item> &items)
{
    std::ranges::stable_sort(items, [](const Item &one, const Item &other) {
        const auto first = volumeNumberOf(one);
        const auto second = volumeNumberOf(other);
        return first && second ? *first < *second : first.has_value() && !second.has_value();
    });
}

} // namespace

QVariantList Review::rows() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const Card *card = m_frame->aimed())
        return Aimed::rows(*card, std::to_underlying(m_frame->filter), m_frame->showIdentical,
                           m_frame->focus, m_frame->searchKey);
    ++spent().rows;
    const QList<Item> items = shownIn(*m_frame);
    QList<Filter> groups;
    groups.reserve(items.size());
    for (const Item &item : items)
        groups << groupOf(item);
    Weights weights;
    QVariantList out;
    // A series whose volumes are credited apart shows each volume's credits on its line:
    // the one place where « Auteur F drew only volume 4 » can be read without opening nine
    // sheets.
    const bool credits = m_frame->creditsShown().has_value();

    const auto lineOf = [&](const Item &item, Filter group) {
        return listLine(m_frame->imports, item, group, weights, credits,
                        m_frame->ticked.contains(idOf(item)), idOf(item) == m_frame->focus);
    };

    // A universe's archives at its root come first, in a group of their own: what the scan
    // makes of each is a question of its own, and folded among the series it was the line
    // nobody reached. Counted in the filters like any other line, and kept to the filter.
    QList<qsizetype> atRoot;
    for (qsizetype at = 0; at < items.size(); ++at) {
        if (atAUniverseRoot(items.at(at))
            && (m_frame->filter == Filter::All || m_frame->filter == groups.at(at)))
            atRoot << at;
    }
    if (!atRoot.isEmpty()) {
        // No group of the four: -1, as the tree's nodes that are no level.
        out << QVariantMap{{u"header"_s, true},
                           {u"group"_s, -1},
                           {u"text"_s, Words::atTheRoot(int(atRoot.size()))},
                           {u"action"_s, QString()}};
        for (const qsizetype at : std::as_const(atRoot))
            out << lineOf(items.at(at), groups.at(at));
    }

    // A universe lists its series once each, grouped by what is to be done about them like
    // any other list: grouped by tag, a series carrying five tags stood in the list five times,
    // each a line of the same series.
    for (const Filter group : {Filter::ToReview, Filter::Ready, Filter::Identical}) {
        if (m_frame->filter != Filter::All && m_frame->filter != group)
            continue;
        QList<Item> inGroup = inGroupOf(items, groups, group);
        if (inGroup.isEmpty())
            continue;
        // Folded unless asked for, or unless the filter asks for nothing else: « Identiques »
        // chosen and answered by one folded line would be a filter that shows nothing.
        const bool shown = group != Filter::Identical || m_frame->showIdentical
                           || m_frame->filter == Filter::Identical;
        out << groupHeader(group, inGroup, m_frame->filter, m_frame->showIdentical, weights);
        if (!shown)
            continue;
        sortByNumber(inGroup);
        for (const Item &item : inGroup)
            out << lineOf(item, group);
    }
    return out;
}

QVariantList Review::counts() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const Card *card = m_frame->aimed())
        return Aimed::counts(*card, std::to_underlying(m_frame->filter));
    using enum Filter;
    const QList<Item> items = shownIn(*m_frame);
    QVariantList out;
    for (const Filter which : {All, ToReview, Ready, Identical}) {
        const qsizetype count = which == All
            ? items.size()
            : std::ranges::count_if(items,
                                    [which](const Item &item) { return groupOf(item) == which; });
        out << QVariantMap{{u"label"_s, Words::reviewFilter(Words::Reviewed(std::to_underlying(which)))},
                           {u"count"_s, int(count)},
                           {u"lit"_s, which == m_frame->filter}};
    }
    return out;
}

void ReviewView::setSearch(const QString &text)
{
    m_frame->search = text;
    const QString key = Fold::searchKey(text);
    if (key == m_frame->searchKey)
        return;
    m_frame->searchKey = key;
    m_frame->untickAll();
    emit m_review->changed();
}

void ReviewView::setFilter(int filter)
{
    const auto chosen = Filter(std::clamp(filter, std::to_underlying(Filter::All),
                                          std::to_underlying(Filter::Identical)));
    if (chosen == m_frame->filter)
        return;
    m_frame->filter = chosen;
    // What a value is applied to is what is seen ticked: lines ticked under another filter
    // would be written out of sight.
    m_frame->untickAll();
    emit m_review->changed();
}

QString Review::listTitle() const
{
    if (const Card *card = m_frame->aimed())
        return Aimed::listTitle(*card);
    if (m_frame->node == WholeNode)
        return Words::wholeApport();
    if (m_frame->node == Loose)
        return Words::withoutUniverse();
    if (const auto shelf = shelfOf(m_frame->node)) {
        const Shape::Drop *drop =
            m_frame->imports ? m_frame->imports->dropOf(shelf->first) : nullptr;
        const Manifest::Node *folder = drop ? nodeIn(drop->whole, shelf->second) : nullptr;
        return folder ? Words::insideOf(folder->name) : QString();
    }
    const Item item = itemOf(cardsOf(m_frame->imports), m_frame->node);
    if (!item.sheet)
        return {};
    if (item.sheet->level == Level::Universe)
        return Words::seriesOfTheUniverse();
    if (m_frame->creditsShown())
        return Words::volumesCredited(nameOf(*item.sheet));
    return Words::volumesOf(nameOf(*item.sheet), entriesOfFiles(filesOf(item)));
}

QString Review::railTitle() const
{
    if (m_frame->aimed())
        return Words::aimedRail();
    return m_frame->state().anyProposed ? Words::proposedApport() : Words::apport();
}

QString Review::railHint() const
{
    if (m_frame->aimed())
        return {};
    return m_frame->state().anyProposed ? Words::roleHint() : QString();
}

QVariantList Review::editionRows() const
{
    const Card *card = m_frame->aimed();
    return card ? Aimed::editionRows(*card) : QVariantList();
}

QString Review::editionNameHelp() const
{
    return Words::editionNameHelp();
}

QString Review::railNote() const
{
    if (const Card *card = m_frame->aimed())
        return Aimed::railNote(*card);
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    if (cards.isEmpty())
        return {};
    // An archive at a universe's root that is not said a book is the one thing there the
    // scan would leave unread, and the rule is said once beside the filters.
    for (const Card *card : cards) {
        for (const Item &one : rootArchivesOf(*card)) {
            if (one.sheet->roleOrigin != Shape::Origin::Said)
                return Words::onlyABookAtTheRoot();
        }
    }
    if (sourceOf(cards) == Words::Source::Nothing && m_frame->state().foldersProposed)
        return Words::nothingSaid();
    int converted = 0;
    bool allSaid = true;
    for (const Card *card : cards) {
        const Facts::Composed composed = m_frame->composedOf(*card);
        for (auto it = composed.rewrites.cbegin(); it != composed.rewrites.cend(); ++it) {
            if (!held(*card, it.key()) && it.value().remove.contains(ComicInfoXml))
                ++converted;
        }
        allSaid = allSaid && std::ranges::none_of(card->road.sheets, [](const Sheet &sheet) {
            return Facts::needsReview(sheet)
                   || std::ranges::any_of(sheet.fields, [](const Field &field) {
                          return field.origin == Facts::Origin::Taken
                                 || field.origin == Facts::Origin::Guessed;
                      });
        });
    }
    if (converted > 0)
        return Words::comicInfoConverted(converted);
    return allSaid ? Words::everythingSaid() : QString();
}

QString Review::note() const
{
    if (const Card *card = m_frame->aimed())
        return Aimed::note(*card);
    // Over cards rather than one series, what its identical lines spare: folded in their
    // group, fifteen series the library already holds said nothing of their weight.
    if (m_frame->node == WholeNode || m_frame->node == Loose || shelfOf(m_frame->node)) {
        int identical = 0;
        qint64 bytes = 0;
        Weights weights;
        const QList<const Card *> cards = cardsOf(m_frame->imports);
        for (const Item &item : contentOf(cards, m_frame->node, m_frame->imports)) {
            if (groupOf(item) != Filter::Identical)
                continue;
            ++identical;
            bytes += weights.of(item);
        }
        return identical > 0 ? Words::identicalSpared(identical, bytes) : QString();
    }
    const Item item = itemOf(cardsOf(m_frame->imports), m_frame->node);
    if (!item.sheet || item.sheet->level == Level::Universe)
        return {};
    const QList<Item> files = filesOf(item);
    const qsizetype there = std::ranges::count_if(files, [](const Item &one) {
        return held(*one.card, one.sheet->at);
    });
    if (there == 0)
        return {};
    return Words::alreadyHeld(nameOf(*item.sheet), int(there), int(files.size()));
}

namespace {

/// `sheet` with what a sheet holds of the shape. A folder read two ways is first of all
/// that: its values are the reading's, and saying where they came from before which reading
/// holds answered the second question first.
QVariantMap withShape(const QVariantMap &shape, QVariantMap sheet)
{
    if (const qsizetype readings = shape.value(u"readings"_s).toList().size(); readings >= 2)
        sheet.insert(u"subtitle"_s, Words::readingsPossible(int(readings)));
    sheet.insert(shape);
    return sheet;
}

/// The sheet of the shelf `shelf` names, `id`: its readings, and nothing to type.
QVariantMap shelfSheet(const Imports *imports, const std::pair<quint64, QString> &shelf,
                       QVariantMap shape, const QString &id)
{
    const Shape::Drop *drop = imports ? imports->dropOf(shelf.first) : nullptr;
    const Manifest::Node *folder = drop ? nodeIn(drop->whole, shelf.second) : nullptr;
    if (!folder)
        return {};
    readingsInto(shape, *drop, shelf.second, false);
    return withShape(shape, {{u"id"_s, id},
                             {u"title"_s, folder->name},
                             {u"subtitle"_s, QString()},
                             {u"editable"_s, false},
                             {u"fields"_s, QVariantList{}},
                             {u"notes"_s, QVariantList{}}});
}

/// Whether the sheet shows no box for `field`.
bool hasNoBox(const Sheet &sheet, const Field &field)
{
    // The orders are a list of their own (`orders`), not a box to type JSON into. As the orders,
    // a list of ranges (`arcs`) is edited in a window of its own, not typed.
    if (field.key == u"orders"_s || field.key == u"defaultOrder"_s || field.key == u"arcs"_s)
        return true;
    // Hidden, not greyed, on a webtoon: « Verticale » is a direction for reading a BD or a
    // manga vertically, and a webtoon has none — its reader is vertical by itself. What the
    // file says is left as it is, and nothing is put in it: a field nobody is shown is
    // neither filled in nor emptied, and it is no longer asked for (`Facts::lacks`).
    return sheet.webtoon && field.key == u"readingDirection"_s;
}

/// One box of a sheet, without the words a list offers. `typed` is what could not be read.
QVariantMap boxOf(const Sheet &sheet, const Field &field, bool writable, const QString &typed)
{
    const bool missing = field.origin == Facts::Origin::Missing;
    const InheritedValue inherited = inheritedOf(sheet, field);
    // An empty box with a value given from elsewhere shows that value, greyed, where it
    // said « Non renseigné »: the series' default form of a chapter's name was computed
    // and never drawn. A list draws its own (`inheritedWords`).
    const bool given = missing && inherited.held && !isListKey(field.key);
    QVariantMap shown{{u"key"_s, field.key},
                      {u"label"_s, Words::fieldLabel(field.key, sheet.level, entriesHeld(sheet))},
                      {u"text"_s, missing ? QString() : textOf(field)},
                      // Whether it is red, and nothing of where it was read: a field
                      // shows what it holds.
                      {u"lacking"_s, Facts::lacks(sheet, field)},
                      {u"placeholder"_s, given ? inherited.text : Words::notFilledIn()},
                      {u"choices"_s, choicesOf(field.key)},
                      // Per field: a box that takes keystrokes `edit` then drops would
                      // be worse than one that says it cannot be typed into.
                      {u"editable"_s, writable && field.key != u"chapters"_s},
                      {u"doubt"_s, typed.isEmpty() ? field.doubt : typed}};
    shown.insert(u"kind"_s, kindOf(field.key));
    shown.insert(u"required"_s, field.weight == Facts::Weight::Required);
    shown.insert(u"inherited"_s, inherited.held);
    shown.insert(u"inheritedText"_s, inherited.text);
    shown.insert(u"inheritedWords"_s, inherited.words);
    shown.insert(u"hint"_s, hintOf(sheet, field));
    if (field.key == u"chapters"_s) {
        shown.insert(u"lines"_s, missing ? QVariantList() : chapterLines(field));
        shown.insert(u"text"_s, QString());
    }
    return shown;
}

/// The boxes of the sheet `id`, as the screen draws them. `doubts` is what could not be
/// read, by `id + '\n' + key`; `library` the names the library holds.
QVariantList fieldsOf(const Sheet &sheet, bool writable, const QHash<QString, QString> &doubts,
                      const QString &id, const QList<const Card *> &cards,
                      const QVariantMap &library)
{
    QVariantList fields;
    QHash<QString, QStringList> offered;
    for (const Field &field : sheet.fields) {
        if (hasNoBox(sheet, field))
            continue;
        QVariantMap shown = boxOf(sheet, field, writable, doubts.value(id + u'\n' + field.key));
        if (isListKey(field.key)) {
            shown.insert(u"words"_s, wordsOf(&field));
            // Authors and artists offer the same words — whoever writes may draw — so the
            // queue is walked once for the two, and not once for each.
            const QString shared = wordKeysOf(field.key).join(u',');
            if (!offered.contains(shared))
                offered.insert(shared, vocabularyOf(cards, field.key, library));
            shown.insert(u"vocabulary"_s, offered.value(shared));
        }
        fields << shown;
    }
    return fields;
}

/// What a series says of `all` the people its volumes credit.
QVariantMap creditsSaid(const Sheet &sheet, const QStringList &all)
{
    const Field *authors = fieldIn(sheet, u"authors"_s);
    const bool written = authors && authors->origin != Facts::Origin::Missing;
    return QVariantMap{{u"computed"_s, Words::creditsListed(all)},
                       {u"all"_s, all},
                       {u"count"_s, int(all.size())},
                       {u"written"_s, written},
                       {u"writtenText"_s, written ? textOf(*authors) : QString()}};
}

/// The chapters a volume lists, as its window edits them, and the arcs of its series that
/// cross them. Nothing for any other sheet.
void chaptersInto(QVariantMap &shape, const Item &item, bool writable)
{
    const Sheet &sheet = *item.sheet;
    const Field *held = fieldIn(sheet, u"chapters"_s);
    if (!held || sheet.level != Level::Volume)
        return;
    QVariantList lines;
    const QJsonArray all = held->origin == Facts::Origin::Missing ? QJsonArray()
                                                                  : held->value.toArray();
    for (int at = 0; at < all.size(); ++at) {
        const QJsonObject chapter = all.at(at).toObject();
        lines << QVariantMap{{u"number"_s, chapter.value(u"number"_s).isDouble()
                                               ? Words::number(chapter.value(u"number"_s).toDouble())
                                               : QString()},
                             {u"title"_s, chapter.value(u"title"_s).toString()},
                             {u"page"_s, chapter.value(u"startPage"_s).isDouble()
                                             ? QString::number(chapter.value(u"startPage"_s).toInt())
                                             : QString()},
                             {u"source"_s, at}};
    }
    shape.insert(u"chaptersHeld"_s, lines);
    shape.insert(u"chaptersEditable"_s, writable);
    shape.insert(u"chaptersPages"_s, sheet.contents.pages);
    const auto work = std::ranges::find_if(item.card->road.sheets, [&](const Sheet &one) {
        return one.level == Level::Work && isVolumeOf(one, sheet);
    });
    if (work != item.card->road.sheets.end()) {
        shape.insert(u"chaptersArcs"_s, arcsCrossing(*work, item.card->road.sheets, sheet));
        shape.insert(u"chaptersWork"_s, QString::number(item.card->token) + u'/' + work->at);
    }
}

/// The arcs a series holds, each with where it falls in every edition. Nothing for any
/// other sheet.
void arcsInto(QVariantMap &shape, const Item &item, bool writable)
{
    const Sheet &sheet = *item.sheet;
    if (sheet.level != Level::Work)
        return;
    const QVariantList editions = arcsEditions(sheet, item.card->road.sheets);
    shape.insert(u"arcsEditions"_s, editions);
    QVariantList arcs;
    if (const Field *held = fieldIn(sheet, u"arcs"_s); held && held->origin != Facts::Origin::Missing) {
        for (const QJsonValue &one : held->value.toArray()) {
            const QJsonObject arc = one.toObject();
            QVariantMap said{{u"name"_s, arc.value(u"name"_s).toString()},
                             {u"parent"_s, arc.value(u"parent"_s).toString()},
                             {u"unit"_s, arc.value(u"unit"_s).toString()},
                             {u"from"_s, arc.value(u"from"_s).toInt()},
                             {u"to"_s, arc.value(u"to"_s).toInt()}};
            QVariantList falls;
            for (const QVariant &edition : editions)
                falls << arcFalls(sheet, edition.toMap().value(u"at"_s).toString(),
                                  item.card->road.sheets, said);
            said.insert(u"falls"_s, falls);
            arcs << said;
        }
    }
    shape.insert(u"arcs"_s, arcs);
    shape.insert(u"arcsEditable"_s, writable);
}

/// What is said over a sheet: why its card was refused, what is wrong with its file or its
/// orders, what it lacks, and where its names meet others.
QVariantList notesOf(const Item &item)
{
    const Sheet &sheet = *item.sheet;
    QVariantList notes;
    // A card refused says why first (`Review::sheet` offers to take it away).
    const bool failed = item.card->stage == Card::Stage::Failed;
    if (failed)
        notes << QVariantMap{{u"text"_s, item.card->trouble}, {u"alarming"_s, true}};
    if (!sheet.trouble.isEmpty() && !(failed && sheet.trouble == item.card->trouble))
        notes << QVariantMap{{u"text"_s, sheet.trouble}, {u"alarming"_s, true}};
    if (const Field *direction = fieldIn(sheet, u"readingDirection"_s);
        direction && direction->origin == Facts::Origin::Missing && !sheet.webtoon)
        notes << QVariantMap{{u"text"_s, Words::readingDirectionUnsaid()}, {u"alarming"_s, true}};
    // On the series only: its volumes lacking a credit are counted there, where one name
    // typed releases them all, and not said again on each of forty volumes.
    // One note for the two roles: either names somebody, and the note says that neither does.
    if (const Field *credit = fieldIn(sheet, u"authors"_s);
        credit && sheet.level == Level::Work && Facts::lacks(sheet, *credit))
        notes << QVariantMap{{u"text"_s, Words::creditLacking(Facts::lackingFor(sheet, u"authors"_s),
                                                              entriesOfFiles(filesOf(item)))},
                             {u"alarming"_s, true}};
    if (sheet.comicInfo.unreadable && sheet.trouble.isEmpty())
        notes << QVariantMap{{u"text"_s, Words::comicInfoUnreadable()}, {u"alarming"_s, false}};
    // `Facts` reads it as the server will, no book, and the sheet has to say why « Livre
    // seul » is greyed on it: the flag was set and the sentence shown nowhere.
    // The orders are no field of the sheet, so what is wrong with them is said over it: an
    // inclusion the announcement refuses holds the whole card back.
    if (const Field *orders = fieldIn(sheet, u"orders"_s); orders && !orders->doubt.isEmpty())
        notes << QVariantMap{{u"text"_s, orders->doubt}, {u"alarming"_s, Facts::blocks(sheet)}};
    if (sheet.oneShotUnreadable && sheet.trouble.isEmpty())
        notes << QVariantMap{{u"text"_s, Words::oneShotUnreadable()}, {u"alarming"_s, false}};
    if (sheet.role == Shape::Role::Unread && atAUniverseRoot(item) && !failed)
        notes.prepend(QVariantMap{{u"text"_s, Words::unreadAtTheRoot()}, {u"alarming"_s, true}});
    for (const Api::NamesMeet &meet : item.card->road.collisions) {
        if (sheet.at.isEmpty() || meet.path.startsWith(sheet.at + u'/'))
            notes << QVariantMap{{u"text"_s, Words::namesMeet(meet.path, meet.with)},
                                 {u"alarming"_s, true}};
    }
    return notes;
}

/// Where the files of a series will be filed replaces where its values came from: the
/// second is of use to whoever edits a field, the first to whoever is about to send.
QString subtitleShown(const Card &card, const Sheet &sheet)
{
    const QString filedUnder =
        sheet.level == Level::Work && !filedFolderOf(card, sheet).isEmpty()
            ? Words::filedUnder(filedFolderOf(card, sheet))
            : QString();
    return filedUnder.isEmpty() ? subtitleOf(sheet) : filedUnder;
}

/// What is offered for a series the library holds a look-alike of.
QVariantList resemblanceChoices(const Api::Resemblance &like)
{
    QVariantList choices;
    // Only the folder announced can be reimported onto the one held: a folder inside a
    // bigger drop cannot be split from it.
    if (like.at.isEmpty()) {
        choices << QVariantMap{{u"id"_s, u"onto"_s},
                               {u"label"_s, Words::reimportOnto(like.name)},
                               {u"badge"_s, Words::recommended()},
                               {u"chosen"_s, false},
                               {u"detail"_s, QString()}};
    }
    // Beside « onto »: the folder is another edition of the series held, not its volumes
    // again, and not a series of its own.
    if (like.at.isEmpty()) {
        choices << QVariantMap{{u"id"_s, u"edition"_s},
                               {u"label"_s, Words::newEditionOf(like.name)},
                               {u"badge"_s, QString()},
                               {u"chosen"_s, false},
                               {u"detail"_s, Words::newEditionDetail()}};
    }
    choices << QVariantMap{{u"id"_s, u"second"_s},
                           {u"label"_s, Words::createSecondSeries()},
                           {u"badge"_s, QString()},
                           {u"chosen"_s, false},
                           {u"detail"_s, Words::existingStaysPut()}};
    return choices;
}

/// The sheet of what is not a card: the whole apport, or what sits under no universe. It
/// edits nothing and says nothing more than its name.
QVariantMap openingSheet(const QVariantMap &shape, const QString &focus)
{
    const QString title = focus == WholeNode ? Words::wholeApport() : Words::withoutUniverse();
    return withShape(shape, {{u"id"_s, focus},
                             {u"title"_s, title},
                             {u"subtitle"_s, QString()},
                             {u"editable"_s, false},
                             {u"fields"_s, QVariantList{}},
                             {u"notes"_s, QVariantList{}}});
}

/// The cover of a series or an edition: what the folder holds or the reader chose, and the
/// way to change it. A volume has its own, and a file no folder.
void coverInto(QVariantMap &out, const Item &item, const Sheet &sheet, bool writable)
{
    if (!item.card->folder || (sheet.level != Level::Work && sheet.level != Level::Edition))
        return;
    const QString shown = item.card->coverOf(sheet.at);
    out.insert(u"cover"_s,
               QVariantMap{{u"at"_s, sheet.at},
                           {u"url"_s, shown.isEmpty() ? QString()
                                                      : QUrl::fromLocalFile(shown).toString()},
                           {u"picked"_s, item.card->coverPicked(sheet.at)},
                           {u"editable"_s, writable}});
}

} // namespace

QVariantMap Review::sheet() const
{
    if (const Card *card = m_frame->aimed())
        return Aimed::sheet(*card, m_frame->composedOf(*card), m_frame->focus);
    // What a sheet holds of the shape: every key always there, empty where it says nothing,
    // so a screen binds to one shape of sheet.
    QVariantMap shape{{u"readings"_s, QVariantList{}}, {u"cluesTitle"_s, QString()},
                      {u"clues"_s, QVariantList{}},    {u"writes"_s, QVariantList{}},
                      {u"writesNote"_s, QString()},    {u"place"_s, QVariantList{}},
                      {u"credits"_s, QVariantMap{}},   {u"orders"_s, QVariantList{}},
                      {u"ordersNote"_s, QString()},    {u"ordersEditable"_s, false},
                      {u"removable"_s, false}};

    if (m_frame->focus == WholeNode || m_frame->focus == Loose)
        return openingSheet(shape, m_frame->focus);
    if (const auto shelf = shelfOf(m_frame->focus))
        return shelfSheet(m_frame->imports, *shelf, shape, m_frame->focus);
    const Item item = itemOf(cardsOf(m_frame->imports), m_frame->focus);
    if (!item.sheet)
        return {};
    const Sheet &sheet = *item.sheet;
    if (const Shape::Drop *drop = dropOfCard(m_frame->imports, *item.card)) {
        const QString at = inTheDrop(item.card->road.within, sheet.at);
        if (atAUniverseRoot(item)) {
            shape.insert(u"place"_s, placeOf(*drop, at, sheet));
        } else if (!isFile(sheet.level) && drop->suggestions.contains(at)) {
            readingsInto(shape, *drop, at, nameMissing(*item.card, sheet));
            const QVariantList writes =
                writesOf(*item.card, m_frame->composedOf(*item.card), sheet.at);
            shape.insert(u"writes"_s, writes);
            shape.insert(u"writesNote"_s, writes.isEmpty() ? QString() : Words::writesNote());
        }
    }

    // Nothing to write into a file nobody could open (`Sheet::trouble`).
    const bool writable = Carrier::correctable(*item.card) && sheet.trouble.isEmpty();
    const QVariantList fields =
        fieldsOf(sheet, writable, m_frame->doubts, m_frame->focus, cardsOf(m_frame->imports),
                 m_frame->libraryWords);

    if (sheet.level == Level::Work) {
        if (const Frame::Credits credits = m_frame->creditsOf(item.card->token, sheet.at);
            !credits.all.isEmpty())
            shape.insert(u"credits"_s, creditsSaid(sheet, credits.all));
    }
    chaptersInto(shape, item, writable);
    arcsInto(shape, item, writable);
    if (const std::optional<Orders::Universe> universe = ordersOf(sheet)) {
        const auto [orders, note] = ordersSaid(*universe);
        shape.insert(u"orders"_s, orders);
        shape.insert(u"ordersNote"_s, note);
        shape.insert(u"ordersEditable"_s, Carrier::correctable(*item.card));
    }

    // A card refused is offered to be taken away: nothing on it can be corrected, and left
    // there it would wait for ever under a frame that cannot send it.
    if (item.card->stage == Card::Stage::Failed)
        shape.insert(u"removable"_s, true);
    // Its id, for the field that hands a correction back to `edit`.
    QVariantMap out = withShape(shape, {{u"id"_s, m_frame->focus},
                                        {u"title"_s, nameOf(sheet)},
                                        {u"subtitle"_s, subtitleShown(*item.card, sheet)},
                                        {u"editable"_s, writable},
                                        {u"fields"_s, fields},
                                        {u"notes"_s, notesOf(item)}});
    coverInto(out, item, sheet, writable);
    if (const Api::Resemblance *like = resemblanceAt(*item.card, sheet.at)) {
        out.insert(u"alarming"_s, QVariantMap{{u"title"_s, Words::alreadyInLibrary(like->name)},
                                              {u"text"_s, QString()}});
        out.insert(u"choices"_s, resemblanceChoices(*like));
    }
    return out;
}

QString Review::footer() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (!m_frame->imports)
        return {};
    if (m_frame->aimed())
        return Aimed::footer(*m_frame->aimed());
    int missing = 0;
    int rewritten = 0;
    int leftOut = 0;
    for (const Card *card : cardsOf(m_frame->imports)) {
        for (const Sheet &sheet : card->road.sheets) {
            if (!doing(Item{card, &sheet}))
                continue;
            // Only what blocks: a writer or a drawer a series' volumes name is not missing, and
            // « Rien ne manque » over a series that « Suivant » then refuses was a lie.
            missing += Facts::lacking(sheet);
        }
        const Facts::Composed composed = m_frame->composedOf(*card);
        for (auto it = composed.rewrites.cbegin(); it != composed.rewrites.cend(); ++it)
            rewritten += held(*card, it.key()) ? 0 : 1;
        leftOut += int(composed.leftOut.size());
    }
    // Who waits, and why, first: « Importer » sends the others without them, and at fifty
    // series a footer that only counted what was missing read as the reason nothing went.
    int blocked = 0;
    int reading = 0;
    int failed = 0;
    for (const Card &card : m_frame->imports->cards()) {
        if (!card.folder)
            continue;
        if (card.stage == Card::Stage::Failed)
            ++failed;
        else if (card.stage == Card::Stage::Asking)
            ++reading;
        else if (Carrier::correctable(card) && Carrier::heldBack(card))
            ++blocked;
    }
    const QString waiting = Words::waitingSeries(blocked, reading, failed);
    const auto after = [&waiting, leftOut](const QString &rest) {
        const QString said = Words::afterLeftOut(leftOut, rest);
        return waiting.isEmpty() ? said : waiting + u' ' + said;
    };
    // While a reading is left, « Importer » confirms it first: the footer says that, rather
    // than counts of values the reading may still change.
    if (const int readings = m_frame->state().readings; readings > 0)
        return after(Words::nothingSentBeforeReadings(readings));
    // A series credited apart counts what its volumes still lack and who it is credited to,
    // which is what that list is about.
    if (const std::optional<Frame::Credits> credits = m_frame->creditsShown()) {
        return after(Words::creditsFooter(int(credits->all.size()), missing));
    }
    return after(Words::reviewFooter(missing, rewritten));
}

QString Review::importLabel() const
{
    // One reading of each card for the whole of this, and not one per series asked about.
    const Pass pass;
    if (const Card *card = m_frame->aimed())
        return Aimed::importLabel(*card);
    if (nothingToImport())
        return Words::nothingToImport();
    if (const int readings = m_frame->state().readings; readings > 0)
        return Words::confirmReadings(readings);
    return Words::importVolumes(travelling(m_frame->imports));
}

bool Review::importable() const
{
    if (const Card *card = m_frame->aimed())
        return goesNow(*card) && Aimed::anything(*card);
    // What « Importer » would let go: a card stopped or ready, something of which is not
    // identical, that no sheet holds back — or a file dropped alone that is ready.
    return m_frame->imports && std::ranges::any_of(m_frame->imports->cards(), goesNow);
}

bool Review::nothingToImport() const
{
    if (const Card *card = m_frame->aimed())
        return !Aimed::anything(*card) && card->stage != Card::Stage::Asking;
    // Nothing of the frame becomes anything, and nothing else of the queue goes either:
    // `confirm` ends by starting the whole queue. Nor is anything still read or waiting
    // for its answer: « Fermer » over a drop half read let the rest go unseen.
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    return !cards.isEmpty() && std::ranges::none_of(cards, [](const Card *card) {
        return anythingGoes(Item{card, &card->road.sheets.constFirst()});
    }) && std::ranges::none_of(m_frame->imports->cards(), goesNow)
           && std::ranges::none_of(m_frame->imports->cards(), [](const Card &card) {
                  return card.stage == Card::Stage::Asking;
              });
}

bool Review::sparesSomething() const
{
    // Identical is the library holding the file already (`Carrier::travels`): the cards'
    // button goes on to the frame for it, since a reader who dropped a held folder was
    // shown « Fermer » and never the frame that says so.
    return std::ranges::any_of(cardsOf(m_frame->imports), [](const Card *card) {
        return std::ranges::any_of(card->road.sheets, [card](const Sheet &sheet) {
            return isFile(sheet.level) && !Carrier::travels(*card, sheet);
        });
    });
}

void ReviewView::open()
{
    // In the tree's order, the one « Revoir la suivante » walks: in the order things were
    // dropped, a series without universe dropped first opened below a universe drawn above.
    // Read once, for the order below and for folding: the tree was built twice per opening.
    const QVariantList whole = wholeRail();
    QList<const Card *> cards;
    {
        const QList<const Card *> all = cardsOf(m_frame->imports);
        for (const quint64 token : tokensInOrder(whole)) {
            if (const auto found = std::ranges::find(all, token, &Card::token);
                found != all.cend())
                cards << *found;
        }
    }
    m_frame->filter = Filter::All;
    m_frame->showIdentical = false;
    m_frame->node = WholeNode;
    m_frame->focus = WholeNode;
    // Opened on what is to review: a search left from before hid it.
    m_frame->search.clear();
    m_frame->searchKey.clear();
    m_frame->untickAll();

    // A card refused before anything else: it will never go, and opened below a series that
    // only needed a word, it was the line nobody reached. Then a container's sheet: one value
    // said for a series is said for every volume in it, and opening on a volume first would
    // show sheets that cannot fix it.
    std::optional<Item> first;
    for (const Card *card : cards) {
        if (card->stage == Card::Stage::Failed) {
            first = Item{card, &card->road.sheets.constFirst()};
            break;
        }
    }
    for (const bool files : {false, true}) {
        for (const Card *card : cards) {
            if (first)
                break;
            first = stopOf(*card, files);
        }
    }
    if (first) {
        std::tie(m_frame->node, m_frame->focus) = placeOfReview(m_frame->imports, *first);
        foldAround(whole);
        emit m_review->changed();
        return;
    }
    QList<Item> series;
    for (const Card *card : cards)
        series << seriesOf(*card);
    if (series.size() == 1) {
        m_frame->node = idOf(series.constFirst());
        m_frame->focus = m_frame->node;
    }
    foldAround(whole);
    emit m_review->changed();
}

QVariantList ReviewView::wholeRail()
{
    const QSet<QString> folded = std::exchange(m_frame->folded, {});
    QVariantList whole = m_review->rail();
    m_frame->folded = folded;
    return whole;
}

QSet<QString> ReviewView::shownBy(const QVariantList &whole) const
{
    // Each line's parent is the nearest line above it one level up.
    QList<qsizetype> parents(whole.size(), -1);
    QList<qsizetype> above;
    for (qsizetype at = 0; at < whole.size(); ++at) {
        const int depth = whole.at(at).toMap().value(u"depth"_s).toInt();
        while (above.size() > depth)
            above.removeLast();
        parents[at] = above.isEmpty() ? -1 : above.constLast();
        above.append(at);
    }
    QSet<QString> kept;
    for (qsizetype at = 0; at < whole.size(); ++at) {
        if (const QString id = whole.at(at).toMap().value(u"id"_s).toString();
            id != m_frame->node && id != m_frame->focus)
            continue;
        for (qsizetype up = at; up >= 0; up = parents.at(up))
            kept.insert(whole.at(up).toMap().value(u"id"_s).toString());
    }
    // And a node alone under its parent: folded, it is one line hiding all there is.
    QHash<qsizetype, int> children;
    for (const qsizetype parent : std::as_const(parents))
        ++children[parent];
    for (qsizetype at = 0; at < whole.size(); ++at) {
        if (children.value(parents.at(at)) == 1)
            kept.insert(whole.at(at).toMap().value(u"id"_s).toString());
    }
    return kept;
}

void ReviewView::foldAround()
{
    foldAround(wholeRail());
}

void ReviewView::foldAround(const QVariantList &whole)
{
    // Every node folded but what leads to what is opened, and a node alone at its depth:
    // fifty series unfolded were a wall of sixty lines over the one asking something, and
    // one universe folded hid the two series it was dropped for. A rule of shape, not of
    // number.
    const QSet<QString> kept = shownBy(whole);
    m_frame->folded.clear();
    for (const QVariant &one : whole) {
        const QVariantMap line = one.toMap();
        const QString id = line.value(u"id"_s).toString();
        if (line.value(u"expandable"_s).toBool() && !kept.contains(id))
            m_frame->folded.insert(id);
    }
}


int Review::toReview() const
{
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    return int(std::ranges::count_if(
        cards, [](const Card *card) { return firstToReview(*card).has_value(); }));
}

bool ReviewView::reviewNext()
{
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    const QVariantList whole = wholeRail();
    const QList<quint64> order = tokensInOrder(whole);
    const auto cardOf = [&cards](quint64 token) {
        const auto found = std::ranges::find(cards, token, &Card::token);
        return found == cards.cend() ? nullptr : *found;
    };
    const Item shown = itemOf(cards, m_frame->focus);
    const qsizetype from = shown.card ? order.indexOf(shown.card->token) : -1;
    for (qsizetype step = 1; step <= order.size(); ++step) {
        // After the card shown, coming back round; from the first when none is.
        const qsizetype at = from < 0 ? step - 1 : (from + step) % order.size();
        const Card *card = cardOf(order.at(at));
        const std::optional<Item> first = card ? firstToReview(*card) : std::nullopt;
        if (!first)
            continue;
        const auto [node, focus] = placeOfReview(m_frame->imports, *first);
        if (node != m_frame->node)
            m_frame->untickAll();
        m_frame->node = node;
        m_frame->focus = focus;
        // What leads to it is unfolded, and nothing else is folded for it.
        for (const QString &id : shownBy(whole))
            m_frame->folded.remove(id);
        emit m_review->changed();
        return true;
    }
    return false;
}

bool ReviewView::showBlocked()
{
    const QList<const Card *> cards = cardsOf(m_frame->imports);
    const QVariantList whole = wholeRail();
    for (const quint64 token : tokensInOrder(whole)) {
        const auto found = std::ranges::find(cards, token, &Card::token);
        if (found == cards.cend())
            continue;
        const Card &card = **found;
        if (!Carrier::correctable(card) || !Carrier::heldBack(card))
            continue;
        // A container's sheet first, as `firstToReview` has it: one value said for a series is
        // said for every volume in it.
        const Sheet *chosen = nullptr;
        for (const Sheet &sheet : card.road.sheets) {
            if (!Carrier::travels(card, sheet) || !Facts::blocks(sheet))
                continue;
            if (!chosen || (isFile(chosen->level) && !isFile(sheet.level)))
                chosen = &sheet;
        }
        if (!chosen)
            continue;
        const auto [node, focus] = placeOfReview(m_frame->imports, Item{&card, chosen});
        if (node != m_frame->node)
            m_frame->untickAll();
        m_frame->node = node;
        m_frame->focus = focus;
        for (const QString &id : shownBy(whole))
            m_frame->folded.remove(id);
        emit m_review->changed();
        return true;
    }
    return false;
}

void ReviewView::select(const QString &id)
{
    // The lines of an aimed card are the server's comparisons, not the nodes of a tree: the
    // focus is the line, and the target is what no line names.
    if (const Card *card = m_frame->aimed()) {
        // Another chapter of the volume in the rail aims the card at that one.
        if (Aimed::isChapterOfAimedVolume(*card, id)) {
            m_frame->imports->retarget(card->token, QString(), u"CHAPTER"_s, id);
            return;
        }
        m_frame->focus = id;
        emit m_review->changed();
        return;
    }
    if (id == WholeNode || id == Loose) {
        m_frame->node = id;
        m_frame->focus = id;
        emit m_review->changed();
        return;
    }
    if (const auto shelf = shelfOf(id)) {
        if (!isFrameShelf(cardsOf(m_frame->imports), m_frame->imports, shelf->first, shelf->second))
            return;
        m_frame->node = id;
        m_frame->focus = id;
        emit m_review->changed();
        return;
    }
    const Item item = itemOf(cardsOf(m_frame->imports), id);
    if (!item.sheet)
        return;
    m_frame->grouped = false;
    // While lines are ticked, a click on one of them shows its sheet beside them: moving
    // into the series instead forgot every tick for a look at one.
    if (const bool aTickedLine =
            !m_frame->ticked.isEmpty()
            && std::ranges::any_of(shownIn(*m_frame),
                                   [&id](const Item &one) { return idOf(one) == id; });
        inTheRail(item) && !aTickedLine && m_frame->node != id) {
        m_frame->node = id;
        m_frame->untickAll();
    }
    m_frame->focus = id;
    emit m_review->changed();
}

void ReviewView::toggle(const QString &id)
{
    if (!m_frame->folded.remove(id))
        m_frame->folded.insert(id);
    emit m_review->changed();
}

void ReviewView::toggleIdentical()
{
    m_frame->showIdentical = !m_frame->showIdentical;
    emit m_review->changed();
}
