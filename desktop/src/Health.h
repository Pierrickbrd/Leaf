#pragma once

// What the server is, and whether it answers.
//
// Asked once when the settings screen opens, and again when somebody asks. Not polled: a
// server's version does not change while you look at it, and a client that keeps asking is
// a client that keeps the disk awake for nothing.
//
// `reachable` and `configured` are not the same question, and the screen has to tell them
// apart: no address at all is a setup that was never finished, an address that does not
// answer is a server that is down or a tunnel that is closed. One is fixed by reading the
// instructions, the other by looking at the machine.

#include "Api.h"
#include "Server.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>

class Health : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool asking READ asking NOTIFY changed)
    /// True once an answer came back and could be read. False before the first question,
    /// and false again after one that failed.
    Q_PROPERTY(bool reachable READ reachable NOTIFY changed)
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(int api READ api NOTIFY changed)
    Q_PROPERTY(int format READ format NOTIFY changed)
    /// The release the server says it is, or nothing when it does not say.
    Q_PROPERTY(QString version READ version NOTIFY changed)
    /// « Leaf 1.1.0 est sortie » when the server heard of a later release and says so to
    /// this profile; empty otherwise.
    Q_PROPERTY(QString update READ update NOTIFY changed)
    /// Whether the server is an older release than this application by a minor release or more
    /// (`Updates::behind`): the line of Réglages › À propos and the bubble are made from it.
    Q_PROPERTY(bool behind READ behind NOTIFY changed)
    Q_PROPERTY(QString behindLine READ behindLine NOTIFY changed)
    /// How many series it holds. The one number that says the library is really there: a
    /// server answering perfectly over an unmounted disk answers zero.
    Q_PROPERTY(int library READ library NOTIFY changed)
    Q_PROPERTY(bool localDrop READ localDrop NOTIFY changed)
    /// Whether the library is closed to anyone without a key, as `/health` says.
    Q_PROPERTY(bool linked READ linked NOTIFY changed)
    /// Whether « Relier un autre appareil » is offered: only by a library that answers, is
    /// closed, and is reached by other devices. An open one issues no code — its first device
    /// is linked from its terminal — and one nobody else reaches has no address to put in the
    /// link: the button would only ever bring back a refusal.
    Q_PROPERTY(bool linksOthers READ linksOthers NOTIFY changed)
    /// Whether « Délier cet appareil » is offered. Not by a library nobody else reaches: this
    /// device is then on the machine that holds it, and unlinking would strand it on the
    /// link screen with no device able to give it a link back. Judged on the last answer, so
    /// that a server out of reach for a moment does not bring the button back.
    Q_PROPERTY(bool unlinks READ unlinks NOTIFY changed)
    /// « Cette bibliothèque n'est accessible que depuis cet ordinateur. », in place of the two
    /// buttons; empty when they are offered.
    Q_PROPERTY(QString onlyHere READ onlyHere NOTIFY changed)

    /// The section's words. Carried by the object that owns the subject, the way `Search`
    /// carries the bar's: French lives in `Words`, and a screen never spells it.
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString answering READ answering NOTIFY changed)
    /// « Bibliothèque connectée ». What a reader needs of a server; the address and the
    /// version are a deployment's business.
    Q_PROPERTY(QString connected READ connected NOTIFY changed)
    Q_PROPERTY(QString versions READ versions NOTIFY changed)
    Q_PROPERTY(QString holds READ holds NOTIFY changed)
    /// « Fermée : il faut une clé », or the open library of one machine.
    Q_PROPERTY(QString access READ access NOTIFY changed)
    Q_PROPERTY(QString sharedFolder READ sharedFolder NOTIFY changed)

public:
    explicit Health(Server *server, QObject *parent = nullptr);

    static Health *create(QQmlEngine *engine, QJSEngine *);

    bool asking() const { return m_asking; }
    bool reachable() const { return m_reachable; }
    QString trouble() const { return m_trouble; }
    QString status() const { return m_said.status; }
    int api() const { return m_said.api; }
    int format() const { return m_said.format; }
    QString version() const { return m_said.version; }
    QString update() const;
    bool behind() const;
    QString behindLine() const;
    int library() const { return m_said.library; }
    bool localDrop() const { return m_said.localDrop; }
    bool linked() const { return m_said.linked; }
    bool linksOthers() const { return m_reachable && m_said.linked && m_said.relay; }
    bool unlinks() const { return m_said.relay; }
    QString onlyHere() const;
    QString title() const;
    QString answering() const;
    QString connected() const;
    QString versions() const;
    QString holds() const;
    QString access() const;
    QString sharedFolder() const;

    Q_INVOKABLE void ask();

signals:
    void changed();
    /// The server answered and is older than this application, said once per run — what the
    /// bubble is made from. Not said again by the next answer, which would say the same.
    void serverBehind(const QString &server);

private:
    void took(const Server::Answer &answer);

    Server *m_server;
    Api::Health m_said;
    bool m_asking = false;
    bool m_reachable = false;
    QString m_trouble;
    int m_generation = 0;
    bool m_toldBehind = false;
};
