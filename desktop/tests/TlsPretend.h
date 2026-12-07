#pragma once

// What the three test servers that speak TLS have in common.
//
// `keeps_the_bond`, `links_a_device` and `pins_a_certificate` each carried their own copy of
// the certificate loading and of the half-page that dresses a `QSslServer` with it — and
// `links_a_device` named its copy `Pretend`, the same as the plain-HTTP class everywhere else,
// so a reader had to check which one a test file meant. What differs between them (how a
// request is cut, when the connection is closed) stays in each file, where the test reads it.

#include <QByteArray>
#include <QFile>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QString>

using namespace Qt::StringLiterals;

namespace TlsPretend {

/// A file of `tests/data`, or nothing.
inline QByteArray contents(const QString &name)
{
    QFile file(QStringLiteral(LEAF_TEST_DATA "/") + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

/// The certificate `tests/data/<name>.crt`.
inline QSslCertificate certificate(const QString &name)
{
    return QSslCertificate(contents(name + u".crt"_s), QSsl::Pem);
}

/// Makes `server` present `<name>.crt` with its key and ask nothing of the client.
inline void present(QSslServer &server, const QString &name)
{
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
    tls.setLocalCertificate(certificate(name));
    tls.setPrivateKey(QSslKey(contents(name + u".key"_s), QSsl::Ec, QSsl::Pem));
    tls.setPeerVerifyMode(QSslSocket::VerifyNone);
    server.setSslConfiguration(tls);
}

/// A JSON answer that closes the connection after it.
inline QByteArray reply(int status, const QByteArray &body)
{
    return "HTTP/1.1 " + QByteArray::number(status) + " .\r\nContent-Type: application/json\r\n"
           + "Content-Length: " + QByteArray::number(body.size())
           + "\r\nConnection: close\r\n\r\n" + body;
}

} // namespace TlsPretend
