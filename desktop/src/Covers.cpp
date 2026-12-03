#include "Covers.h"

#include "Pinning.h"
#include "Server.h"
#include "Settings.h"

#include <QDebug>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QMetaObject>
#include <QQmlEngine>

using namespace Qt::StringLiterals;

namespace {

/// The port a scheme means when nobody wrote one.
int usual(const QString &scheme)
{
    if (scheme == u"https"_s) {
        return 443;
    }
    if (scheme == u"http"_s) {
        return 80;
    }
    return -1;
}

/// The engine's network manager, with one thing added.
class Keyed : public QNetworkAccessManager
{
public:
    Keyed(Covers *covers, QObject *parent)
        : QNetworkAccessManager(parent)
        , m_covers(covers)
    {
    }

protected:
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request,
                                 QIODevice *outgoing) override
    {
        // Here, on this manager's own thread, because `clearConnectionCache` belongs to it.
        Pinning::renew(*this, m_covers ? m_covers->pin() : QString());
        // Through `Pinning`, like every request of this client: QML hands in its own, which
        // would take HTTP/2 when offered.
        QNetworkRequest carried = Pinning::request(request);
        // Asked of the factory each time rather than held: the address and the key both change
        // — the keyring answers after the run has started, and the settings screen can change
        // them again — and a manager built at the first cover would carry whatever was true
        // then for the rest of the session. `carry` answers from a copy taken on the
        // factory's own thread, because this runs on whichever thread Qt loads an image on.
        if (QByteArray key; m_covers && m_covers->carry(request.url(), key)) {
            carried.setRawHeader(Server::KeyHeader, key);
            // The library the page is in. A cover asked without it is the common library's, and
            // a personal one's would be answered 403 as somebody else's.
            if (const QString library = Server::activeLibrary(); !library.isEmpty())
                carried.setRawHeader(Server::LibraryHeader, library.toUtf8());
            // Never followed with the key on it: Qt carries a request's headers across a
            // redirect, to another host as to the same, so the server of the library could
            // hand the key to any address by answering a cover with a 302.
            carried.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                 QNetworkRequest::ManualRedirectPolicy);
        }
        return QNetworkAccessManager::createRequest(operation, carried, outgoing);
    }

private:
    QPointer<Covers> m_covers;
};

} // namespace

Covers::Covers(QQmlEngine *engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    // Not now — "Leaf" is not a resolvable module until the engine has loaded, and this is
    // built before that on purpose. Queued, so it lands on this thread once the loop turns.
    QMetaObject::invokeMethod(this, [this] { resolve(); }, Qt::QueuedConnection);
}

Covers::Covers(Settings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    follow();
}

QNetworkAccessManager *Covers::create(QObject *parent)
{
    auto *network = new Keyed(this, parent);
    // The same pin as `Server`'s: a cover carries the key too. Read from the copy `take`
    // keeps, because this manager answers on whichever thread Qt loads an image on, and
    // reaching into `Settings` from there is the heap corruption `resolve` describes.
    // Every https fetch of this manager is held to the pin, the server's or not, on purpose:
    // what it cannot place is refused rather than trusted — closed, never open.
    Pinning::guard(*network, [covers = QPointer<Covers>(this)] {
        return covers ? covers->pin() : QString();
    });
    return network;
}

QString Covers::pin() const
{
    const QMutexLocker held(&m_lock);
    return m_fingerprint;
}

Settings *Covers::settings() const
{
    return m_settings;
}

void Covers::resolve()
{
    if (!m_settings && m_engine) {
        m_settings =
            m_engine->singletonInstance<Settings *>(qmlTypeId("Leaf", 1, 0, "Settings"));
        if (!m_settings) {
            // Nothing else catches this. Every cover would come back 403 and the grid would
            // look like a library of broken files rather than a client that lost its key.
            qWarning().noquote()
                << QStringLiteral("error resolving the Settings singleton — covers will be "
                                  "asked for without a key");
        }
    }
    follow();
}

void Covers::follow()
{
    if (m_settings) {
        connect(m_settings, &Settings::changed, this, &Covers::take, Qt::UniqueConnection);
    }
    take();
}

void Covers::take()
{
    const QMutexLocker held(&m_lock);
    m_address = m_settings ? m_settings->address() : QString();
    m_key = m_settings ? m_settings->key() : QString();
    m_fingerprint = m_settings ? m_settings->fingerprint() : QString();
}

bool Covers::carry(const QUrl &url, QByteArray &key) const
{
    QString address;
    {
        const QMutexLocker held(&m_lock);
        if (m_address.isEmpty()) {
            return false;
        }
        address = m_address;
        key = m_key.toUtf8();
    }
    if (sameServer(url, QUrl(Server::tidy(address)))) {
        return true;
    }
    key.clear();
    return false;
}

bool Covers::sameServer(const QUrl &one, const QUrl &other)
{
    // No host is not a host that matches no host. An unconfigured client has an empty address,
    // and the engine fetches plenty that carries no host either — `qrc:`, `file:`, the empty
    // `source:` of a tile whose row has not arrived. Every one of those would be told the key.
    if (one.host().isEmpty() || other.host().isEmpty()) {
        return false;
    }
    // The port each scheme implies, filled in on both sides: otherwise `https://leaf.local`
    // and `https://leaf.local:443` are two different servers, and the key rides to one of them
    // and not the other for a reason nobody could see from either string.
    return one.scheme() == other.scheme()
        && one.host().compare(other.host(), Qt::CaseInsensitive) == 0
        && one.port(usual(one.scheme())) == other.port(usual(other.scheme()));
}
