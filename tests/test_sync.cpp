#include "pinnote/database/NoteRepository.h"
#include "pinnote/ipc/ChangeNotifier.h"
#include "pinnote/services/NoteService.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

class TestSync : public QObject
{
    Q_OBJECT

  private slots:
    void buildsTheSameSocketNameForTheSameFile();
    void buildsDifferentNamesForDifferentFiles();
    void notifiesWithoutListener();
    void deliversTheChangeToTheServer();
    void reloadsOpenNotesFromStorage();

  private:
    QString databasePath() const;
    std::unique_ptr<QTemporaryDir> m_dir;
};

QString TestSync::databasePath() const
{
    return m_dir->path() + QStringLiteral("/notes.db");
}

void TestSync::buildsTheSameSocketNameForTheSameFile()
{
    m_dir = std::make_unique<QTemporaryDir>();
    const QString path = databasePath();
    QCOMPARE(ipc::socketName(path), ipc::socketName(path));
    QCOMPARE(ipc::socketName(path), ipc::socketName(m_dir->path() + QStringLiteral("/./notes.db")));
}

void TestSync::buildsDifferentNamesForDifferentFiles()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(ipc::socketName(databasePath()) !=
            ipc::socketName(m_dir->path() + QStringLiteral("/other.db")));
}

void TestSync::notifiesWithoutListener()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(!ipc::notifyChange(databasePath(), 100));
}

void TestSync::deliversTheChangeToTheServer()
{
    m_dir = std::make_unique<QTemporaryDir>();

    ipc::ChangeServer server(databasePath());
    QVERIFY2(server.listen(), qPrintable(server.lastError()));

    QSignalSpy spy(&server, &ipc::ChangeServer::notesChanged);
    QVERIFY(ipc::notifyChange(databasePath()));
    // The server accepts the connection from its own event loop.
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);

    QVERIFY(ipc::notifyChange(databasePath()));
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 2, 3000);
}

void TestSync::reloadsOpenNotesFromStorage()
{
    m_dir = std::make_unique<QTemporaryDir>();

    NoteService service(databasePath());
    const Note created = service.createNote(QStringLiteral("from the GUI"));
    QVERIFY(created.id > 0);

    // A second service stands in for a command line process on the same file.
    NoteService other(databasePath());
    QVERIFY(other.setNoteText(created.id, QStringLiteral("from the command line")));
    QVERIFY(other.setNoteTag(created.id, QStringLiteral("red")));

    const auto reloaded = service.note(created.id);
    QVERIFY(reloaded.has_value());
    QCOMPARE(reloaded->body, QStringLiteral("from the command line"));
    QCOMPARE(reloaded->tag, QStringLiteral("red"));
}

QTEST_GUILESS_MAIN(TestSync)

#include "test_sync.moc"
