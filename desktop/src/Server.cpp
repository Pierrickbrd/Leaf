#include "Server.h"

#include "Api.h"
#include "Pinning.h"
#include "Settings.h"
#include "Words.h"

#include <QDebug>

#include <QJsonObject>
#include <QJsonParseError>
#include <QMutex>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace {
/// How many requests may be waiting on the keyring at once.
///
/// Generous, because the answer is "every screen a run opens with" and there is no honest
/// number for that. It is a ceiling on a caller that does not know it is waiting — one
/// retrying on a timer appends for ever, and the whole queue is then replayed at once the
/// moment the keyring answers — not a budget anybody is meant to spend.
constexpr int MostWaiting = 32;
} // namespace

namespace {
/// The library the requests name, and the lock that guards it. Behind a function, not in the
/// namespace: a mutable global is read from every thread Qt loads pictures on, and one built
/// on first use cannot be reached before it exists.
struct Named {
    QMutex lock;
    QString id;
};

Named &named()
{
    static Named theOne;
    return theOne;
}
} // namespace

void Wire::setActiveLibrary(const QString &id)
{
    Named &mine = named();
    const QMutexLocker held(&mine.lock);
    mine.id = id;
}

QString Wire::activeLibrary()
{
    Named &mine = named();
    const QMutexLocker held(&mine.lock);
    return mine.id;
}

bool Wire::besideTheGate(const QString &path)
{
    // Prefixes: « /profile » is also `/profiles`, « /device » also `/devices` (which was listed
    // beside it, saying nothing more).
    static const std::array prefixes{u"/libraries"_s, u"/profile"_s, u"/device"_s,
                                     u"/health"_s,    u"/format"_s,  u"/link"_s};
    return std::ranges::any_of(
        prefixes, [&path](const QString &prefix) { return path.startsWith(prefix); });
}

Wire::Wire(Settings *settings, QObject *parent) : QObject(parent), m_settings(settings)
{
    // Asked at each handshake rather than copied now: the pin changes with the link, and a
    // manager holding the one it was built with would refuse the server it was just moved to.
    Pinning::guard(m_network, [settings] { return settings->fingerprint(); });

    // A key that changes is a reason to try again, and the only one. Nothing else the client
    // could do would make a refusal into an acceptance.
    connect(settings, &Settings::changed, this, [this] {
        m_stopped.clear();
        // And whatever was asked for before the settings had loaded is asked again. Taken
        // out of the list before it is walked: a request that still finds them unloaded goes
        // straight back in, and iterating a list being appended to does not end.
        const QList<Waiting> waiting = std::exchange(m_waiting, {});
        for (const Waiting &one : waiting) {
            // The screen that asked is gone, so there is nobody to answer. Silence is the
            // whole of it: `then` captured that screen, and calling it now reads freed
            // memory.
            if (!one.caller) {
                continue;
            }
            send({one.verb, one.path, one.encodedQuery, one.body, one.range,
                  one.octets},
                 one.caller, one.then, one.reading);
        }
    });
}

void Wire::whenLoaded(const QObject *caller, std::function<void()> then) const
{
    if (m_settings->loaded()) {
        then();
        return;
    }
    auto done = std::make_shared<QMetaObject::Connection>();
    *done = connect(m_settings, &Settings::changed, caller,
                    [this, done, then = std::move(then)] {
                        if (!m_settings->loaded())
                            return;
                        disconnect(*done);
                        then();
                    });
}

void Server::coverChanged()
{
    ++m_coverStamp;
    emit coverStampChanged();
}

Server *Server::create(QQmlEngine *engine, QJSEngine *)
{
    // Resolved here rather than handed in: a QML singleton is built by the engine with nothing
    // but the engine to go on. The type id resolves by now — QML asks for this the first time
    // a screen names it, long after the module was registered, which is the same reason `Boot`
    // reads the `Theme` back *after* `engine.load(...)` and not before.
    auto *settings =
        engine->singletonInstance<Settings *>(qmlTypeId("Leaf", 1, 0, "Settings"));
    if (!settings) {
        // Said out loud rather than crashed on: nothing covers a registration that stopped
        // resolving, and a client that cannot reach its own settings has nothing to ask
        // anybody. `Shelf` turns a missing server into a sentence on the screen.
        qWarning().noquote()
            << QStringLiteral("error resolving the Settings singleton — nothing can be asked "
                              "of the server");
        return nullptr;
    }
    return new Server(settings);
}

QString Wire::address() const
{
    return tidy(m_settings->address());
}

QString Server::seriesCover(const QString &address, const QString &id)
{
    return address + u"/series/"_s + segment(id) + u"/cover"_s;
}

QString Server::entryCover(const QString &address, const QString &id)
{
    return address + u"/entries/"_s + segment(id) + u"/cover"_s;
}

QString Server::segment(const QString &id)
{
    return QString::fromUtf8(QUrl::toPercentEncoding(id));
}

bool Wire::loopback(const QString &host)
{
    return host == QStringLiteral("127.0.0.1") || host == QStringLiteral("::1")
           || host.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0;
}

QString Wire::tidy(const QString &address)
{
    QString out = address.trimmed();
    if (out.isEmpty()) {
        return out;
    }
    if (!out.contains(QStringLiteral("://"))) {
        // https, not http. A key travels on every single request, and a server reached
        // without a proxy in front speaks TLS itself — see the server's own net::tls.
        out.prepend(QStringLiteral("https://"));
    }
    while (out.endsWith(u'/')) {
        out.chop(1);
    }
    return out;
}

void Server::get(const QString &path, const QObject *caller,
                 std::function<void(const Answer &)> then)
{
    get(path, QUrlQuery(), caller, std::move(then));
}

void Server::post(const QString &path, const QByteArray &body, const QObject *caller,
                  std::function<void(const Answer &)> then)
{
    send({"POST", path, QString(), body, {}}, caller, std::move(then));
}

void Server::get(const QString &path, const QUrlQuery &query, const QObject *caller,
                 std::function<void(const Answer &)> then)
{
    send({"GET", path, query.toString(QUrl::FullyEncoded), {}, {}}, caller, std::move(then));
}

void Server::remove(const QString &path, const QObject *caller,
                    std::function<void(const Answer &)> then)
{
    send({"DELETE", path, QString(), {}, {}}, caller, std::move(then));
}

void Server::remove(const QString &path, const QByteArray &body, const QObject *caller,
                    std::function<void(const Answer &)> then)
{
    send({"DELETE", path, QString(), body, {}, false}, caller, std::move(then));
}

void Server::patch(const QString &path, const QByteArray &body, const QObject *caller,
                   std::function<void(const Answer &)> then)
{
    send({"PATCH", path, QString(), body, {}}, caller, std::move(then));
}

void Server::getFile(const QString &path, const QObject *caller,
                     std::function<void(const Answer &)> then)
{
    send({"GET", path, QString(), {}, {}}, caller, std::move(then), Reading::Bytes);
}

void Server::download(const QString &path, const QObject *caller,
                      std::function<bool(const QByteArray &)> chunk,
                      std::function<void(const Answer &)> then)
{
    send({"GET", path, QString(), {}, {}, false, std::move(chunk)}, caller, std::move(then),
         Reading::Stream);
}

void Server::put(const QString &path, const QByteArray &body, qint64 from, qint64 whole,
                 const QObject *caller, std::function<void(const Answer &)> then)
{
    put(path, QUrlQuery(), body, from, whole, caller, std::move(then));
}

void Server::put(const QString &path, const QUrlQuery &query, const QByteArray &body,
                 qint64 from, qint64 whole, const QObject *caller,
                 std::function<void(const Answer &)> then)
{
    // `bytes 104857600-134217727/134217728` — inclusive at both ends, which is why the last
    // byte is one before the sum and not the sum. An empty body carries no range at all:
    // there is no such thing as a range of nothing, and the server reads its absence as
    // "from zero".
    QByteArray range;
    if (!body.isEmpty()) {
        range = "bytes " + QByteArray::number(from) + '-'
                + QByteArray::number(from + body.size() - 1) + '/'
                + QByteArray::number(whole);
    }
    send({"PUT", path, query.toString(QUrl::FullyEncoded), body, range, true}, caller, std::move(then));
}

void Server::set(const QString &path, const QByteArray &body, const QObject *caller,
                 std::function<void(const Answer &)> then)
{
    send({"PUT", path, QString(), body, {}, false}, caller, std::move(then));
}

std::optional<Wire::Answer> Wire::refusedAtOnce(const Sending &what) const
{
    // A caller that built its own query string has already lost the ampersands. Saying so
    // is better than encoding it twice or sending it broken.
    if (what.path.contains(u'?'))
        return Answer{0, {}, Words::queryBelongsApart()};
    if (!m_stopped.isEmpty())
        return Answer{0, {}, m_stopped};
    // A library the server has already said is closed is not asked again for what it holds. The
    // shelf, the covers and the search each asked once more, and each was answered the same
    // refusal — a wall of errors where one sentence is owed, and ten more guesses at a server
    // that is busy building the index.
    if (activeLibrary().isEmpty() && m_gate != Gate::Open && !besideTheGate(what.path)) {
        const bool shut = m_gate == Gate::Closed;
        return Answer{shut ? 423 : 503, {}, shut ? Words::libraryClosed() : Words::libraryOpening(),
                      {}, shut ? QString() : u"2"_s};
    }
    if (m_notBefore.isValid() && QDateTime::currentDateTime() < m_notBefore) {
        return Answer{0, {},
                      Words::waitingBeforeAsking(
                          int(QDateTime::currentDateTime().secsTo(m_notBefore)))};
    }
    return std::nullopt;
}

bool Wire::holdUntilLoaded(const Sending &what, const QPointer<const QObject> &alive,
                             std::function<void(const Answer &)> &then, Reading reading)
{
    // Nothing is decided while the keyring is still answering — see `Waiting`. Past this
    // point `missing()` speaks for certain, because it is silent only before `loaded`.
    if (m_settings->loaded())
        return false;
    // A download is not held back: its pieces are owed to someone who is watching them
    // arrive, and a queue of closures cannot hold that.
    if (what.chunks) {
        then({0, {}, Words::noLibrary()});
        return true;
    }
    if (m_waiting.size() >= MostWaiting) {
        // Said, and not held. A queue that quietly stops taking requests is a screen
        // waiting on an answer that was never going to come.
        then({0, {}, Words::tooManyWaiting()});
        return true;
    }
    // Already encoded when it was made into a `Sending` — see `Waiting::encodedQuery` for why
    // it is not the `QUrlQuery` itself. `FullyEncoded` is the only form that survives the
    // round trip: a `PrettyDecoded` query hands its own ampersands back to the parser.
    m_waiting.append({what.verb, what.path, what.query, what.body,
                      what.range, what.octets, reading, alive, std::move(then)});
    return true;
}

std::optional<Wire::Answer> Wire::unusableAddress(const QString &address) const
{
    if (address.isEmpty()) {
        // `trouble` empty is what `went()` reads as success, and nothing was sent at all: a
        // caller took a null document for an answer and showed an empty shelf as though the
        // server had said the library was empty, with nothing to display as an error. A
        // request that did not happen always says why — so the sentence below stands even
        // for the case `missing()` should have covered and did not.
        const QString said = m_settings->missing();
        return Answer{0, {}, said.isEmpty() ? Words::noLibrary() : said};
    }
    // The key is on every request, and in clear on a network it is anyone's who listens. The
    // refusal that `Link` and `Bond` make for an address typed in the application, made here
    // for one written by hand in the file or the environment (`LEAF_ADDRESS`), which neither
    // of them sees.
    if (const QUrl typed(address);
        typed.scheme() == QStringLiteral("http") && !loopback(typed.host()))
        return Answer{0, {}, Words::httpsElsewhere()};
    return std::nullopt;
}

void Wire::dress(QNetworkRequest &request, const Sending &what, const QString &library) const
{
    request.setRawHeader(KeyHeader, m_settings->key().toUtf8());
    if (!m_settings->kindKept())
        request.setRawHeader(KindHeader, Kind);
    if (!library.isEmpty())
        request.setRawHeader(LibraryHeader, library.toUtf8());
    // Never followed: the key is on this request, and a redirect names an address nobody
    // configured here. Qt carries custom headers across one, to another host as to the same, so
    // a server that answered with a 302 was handed the key by the client.
    // A Leaf server never redirects; the answer is the redirect itself, and says so.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(m_patience);

    // A body means something to send, and a server that reads a length. Set even when the
    // body is empty: `POST /scan` carries nothing, and a POST with no length at all is one
    // some proxies hold open waiting for it.
    if (what.verb != "GET") {
        // Part of a file is never JSON, and everything else this client sends is.
        request.setHeader(QNetworkRequest::ContentTypeHeader,
                          what.octets ? QByteArrayLiteral("application/octet-stream")
                                      : QByteArrayLiteral("application/json"));
    }
    if (!what.range.isEmpty()) {
        request.setRawHeader("Content-Range", what.range);
    }
}

void Wire::send(const Sending &what, const QObject *caller,
                  std::function<void(const Answer &)> then, Reading reading)
{
    // Nothing given is this client itself: the answer then stands for as long as the thing
    // that would send it, which is what every caller had before there was anything to say.
    QPointer<const QObject> alive(caller != nullptr ? caller : this);

    if (!m_settings)
        return;
    if (const auto refused = refusedAtOnce(what)) {
        then(*refused);
        return;
    }
    if (holdUntilLoaded(what, alive, then, reading))
        return;

    const QString address = tidy(m_settings->address());
    if (const auto unusable = unusableAddress(address)) {
        then(*unusable);
        return;
    }

    const QString library = activeLibrary();
    QUrl url(address + what.path);
    if (!what.query.isEmpty()) {
        url.setQuery(QUrlQuery(what.query));
    }
    QNetworkRequest request = Pinning::request(url);
    dress(request, what, library);
    Pinning::renew(m_network, m_settings->fingerprint());
    QNetworkReply *reply =
        what.verb == "GET" ? m_network.get(request)
                           : m_network.sendCustomRequest(request, what.verb, what.body);
    if (what.chunks) {
        // Taken as it comes, and only when it is the file: a refusal keeps its body for
        // `read`, which has the sentence the server gave. A reader that lags behind lets Qt
        // stop reading the socket past a megabyte, so a slow disk slows the transfer and
        // does not fill the memory.
        reply->setReadBufferSize(1 << 20);
        connect(reply, &QIODevice::readyRead, this, [reply, chunk = what.chunks] {
            if (const int status =
                    reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                status < 200 || status >= 300)
                return;
            if (!chunk(reply->readAll()))
                reply->abort();
        });
    }
    const auto flight = std::make_shared<const Flight>(
        what, alive, reading, library, m_settings->key(), address, std::move(then));
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, flight] { finished(reply, *flight); });
}

void Wire::finished(QNetworkReply *reply, const Flight &flight)
{
    const Sending &what = flight.what;
    reply->deleteLater();
    // Cancelled because the pin changed — a device just linked, or moved — and
    // not answered: shown, it read « Le serveur est injoignable — Operation
    // canceled » about a server nobody had asked anything yet. A question is
    // asked again of whatever the settings now name. A turn later and not from
    // here: this runs inside `renew`, whose next step drops the connections, and
    // a request started now would be orphaned by it and never finish.
    //
    // Only a question. A command may already have reached the server before the
    // cancel, and sending it twice is not this file's call to make.
    if (Pinning::renewed(reply) && what.verb == "GET" && !what.chunks) {
        QTimer::singleShot(0, this, [this, what, alive = flight.alive, reading = flight.reading,
                                     then = flight.then] {
            if (alive) {
                send(what, alive.data(), then, reading);
            }
        });
        return;
    }
    // A command is answered — but not as a failure of the server, which never
    // saw the cancel and may well have done what was asked. Said as what it is,
    // so the screen that sent it does not read « injoignable » about a library
    // that answers.
    if (Pinning::renewed(reply)) {
        if (flight.alive) {
            flight.then({0, {}, Words::cutShortByANewPin()});
        }
        return;
    }
    const Answer answer = read(reply, flight.reading);
    keepAccount(reply, answer, flight);
    // The bookkeeping above stands whoever asked: a refusal is a refusal, and a 429 is owed by
    // every request after it. The answer itself is the caller's, and there is nobody to hand
    // it to.
    if (!flight.alive) {
        return;
    }
    flight.then(answer);
}

void Wire::keepAccount(const QNetworkReply *reply, const Answer &answer, const Flight &flight)
{
    const Sending &what = flight.what;
    // Only for the key still held, at the address still used: a refusal on its
    // way back for a key since replaced, or from the address a device has just
    // moved away from, says nothing about the link as it now stands.
    const bool current =
        flight.key == m_settings->key() && flight.sentTo == tidy(m_settings->address());
    const bool keyRefused = answer.status == 403
                            && answer.body.object().value(QStringLiteral("error")).toString()
                                   == QStringLiteral("unknown key");
    // A device that must choose is refused by every route but two, and the refusal
    // is the same wherever it lands: said here, once, so that a screen which only
    // asked for a shelf does not have to know what to do with it.
    if (answer.status == 409 && current
        && answer.body.object().value(QStringLiteral("error")).toString()
               == QStringLiteral("choose a profile")) {
        emit mustChoose();
    }
    // Only the key's own refusal stops the client — the server's answer to no key
    // or one it does not know, which it counts towards its throttle. A route that
    // refuses this key a right (a read-only key asking to import, or to make a
    // code) answers that request alone: the key still opens everything else.
    // Whether it is still the library on screen that was asked: an answer from the one
    // just left says nothing about this one.
    if (const bool stillAsked = current && flight.library == activeLibrary();
        answer.status == 423 && stillAsked && !besideTheGate(what.path)) {
        emit flight.library.isEmpty() ? commonShut() : personalShut();
    } else if (answer.status == 503 && stillAsked && !besideTheGate(what.path)) {
        emit flight.library.isEmpty() ? commonOpening() : personalOpening();
    }
    if (keyRefused && current) {
        m_stopped = answer.trouble;
        emit keyUnknown();
    } else if (answer.status == 429 && what.verb != "GET"
               && what.path.startsWith(u"/libraries/"_s)) {
        // The brake on guesses at a password or a key, which is per device and runs
        // fifteen minutes: the screen that guessed says so and waits, and the rest of
        // the application, which asked nothing wrong, is not made to wait with it.
    } else if (answer.status == 429) {
        const int seconds = reply->rawHeader("Retry-After").toInt();
        m_notBefore = QDateTime::currentDateTime().addSecs(seconds > 0 ? seconds : 60);
    }
}

Wire::Answer Wire::read(QNetworkReply *reply, Reading reading) const
{
    const int status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // Refused for its certificate, which is not a server that is down: the server answered,
    // as somebody this device was not linked to. Said before anything else, because Qt's own
    // words for it — « the handshake failed » — read as a network hiccup worth retrying.
    if (Pinning::mismatched(reply)) {
        return {0, {}, Words::certificateMismatch()};
    }

    // Nothing came back at all: the machine is off, the name does not resolve, the system
    // refused a certificate nothing was pinned for. Said as what it is rather than as a code.
    if (status == 0) {
        return {0, {}, Words::unreachable(reply->errorString())};
    }

    // Another API: whatever it says, this client would read it by the wrong contract. Said
    // whatever the status, since the first thing asked may be refused. A server older than the
    // header says nothing, and is read as before.
    if (const QByteArray theirs = reply->rawHeader("Leaf-Api");
        !theirs.isEmpty() && theirs.toInt() != Api::Version) {
        return {0, {}, Words::otherApi(theirs.toInt(), Api::Version)};
    }

    // The server took the word this request carried, so it is not said again. Not for the
    // routes that never ask who is calling: an answer from them says nothing about a key.
    if (status >= 200 && status < 300 && reply->request().hasRawHeader(KindHeader)
        && !reply->url().path().startsWith(u"/format"_s)
        && !reply->url().path().startsWith(u"/link"_s)) {
        m_settings->keepKind();
    }

    // Cut short on the way: the status was already 200 when the connection went, and the
    // pieces handed over would pass for a whole file.
    if (reading == Reading::Stream && reply->error() != QNetworkReply::NoError
        && status >= 200 && status < 300) {
        return {0, {}, Words::unreachable(reply->errorString())};
    }

    const QByteArray bytes = reply->readAll();
    if (reading == Reading::Stream && status >= 200 && status < 300) {
        return {status, {}, {}, {}};
    }
    // An archive is not a document, and reading it as one would turn the one answer that
    // arrived whole into « the server said something this client cannot read ». A refusal
    // still carries its sentence in JSON, so only the successful answer is left alone.
    if (reading == Reading::Bytes && status >= 200 && status < 300) {
        return {status, {}, {}, bytes};
    }

    QJsonParseError fault{};
    const QJsonDocument body = QJsonDocument::fromJson(bytes, &fault);

    if (status >= 200 && status < 300) {
        if (fault.error != QJsonParseError::NoError && !bytes.isEmpty()) {
            return {status, {}, Words::unreadableAnswer()};
        }
        return {status, body, {}};
    }

    // The server says what went wrong in the body, and it is better wording than anything
    // invented here — it knows which of the three reasons a 403 had.
    const QString said = body.isObject()
                             ? body.object().value(QStringLiteral("error")).toString()
                             : QString();
    switch (status) {
    case 403:
        return {status, body,
                Words::keyRefused(said)};
    case 429: {
        const QString seconds = QString::fromUtf8(reply->rawHeader("Retry-After"));
        return {status, body, Words::tooManyWrongKeys(seconds), {}, seconds};
    }
    case 404: {
        const QString french = Words::serverSaid(said);
        const QString otherwise = said.isEmpty() ? Words::noSuchThing() : said;
        return {status, body, !french.isEmpty() ? french : otherwise};
    }
    case 423:
        return {status, body, Words::libraryClosed()};
    case 503:
        return {status, body, Words::libraryOpening(), {},
                QString::fromUtf8(reply->rawHeader("Retry-After"))};
    default:
        return {status, body,
                Words::serverAnswered(status, said)};
    }
}
