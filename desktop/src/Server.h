#pragma once

// Talking to the server.
//
// One place that knows the address, puts the key on every request, and turns what comes back
// into either a document or **a sentence a person can read**. That last part is the reason
// this is a class and not a helper: without it every screen invents its own wording for a
// refused key, and they disagree.

#include <QDateTime>
#include <QJsonDocument>
#include <QList>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QQmlEngine>
#include <QUrlQuery>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>
#include <type_traits>

class Settings;

/// What speaks to the server: the key, the library, the queue held while the keyring answers,
/// the refusals that stop the client, and the signals those raise. Apart from `Server`, which
/// is the list of questions a screen can ask, because the two grow for different reasons and
/// one class carrying both was past what a reader can hold at once.
class Wire : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    /// The header the key rides on. Spelled once because two different network managers write
    /// it now: this one, and the engine's own for the covers an `Image` fetches.
    static constexpr const char *KeyHeader = "X-Leaf-Key";
    /// What this client is, beside the key. A device linked before the server knew the word
    /// is told apart from a new one by nothing but this: its first request after the update
    /// says it, and the server keeps it.
    static constexpr const char *KindHeader = "X-Leaf-Kind";
    static constexpr const char *Kind = "desktop";
    /// Which library a request reads. Absent is the common one.
    static constexpr const char *LibraryHeader = "X-Leaf-Library";

    /// Where the common library stands, as this device last met it. A sealed one answers every
    /// route that reads it with 423 until a key opens it, and with 503 while its index is built.
    /// Once either has been met, nothing that reads is sent until it is `Open` again: the index
    /// is not there, and a request for it is a request that cannot succeed.
    enum class Gate { Open, Closed, Opening };

    /// The library every request names from now on, `personal:` and a profile's id, or none for
    /// the common one. Static, and behind a lock, because the covers an `Image` fetches are
    /// asked by the engine's own network manager on whichever thread Qt loads pictures on, and
    /// they must name the library the page is in or the server answers them as the common one's.
    static void setActiveLibrary(const QString &id);
    static QString activeLibrary();

    void setCommonGate(Gate gate) { m_gate = gate; }
    Gate commonGate() const { return m_gate; }

    /// Whether a sealed common library answers this route whether or not it is open: the
    /// server's own, the libraries, the profiles, the devices and linking. The same list as the
    /// server's, because a route held back here that the server would have answered is a
    /// screen that cannot ask who is reading.
    static bool besideTheGate(const QString &path);

    /// What came back. `trouble` is empty when it went, and is the only thing a screen
    /// should ever show — the status is here for the few callers that treat one specially.
    struct Answer {
        int status = 0;
        QJsonDocument body;
        QString trouble;
        /// What came back before anything tried to read it, and empty unless it was asked
        /// for. A `.cbz` is not JSON and parsing it would turn a good answer into « the
        /// server said something this client cannot read ».
        ///
        /// Given a value here rather than left to the brace: every `Answer` in this file is
        /// built with a brace list, warnings are errors, and a field added with none would
        /// break the five of them that have nothing to say about it.
        QByteArray file = {};
        /// The seconds a 429 says to wait, as sent. `trouble` words them for the key, and a
        /// route that takes the code has its own throttle and its own sentence for it.
        QString retryAfter = {};

        bool went() const { return trouble.isEmpty(); }
    };

    explicit Wire(Settings *settings, QObject *parent = nullptr);

    /// How long a request may stall — no byte sent or received — before it fails as an
    /// unreachable server. Without one a server that accepted the connection and never
    /// answered held a screen on « loading » for ever. Two minutes by default: a scan or a
    /// large opening answers late, but not silently.
    void setPatience(int milliseconds) { m_patience = milliseconds; }

    /// Where the server is, tidied — for whoever has to build a URL this class will not fetch
    /// itself. A cover is one: it is drawn by an `Image`, not asked for here.
    QString address() const;

    /// Runs `then` once `Settings` has loaded: at once if it has, otherwise on the change that
    /// says so. For what must name the address it speaks to — an address read before the
    /// keyring answered is empty, and a thing done under it is done under no server at all.
    /// Dropped with `caller`.
    void whenLoaded(const QObject *caller, std::function<void()> then) const;

    /// What to make of the bytes that come back. A route that answers with an archive and a
    /// route that answers with a document are read differently, and nothing else about the
    /// call changes — so it is one word here rather than a second `send`.
    enum class Reading { Document, Bytes, Stream };

    /// Whether anything more will be sent.
    ///
    /// A refused key is not a hiccup: it stays refused until somebody changes a file, and the
    /// server counts wrong keys — ten in five minutes and the address is shut out for a
    /// quarter of an hour. A client that retried a 403 would lock itself out, and with it
    /// everything else answering from that address.
    ///
    /// So one refusal of the key — `403 unknown key`, the only one the server counts — stops
    /// the client for good, and a 429 stops it until Retry-After. A route refusing this key a
    /// right it lacks is not counted, and stops nothing: the key still opens the rest. The
    /// distinction is the whole reason there is no generic "something went wrong, try again".
    bool stopped() const { return !m_stopped.isEmpty(); }

    /// Why it stopped, in the words the server used. Empty while it will still send.
    QString whyStopped() const { return m_stopped; }

    /// The address with its edges filed off: a scheme if none was given, no trailing slash.
    /// Typing `leaf.local:8081` into a box is not a mistake anybody should be corrected for.
    static QString tidy(const QString &address);

    /// The loopback, the one place plain http is allowed: nothing on it leaves the machine.
    /// Asked of the host alone, no port, no brackets.
    static bool loopback(const QString &host);

signals:
    /// The server refused the key as one it does not know — `403 unknown key`. Not a key
    /// that lacks a right, nor a library that is shut: this device was removed from it with
    /// `device revoke`, or never was in it. Said once per refusal, and only for the key this
    /// device still holds; whoever listens decides what forgetting means — see `Bond`.
    void keyUnknown();
    /// Some route answered `409 choose a profile`: the profile this device sat on was deleted,
    /// and the server refuses everything but « Qui lit ? » until it chooses. Said by whichever
    /// request met it first — the shelf, a cover, a progress write — because no screen knows
    /// it is the one that will; whoever listens (`Profiles`) turns it into the question.
    /// Said once per refusal, for the key still held only, like `keyUnknown`.
    void mustChoose();
    /// A request that reads the common library was answered 423: sealed, and nothing has opened
    /// it. Said once per refusal while the request's library is still the one on screen.
    void commonShut();
    /// The same, 503: its index is being built.
    void commonOpening();
    /// A personal library that answers 503: its password was right and its index is being built.
    void personalOpening();
    /// A request that named the personal library was answered 423: the server let go of its key
    /// (thirty minutes without a request), and it is closed.
    void personalShut();


protected:
    /// One request, as the five things that make it. Grouped rather than passed loose: they
    /// travel together everywhere — the queue holds them, the drain replays them — and a
    /// function taking eight arguments is a call site where two of them get swapped.
    struct Sending {
        /// `GET`, `POST`, `PATCH`, `PUT` or `DELETE`.
        QByteArray verb;
        QString path;
        /// Encoded, and named so, for what `Waiting::encodedQuery` says of it. A `QUrlQuery`
        /// here would also make a request a thing that cannot promise a `noexcept` move: it
        /// declares a copy and no move, so moving one copies it, and a copy can throw.
        QString query;
        QByteArray body;
        /// What a PUT carries beyond the key: the range its body starts at.
        QByteArray range;
        /// Part of a file, sent as octets; everything else this client sends is JSON. Said by
        /// the caller rather than read off the verb, since `set` is a PUT that carries a
        /// document — the one PUT in the contract that is not part of a file.
        bool octets = false;
        /// Where the pieces of the answer go, for a download too big to hold. Empty for
        /// everything else.
        std::function<bool(const QByteArray &)> chunks = {};
    };
    static_assert(std::is_nothrow_move_constructible_v<Sending>,
                  "a request has to move without throwing: a held one is relocated with it");

    void send(const Sending &what, const QObject *caller,
              std::function<void(const Answer &)> then,
              Reading reading = Reading::Document);

private:
    Gate m_gate = Gate::Open;

    /// A request made before `Settings` had finished loading, kept until it can be sent.
    ///
    /// A keyring is a service: for the first moments of a run there is no address, and no
    /// answer worth giving either. Held here rather than refused, because a refusal is
    /// final — a screen told "Leaf is still looking" had nothing to tell it the looking had
    /// ended half a second later, and stayed on that sentence for the rest of the session.
    ///
    /// It is emptied on the next `Settings::changed`, which `Settings` emits however the
    /// keyring went — refused included — so nothing is held for ever.
    ///
    /// Bounded, and watched. A request held here is one nobody has answered yet, so the two
    /// things a queue can do wrong are both open: a caller that retries on a timer while
    /// `loaded()` is false appends every time and nothing ever leaves, and a caller destroyed
    /// while its request waits is a `std::function` holding a `this` that the drain would
    /// call. Before this branch neither could happen, because an unloaded client answered on
    /// the spot and no request outlived the call that made it.
    struct Waiting {
        /// `GET` or `POST`. Held rather than assumed: a command held back until the keyring
        /// answers and then replayed as a question would silently do nothing.
        QByteArray verb;
        QString path;
        /// Encoded, and named so — not a `QUrlQuery`, and not a query anybody can read.
        ///
        /// `QUrlQuery` declares a copy constructor, a copy assignment and a destructor, and
        /// no move constructor — so moving one calls the copy, which Qt does not mark
        /// `noexcept`. Held by value in a `QList` that grows, that is a relocation which may
        /// throw while it is carrying up to thirty-two `std::function`s, each holding a
        /// screen's `this`. The round trip costs nothing: measured on the very string this
        /// file was written for, `q=Haiky%C5%AB%20!!%20%26%20l'%C3%A9t%C3%A9` parses back
        /// equal to the query it came from, ampersand included.
        QString encodedQuery;
        QByteArray body;
        /// What a PUT carries beyond the key: the range its body starts at. Held with the
        /// rest, because a transfer replayed after the keyring answers and stripped of its
        /// offset would write the middle of a volume over its beginning.
        QByteArray range;
        /// Whether the body is part of a file rather than a document. Held for `range`'s reason:
        /// a transfer replayed as JSON is refused by a server reading the type it was sent.
        bool octets = false;
        /// Whether the answer is a document or a file. Held with the rest: a download held
        /// back until the keyring answers and then replayed as a document would come back
        /// « unreadable », which is the one thing it is not.
        Reading reading = Reading::Document;
        QPointer<const QObject> caller;
        std::function<void(const Answer &)> then;
    };

    /// Checked, not assumed. Every member above promises a `noexcept` move, so `QList`
    /// relocates the queue rather than copying it. A member added later that does not
    /// promise it fails this line, instead of failing the next time the queue grows.
    static_assert(std::is_nothrow_move_constructible_v<Waiting>,
                  "a held request has to move without throwing: QList relocates them");

    /// What one request that went out remembers for when it comes back. Held whole, in one
    /// place, because the answer's bookkeeping needs the key and the address it left under,
    /// not the ones in force by then.
    struct Flight {
        Sending what;
        QPointer<const QObject> alive;
        Reading reading = Reading::Document;
        QString library;
        QString key;
        QString sentTo;
        std::function<void(const Answer &)> then;
    };
    static_assert(std::is_nothrow_move_constructible_v<Flight>,
                  "a request in flight has to move without throwing");

    /// The answer a request is owed without anything being sent, or nothing when it may go.
    std::optional<Answer> refusedAtOnce(const Sending &what) const;
    /// Keeps `what` until `Settings` has loaded, or says why it cannot. True when it did either,
    /// and `then` is moved from only when it was kept.
    bool holdUntilLoaded(const Sending &what, const QPointer<const QObject> &alive,
                         std::function<void(const Answer &)> &then, Reading reading);
    /// The answer owed for an address that cannot be sent to, or nothing when it can.
    std::optional<Answer> unusableAddress(const QString &address) const;
    /// Puts on `request` what every request carries: the key, the library, the redirect policy,
    /// the timeout and, for a body, its type and range.
    void dress(class QNetworkRequest &request, const Sending &what, const QString &library) const;
    /// What a request does once it came back, before its caller hears of it.
    void finished(class QNetworkReply *reply, const Flight &flight);
    /// This client's own bookkeeping on an answer, which stands whoever asked.
    void keepAccount(const class QNetworkReply *reply, const Answer &answer,
                     const Flight &flight);

    Answer read(class QNetworkReply *reply, Reading reading) const;

    /// Guarded: the engine tears its singletons down in an order nobody promised, and a reader
    /// closing writes its page through this on the way out — after the settings are gone, that
    /// write has nobody to ask and says nothing.
    QPointer<Settings> m_settings;
    QNetworkAccessManager m_network;
    /// How long a transfer may go without a byte either way before it is given up.
    int m_patience = 120000;
    /// Empty while it will still send. Set by a refusal, cleared when the key changes.
    QString m_stopped;
    QDateTime m_notBefore;
    QList<Waiting> m_waiting;
};

class Server : public Wire
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// How many times a cover has been changed from this window, for a picture to be asked for
    /// again. See `coverChanged`.
    Q_PROPERTY(int coverStamp READ coverStamp NOTIFY coverStampChanged)

public:
    using Wire::Wire;

    /// The one instance the application talks through, built by the engine from the `Settings`
    /// singleton.
    ///
    /// One, and not one per screen: `stopped()` is the whole reason. A refused key stops this
    /// client for good, and three screens each holding their own `Server` would each have to
    /// be refused separately — ten times over, which is what the server counts before it shuts
    /// the address out for a quarter of an hour.
    static Server *create(QQmlEngine *engine, QJSEngine *);

    int coverStamp() const { return m_coverStamp; }

    /// A cover was chosen, replaced or taken back, and every picture of a cover is now asked for
    /// again.
    ///
    /// **Measured, not supposed:** a cover URL is the same string before and after the change
    /// (`/series/{id}/cover`), and an `Image` keeps its pixmap under that string for as long as
    /// the application runs — the old picture stayed on the shelf and in the window until the
    /// restart, and the server's ETag, which does change, was never asked about. So the pictures
    /// ask under a new address, `RoundedCover` adding `?v=<stamp>` once this is not zero. One
    /// stamp for all of them and not one per series: the cover of a series is its first volume's
    /// when nothing else was chosen, so a volume's change reaches the shelf.
    void coverChanged();

    /// A path, and what goes after the `?` — separately, and never spliced by the caller.
    ///
    /// Measured, not feared: `"/search?q=" + "Haikyū !! & l'été"` leaves the `&` unencoded,
    /// so the server reads a search for `Haikyū !!` and an unrelated parameter called
    /// `l’été`. Half the query is silently gone and a search term can introduce parameters
    /// of its own. `QUrlQuery` percent-encodes it as UTF-8 and the round trip is exact.
    ///
    /// Which is why a `?` in `path` is refused rather than passed on: the one shape that
    /// cannot be encoded correctly is the one nobody should be able to reach for.
    ///
    /// `caller` is whoever the answer belongs to, and its life is what the answer waits on: a
    /// screen destroyed while its request is out is not told anything, because there is
    /// nobody left to tell. Nothing about it is advisory — `then` almost always captures a
    /// `this`, and calling it afterwards reads freed memory. A null `caller` binds the answer
    /// to this client instead, which is as long as an answer can possibly be held.
    void get(const QString &path, const QUrlQuery &query, const QObject *caller,
             std::function<void(const Answer &)> then);
    void get(const QString &path, const QObject *caller,
             std::function<void(const Answer &)> then);

    /// The same request, for a route that answers with a file rather than with a document.
    /// The bytes arrive in `Answer::file` and nothing is parsed — everything else about the
    /// call is `get` word for word, which is why it goes through the same place.
    void getFile(const QString &path, const QObject *caller,
                 std::function<void(const Answer &)> then);

    /// The same request, for a file too big to hold: every piece is handed to `chunk` as it
    /// arrives, and nothing is kept. `chunk` answers whether to go on; false drops the
    /// connection, which is how a cancelled export stops a transfer without waiting for its
    /// end. The Answer's `file` stays empty, and a transfer cut short is an `unreachable`
    /// answer rather than a short file called a success.
    void download(const QString &path, const QObject *caller,
                  std::function<bool(const QByteArray &)> chunk,
                  std::function<void(const Answer &)> then);

    /// The same path, the same waiting, the same refusals — with a body, and a verb the
    /// server reads as a command rather than a question.
    ///
    /// Everything `get` promises above holds here word for word, which is why the two share
    /// one implementation: a second copy of the key header, the redirect policy, the 403
    /// that stops the client and the 429 that holds it would be a second place to forget
    /// one of them.
    void post(const QString &path, const QByteArray &body, const QObject *caller,
              std::function<void(const Answer &)> then);

    /// Bytes, from an offset — the verb the import's transfers ride on.
    ///
    /// `from` and `whole` become the `Content-Range` the resumable paths read, and the body
    /// is sent as octets rather than as JSON. Those two facts are the only difference from
    /// `post`, and they are a rule here rather than an argument: a PUT in this client is
    /// always part of a file, and part of a file is never JSON.
    ///
    /// `whole` is what the *file* weighs, not what this call carries. A server told the
    /// wrong total would believe the transfer finished early.
    void put(const QString &path, const QByteArray &body, qint64 from, qint64 whole,
             const QObject *caller, std::function<void(const Answer &)> then);

    /// The same, for a route that names which file inside a session the bytes belong to.
    /// Separately from the path and never spliced into it, for the reason `get` gives at
    /// length: a file called « Tome 1 & 2.cbz » loses half its name to an unencoded `&`.
    void put(const QString &path, const QUrlQuery &query, const QByteArray &body, qint64 from,
             qint64 whole, const QObject *caller, std::function<void(const Answer &)> then);

    /// A whole value replaced by the one given, as JSON — the PUT the contract uses for a
    /// reader's choice (`/series/{id}/reading-direction`), which is not part of any file.
    /// Apart from `put` because the two differ in the one thing a server reads first: what
    /// the body is.
    void set(const QString &path, const QByteArray &body, const QObject *caller,
             std::function<void(const Answer &)> then);

    /// Changes part of something that is already there. The verb the contract uses wherever
    /// a screen edits one field of many — a reading state, a sidecar — and never the one that
    /// creates. `sendCustomRequest` carries it, as it carries DELETE.
    void patch(const QString &path, const QByteArray &body, const QObject *caller,
               std::function<void(const Answer &)> then);

    /// Takes something back off the server. No body either way.
    ///
    /// The import needs it: abandoning a file has to reach the server, because the server
    /// keeps what nobody named — a proposal made and never answered holds the library's
    /// own space for good.
    void remove(const QString &path, const QObject *caller,
                std::function<void(const Answer &)> then);

    /// The same with a document, for the one removal that has to prove who asks: taking the
    /// code off carries the code it is now.
    void remove(const QString &path, const QByteArray &body, const QObject *caller,
                std::function<void(const Answer &)> then);

    /// An identifier as one segment of a path. They come from the server and are put into
    /// addresses the key rides to: one holding `/`, `..` or `?` would name another route.
    static QString segment(const QString &id);
    /// The route of a series' cover, and of a file's, under `address`: spelled here once
    /// where five screens assembled it each their own way.
    static QString seriesCover(const QString &address, const QString &id);
    static QString entryCover(const QString &address, const QString &id);

signals:
    void coverStampChanged();

private:
    int m_coverStamp = 0;
};
