#include "Updates.h"

#include "Pinning.h"
#include "Words.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QHostAddress>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QSaveFile>
#include <QStandardPaths>

#include <array>
#include <utility>
#include <functional>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

/// Where the latest release is asked for.
const auto RELEASES = u"https://github.com/Pierrickbrd/Leaf/releases/latest"_s;

/// The installer a release carries for Windows, as `windows/leaf.iss` names it.
QString installerOf(const QString &version)
{
    return u"Leaf-%1-windows-x64.exe"_s.arg(version);
}

std::optional<std::array<int, 3>> parts(QString version)
{
    version = version.trimmed();
    if (version.startsWith(u'v'))
        version.remove(0, 1);
    const QStringList each = version.split(u'.');
    if (each.size() != 3)
        return std::nullopt;
    std::array<int, 3> read{};
    for (int i = 0; i < 3; ++i) {
        bool ok = false;
        read[i] = each[i].toInt(&ok);
        if (!ok || read[i] < 0)
            return std::nullopt;
    }
    return read;
}

} // namespace

namespace {

/// Where the switch is kept: the preferences file, beside the rest of what is chosen here.
QSettings preferences()
{
    return QSettings{QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s, u"preferences"_s};
}

} // namespace

Updates::Updates(QObject *parent, bool keeps) : QObject(parent), m_keeps(keeps)
{
    if (m_keeps)
        m_checking = preferences().value(u"updates/check"_s, true).toBool();
}

Updates *Updates::create(QQmlEngine *, QJSEngine *)
{
    // QML takes the singleton and deletes it: released from the pointer that made it, not `new`ed bare.
    return std::make_unique<Updates>(nullptr, true).release();
}

void Updates::setChecking(bool on)
{
    if (on == m_checking)
        return;
    m_checking = on;
    if (m_keeps)
        preferences().setValue(u"updates/check"_s, on);
    // Switched off, what was said of a later release is not a thing this run goes on saying;
    // switched on, the question that was held back is asked now.
    if (!on) {
        m_newer.clear();
        m_release.clear();
        m_asked = false;
    }
    emit changed();
    if (on)
        ask();
}

QString Updates::checkLabel() const
{
    return Words::checkUpdatesLabel();
}

QString Updates::checkDetail() const
{
    return Words::checkUpdatesDetail();
}

bool Updates::behind(const QString &server, const QString &application)
{
    const auto s = parts(server);
    const auto a = parts(application);
    return s && a && std::pair{(*s)[0], (*s)[1]} < std::pair{(*a)[0], (*a)[1]};
}

std::optional<QString> Updates::versionOf(const QString &location)
{
    QString path = QUrl(location.trimmed()).path();
    while (path.endsWith(u'/'))
        path.chop(1);
    const auto read = parts(path.section(u'/', -1));
    if (!read)
        return std::nullopt;
    return u"%1.%2.%3"_s.arg((*read)[0]).arg((*read)[1]).arg((*read)[2]);
}

bool Updates::newerThan(const QString &latest, const QString &current)
{
    const auto l = parts(latest);
    const auto c = parts(current);
    return l && c && *l > *c;
}

QByteArray Updates::digestFor(const QByteArray &sums, const QString &file)
{
    // `sha256sum`'s own lines: the digest, two spaces — or a space and `*` for a binary
    // read — and the name. A name that only ends like this one is another file.
    for (const QByteArray &line : sums.split('\n')) {
        const QList<QByteArray> words = line.trimmed().split(' ');
        if (words.size() < 2)
            continue;
        QByteArray name = words.last();
        if (name.startsWith('*'))
            name.remove(0, 1);
        const QByteArray digest = words.first().toLower();
        if (name == file.toUtf8() && digest.size() == 64
            && QByteArray::fromHex(digest).toHex() == digest)
            return digest;
    }
    return {};
}

bool Updates::wanted(const QString &setting)
{
    static const QStringList no{u"off"_s, u"0"_s, u"false"_s, u"no"_s};
    return !no.contains(setting.trimmed().toLower());
}

QString Updates::notice() const
{
    return m_newer.isEmpty() ? QString() : Words::updateAvailable(m_newer);
}

QString Updates::arrives() const
{
#ifdef Q_OS_WIN
    return {};
#else
    if (m_newer.isEmpty())
        return {};
    return Words::updateArrives(!qEnvironmentVariableIsEmpty("FLATPAK_ID"));
#endif
}

bool Updates::installs() const
{
#ifdef Q_OS_WIN
    return !m_newer.isEmpty();
#else
    return false;
#endif
}

bool Updates::mayInstallFrom(const QUrl &release)
{
    return release.scheme() == u"https"_s || release.host().compare(u"localhost"_s, Qt::CaseInsensitive) == 0
           || QHostAddress(release.host()).isLoopback();
}

QString Updates::installLabel() const
{
    return Words::installUpdate();
}

void Updates::ask()
{
    if (m_asked || !m_checking || !wanted(qEnvironmentVariable("LEAF_UPDATE_CHECK")))
        return;
    m_asked = true;
    const QString url = qEnvironmentVariable("LEAF_UPDATE_URL", RELEASES);
    QNetworkRequest request = Pinning::request(QUrl(url));
    // The redirect is the answer: followed, it would fetch a whole page to learn nothing more.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      u"leaf-desktop/%1"_s.arg(QCoreApplication::applicationVersion()));
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { heard(reply); });
}

void Updates::heard(QNetworkReply *reply)
{
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QUrl location = reply->url().resolved(
        reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl());
    // No network, no release, no redirect: no update offered, and nothing said about it —
    // a check that fails is not something the person reading their settings can act on.
    if (status < 300 || status >= 400 || location.isEmpty())
        return;
    const auto latest = versionOf(location.toString());
    if (!latest || !newerThan(*latest, QCoreApplication::applicationVersion()))
        return;
    // Switched off while the answer was on its way: it is not said.
    if (!m_checking)
        return;
    m_newer = *latest;
    m_release = location;
    emit changed();
    emit found(m_newer);
}

void Updates::fetch(const QUrl &url, std::function<void(const QByteArray &)> then)
{
    QNetworkRequest request = Pinning::request(url);
    // GitHub hands a release's files out from another host; https to https only.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, then = std::move(then)] {
        reply->deleteLater();
        if (const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->error() != QNetworkReply::NoError || status != 200) {
            failed(Words::updateFailed(reply->errorString()));
            return;
        }
        then(reply->readAll());
    });
}

void Updates::failed(const QString &why)
{
    m_busy = false;
    m_trouble = why;
    emit changed();
}

void Updates::install()
{
    if (!installs() || m_busy)
        return;
    // An installer is run as it comes: fetched over plain http its checksum list is as
    // forged as the file it vouches for. https, or the loopback a test serves from; the
    // check of the address the release was announced from used to stop at « a redirect ».
    if (!mayInstallFrom(m_release)) {
        failed(Words::updateUnverified());
        return;
    }
    m_busy = true;
    m_trouble.clear();
    emit changed();

    // `…/releases/tag/v1.1.0` → `…/releases/download/v1.1.0/<file>`.
    QUrl files = m_release;
    files.setPath(m_release.path().replace(u"/releases/tag/"_s, u"/releases/download/"_s) + u'/');
    const QString name = installerOf(m_newer);

    fetch(files.resolved(QUrl(u"SHA256SUMS"_s)), [this, files, name](const QByteArray &sums) {
        const QByteArray expected = digestFor(sums, name);
        if (expected.isEmpty()) {
            failed(Words::updateUnverified());
            return;
        }
        fetch(files.resolved(QUrl(name)), [this, expected, name](const QByteArray &installer) {
            run(installer, expected, name);
        });
    });
}

void Updates::run(const QByteArray &installer, const QByteArray &expected, const QString &name)
{
    // Checked before it touches the disk: a file that is not the release's is never written
    // where it could be run.
    if (QCryptographicHash::hash(installer, QCryptographicHash::Sha256).toHex() != expected) {
        failed(Words::updateUnverified());
        return;
    }
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                           + u"/leaf-update-"_s + m_newer;
    QSaveFile file(folder + u'/' + name);
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly)
        || file.write(installer) != installer.size() || !file.commit()) {
        failed(Words::updateFailed(file.errorString()));
        return;
    }
    // Silent, and told to open the new application once it is in place: this one quits now so
    // that its files can be replaced.
    if (!QProcess::startDetached(file.fileName(), {u"/VERYSILENT"_s, u"/SUPPRESSMSGBOXES"_s,
                                                   u"/NORESTART"_s, u"/RELAUNCH=1"_s})) {
        failed(Words::updateFailed(file.fileName()));
        return;
    }
    QCoreApplication::quit();
}
