#pragma once

// The files of one edition, as the volumes tab draws them.
//
// **It marries two answers.** `Entry` carries no reading state at all — the contract is plain
// about it — and `/series/{id}/progress` holds « one record per entry that has been opened ».
// So a line is an entry and the record that may or may not exist beside it, joined here: one
// request for thirty volumes, not thirty.
//
// **The missing volumes are rows too**, and they come from neither answer: they are gaps
// `holding.missingVolumes` reports, and the page hands them over because it already knows
// them. A gap has no file, so it has no identifier, no pages and no menu — the list draws it
// and nothing can be done to it.
//
// **Nothing is re-sorted.** The server answers « volumes and standalone chapters, mixed, in
// reading order »; sorting by file name is how « Tome 10 » lands before « Tome 2 ».

#include "Api.h"
#include "Server.h"
#include "Settling.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QQmlEngine>
#include <QString>
#include <QTimer>
#include <QVariantList>

/// Outside the class so that weaving the arcs in — which reads lines and answers lines, and
/// touches nothing else of the model — can be plain functions of `Entries.cpp`: as methods
/// they were four of the thirty-nine `cpp:S1448` counted on the class.
namespace Listing {

/// One line: a file, or a hole where one is not.
struct Line {
    Api::Entry file;
    std::optional<Api::Progress> read;
    /// Set on a gap, which has no file behind it.
    std::optional<double> missingNumber;
    /// Set on a separator: the arc that begins here.
    std::optional<Api::Arc> arc;
    /// Set on a stretch of chapters inside the volume above — the two halves of a file an
    /// arc runs through.
    QString range;
    /// One level of indentation, and one only: a saga holds its arcs, and past that the
    /// eye loses the thread.
    int depth = 0;
};

} // namespace Listing

class Entries final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)
    /// What is being looked for inside the list, or nothing. Local: the whole list is already
    /// in hand — `/series/{id}/entries` takes no parameter — so the answer arrives before the
    /// next keystroke.
    Q_PROPERTY(QString query READ query NOTIFY changed)
    /// The edition this list is showing, so the screen can tell whether it is already the one
    /// asked for. Without it the shell would re-point the list on every change of the page —
    /// including the one its own answer caused.
    Q_PROPERTY(QString pointedAt READ pointedAt NOTIFY changed)
    /// True when a search emptied the list, which is not the same as a series with no files.
    Q_PROPERTY(bool narrowedToNothing READ narrowedToNothing NOTIFY changed)
    /// The number of the volume being read, and NaN when none is open. The universe block
    /// wants it to write « ici » on the right step: a reading order may send the same work
    /// round twice, and « where am I in the universe » is a question nothing else answers.
    /// Counted off the whole list and not the shown one, because a search narrows what is
    /// drawn here and has no business moving a mark on another block.
    Q_PROPERTY(double reading READ reading NOTIFY changed)
    /// The identifier of the entry the reader stands in, empty when none is open. Beside
    /// `reading` and not instead of it: a webtoon's chapters carry no number, so the number
    /// cannot say which line is the one being read — a list washed none of its two open
    /// chapters for that reason.
    Q_PROPERTY(QString readingEntry READ readingEntry NOTIFY changed)

public:
    /// What a line shows. `State` and not three booleans: a line draws one mark, and three
    /// flags is three ways for a delegate to draw two.
    enum class State { NeverRead, InProgress, Read, Missing };
    Q_ENUM(State)

    /// What a row *is*. An arc is a separator and a range is a stretch of chapters inside one
    /// volume; neither is a file, and neither can be opened. One list and not three, because
    /// they are read in one column and a reader scrolls through them together.
    enum class Kind { File, Gap, Arc, Range };
    Q_ENUM(Kind)

    enum class Role {
        EntryId = Qt::UserRole,
        Number,
        Title,
        Pages,
        Weight,
        State_,
        HowFarRead,
        TimesFinished,
        Kind_,
        Detail,
        Depth,
        /// Whole, and straight into an `Image`. The route is spelled here for the reason the
        /// shelf gives: assembled out of `Settings.address` in every `.qml` that draws a
        /// cover, it is one more place to forget the key the engine puts on.
        Cover,
        /// The file's own name, which is all a deletion has to show. « the file name alone,
        /// never a path » — the client knows no path and does not invent one.
        FileName,
        /// How many chapters the volume says it holds: what decides that one of them can be
        /// replaced from another volume.
        Chapters,
        /// « Scénario : Jul · Dessin : Achdé » under the title, empty for a volume credited with
        /// its series' default: sixty grey lines saying the same two names hid the three where
        /// the team changed.
        Credits,
        /// The name under a tile: see `Words::tileCaption`.
        Caption,
        /// No cover of its own: the tile shows the series' and writes its number over it.
        Borrowed,
        /// The number written over a borrowed cover: `Api::numberOf`, a chapter's included.
        CoverNumber,
        /// « TOME » or « CHAPITRE » over that number, in an edition that holds both kinds;
        /// empty in one that holds one, where the word would only repeat itself on every tile.
        KindWord,
        /// « 42 % », how far through: what a webtoon's tile says in place of its pages.
        ReadPercent,
        /// A chapter that arrived on its own, and not a volume: what decides the word a menu
        /// uses for it (« Supprimer le chapitre… ») and what it may be offered.
        IsChapter,
    };
    Q_ENUM(Role)

    explicit Entries(Server *server, QObject *parent = nullptr);

    static Entries *create(QQmlEngine *engine, QJSEngine *);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_shown.size()); }
    bool loading() const { return m_loading; }
    QString trouble() const { return m_trouble; }
    QString query() const { return m_query; }
    QString pointedAt() const { return m_id; }
    bool narrowedToNothing() const { return m_shown.isEmpty() && !m_query.isEmpty(); }
    double reading() const;
    QString readingEntry() const;

    /// Points the list at an edition, with the gaps the page already knows about and how many
    /// arcs it declares. Keeps what it holds until the answer arrives, like everything else on
    /// this screen. The count is the guard the contract asks for — a screen knows before it
    /// asks whether there is anything to ask for.
    Q_INVOKABLE void point(const QString &seriesId, const QVariantList &missing = {},
                           int arcCount = 0);
    Q_INVOKABLE void reload();
    /// Asks again for the reading states, and for nothing else.
    ///
    /// Marking one volume « lu » went through `reload`, which asks for the list, then the
    /// progress, then the arcs, and ends on `beginResetModel` — forty covers torn down and
    /// built again because one of them changed a word. Nothing about the list had moved: the
    /// same files, in the same order, with one state different. So this asks the one cheap
    /// route that carries the states and tells the view its rows changed, which leaves every
    /// delegate where it was and every cover decoded.
    Q_INVOKABLE void refreshProgress();
    /// What is known of one file, as lines ready to draw — `[{ name, value }]` — and nothing
    /// for a field the server left empty. Empty when the file is not on this page.
    Q_INVOKABLE QVariantMap describe(const QString &entryId) const;
    /// What the editing window starts from: number, title, ISBN, parution and summary, each
    /// empty when the file says nothing.
    Q_INVOKABLE QVariantMap forEditing(const QString &entryId) const;
    /// The gaps and the arcs of the series the list is already pointed at, as its page now
    /// says them: asked again when they are not the ones the list was woven with. A volume
    /// deleted, a scan that found one — the header counted the change and the list did not.
    Q_INVOKABLE void follow(const QVariantList &missing, int arcCount);
    /// Lets go of the list, for a reader who has left the page it belongs to. See
    /// `Series::forget`: what is kept is kept for a page being replaced under the eye, and a
    /// page one has left is not that.
    Q_INVOKABLE void forget();
    /// Forgets every series kept for the next opening: what is kept holds the reading states of
    /// the profile that was reading, and another one must not be shown them.
    Q_INVOKABLE void dropCache();

    /// Narrows what is shown to the lines whose number or title match. Blank is not a search:
    /// a cleared field is the whole list back, the way a cleared chip is the whole shelf.
    Q_INVOKABLE void searchFor(const QString &query);

    /// The files of the edition, without the gaps and the separators: what the page counts
    /// its people from, rather than asking for the list a second time.
    QList<Api::Entry> files() const;

signals:
    void changed();

private:
    using Line = Listing::Line;

    void tookEntries(const Server::Answer &answer);
    void tookProgress(const Server::Answer &answer);
    /// The same answer read a second time, into a list that already exists.
    void tookProgressAgain(const Server::Answer &answer);
    void tookArcs(const Server::Answer &answer);
    /// Draws the list once the states and the separators it waits for have answered.
    void settle();
    void rebuild();

    Server *m_server;
    QString m_id;
    QList<double> m_missing;
    int m_arcCount = 0;
    QList<Api::Arc> m_arcs;
    /// The files alone, before any separator is woven in. Kept apart so a second answer can
    /// be woven again without asking for the first one twice.
    QList<Line> m_files;
    /// Whether the files hold volumes and chapters both: see `Role::KindWord`.
    bool m_mixed = false;
    QList<Line> m_all;
    QList<Line> m_shown;
    /// The pause a search waits for, exactly as the shelf's field waits for it. Filtering
    /// asks the server nothing here, so this is not about a request: `rebuild` resets the
    /// model, and a reset per key tore down and rebuilt every tile of a grid — each one now
    /// carrying a masked cover, which is a texture a keystroke has no business allocating.
    QTimer m_settling;
    QString m_query;
    bool m_loading = false;
    bool m_entriesPending = false;
    bool m_progressPending = false;
    bool m_arcsPending = false;
    /// The reading states, which may arrive before the entries they belong to.
    QHash<QString, Api::Progress> m_states;
    bool m_haveStates = false;

    /// What a series showed when it was last complete, so that opening it again draws that at
    /// once and asks the server again behind it. Raw data, a few lines per volume: it costs
    /// nothing next to the covers, and a series opened twice paid three round trips twice.
    struct Kept {
        QList<Listing::Line> files;
        QList<Api::Arc> arcs;
        bool mixed = false;
    };
    QHash<QString, Kept> m_kept;
    void remember();
    void applyStates();
    QString m_trouble;
    int m_generation = 0;
};
