#pragma once

// The shelf: what this library holds, kept for a grid to draw.
//
// The first model this client has. `Server` knows how to ask, `Api` knows how to read the
// answer, and until now nothing kept one — so every pixel of the shelf would have been
// written against nothing. A `GridView` binds to a model or to no shelf at all.
//
// **It words its own rows.** `Api::Series` carries numbers and enumerations and says so:
// "whether it reads 21 tomes or 7 albums is the shelf's business". So a role hands QML a
// sentence out of `Words`, never a value to switch on, and no `.qml` file spells a French
// string or a medium's name.
//
// **A `Server *` through the constructor**, the way `Server` takes a `Settings *`: one
// instance in the application, and a test builds its own against a server of forty lines.
// Nothing here needs a window.
//
// Whether a series is being read is a **fact the tile draws**, not a word: §01 asks for an
// accent bar on a cover that is in progress, nothing at all on one never opened, and no mark
// on one finished. So the role is a boolean and not the enumeration — QML draws or does not
// draw, and never sorts three cases. The *word* is still missing on purpose: the plural from
// `Words::readStatus` says « Terminées », which is right on a filter pill and wrong on one
// tile. It arrives when `Words` has the singular.

#include "Api.h"
#include "Server.h"
#include "Settling.h"

#include <QAbstractListModel>
#include <QHash>
#include <QQmlEngine>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QTimer>

/// What a shelf is asked for: the order, the words typed, the pills lit — and the pause that
/// lets a hand finish before the question goes out.
///
/// A layer of `Shelf`, and not an object of its own for QML: the grid and the bar read
/// `Shelf.sort` and `Shelf.query`, and what they read is one shelf. It was counted among the
/// methods of the class that also holds the rows, the pages in flight and the series being
/// erased — Sonar's `cpp:S1448`, forty-eight against thirty-five. What it does not know is the
/// rows: when the criteria move it says `criteriaChanged` and asks its heir to `reload`, and
/// when a new selection arrives it asks it to let the rows go.
class ShelfCriteria : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS

    /// The lit pills, in the contract's own spelling — "UNREAD", "manga" — because that is
    /// what goes on the wire and a second spelling here would be a second thing to keep in
    /// step. Readable so the pills can light themselves from the shelf rather than keep a
    /// copy of what they asked for.
    Q_PROPERTY(QStringList readStatuses READ readStatuses NOTIFY changed)
    Q_PROPERTY(QStringList media READ media NOTIFY changed)
    /// The order asked for, in the contract's spelling. Reported back so the bar can show the
    /// value in full — the value is the information, which is why it is not an icon alone.
    Q_PROPERTY(QVariantMap narrowing READ narrowing NOTIFY changed)
    Q_PROPERTY(QString sort READ sort NOTIFY changed)
    Q_PROPERTY(bool sortReversed READ sortReversed NOTIFY changed)
    Q_PROPERTY(QString sortDirection READ sortDirection NOTIFY changed)
    /// What is being looked for, or nothing. The shelf carries it rather than a search object
    /// holding a second list beside this one: the grid shows series either way, and two models
    /// for one grid is two ways for it to be wrong.
    Q_PROPERTY(QString query READ query NOTIFY changed)

public:
    explicit ShelfCriteria(QObject *parent = nullptr);

    QStringList readStatuses() const { return m_narrowing.value(QStringLiteral("read")).toStringList(); }
    QStringList media() const { return m_narrowing.value(QStringLiteral("medium")).toStringList(); }
    /// The whole selection, by the contract's own axis names. One value rather than eight
    /// getters: the panel repeats over it, and a ninth axis costs nothing.
    QVariantMap narrowing() const { return m_narrowing; }
    /// The base's own `sort(int, Qt::SortOrder)` brought back into scope beside this one.
    /// Without it this getter hid it, and `model->sort(0)` — which nothing here calls, and
    /// which anything reaching this model through `QAbstractItemModel` might — stopped
    /// compiling for a reason no reader of either signature could see.
    using QAbstractListModel::sort;
    QString sort() const { return m_sort; }
    bool sortReversed() const { return m_reversed.value(m_sort, false); }
    QString sortDirection() const;
    QString query() const { return m_query; }

    /// What a row of pills does. The contract settles what it means: repeating a parameter
    /// widens the choice and naming a second one narrows it, so two lit pills on one axis are
    /// an "or" and one on each axis is an "and". Nothing here interprets them — they are
    /// passed through, and blank values are dropped the way the contract says they are.
    ///
    /// An unchanged selection asks nothing. A pill that is lit again by a stray binding must
    /// not cost a page, and a shelf that reloads on every notify is one nobody can read while
    /// it works.
    Q_INVOKABLE void filterBy(const QVariantMap &narrowing);
    /// Narrows, and lets go of the wall at the same time.
    ///
    /// `filterBy` keeps what is showing until the narrower answer arrives, and waits for the
    /// hand to stop before asking — both right for a reader ticking chips while looking at
    /// the shelf. Neither is right for a link that *arrives* here: what is kept is the whole
    /// library, which is the one thing that reader did not ask to see, and the settling adds
    /// a fifth of a second of it on top. So this one empties and asks at once.
    Q_INVOKABLE void narrowTo(const QVariantMap &narrowing);
    /// No question, no pill, no tile, and the first page asked once — another profile's
    /// shelf. Clearing the field and the pills one after the other asked twice.
    Q_INVOKABLE void startOver();

    /// The order, normalised through `Api` on the way in: a word the client does not know
    /// becomes `name`, which is what the server falls back to. Reporting anything else would
    /// have the bar name an order nobody is looking at. Asking for the order already in force
    /// reverses its direction — the second click on a criterion, rather than a fifth entry —
    /// and every criterion remembers the direction it was left in.
    Q_INVOKABLE void sortBy(const QString &order);

    /// What was typed. Blank is not a search — a cleared field means the whole shelf, the way
    /// a cleared chip does — and the lit chips still apply, because a search runs inside what
    /// is showing rather than beside it.
    ///
    /// **What is typed is kept at once; what is asked waits for the typing to stop.** A key at
    /// a time on a five-hundred-series library is a page of a hundred rows fetched per letter,
    /// plus a search of its own, and every one of them but the last is read by nobody. The
    /// field still shows the letter the moment it is pressed — the delay is on the question,
    /// never on the answer to the reader.
    ///
    /// Clearing does not wait. Coming back to the whole shelf is not typing, and a field that
    /// takes a fifth of a second to empty feels broken in a way that a field that takes a
    /// fifth of a second to answer does not.
    Q_INVOKABLE void searchFor(const QString &query);

signals:
    /// One signal for the four properties above. It fires on every transition of every one of
    /// them — a `NOTIFY` that only fires sometimes is a binding that is sometimes wrong.
    void changed();

    /// Only the part of changed that alters what a search is allowed to find. Loading a page
    /// and changing its total must not ask /search again; changing a chip or the field must.
    /// A search-results model can therefore follow the shelf without guessing which of its
    /// many transitions mattered.
    void criteriaChanged();

protected:
    /// Forget everything and ask again from the first page, for what the criteria now say.
    virtual void reload() = 0;
    /// Lets go of every row, between the two halves of a reset that `narrowTo` brackets.
    virtual void emptyRows() = 0;

private:
    QString m_sort = Api::spell(Api::Sort::Name);
    /// The way each criterion was last being read, by its contract spelling. Held per
    /// criterion rather than once for the shelf: coming back to « Ajout » from an alphabet
    /// turned round should give the dates the way they were left, and a single flag made the
    /// reversal of one order silently become the reversal of the next.
    QHash<QString, bool> m_reversed;
    QString m_query;
    QTimer m_settling;
    /// Axis name to the values lit on it — `read`, `medium`, `universe`, `genre`, `author`,
    /// `publisher`, `language`, `status`. Held as one map because it goes out as one query
    /// and comes back from one panel; two lists could disagree about what is being asked.
    QVariantMap m_narrowing;
};

class Shelf final : public ShelfCriteria
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)

public:
    /// What a tile shows, one role each. `Q_ENUM` so a test names them rather than counting
    /// from `Qt::UserRole` and hoping.
    enum class Role {
        SeriesId = Qt::UserRole,
        Name,
        Work,
        Cover,
        Medium,
        Volumes,
        InProgress,
        Finished,
        HowFarRead,
        /// The one file of a book that is a whole book on its own, empty for any other
        /// series: its tile opens the reader on it (spec §01).
        OneShotEntry,
        /// The volumes held, as a number: `Volumes` is the sentence a tile prints.
        VolumeCount,
        /// A webtoon, which is not read in a direction: its menu does not offer to choose one.
        Webtoon,
    };
    Q_ENUM(Role)

    explicit Shelf(Server *server, QObject *parent = nullptr);

    /// The shelf the application shows, built by the engine from the `Server` singleton.
    static Shelf *create(QQmlEngine *engine, QJSEngine *);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Qt's own paging hooks rather than a `loadNextPage()` of this client's invention:
    /// `libQt6QmlModels` carries undefined references to both `QAbstractItemModel::fetchMore`
    /// and `::canFetchMore`, so the delegate model behind every `GridView` calls them itself
    /// as the view runs past the rows it has. A method of our own would be a second way to
    /// say the same thing, and QML would have to remember which one.
    ///
    /// What they cannot do is start. A view showing nothing asks for nothing, so the first
    /// page is `reload`'s job and never theirs.
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    int count() const;
    /// How many there are behind the current answer, which is not how many are held.
    int total() const;
    bool loading() const;
    /// Empty while nothing is wrong. The only thing a screen should ever show about a shelf
    /// that did not fill.
    QString trouble() const;

    /// Forget everything and ask again from the first page. Also the retry after a refusal,
    /// and what a changed filter does.
    Q_INVOKABLE void reload() override;
    /// The same criteria, asked again because the library changed under them — a scan, an
    /// import. As many as are held come back in one answer, where `reload` asked for the
    /// first hundred: a reader a hundred and fifty series down saw the rest taken off the
    /// wall, and the scroll jump back to where the hundredth had been.
    Q_INVOKABLE void refresh();
    /// `refresh`, for what an import brought: `arriving` is said first, and the tiles the answer
    /// adds come in with the choreography of an arrival.
    Q_INVOKABLE void refreshForArrivals();

    /// One series as the server now has it, after something was done to it. Its tile alone
    /// changes; nothing is asked. When the change can move it — out of a lit read status, or
    /// to another place in an order by reading — `outOfOrder` asks the window to decide
    /// whether the wall is worth asking again, since only the server knows where it goes.
    void take(const Api::Series &fresh);
    /// Taken off the disk: its tile leaves, and nothing is asked.
    void forget(const QString &seriesId);

    /// How long a series taken off the disk stays in the model after `forgetting` is said, in
    /// milliseconds: the time its tile needs to leave in front of the reader. Nought removes it
    /// at once, which is what everything but the shelf's own window wants.
    Q_PROPERTY(int erasureLead READ erasureLead WRITE setErasureLead NOTIFY erasureLeadChanged)
    int erasureLead() const { return m_erasureLead; }
    void setErasureLead(int milliseconds);

signals:
    void erasureLeadChanged();
    /// A series is about to leave because it was taken off the disk — said before its row goes,
    /// so that its tile can still be told why and leave with the choreography of an erasure
    /// rather than vanishing as it does for a filter that no longer holds it.
    void forgetting(const QString &seriesId);
    /// The shelf is about to be asked for what an import brought — said before the answer, which
    /// is when the tiles it adds are told how to come in.
    void arriving();

    /// A series changed in a way only a fresh page can place. See `take`.
    void outOfOrder();
    /// What `take` found: whether the series was on the wall, and its read status before and
    /// after, as `Api::ReadStatus`, or -1 where the server said none. The counts on the pills follow from it without a question
    /// when it was; when it was not, nobody here knew what it was before.
    void taken(bool held, int before, int after);

protected:
    void emptyRows() override;

private:
    /// `size` is the shelf's own page except for `refresh`, which asks for all it holds.
    void ask(int page, int size);
    void replaceWith(const QList<Api::Series> &fresh);
    void took(int page, int size, const Server::Answer &answer);

    Server *m_server;

    /// Whether the answer in flight replaces the shelf rather than extending it. Held here
    /// because the reply arrives long after the criteria changed, and what is on screen in
    /// between is the old shelf, deliberately.
    bool m_replacing = false;
    QList<Api::Series> m_held;
    int m_total = 0;
    int m_erasureLead = 0;
    /// Told to leave, and still in the model for the length of the lead.
    QSet<QString> m_leaving;
    void takeOff(const QString &seriesId);
    /// The page to ask for next, counted here rather than read from the answer's echo: a
    /// server repeating the page it was given would otherwise fetch the same one for ever.
    int m_next = 0;
    /// Cleared by a page that arrives empty. A `total` disagreeing with what actually comes
    /// back is the shape of an endless loop — the view asks, nothing arrives, the count still
    /// falls short, the view asks again.
    bool m_more = true;
    bool m_loading = false;
    QString m_trouble;
    /// Which shelf an answer belongs to. `Server` has no cancel, so a request already out
    /// arrives whatever happens next; without this a `reload` during one would see the old
    /// page land on top of the new. Bumped by every `reload`, and an answer carrying a stale
    /// number is dropped unread.
    int m_generation = 0;
};
