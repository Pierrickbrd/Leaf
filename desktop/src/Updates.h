#pragma once

// Whether a later release of the application is out, and on Windows, installing it.
//
// Asked when Réglages › À propos opens, and once a run: a question to GitHub nobody looks at
// the answer of is a question not worth sending. The latest release's address is asked, not
// the API — GitHub answers it with a redirect to the release's tag, which names the version,
// and counts nothing against anyone. `LEAF_UPDATE_CHECK=off` never asks; `LEAF_UPDATE_URL`
// asks elsewhere, which is how a test and a mirror do it.
//
// On Linux the update arrives the way the application did, by the system's packages or by
// Flatpak, and the screen says so. On Windows nothing else would bring it: the installer of the
// release is downloaded, checked against the release's `SHA256SUMS`, run silently, and the
// application quits so that it can be replaced; the installer opens the new one.

#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class QNetworkReply;

class Updates : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// « Leaf 1.1.0 est sortie », or empty when this is the latest release asked of.
    Q_PROPERTY(QString notice READ notice NOTIFY changed)
    /// How it arrives here, when it is not by `install()`; empty on Windows.
    Q_PROPERTY(QString arrives READ arrives NOTIFY changed)
    /// Whether `install()` is offered: on Windows, once a later release is known.
    Q_PROPERTY(bool installs READ installs NOTIFY changed)
    Q_PROPERTY(QString installLabel READ installLabel CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    /// What went wrong downloading or checking, said under the button.
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)
    /// Whether the application may ask GitHub for the latest release: the switch of Réglages ›
    /// À propos, on by default. `LEAF_UPDATE_CHECK=off` still wins, and then the switch is
    /// shown as it is and acts on nothing.
    Q_PROPERTY(bool checking READ checking WRITE setChecking NOTIFY changed)
    Q_PROPERTY(QString checkLabel READ checkLabel CONSTANT)
    Q_PROPERTY(QString checkDetail READ checkDetail CONSTANT)

public:
    /// `keeps` is whether the switch is read from and written to the preferences file: the
    /// application's one is, a test's is not, so that a test never reads a developer's choice.
    explicit Updates(QObject *parent = nullptr, bool keeps = false);

    static Updates *create(QQmlEngine *, QJSEngine *);

    QString notice() const;
    QString arrives() const;
    bool installs() const;
    /// Whether an installer announced at `release` may be fetched from there: https, or the
    /// loopback a test serves from. Apart from `install` so that it is tested on a machine
    /// where nothing installs.
    static bool mayInstallFrom(const QUrl &release);
    QString installLabel() const;
    bool busy() const { return m_busy; }
    QString trouble() const { return m_trouble; }
    bool checking() const { return m_checking; }
    void setChecking(bool on);
    QString checkLabel() const;
    QString checkDetail() const;

    /// Asks once a run, unless `LEAF_UPDATE_CHECK` says not to.
    Q_INVOKABLE void ask();
    /// Windows: downloads, checks and runs the installer of the later release, then quits.
    Q_INVOKABLE void install();

    /// `MAJOR.MINOR.PATCH`, `v` dropped, out of a release's address; nothing for anything else.
    static std::optional<QString> versionOf(const QString &location);
    /// Whether `latest` is a later release than `current`; one that cannot be read never is.
    static bool newerThan(const QString &latest, const QString &current);
    /// The digest `SHA256SUMS` gives `file`, lower-case hex, or empty when it names it not.
    static QByteArray digestFor(const QByteArray &sums, const QString &file);
    /// Whether the check is wanted: anything but `off`, `0`, `false` or `no`.
    static bool wanted(const QString &setting);
    /// Whether a server of release `server` is older than this application `application` by a
    /// minor release or more — the day the two stopped saying the same things. A patch apart is
    /// not: a fix on one side asks nothing of the other. One that cannot be read is never behind.
    static bool behind(const QString &server, const QString &application);

signals:
    void changed();
    /// A later release was heard of, said once per run: what the bubble is made from.
    void found(const QString &version);

private:
    void heard(QNetworkReply *reply);
    void fetch(const QUrl &url, std::function<void(const QByteArray &)> then);
    void failed(const QString &why);
    /// Checks the downloaded installer against the release's sum, writes it and starts it.
    void run(const QByteArray &installer, const QByteArray &expected, const QString &name);

    QNetworkAccessManager m_network;
    bool m_asked = false;
    bool m_keeps;
    bool m_checking = true;
    bool m_busy = false;
    QString m_newer;
    /// The release's page, `…/releases/tag/v1.1.0`: its files are beside it, under `download`.
    QUrl m_release;
    QString m_trouble;
};
