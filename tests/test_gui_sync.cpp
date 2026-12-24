#include "pinnote/ipc/ChangeNotifier.h"
#include "pinnote/services/NoteService.h"
#include "pinnote/ui/HubWindow.h"

#include <QListWidget>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

namespace {

struct Result
{
    int code = -1;
    QString out;
    QString err;
};

} // namespace

/// Checks the full chain: a command line tool changes the database and an open
/// hub window follows it through the local socket, without a restart.
class TestGuiSync : public QObject
{
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void hubFollowsTheCommandLine();

  private:
    Result runTool(const QString& program, const QStringList& arguments);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestGuiSync::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
}

void TestGuiSync::cleanup()
{
    m_dir.reset();
}

Result TestGuiSync::runTool(const QString& program, const QStringList& arguments)
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PINNOTE_DATA_DIR"), m_dir->path());

    QProcess process;
    process.setProcessEnvironment(environment);
    process.start(program, arguments);
    if (!process.waitForStarted(10000))
        return {-1, QString(), process.errorString()};

    process.closeWriteChannel();
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(2000);
    }
    return {process.exitCode(), QString::fromUtf8(process.readAllStandardOutput()),
            QString::fromUtf8(process.readAllStandardError())};
}

void TestGuiSync::hubFollowsTheCommandLine()
{
    NoteService service(m_dir->path() + QStringLiteral("/notes.db"));
    HubWindow hub(service);

    auto* list = hub.findChild<QListWidget*>(QStringLiteral("NoteList"));
    QVERIFY(list);
    QCOMPARE(list->count(), 0);

    ipc::ChangeServer server(service.databasePath());
    QVERIFY2(server.listen(), qPrintable(server.lastError()));
    connect(&server, &ipc::ChangeServer::notesChanged, &hub, &HubWindow::reloadFromStorage);

    // The command line tool writes the note and announces the change.
    const Result created = runTool(PN_NEW_BIN, {QStringLiteral("--tag"), QStringLiteral("green"),
                                                QStringLiteral("written by pn-new")});
    QCOMPARE(created.code, 0);
    QTRY_COMPARE_WITH_TIMEOUT(list->count(), 1, 5000);
    QVERIFY(list->item(0)->data(Qt::UserRole + 2).toString().contains(QStringLiteral("pn-new")));

    // An edit reaches the open list too.
    const Result changed = runTool(
        PN_BIN, {QStringLiteral("set"), QStringLiteral("1"), QStringLiteral("--tag"),
                 QStringLiteral("red"), QStringLiteral("--text"), QStringLiteral("edited text")});
    QCOMPARE(changed.code, 0);
    QTRY_VERIFY_WITH_TIMEOUT(
        list->count() == 1 &&
            list->item(0)->data(Qt::UserRole + 2).toString().contains(QStringLiteral("edited")),
        5000);

    // A delete removes the row without a restart.
    const Result removed =
        runTool(PN_BIN, {QStringLiteral("delete"), QStringLiteral("1"), QStringLiteral("--yes")});
    QCOMPARE(removed.code, 0);
    QTRY_COMPARE_WITH_TIMEOUT(list->count(), 0, 5000);

    // A second change after the first one still arrives.
    QCOMPARE(runTool(PN_NEW_BIN, {QStringLiteral("again")}).code, 0);
    QTRY_COMPARE_WITH_TIMEOUT(list->count(), 1, 5000);
}

QTEST_MAIN(TestGuiSync)

#include "test_gui_sync.moc"
