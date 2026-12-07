#include "Libraries.h"

#include "Words.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace {

/// How often the opening of a sealed common library is asked about: what the server itself
/// tells a client to wait (`Retry-After: 2`).
constexpr int PollEvery = 2000;
constexpr int WatchEvery = 30 * 1000;

QString personalName(const QString &id)
{
    return id.startsWith(u"personal:"_s) ? id : QString();
}

} // namespace

Libraries *Libraries::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote() << QStringLiteral(
            "error resolving the Server singleton — the libraries will not be asked");
    }
    return new Libraries(server);
}

LibraryLink::LibraryLink(Server *server, QObject *parent)
    : LibraryStanding(parent), m_server(server)
{
    m_count.setInterval(1000);
    connect(&m_count, &QTimer::timeout, this, [this] {
        const auto left =
            int(qMax<qint64>(0, QDateTime::currentDateTime().secsTo(state().until)));
        if (left == state().wait)
            return;
        state().wait = left;
        if (left == 0)
            m_count.stop();
        emit changed();
    });
}

Libraries::Libraries(Server *server, QObject *parent) : LibraryLink(server, parent)
{
    m_poll.setInterval(PollEvery);
    connect(&m_poll, &QTimer::timeout, this, &Libraries::refresh);
    // The server closes a library thirty minutes after the last request that names it, and says
    // so to nobody: a window left behind a locked screen would go on drawing it until the first
    // click met a 423. Asking the list, which is no activity to the server, learns it on time.
    m_watch.setInterval(WatchEvery);
    connect(&m_watch, &QTimer::timeout, this, [this] {
        if (!m_told)
            refresh();
    });
    if (!server)
        return;
    // What the server said of the common library to any request at all, not only to ours: the
    // shelf asks first, and the answer is the news.
    connect(server, &Server::commonShut, this, [this] { setCommon(Server::Gate::Closed); });
    connect(server, &Server::commonOpening, this, [this] {
        setCommon(Server::Gate::Opening);
        startPolling();
    });
    // The library on screen answers that it is being opened: asked while the unlock waited for
    // it, or after an answer that said so. The list is asked until it says `open`.
    connect(server, &Server::personalOpening, this, [this] {
        if (!state().inPersonal || state().personal == Api::LibraryState::Opening)
            return;
        state().personal = Api::LibraryState::Opening;
        startPolling();
        emit changed();
    });
    connect(server, &Server::personalShut, this, [this] {
        if (!state().inPersonal)
            return;
        reduce();
        emit lockedByServer();
    });
}

Libraries::~Libraries()
{
    // A static the covers read from any thread: left set, the next window's covers would ask
    // for a library nobody on screen is in.
    Server::setActiveLibrary({});
}

QString LibraryStanding::commonState() const
{
    using enum Server::Gate;
    switch (m_state.common) {
    case Closed:
        return u"closed"_s;
    case Opening:
        return u"opening"_s;
    case Open:
        break;
    }
    return u"open"_s;
}

QString LibraryStanding::personalState() const
{
    if (!m_state.listedPersonal)
        return u"none"_s;
    using enum Api::LibraryState;
    switch (m_state.personal) {
    case Absent:
        return u"absent"_s;
    case Open:
        return u"open"_s;
    case Suspended:
        return u"suspended"_s;
    // Right password, index still being built: the page that says so, not the closed door.
    case Opening:
        return u"opening"_s;
    // A state this client was not taught is the narrowest: closed.
    case Locked:
    case Other:
        break;
    }
    return u"locked"_s;
}

bool LibraryStanding::available() const
{
    // `suspended` is a library the profile lost the right to, kept for when it returns: the
    // button is not shown, because the profile may not enter it.
    return m_state.listedPersonal && m_state.personal != Api::LibraryState::Suspended;
}

void LibraryStanding::setHeld(bool held)
{
    if (m_state.held == held)
        return;
    m_state.held = held;
    emit changed();
}

void LibraryLink::ask(Verb verb, const QString &path, const QJsonObject &body, const Then &ok)
{
    if (!m_server) {
        state().trouble = Words::notSetUp(Words::Asking::State);
        emit changed();
        return;
    }
    ++state().out;
    emit changed();

    const Then then = [this, ok](const Server::Answer &answer) {
        --state().out;
        ok(answer);
    };
    const QByteArray bytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    switch (verb) {
    case Verb::Get:
        server()->get(path, this, then);
        break;
    case Verb::Post:
        server()->post(path, bytes, this, then);
        break;
    case Verb::Put:
        server()->set(path, bytes, this, then);
        break;
    case Verb::Delete:
        server()->remove(path, this, then);
        break;
    }
}

bool LibraryLink::refusedAttempt(const Server::Answer &answer, const QString &wrong)
{
    state().refused = false;
    if (answer.went()) {
        state().trouble.clear();
        return false;
    }
    if (answer.status == 429) {
        // The brake of the guesses, not the client's own: said as a count that goes down, and
        // the field that took the guess stays shut for as long.
        brake(answer.retryAfter);
        state().trouble = Words::tooManyTries(answer.retryAfter);
    } else if (answer.status == 401) {
        state().refused = true;
        state().trouble = wrong;
    } else {
        state().trouble = answer.trouble;
    }
    emit changed();
    return true;
}

void LibraryLink::brake(const QString &seconds)
{
    const int left = seconds.toInt() > 0 ? seconds.toInt() : 60;
    state().until = QDateTime::currentDateTime().addSecs(left);
    state().wait = left;
    m_count.start();
}

void Libraries::take(const QList<Api::Library> &all)
{
    state().listedPersonal = false;
    bool closedUnderUs = false;
    bool nowOpen = false;
    for (const Api::Library &one : all) {
        if (one.kind == Api::LibraryKind::Common) {
            // Only the one fact the shelf cannot tell: it is being built. `locked` is not
            // news — a device that has an envelope opens it with its first request, and a
            // shelf that has not asked yet would be shown a closed door that is not one.
            if (one.state == Api::LibraryState::Opening) {
                setCommon(Server::Gate::Opening);
                startPolling();
            } else if (one.state == Api::LibraryState::Open
                       && state().common != Server::Gate::Open) {
                setCommon(Server::Gate::Open);
            }
        } else if (one.kind == Api::LibraryKind::Personal) {
            state().listedPersonal = true;
            // Up now what was being built: the screens drawn under the page are asked again.
            if (state().inPersonal && state().personal == Api::LibraryState::Opening
                && one.state == Api::LibraryState::Open)
                nowOpen = true;
            const bool shut = state().inPersonal && one.state == Api::LibraryState::Locked;
            state().personal = one.state;
            state().personalId = one.id;
            closedUnderUs = closedUnderUs || shut;
            state().color = one.color.value_or(QString());
        }
    }
    if (!state().listedPersonal) {
        state().personalId.clear();
        state().color.clear();
        // A profile that lost the right while inside it has nothing to be inside of.
        if (state().inPersonal)
            reduce();
    } else if (closedUnderUs) {
        reduce();
        emit lockedByServer();
    } else if (nowOpen) {
        stopPollingUnlessOpening();
        emit personalOpened();
    }
}

void Libraries::setCommon(Server::Gate gate)
{
    if (state().common == gate)
        return;
    const bool opened = gate == Server::Gate::Open;
    state().common = gate;
    server()->setCommonGate(gate);
    if (gate != Server::Gate::Opening)
        m_poll.stop();
    emit changed();
    if (opened)
        emit commonOpened();
}

void Libraries::stopPollingUnlessOpening()
{
    if (state().common != Server::Gate::Opening
        && !(state().inPersonal && state().personal == Api::LibraryState::Opening))
        m_poll.stop();
}

void Libraries::startPolling()
{
    if (!m_poll.isActive())
        m_poll.start();
}

void Libraries::setTold(bool on)
{
    if (on == m_told)
        return;
    m_told = on;
    emit toldChanged();
}

void Libraries::refresh()
{
    // Armed for the list asked now, and for no other: one asked before the library existed
    // cannot name it, and must not spend the arming. A list that did not come, or that names
    // no personal library, used to leave it armed, and the next refresh — a scan, a lock —
    // entered a library nobody had asked to enter at that moment.
    const bool enterNow = state().enterWhenListed;
    ask(Verb::Get, u"/libraries"_s, {}, [this, enterNow](const Server::Answer &answer) {
        if (enterNow)
            state().enterWhenListed = false;
        if (!answer.went()) {
            state().trouble = answer.trouble;
            emit changed();
            return;
        }
        const Api::Read<QList<Api::Library>> read = Api::libraries(answer.body.object());
        if (!read.ok()) {
            state().trouble = read.trouble;
            emit changed();
            return;
        }
        take(*read.value);
        // A library just made, or recovered, is open on this device already; its id is what
        // this list is for.
        if (enterNow && !state().personalId.isEmpty()) {
            activate(state().personalId);
        }
        emit changed();
    });
}

void Libraries::unlockCommon(const QString &typed)
{
    const std::optional<QString> key = Api::typedKey(typed);
    if (!key) {
        state().refused = true;
        state().trouble = Words::notARecoveryKey();
        emit changed();
        return;
    }
    if (state().wait > 0)
        return;
    state().refused = false;
    ask(Verb::Post, u"/libraries/common/unlock"_s, QJsonObject{{u"recoveryKey"_s, *key}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::recoveryKeyRefused()))
                return;
            // 202: being opened, and 204: it already was. Either way the server decides when
            // it is over, and `GET /libraries` says.
            if (answer.status == 202) {
                setCommon(Server::Gate::Opening);
                startPolling();
            } else {
                setCommon(Server::Gate::Open);
            }
            emit changed();
        });
}

void Libraries::activate(const QString &id)
{
    if (personalName(id).isEmpty())
        return;
    state().inPersonal = true;
    state().personalId = id;
    m_lastSign.restart();
    m_watch.start();
    Server::setActiveLibrary(id);
    // One stamp for every picture: the covers of the other library are asked again, and the
    // address they were asked under is not the one these are.
    server()->coverChanged();
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);
    emit changed();
    emit switched();
}

void Libraries::enter(const QString &password)
{
    if (state().held || state().wait > 0 || state().inPersonal)
        return;
    state().refused = false;
    ask(Verb::Post, u"/libraries/personal/unlock"_s, QJsonObject{{u"password"_s, password}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::wrongPassword()))
                return;
            // 204 says nothing of which library it was, and there is one per profile: the
            // last list names it.
            if (state().personalId.isEmpty()) {
                state().enterWhenListed = true;
                refresh();
                return;
            }
            // 202: the password was right and the library is still being built, which takes
            // minutes for a big one. The device is in, a page says so, and the list is asked
            // until it says `open`.
            const bool building = answer.status == 202;
            state().personal =
                building ? Api::LibraryState::Opening : Api::LibraryState::Open;
            activate(state().personalId);
            if (building)
                startPolling();
        });
}

void Libraries::reduce()
{
    m_watch.stop();
    if (state().common != Server::Gate::Opening)
        m_poll.stop();
    state().inPersonal = false;
    Server::setActiveLibrary({});
    server()->coverChanged();
    if (QCoreApplication::instance())
        QCoreApplication::instance()->removeEventFilter(this);
    state().personal = Api::LibraryState::Locked;
    emit changed();
    emit switched();
}

void Libraries::leave()
{
    if (!state().inPersonal || state().held)
        return;
    // Closed on the server first and whatever it answers: this device is out of the library
    // either way, and a request that failed leaves it to the thirty minutes.
    reduce();
    ask(Verb::Post, u"/libraries/personal/lock"_s, {}, [this](const Server::Answer &) {
        // Nothing to do with the answer: the device has left whatever the server said. Only
        // those who waited for it are told, so that closing the window can follow.
        emit left();
    });
}

void Libraries::panic()
{
    // Held like the button: the same rule everywhere, and the touch that is not a panic key
    // while a file is on its way is the one that does not orphan the upload.
    if (!state().inPersonal || state().held)
        return;
    emit panicked();
    leave();
}

void Libraries::create(const QString &password, const QString &color)
{
    ask(Verb::Post, u"/libraries/personal"_s,
        QJsonObject{{u"password"_s, password}, {u"color"_s, color}},
        [this, color](const Server::Answer &answer) { created(color, answer); });
}

void Libraries::created(const QString &color, const Server::Answer &answer)
{
    if (!answer.went()) {
        state().trouble =
            answer.status == 409 ? Words::alreadyHasAPersonalLibrary() : answer.trouble;
        emit changed();
        return;
    }
    const Api::Read<QString> key = Api::recoveryKey(answer.body.object());
    if (!key.ok()) {
        state().trouble = key.trouble;
        emit changed();
        return;
    }
    state().trouble.clear();
    state().key = Api::groupedKey(*key.value);
    state().color = color;
    state().personal = Api::LibraryState::Open;
    state().listedPersonal = true;
    state().enterWhenListed = true;
    emit keyToShow();
    refresh();
}

void Libraries::recover(const QString &typed, const QString &password)
{
    const std::optional<QString> key = Api::typedKey(typed);
    if (!key) {
        state().refused = true;
        state().trouble = Words::notARecoveryKey();
        emit changed();
        return;
    }
    if (state().wait > 0)
        return;
    ask(Verb::Post, u"/libraries/personal/recover"_s,
        QJsonObject{{u"recoveryKey"_s, *key}, {u"password"_s, password}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::recoveryKeyRefused()))
                return;
            const Api::Read<QString> fresh = Api::recoveryKey(answer.body.object());
            if (!fresh.ok()) {
                state().trouble = fresh.trouble;
                emit changed();
                return;
            }
            state().key = Api::groupedKey(*fresh.value);
            state().personal = Api::LibraryState::Open;
            state().enterWhenListed = true;
            emit keyToShow();
            refresh();
        });
}

void Libraries::changePassword(const QString &current, const QString &next)
{
    if (state().wait > 0)
        return;
    ask(Verb::Put, u"/libraries/personal/password"_s,
        QJsonObject{{u"current"_s, current}, {u"next"_s, next}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::wrongPassword()))
                return;
            emit changed();
        });
}

void Libraries::chooseColor(const QString &color)
{
    ask(Verb::Put, u"/libraries/personal/color"_s, QJsonObject{{u"color"_s, color}},
        [this, color](const Server::Answer &answer) {
            if (!answer.went()) {
                state().trouble = answer.trouble;
                emit changed();
                return;
            }
            state().trouble.clear();
            state().color = color;
            emit changed();
        });
}

void Libraries::remove(const QString &profileId)
{
    ask(Verb::Delete, u"/libraries/personal/"_s + Server::segment(profileId), {},
        [this](const Server::Answer &answer) {
            if (!answer.went()) {
                state().trouble = answer.trouble;
                emit changed();
                return;
            }
            if (state().inPersonal)
                reduce();
            refresh();
        });
}

void Libraries::forgetRefusal()
{
    if (!state().refused)
        return;
    state().refused = false;
    emit changed();
}

void Libraries::keyKept()
{
    if (state().key.isEmpty())
        return;
    state().key.clear();
    emit changed();
}

void Libraries::touch()
{
    if (!state().inPersonal)
        return;
    if (m_lastSign.isValid() && m_lastSign.elapsed() < m_signEvery)
        return;
    m_lastSign.restart();
    // The smallest question the personal library answers: one series of the shelf. Any request
    // that names the library is a sign to the server, and this is the cheapest that does.
    server()->get(u"/series"_s, QUrlQuery(u"size=1"_s), this, [](const Server::Answer &) {
        // Nothing to read: the request is the sign of life, whatever it answers.
    });
}

bool Libraries::eventFilter(QObject *, QEvent *event)
{
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
        touch();
        break;
    default:
        break;
    }
    return false;
}
