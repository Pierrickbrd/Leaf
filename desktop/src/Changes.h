#pragma once

// What the server says has changed, so that nothing on screen waits to be asked again.
//
// One question held open: `GET /changes` comes back when a counter of the server has moved, or
// after twenty-five seconds with nothing to say, and is asked again at once. The answer names
// *that* a domain moved — the catalogue, this profile's reading, the profiles, the devices,
// the libraries, a scan — never what changed in it: whoever shows that domain loads it the way
// it loaded it the first time, so a value has one way onto a screen and not two.
//
// **Nothing is loaded here.** This object holds a token and six counters and says which moved.
// What to ask again, and whether to ask now or when the page comes back into view, is the
// window's to decide (`Main.qml`), because it alone knows what is on screen.
//
// **The first answer is a baseline, not a change.** Whoever started this has just loaded
// everything itself; announcing that the counters exist would load it all a second time.
//
// **A server that does not know the route is not an error.** An older one answers 404: `live`
// goes false and whatever used to ask on a timer keeps doing so (`Resume`), and the question is
// put again in five minutes, in case the server was updated meanwhile.
//
// Like `Resume`, it takes a `Server *` in tests and is a singleton only in the application.

#include "Api.h"
#include "Server.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>

#include <optional>

class Changes : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// Whether the server answers the question and the loop is turning. False before the first
    /// answer, while it is off, and for a server that does not know the route — which is when a
    /// timer elsewhere has to do what this does not.
    Q_PROPERTY(bool live READ live NOTIFY liveChanged)
    /// Whether the question is being asked at all. Off until the application has a library to
    /// ask about, and again off when it has none.
    Q_PROPERTY(bool listening READ listening WRITE setListening NOTIFY listeningChanged)

public:
    explicit Changes(Server *server, QObject *parent = nullptr);

    static Changes *create(QQmlEngine *engine, QJSEngine *);

    bool live() const { return m_live; }
    bool listening() const { return m_listening; }
    void setListening(bool on);

    /// Forgets where things stood and asks again from scratch, as for the first time: another
    /// library is on screen, or another profile is reading, and the counters held belong to the
    /// one left. What is still on the wire for it is dropped when it lands.
    Q_INVOKABLE void restart();
    /// Asks again at once, keeping what is held: the window came back to the front, and the
    /// question on the wire may be one that a sleeping machine or a dropped connection left
    /// waiting for a server that is no longer there. The server answers the old one, which is
    /// dropped here, and what moved meanwhile is said by the new one.
    Q_INVOKABLE void again();

    /// How long the server may hold a question, and the pauses between failures. For a test,
    /// which cannot wait twenty-five seconds for a server that has nothing to say.
    void setHold(int seconds) { m_hold = seconds; }
    void setPauses(int shortest, int longest, int unknown)
    {
        m_shortest = shortest;
        m_longest = longest;
        m_unknown = unknown;
    }

signals:
    void liveChanged();
    void listeningChanged();

    /// What the library holds: universes, works, editions, volumes, their metadata and covers.
    void catalogueMoved();
    /// Where this profile is in what it reads, and how it reads it. Another profile's reading
    /// is not said.
    void progressMoved();
    void profilesMoved();
    void devicesMoved();
    void librariesMoved();
    /// A scan or an import began, moved or ended.
    void scanMoved();

private:
    void ask();
    void took(const Server::Answer &answer);
    void announce(const Api::Changes &now);
    void askAgainIn(int milliseconds);
    void setLive(bool on);

    Server *m_server;
    bool m_listening = false;
    bool m_live = false;
    /// Moves with every restart: an answer that left under another is dropped.
    int m_generation = 0;
    bool m_asking = false;
    /// What the last answer said, or nothing before the first.
    std::optional<Api::Changes> m_last;
    int m_hold = 25;
    /// The pause after a first failure, doubled for each next one up to `m_longest`.
    int m_shortest = 2000;
    int m_longest = 30000;
    /// The pause before asking a server that did not know the route.
    int m_unknown = 5 * 60 * 1000;
    int m_pause = 0;
    QTimer m_later;
};
