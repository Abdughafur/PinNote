#pragma once

#include <QObject>
#include <QString>

class QLocalServer;

namespace pinnote::ipc {

/// Local socket name for one database file. The name is derived from the
/// database path, so every PinNote process that uses the same file agrees.
QString socketName(const QString& databasePath);

/// Listens for change messages from command line tools and turns them into a
/// signal. Only a short message travels over the socket, never note data.
class ChangeServer : public QObject
{
    Q_OBJECT

  public:
    /// databasePath is the file the GUI keeps open. Listening is optional:
    /// when the socket is busy the GUI still works, it only misses hints.
    explicit ChangeServer(QString databasePath, QObject* parent = nullptr);
    ~ChangeServer() override;

    bool listen();
    bool isListening() const;
    QString lastError() const { return m_lastError; }

  signals:
    void notesChanged();

  private:
    void handleConnection();

    QString m_socketName;
    QLocalServer* m_server = nullptr;
    QString m_lastError;
};

/// Tell a running GUI that the database changed. Returns false when no GUI
/// listens. The caller must not treat that as an error.
bool notifyChange(const QString& databasePath, int timeoutMs = 700);

} // namespace pinnote::ipc
