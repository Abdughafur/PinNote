#include "pinnote/ipc/ChangeNotifier.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>

namespace pinnote::ipc {

namespace {

constexpr char kMessage[] = "notes-changed\n";

} // namespace

QString socketName(const QString& databasePath)
{
    const QString absolute = QFileInfo(databasePath).absoluteFilePath();
    const QByteArray digest =
        QCryptographicHash::hash(absolute.toUtf8(), QCryptographicHash::Sha1).toHex().left(16);
    return QStringLiteral("pinnote-") + QString::fromLatin1(digest);
}

ChangeServer::ChangeServer(QString databasePath, QObject* parent)
    : QObject(parent), m_socketName(socketName(databasePath))
{
}

ChangeServer::~ChangeServer()
{
    if (m_server) {
        m_server->close();
        QLocalServer::removeServer(m_socketName);
    }
}

bool ChangeServer::isListening() const
{
    return m_server && m_server->isListening();
}

bool ChangeServer::listen()
{
    if (isListening())
        return true;

    if (!m_server) {
        m_server = new QLocalServer(this);
        m_server->setSocketOptions(QLocalServer::UserAccessOption);
        connect(m_server, &QLocalServer::newConnection, this, &ChangeServer::handleConnection);
    }

    // A stale socket from a crashed process must not block this one.
    QLocalServer::removeServer(m_socketName);

    if (!m_server->listen(m_socketName)) {
        m_lastError = m_server->errorString();
        return false;
    }
    m_lastError.clear();
    return true;
}

void ChangeServer::handleConnection()
{
    while (QLocalSocket* socket = m_server->nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
        if (!socket->canReadLine() && !socket->waitForReadyRead(2000)) {
            socket->disconnectFromServer();
            continue;
        }
        const QByteArray line = socket->readLine();
        socket->disconnectFromServer();
        if (line.trimmed() == QByteArray(kMessage).trimmed())
            emit notesChanged();
    }
}

bool notifyChange(const QString& databasePath, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(socketName(databasePath));
    if (!socket.waitForConnected(timeoutMs))
        return false;

    socket.write(kMessage);
    socket.flush();
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(timeoutMs);
    return true;
}

} // namespace pinnote::ipc
