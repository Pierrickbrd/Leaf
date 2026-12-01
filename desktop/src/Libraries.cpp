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

Libraries::Libraries(Server *server, QObject *parent) : QObject(parent), m_server(server)
{
    m_poll.setInterval(PollEvery);
    connect(&m_poll, &QTimer::timeout, this, &Libraries::refresh);
    m_count.setInterval(1000);
    connect(&m_count, &QTimer::timeout, this, [this] {
        const int left = int(qMax<qint64>(0, QDateTime::currentDateTime().secsTo(m_until)));
        if (left == m_wait)
            return;
        m_wait = left;
        if (left == 0)
            m_count.stop();
        emit changed();
    });
    if (!m_server)
        return;
    // What the server said of the common library to any request at all, not only to ours: the
    // shelf asks first, and the answer is the news.
    connect(m_server, &Server::commonShut, this, [this] { setCommon(Server::Gate::Closed); });
    connect(m_server, &Server::commonOpening, this, [this] {
        setCommon(Server::Gate::Opening);
        startPolling();
    });
    connect(m_server, &Server::personalShut, this, [this] {
        if (!m_inPersonal)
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

QString Libraries::commonState() const
{
    switch (m_common) {
    case Server::Gate::Closed:
        return u"closed"_s;
    case Server::Gate::Opening:
        return u"opening"_s;
    case Server::Gate::Open:
        break;
    }
    return u"open"_s;
}

QString Libraries::personalState() const
{
    if (!m_listedPersonal)
        return u"none"_s;
    switch (m_personal) {
    case Api::LibraryState::Absent:
        return u"absent"_s;
    case Api::LibraryState::Open:
        return u"open"_s;
    case Api::LibraryState::Suspended:
        return u"suspended"_s;
    // `opening` is the common library's word; a personal one that says it, or a state this
    // client was not taught, is the narrowest: closed.
    case Api::LibraryState::Locked:
    case Api::LibraryState::Opening:
    case Api::LibraryState::Other:
        break;
    }
    return u"locked"_s;
}

bool Libraries::available() const
{
    // `suspended` is a library the profile lost the right to, kept for when it returns: the
    // button is not shown, because the profile may not enter it.
    return m_listedPersonal && m_personal != Api::LibraryState::Suspended;
}

void Libraries::setHeld(bool held)
{
    if (m_held == held)
        return;
    m_held = held;
    emit changed();
}

void Libraries::ask(Verb verb, const QString &path, const QJsonObject &body, const Then &ok)
{
    if (!m_server) {
        m_trouble = Words::notSetUp(Words::Asking::State);
        emit changed();
        return;
    }
    ++m_out;
    emit changed();

    const Then then = [this, ok](const Server::Answer &answer) {
        --m_out;
        ok(answer);
    };
    const QByteArray bytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    switch (verb) {
    case Verb::Get:
        m_server->get(path, this, then);
        break;
    case Verb::Post:
        m_server->post(path, bytes, this, then);
        break;
    case Verb::Put:
        m_server->set(path, bytes, this, then);
        break;
    case Verb::Delete:
        m_server->remove(path, this, then);
        break;
    }
}

bool Libraries::refusedAttempt(const Server::Answer &answer, const QString &wrong)
{
    m_refused = false;
    if (answer.went()) {
        m_trouble.clear();
        return false;
    }
    if (answer.status == 429) {
        // The brake of the guesses, not the client's own: said as a count that goes down, and
        // the field that took the guess stays shut for as long.
        brake(answer.retryAfter);
        m_trouble = Words::tooManyTries(answer.retryAfter);
    } else if (answer.status == 401) {
        m_refused = true;
        m_trouble = wrong;
    } else {
        m_trouble = answer.trouble;
    }
    emit changed();
    return true;
}

void Libraries::brake(const QString &seconds)
{
    const int left = seconds.toInt() > 0 ? seconds.toInt() : 60;
    m_until = QDateTime::currentDateTime().addSecs(left);
    m_wait = left;
    m_count.start();
}

void Libraries::take(const QList<Api::Library> &all)
{
    m_listedPersonal = false;
    for (const Api::Library &one : all) {
        if (one.kind == Api::LibraryKind::Common) {
            // Only the one fact the shelf cannot tell: it is being built. `locked` is not
            // news — a device that has an envelope opens it with its first request, and a
            // shelf that has not asked yet would be shown a closed door that is not one.
            if (one.state == Api::LibraryState::Opening) {
                setCommon(Server::Gate::Opening);
                startPolling();
            } else if (one.state == Api::LibraryState::Open && m_common != Server::Gate::Open) {
                setCommon(Server::Gate::Open);
            }
        } else if (one.kind == Api::LibraryKind::Personal) {
            m_listedPersonal = true;
            m_personal = one.state;
            m_personalId = one.id;
            m_color = one.color.value_or(QString());
        }
    }
    if (!m_listedPersonal) {
        m_personalId.clear();
        m_color.clear();
        // A profile that lost the right while inside it has nothing to be inside of.
        if (m_inPersonal)
            reduce();
    }
}

void Libraries::setCommon(Server::Gate gate)
{
    if (m_common == gate)
        return;
    const bool opened = gate == Server::Gate::Open;
    m_common = gate;
    m_server->setCommonGate(gate);
    if (gate != Server::Gate::Opening)
        m_poll.stop();
    emit changed();
    if (opened)
        emit commonOpened();
}

void Libraries::startPolling()
{
    if (!m_poll.isActive())
        m_poll.start();
}

void Libraries::refresh()
{
    ask(Verb::Get, u"/libraries"_s, {}, [this](const Server::Answer &answer) {
        if (!answer.went()) {
            m_trouble = answer.trouble;
            emit changed();
            return;
        }
        const Api::Read<QList<Api::Library>> read = Api::libraries(answer.body.object());
        if (!read.ok()) {
            m_trouble = read.trouble;
            emit changed();
            return;
        }
        take(*read.value);
        // A library just made, or recovered, is open on this device already; its id is what
        // this list is for.
        if (m_enterWhenListed && !m_personalId.isEmpty()) {
            m_enterWhenListed = false;
            activate(m_personalId);
        }
        emit changed();
    });
}

void Libraries::unlockCommon(const QString &typed)
{
    const std::optional<QString> key = Api::typedKey(typed);
    if (!key) {
        m_refused = true;
        m_trouble = Words::notARecoveryKey();
        emit changed();
        return;
    }
    if (m_wait > 0)
        return;
    m_refused = false;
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
    m_inPersonal = true;
    m_personalId = id;
    m_lastSign.restart();
    m_server->setActiveLibrary(id);
    // One stamp for every picture: the covers of the other library are asked again, and the
    // address they were asked under is not the one these are.
    m_server->coverChanged();
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);
    emit changed();
    emit switched();
}

void Libraries::enter(const QString &password)
{
    if (m_held || m_wait > 0 || m_inPersonal)
        return;
    m_refused = false;
    ask(Verb::Post, u"/libraries/personal/unlock"_s, QJsonObject{{u"password"_s, password}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::wrongPassword()))
                return;
            // 204 says nothing of which library it was, and there is one per profile: the
            // last list names it.
            if (m_personalId.isEmpty()) {
                m_enterWhenListed = true;
                refresh();
                return;
            }
            m_personal = Api::LibraryState::Open;
            activate(m_personalId);
        });
}

void Libraries::reduce()
{
    m_inPersonal = false;
    m_server->setActiveLibrary({});
    m_server->coverChanged();
    if (QCoreApplication::instance())
        QCoreApplication::instance()->removeEventFilter(this);
    m_personal = Api::LibraryState::Locked;
    emit changed();
    emit switched();
}

void Libraries::leave()
{
    if (!m_inPersonal || m_held)
        return;
    // Closed on the server first and whatever it answers: this device is out of the library
    // either way, and a request that failed leaves it to the thirty minutes.
    reduce();
    ask(Verb::Post, u"/libraries/personal/lock"_s, {}, [](const Server::Answer &) {});
}

void Libraries::panic()
{
    // Held like the button: the same rule everywhere, and the touch that is not a panic key
    // while a file is on its way is the one that does not orphan the upload.
    if (!m_inPersonal || m_held)
        return;
    emit panicked();
    leave();
}

void Libraries::create(const QString &password, const QString &color)
{
    ask(Verb::Post, u"/libraries/personal"_s,
        QJsonObject{{u"password"_s, password}, {u"color"_s, color}},
        [this, color](const Server::Answer &answer) {
            if (!answer.went()) {
                m_trouble = answer.status == 409 ? Words::alreadyHasAPersonalLibrary()
                                                 : answer.trouble;
                emit changed();
                return;
            }
            const Api::Read<QString> key = Api::recoveryKey(answer.body.object());
            if (!key.ok()) {
                m_trouble = key.trouble;
                emit changed();
                return;
            }
            m_trouble.clear();
            m_key = Api::groupedKey(*key.value);
            m_color = color;
            m_personal = Api::LibraryState::Open;
            m_listedPersonal = true;
            m_enterWhenListed = true;
            emit keyToShow();
            refresh();
        });
}

void Libraries::recover(const QString &typed, const QString &password)
{
    const std::optional<QString> key = Api::typedKey(typed);
    if (!key) {
        m_refused = true;
        m_trouble = Words::notARecoveryKey();
        emit changed();
        return;
    }
    if (m_wait > 0)
        return;
    ask(Verb::Post, u"/libraries/personal/recover"_s,
        QJsonObject{{u"recoveryKey"_s, *key}, {u"password"_s, password}},
        [this](const Server::Answer &answer) {
            if (refusedAttempt(answer, Words::recoveryKeyRefused()))
                return;
            const Api::Read<QString> fresh = Api::recoveryKey(answer.body.object());
            if (!fresh.ok()) {
                m_trouble = fresh.trouble;
                emit changed();
                return;
            }
            m_key = Api::groupedKey(*fresh.value);
            m_personal = Api::LibraryState::Open;
            m_enterWhenListed = true;
            emit keyToShow();
            refresh();
        });
}

void Libraries::changePassword(const QString &current, const QString &next)
{
    if (m_wait > 0)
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
                m_trouble = answer.trouble;
                emit changed();
                return;
            }
            m_trouble.clear();
            m_color = color;
            emit changed();
        });
}

void Libraries::remove(const QString &profileId)
{
    ask(Verb::Delete, u"/libraries/personal/"_s + Server::segment(profileId), {},
        [this](const Server::Answer &answer) {
            if (!answer.went()) {
                m_trouble = answer.trouble;
                emit changed();
                return;
            }
            if (m_inPersonal)
                reduce();
            refresh();
        });
}

void Libraries::forgetRefusal()
{
    if (!m_refused)
        return;
    m_refused = false;
    emit changed();
}

void Libraries::keyKept()
{
    if (m_key.isEmpty())
        return;
    m_key.clear();
    emit changed();
}

void Libraries::touch()
{
    if (!m_inPersonal)
        return;
    if (m_lastSign.isValid() && m_lastSign.elapsed() < m_signEvery)
        return;
    m_lastSign.restart();
    // The smallest question the personal library answers: one series of the shelf. Any request
    // that names the library is a sign to the server, and this is the cheapest that does.
    m_server->get(u"/series"_s, QUrlQuery(u"size=1"_s), this, [](const Server::Answer &) {});
}

bool Libraries::looksLikeAKey(const QString &typed) const
{
    return Api::typedKey(typed).has_value();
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
