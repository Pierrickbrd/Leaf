#include "Changes.h"

#include <QDebug>
#include <QJsonObject>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

Changes *Changes::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — nothing will be told "
                              "when another device changes something");
    }
    return new Changes(server);
}

Changes::Changes(Server *server, QObject *parent)
    : QObject(parent)
    , m_server(server)
{
    m_later.setSingleShot(true);
    connect(&m_later, &QTimer::timeout, this, &Changes::ask);
}

void Changes::setLive(bool on)
{
    if (on == m_live)
        return;
    m_live = on;
    emit liveChanged();
}

void Changes::setListening(bool on)
{
    if (on == m_listening)
        return;
    m_listening = on;
    if (on) {
        restart();
    } else {
        ++m_generation;
        m_later.stop();
        m_asking = false;
        m_last.reset();
        m_pause = 0;
        setLive(false);
    }
    emit listeningChanged();
}

void Changes::restart()
{
    ++m_generation;
    m_later.stop();
    m_asking = false;
    m_last.reset();
    m_pause = 0;
    if (m_listening)
        ask();
}

void Changes::again()
{
    if (!m_listening)
        return;
    ++m_generation;
    m_later.stop();
    m_asking = false;
    m_pause = 0;
    ask();
}

void Changes::askAgainIn(int milliseconds)
{
    if (m_listening)
        m_later.start(milliseconds);
}

void Changes::ask()
{
    if (!m_listening || !m_server || m_asking)
        return;
    // A server that has been refused for good is not asked a question it cannot answer: the
    // key is the one thing no pause mends, and every question counted against it is one the
    // server counts too.
    if (m_server->stopped())
        return;

    QUrlQuery query;
    if (m_last) {
        query.addQueryItem(u"since"_s, m_last->token);
        query.addQueryItem(u"wait"_s, QString::number(m_hold));
    }
    m_asking = true;
    const int mine = m_generation;
    m_server->get(u"/changes"_s, query, this, [this, mine](const Server::Answer &answer) {
        if (mine != m_generation)
            return;
        m_asking = false;
        took(answer);
    });
}

void Changes::took(const Server::Answer &answer)
{
    if (!answer.went()) {
        // A server older than the route: nothing to wait for, and a timer elsewhere does the
        // asking. Asked again in a while — the server may have been updated.
        if (answer.status == 404) {
            setLive(false);
            askAgainIn(m_unknown);
            return;
        }
        // Everything else is a pause that grows: a server that is down, a library that is shut
        // or being built, a throttle. Asking faster would not be answered sooner. The token is
        // kept, so that what moved meanwhile is said as soon as the server is back.
        setLive(false);
        const int retry = answer.retryAfter.toInt() * 1000;
        m_pause = m_pause == 0 ? m_shortest : std::min(m_pause * 2, m_longest);
        askAgainIn(std::max(m_pause, std::min(retry, m_longest)));
        return;
    }

    const QJsonObject body = answer.body.object();
    const Api::Read<Api::Changes> read = Api::changes(body);
    if (!read.ok()) {
        // Answered, and not understood: the same pause as a failure, and not a loop.
        setLive(false);
        m_pause = m_pause == 0 ? m_shortest : std::min(m_pause * 2, m_longest);
        askAgainIn(m_pause);
        return;
    }

    m_pause = 0;
    setLive(true);
    announce(*read.value);
    m_last = read.value;
    // At once: the server holds the question for as long as it has nothing to say, so asking
    // again is what waiting is.
    askAgainIn(0);
}

void Changes::announce(const Api::Changes &now)
{
    // The first answer is where things stand, not something that happened.
    if (!m_last || now.token == m_last->token)
        return;
    const Api::Changes &before = *m_last;
    // A counter only goes up. One that went down is a server that started over, and then
    // nothing it said before holds — a domain whose counter happens to read what it read
    // would be taken for unchanged.
    const bool startedOver = now.catalogue < before.catalogue || now.progress < before.progress
        || now.profiles < before.profiles || now.devices < before.devices
        || now.libraries < before.libraries || now.scan < before.scan;
    const auto moved = [&](qint64 was, qint64 is) { return startedOver || was != is; };

    if (moved(before.catalogue, now.catalogue))
        emit catalogueMoved();
    if (moved(before.progress, now.progress))
        emit progressMoved();
    if (moved(before.profiles, now.profiles))
        emit profilesMoved();
    if (moved(before.devices, now.devices))
        emit devicesMoved();
    if (moved(before.libraries, now.libraries))
        emit librariesMoved();
    if (moved(before.scan, now.scan))
        emit scanMoved();
}
