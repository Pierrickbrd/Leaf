#pragma once

// Which library is read: the common one, or the personal one of the profile.
//
// The server keeps both and decides every opening; this holds what it last said and turns it
// into the few questions a screen asks. A request names its library with a header
// (`X-Leaf-Library`), and the one thing that header has to do is follow what is on screen, so
// it is set here, when the personal library is entered or left, and nowhere else.
//
// **The common library can be sealed.** Until a device opens it, every route that reads it
// answers 423, and while it opens, 503 with a `Retry-After`. `Server` turns those into a gate:
// once one has been met, nothing that reads is sent again until this says the library is open
// — an index that is not there is never asked for, and a shelf that would have shown a wall
// of errors shows the screen that explains. This opens the gate: with the recovery key the
// principal types, or by polling `GET /libraries` while the server builds the index.
//
// **`GET /scan` is not the poll.** It is a route that reads, so the
// gate answers it 503 as well, and its state has no progress to read — IDLE, RUNNING, DONE.
// `GET /libraries` is answered throughout and says `opening` until it is over; the screen
// that waits shows a bar that moves and no percentage, because there is none to show.
//
// **The personal library is entered with a password every time, and left without one.**
// Leaving locks it on the server (the key is let go of at once), purges what was drawn of it —
// the covers are asked again under a new stamp, so no picture of the other library survives —
// and says so, for the shelf to be read again.

#include "Api.h"
#include "Server.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>
#include <QVariantMap>

#include <functional>

class LibraryStanding : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    /// `open`, `closed` or `opening`: the common library as this device last met it.
    Q_PROPERTY(QString commonState READ commonState NOTIFY changed)
    /// `none` (this profile may not have one, or the server did not list it), `absent`,
    /// `locked`, `open` or `suspended`.
    Q_PROPERTY(QString personalState READ personalState NOTIFY changed)
    /// Whether this profile may have a personal library at all: the button that opens it is
    /// shown to nobody else, and the guide of commands does not name it.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// Whether the library on screen is the personal one.
    Q_PROPERTY(bool inPersonal READ inPersonal NOTIFY changed)
    /// The palette the personal library wears, whether or not it is the one on screen; empty
    /// before one is made.
    Q_PROPERTY(QString personalColor READ personalColor NOTIFY changed)
    /// The palette of what is on screen: the personal colour inside it, empty in the common
    /// library, which keeps the application's own green.
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    /// The switch is held: an import is out, and a library is not left or entered under it.
    Q_PROPERTY(bool held READ held WRITE setHeld NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    /// What went wrong last, in words; empty after a request that went.
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)
    /// The last key or password typed was not the one. Cleared by the next attempt.
    Q_PROPERTY(bool refused READ refused NOTIFY changed)
    /// Seconds left of the brake the server put on guesses, counted down here: a field that
    /// is disabled for as long, and a sentence that says how long, instead of a person who
    /// types the key again into a wall.
    Q_PROPERTY(int waitSeconds READ waitSeconds NOTIFY changed)
    /// The recovery key, grouped as the server wrote it, from the moment a library is made (or
    /// its password recovered) until the window that shows it is closed. Never kept further.
    Q_PROPERTY(QString recoveryKey READ recoveryKey NOTIFY changed)

public:
    using QObject::QObject;

    QString commonState() const;
    QString personalState() const;
    bool available() const;
    bool inPersonal() const { return m_state.inPersonal; }
    QString personalColor() const { return m_state.color; }
    QString accent() const { return m_state.inPersonal ? m_state.color : QString(); }
    bool held() const { return m_state.held; }
    void setHeld(bool held);
    bool busy() const { return m_state.out > 0; }
    QString trouble() const { return m_state.trouble; }
    bool refused() const { return m_state.refused; }
    int waitSeconds() const { return m_state.wait; }
    QString recoveryKey() const { return m_state.key; }

signals:
    void changed();
    /// The library on screen is another one: the shelf, the series and everything drawn of
    /// the one before is stale.
    void switched();
    /// The personal library that was being built is up: what was asked of it meanwhile is asked again.
    void personalOpened();
    /// The common library has finished opening, or a key opened it: what the gate held back
    /// can be asked.
    void commonOpened();
    /// `panic()` was pressed in the personal library: windows and the reader close.
    void panicked();
    /// The server closed the personal library by itself — thirty minutes without a sign.
    void lockedByServer();
    /// `leave()`'s lock request has been answered, or has failed: the server is done with this
    /// device's session, or will be within the thirty minutes. What waits to quit hangs on it.
    void left();
    /// A personal library was made, or its password recovered: it is open, and the key is to
    /// be shown.
    void keyToShow();

protected:
    /// What this device knows of the libraries, in one value. Read by the properties above and
    /// written by the layers that ask the server: a struct handed out by name, not a dozen
    /// fields their derived classes could reach into one by one.
    struct Standing {
        Server::Gate common = Server::Gate::Open;
        Api::LibraryState personal = Api::LibraryState::Other;
        bool listedPersonal = false;
        QString personalId;
        QString color;
        bool inPersonal = false;
        bool held = false;
        bool refused = false;
        /// A made or recovered library has to be entered once the server has said its id.
        bool enterWhenListed = false;
        int out = 0;
        int wait = 0;
        QString trouble;
        QString key;
        QDateTime until;
    };

    Standing &state() { return m_state; }

private:
    Standing m_state;
};

/// What asks the server for the libraries and says how it went: the request, the answer that
/// is a refusal, and the brake the server puts on guesses. Apart from `Libraries`, which is the
/// list of things a screen does, because the two were one class of fifty-two methods.
class LibraryLink : public LibraryStanding
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    explicit LibraryLink(Server *server, QObject *parent);

protected:
    using Then = std::function<void(const Server::Answer &)>;
    enum class Verb { Get, Post, Put, Delete };

    Server *server() const { return m_server; }

    void ask(Verb verb, const QString &path, const QJsonObject &body, const Then &ok);
    /// What every route that takes a password or a key answers wrongly the same way.
    bool refusedAttempt(const Server::Answer &answer, const QString &wrong);

private:
    void brake(const QString &seconds);

    Server *m_server;
    QTimer m_count;
};

class Libraries : public LibraryLink
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Libraries(Server *server, QObject *parent = nullptr);
    ~Libraries() override;

    static Libraries *create(QQmlEngine *engine, QJSEngine *);

    /// Asks which libraries this device may open, and where the common one stands.
    Q_INVOKABLE void refresh();
    /// The recovery key typed on a sealed common library — any case, with or without the
    /// dashes. A text that is not a key at all is refused here and costs the server nothing.
    Q_INVOKABLE void unlockCommon(const QString &typed);
    /// Opens the personal library with its password and reads it from now on. Nothing is sent
    /// while the switch is held or the brake is on.
    Q_INVOKABLE void enter(const QString &password);
    /// Back to the common library: locks the personal one, forgets what it drew.
    Q_INVOKABLE void leave();
    /// The key that leaves at once, wherever one is: `leave()`, and a signal for the windows
    /// to close behind it. Without effect in the common library.
    Q_INVOKABLE void panic();
    Q_INVOKABLE void create(const QString &password, const QString &color);
    /// A forgotten password: the recovery key opens the library, and a new password replaces it.
    Q_INVOKABLE void recover(const QString &typed, const QString &password);
    Q_INVOKABLE void changePassword(const QString &current, const QString &next);
    Q_INVOKABLE void chooseColor(const QString &color);
    /// The principal's, and irreversible: the library, its keys and every session go.
    Q_INVOKABLE void remove(const QString &profileId);
    /// Something was typed since the last refusal: the field is no longer in error.
    Q_INVOKABLE void forgetRefusal();
    /// The window that showed the recovery key is shut.
    Q_INVOKABLE void keyKept();
    /// A sign of life, at most one a minute while the personal library is on screen. Called on
    /// its own for every key and click; it is here for a test and for what has no event.
    Q_INVOKABLE void touch();

    /// Seconds between two signs of life: a minute, shortened by a test that cannot wait one.
    void setSignEvery(int milliseconds) { m_signEvery = milliseconds; }
    void setWatchEvery(int milliseconds) { m_watch.setInterval(milliseconds); }

    /// Whether the server says by itself when the list of libraries moves (`Changes`): then the
    /// timer that asked it every half minute, to learn that the server had closed the personal
    /// library, has nothing left to learn and stays quiet. It asks again the moment the server
    /// stops saying — an older one, or a connection that dropped.
    Q_PROPERTY(bool told READ told WRITE setTold NOTIFY toldChanged)
    bool told() const { return m_told; }
    void setTold(bool on);

    /// Whether `typed` is a recovery key, as the server reads one: 52 symbols of its alphabet,
    /// in any case, `O` read as 0 and `I` and `L` as 1, dashes and spaces ignored.
    Q_INVOKABLE bool looksLikeAKey(const QString &typed) const;

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void toldChanged();

private:
    void take(const QList<Api::Library> &all);
    void setCommon(Server::Gate gate);
    void activate(const QString &id);
    void reduce();
    void startPolling();
    void stopPollingUnlessOpening();
    /// What the server answered the making of a personal library in `color`.
    void created(const QString &color, const Server::Answer &answer);

    QTimer m_poll;
    /// Asks the list while inside a personal library, to learn that the server closed it.
    QTimer m_watch;
    bool m_told = false;
    QElapsedTimer m_lastSign;
    /// The server closes a library after thirty minutes without a request that names it; a
    /// minute is a thirtieth of that and costs one tiny request, where one per key press would
    /// be a request for every letter typed.
    qint64 m_signEvery = 60 * 1000;
};
