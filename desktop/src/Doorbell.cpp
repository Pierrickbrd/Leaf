#include "Doorbell.h"

#include <QLocalSocket>

#include <QStandardPaths>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <sddl.h>

#include <vector>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <memory>

namespace {

/// A link is a few hundred characters. Past this a peer is not sending one, and the process
/// that listens has no reason to keep reading.
constexpr qsizetype Longest = 4096;

/// Long enough for a window that is busy painting, short enough that a click on a dead
/// socket does not look like a click that did nothing.
constexpr int PatienceMs = 1500;

/// A peer that connects and says nothing, or never finishes its line, is not kept.
constexpr int WaitingMs = 2000;

const QByteArray Heard = "ok\n";

#ifdef Q_OS_WIN
/// The account a token belongs to, as the bytes of its SID — or nothing when it cannot be read.
std::vector<unsigned char> userOf(HANDLE token)
{
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    if (size == 0)
        return {};
    std::vector<unsigned char> buffer(size);
    if (!GetTokenInformation(token, TokenUser, buffer.data(), size, &size))
        return {};
    const auto *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());
    const DWORD length = GetLengthSid(user->User.Sid);
    const auto *first = reinterpret_cast<const unsigned char *>(user->User.Sid);
    return {first, first + length};
}

/// The account a process runs as. Opened with the least right that can ask, so that a process
/// belonging to somebody else is refused here and not found fine.
std::vector<unsigned char> userOfProcess(DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == nullptr)
        return {};
    HANDLE token = nullptr;
    std::vector<unsigned char> user;
    if (OpenProcessToken(process, TOKEN_QUERY, &token)) {
        user = userOf(token);
        CloseHandle(token);
    }
    CloseHandle(process);
    return user;
}

/// This user's SID as text, for the name of the pipe: a name another account cannot guess from
/// the user name alone, and one that two accounts of the same name on a domain do not share.
QString thisUserSid()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return {};
    const std::vector<unsigned char> user = userOf(token);
    CloseHandle(token);
    if (user.empty())
        return {};
    LPWSTR text = nullptr;
    QString sid;
    if (ConvertSidToStringSidW(const_cast<unsigned char *>(user.data()), &text)) {
        sid = QString::fromWCharArray(text);
        LocalFree(text);
    }
    return sid;
}
#endif

/// Who is asking, in the number `peerIs` compares. Windows has no such number: the other end's
/// account is read from its process, and this value is not looked at there.
unsigned thisUser()
{
#ifdef Q_OS_WIN
    return 0;
#else
    return unsigned(::getuid());
#endif
}

} // namespace

Doorbell::Doorbell(const QString &name, QObject *parent) : QObject(parent), m_name(name)
{
    // Only this user's processes may ring: the socket file is where a stranger on the
    // machine would otherwise push a link into somebody else's window.
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, &Doorbell::accept);
}

QString Doorbell::defaultName()
{
#ifdef Q_OS_WIN
    // A pipe, not a file: the name is the user's own, so two accounts on one machine each have
    // a door of their own.
    return QStringLiteral("leaf-desktop-%1").arg(thisUserSid());
#else
    QString folder = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (folder.isEmpty()) {
        folder = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        return QStringLiteral("%1/leaf-desktop-%2.sock").arg(folder).arg(thisUser());
    }
    return folder + QStringLiteral("/leaf-desktop.sock");
#endif
}

bool Doorbell::peerIs(qintptr descriptor, unsigned user)
{
#ifdef Q_OS_WIN
    Q_UNUSED(user)
    // The pipe is closed to other accounts when it is made, and what is checked here is the
    // other end all the same: a pipe of this name that somebody else made first would take a
    // link, one-time code included. Whichever end this handle is, the process on the other
    // one must run as the user this one does; the call that names *this* process answers with
    // it, and passes for the same reason. Nothing answering is a refusal.
    const auto pipe = HANDLE(descriptor);
    if (pipe == nullptr || pipe == INVALID_HANDLE_VALUE)
        return false;
    HANDLE own = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &own))
        return false;
    const std::vector<unsigned char> mine = userOf(own);
    CloseHandle(own);
    if (mine.empty())
        return false;
    bool answered = false;
    ULONG pid = 0;
    for (const bool server : {true, false}) {
        const BOOL ok = server ? GetNamedPipeServerProcessId(pipe, &pid)
                               : GetNamedPipeClientProcessId(pipe, &pid);
        if (!ok)
            continue;
        answered = true;
        if (userOfProcess(pid) != mine)
            return false;
    }
    return answered;
#else
    if (descriptor < 0) {
        return false;
    }
    ucred who{};
    if (socklen_t size = sizeof(who);
        ::getsockopt(int(descriptor), SOL_SOCKET, SO_PEERCRED, &who, &size) != 0) {
        return false;
    }
    return who.uid == user;
#endif
}

bool Doorbell::ring(const QString &link, const QString &name)
{
    QLocalSocket socket;
    socket.connectToServer(name);
    if (!socket.waitForConnected(PatienceMs)) {
        return false;
    }
    // Before a byte is written: whoever made this socket first would otherwise read the
    // link, one-time code included, and answer « ok » to it.
    if (!peerIs(socket.socketDescriptor(), thisUser())) {
        return false;
    }
    socket.write(link.toUtf8() + '\n');
    if (!socket.waitForBytesWritten(PatienceMs)) {
        return false;
    }
    // Not leaving before it is acknowledged: a process that exits with the link still in
    // its own buffer has handed over nothing, and the click would have done nothing.
    QByteArray answer;
    while (answer.size() < Heard.size() && socket.waitForReadyRead(PatienceMs)) {
        answer += socket.readAll();
    }
    return answer == Heard;
}

bool Doorbell::listen()
{
    // Probed first, and not after a failed listen: Qt's own `listen` unlinks a socket file
    // that is already there and succeeds, live or not. Somebody answering is a Leaf that is
    // up — a launch with no link never rang, and taking its name would leave that window
    // unreachable. A name nobody answers is what a crash leaves.
    QLocalSocket probe;
    probe.connectToServer(m_name);
    if (probe.waitForConnected(PatienceMs)) {
        return false;
    }
    if (m_server.listen(m_name)) {
        return true;
    }
    QLocalServer::removeServer(m_name);
    return m_server.listen(m_name);
}

void Doorbell::accept()
{
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        socket->setParent(this);
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        if (!peerIs(socket->socketDescriptor(), thisUser())) {
            socket->abort();
            continue;
        }
        QTimer::singleShot(WaitingMs, socket, [socket] { socket->abort(); });
        auto answered = std::make_shared<bool>(false);
        connect(socket, &QLocalSocket::readyRead, socket, [this, socket, answered] {
            if (*answered) {
                return;
            }
            // Everything up to the first newline is the link; a peer that never sends one,
            // or sends too much, is let go without being heard.
            if (socket->bytesAvailable() > Longest) {
                socket->disconnectFromServer();
                return;
            }
            if (!socket->canReadLine()) {
                return;
            }
            *answered = true;
            const QString link = QString::fromUtf8(socket->readLine()).trimmed();
            socket->write(Heard);
            socket->disconnectFromServer();
            emit rang(link);
        });
    }
}
