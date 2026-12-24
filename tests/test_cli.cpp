#include "pinnote/tags/TagRegistry.h"

#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

namespace {

struct Result
{
    int code = -1;
    QString out;
    QString err;
    bool started = false;
};

} // namespace

/// Runs the installed command line tools against a temporary database.
class TestCli : public QObject
{
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void helpTextIsIdenticalEverywhere();
    void createsNoteWithDefaultTag();
    void createsNoteWithTag();
    void rejectsUnknownTag();
    void rejectsMissingTagValue();
    void rejectsEmptyText();
    void rejectsUnknownCommand();
    void rejectsInvalidNoteId();
    void reportsMissingNote();
    void changesTextAndTag();
    void deletesWithYes();
    void cancelsDelete();
    void keepsUnicodeAndLongText();
    void runsSequentialCommands();
    void reportsDatabaseError();

  private:
    Result runTool(const QString& program, const QStringList& arguments,
                   const QString& input = QString());
    Result runHelpTool(const QStringList& arguments = {})
    {
        return runTool(PN_HELP_BIN, arguments);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    QProcessEnvironment m_environment;
};

void TestCli::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());

    m_environment = QProcessEnvironment::systemEnvironment();
    m_environment.insert(QStringLiteral("PINNOTE_DATA_DIR"), m_dir->path());
    m_environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    m_environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
}

void TestCli::cleanup()
{
    m_dir.reset();
}

Result TestCli::runTool(const QString& program, const QStringList& arguments, const QString& input)
{
    QProcess process;
    process.setProcessEnvironment(m_environment);
    process.start(program, arguments);
    if (!process.waitForStarted(10000))
        return {-1, QString(), process.errorString(), false};

    if (!input.isEmpty())
        process.write(input.toUtf8());
    process.closeWriteChannel();

    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(2000);
        return {-1, QString::fromUtf8(process.readAllStandardOutput()),
                QString::fromUtf8(process.readAllStandardError()), true};
    }

    return {process.exitCode(), QString::fromUtf8(process.readAllStandardOutput()),
            QString::fromUtf8(process.readAllStandardError()), true};
}

void TestCli::helpTextIsIdenticalEverywhere()
{
    const Result fromPn = runTool(PN_BIN, {QStringLiteral("--help")});
    const Result fromCommand = runTool(PN_BIN, {QStringLiteral("help")});
    const Result fromTool = runHelpTool();

    QCOMPARE(fromPn.code, 0);
    QCOMPARE(fromCommand.code, 0);
    QCOMPARE(fromTool.code, 0);

    QVERIFY(fromPn.out.contains(QStringLiteral("pn-new")));
    QVERIFY(fromPn.out.contains(QStringLiteral("red, orange, yellow, green, blue, purple, gray")));
    QCOMPARE(fromCommand.out, fromPn.out);
    QCOMPARE(fromTool.out, fromPn.out);
}

void TestCli::createsNoteWithDefaultTag()
{
    const Result created = runTool(PN_NEW_BIN, {QStringLiteral("Hello")});
    QCOMPARE(created.code, 0);
    QVERIFY2(created.out.contains(QStringLiteral("Created note")), qPrintable(created.err));

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QCOMPARE(listed.code, 0);
    QVERIFY(listed.out.contains(QStringLiteral("Hello")));
    QVERIFY(listed.out.contains(QStringLiteral("yellow")));
}

void TestCli::createsNoteWithTag()
{
    const Result created = runTool(PN_NEW_BIN, {QStringLiteral("--tag"), QStringLiteral("red"),
                                                QStringLiteral("Buy milk and bread")});
    QCOMPARE(created.code, 0);

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("Buy milk and bread")));
    QVERIFY(listed.out.contains(QStringLiteral("red")));
}

void TestCli::rejectsUnknownTag()
{
    const Result created = runTool(
        PN_NEW_BIN, {QStringLiteral("--tag"), QStringLiteral("0121"), QStringLiteral("Hello")});
    QCOMPARE(created.code, 2);
    QCOMPARE(created.err, QStringLiteral("Error: Unknown tag '0121'.\n\n"
                                         "Available tags:\n"
                                         "red, orange, yellow, green, blue, purple, gray.\n\n"
                                         "Example:\n"
                                         "pn-new --tag red \"Hello\"\n"));

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("No notes")));
}

void TestCli::rejectsMissingTagValue()
{
    const Result created = runTool(PN_NEW_BIN, {QStringLiteral("--tag")});
    QCOMPARE(created.code, 2);
    QVERIFY(created.err.startsWith(QStringLiteral("Error:")));
    QVERIFY(created.err.contains(QStringLiteral("Available tags")));
}

void TestCli::rejectsEmptyText()
{
    const Result empty = runTool(PN_NEW_BIN, {QStringLiteral("")});
    QCOMPARE(empty.code, 2);

    const Result blank = runTool(PN_NEW_BIN, {QStringLiteral("   ")});
    QCOMPARE(blank.code, 2);

    const Result nothing = runTool(PN_NEW_BIN, {});
    QCOMPARE(nothing.code, 2);
}

void TestCli::rejectsUnknownCommand()
{
    const Result result = runTool(PN_BIN, {QStringLiteral("frobnicate")});
    QCOMPARE(result.code, 2);
    QVERIFY(result.err.contains(QStringLiteral("Unknown command")));

    const Result noCommand = runTool(PN_BIN, {});
    QCOMPARE(noCommand.code, 2);

    const Result badOption = runTool(PN_BIN, {QStringLiteral("list"), QStringLiteral("--all")});
    QCOMPARE(badOption.code, 2);
}

void TestCli::rejectsInvalidNoteId()
{
    for (const QString& id : {QStringLiteral("abc"), QStringLiteral("0"), QStringLiteral("-4"),
                              QStringLiteral("1.5")}) {
        const Result result = runTool(PN_BIN, {QStringLiteral("delete"), id});
        QCOMPARE(result.code, 2);
        QVERIFY(result.err.contains(QStringLiteral("not a valid note ID")));
    }

    const Result missing = runTool(PN_BIN, {QStringLiteral("set")});
    QCOMPARE(missing.code, 2);
}

void TestCli::reportsMissingNote()
{
    const Result deleted =
        runTool(PN_BIN, {QStringLiteral("delete"), QStringLiteral("999"), QStringLiteral("--yes")});
    QCOMPARE(deleted.code, 3);
    QVERIFY(deleted.err.contains(QStringLiteral("999")));

    const Result changed = runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("999"),
                                            QStringLiteral("--text"), QStringLiteral("x")});
    QCOMPARE(changed.code, 3);
}

void TestCli::changesTextAndTag()
{
    QCOMPARE(runTool(PN_NEW_BIN, {QStringLiteral("first text")}).code, 0);

    const Result both = runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1"),
                                         QStringLiteral("--tag"), QStringLiteral("blue"),
                                         QStringLiteral("--text"), QStringLiteral("second text")});
    QCOMPARE(both.code, 0);

    Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("second text")));
    QVERIFY(listed.out.contains(QStringLiteral("blue")));

    QCOMPARE(runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1"), QStringLiteral("--tag"),
                              QStringLiteral("purple")})
                 .code,
             0);
    listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("purple")));
    QVERIFY(listed.out.contains(QStringLiteral("second text")));

    QCOMPARE(runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1"), QStringLiteral("--text"),
                              QStringLiteral("third text")})
                 .code,
             0);
    listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("third text")));
    QVERIFY(listed.out.contains(QStringLiteral("purple")));

    const Result unknownTag = runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1"),
                                               QStringLiteral("--tag"), QStringLiteral("pink")});
    QCOMPARE(unknownTag.code, 2);

    const Result nothing = runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1")});
    QCOMPARE(nothing.code, 2);
}

void TestCli::deletesWithYes()
{
    QCOMPARE(runTool(PN_NEW_BIN, {QStringLiteral("remove me")}).code, 0);
    const Result deleted =
        runTool(PN_BIN, {QStringLiteral("delete"), QStringLiteral("1"), QStringLiteral("--yes")});
    QCOMPARE(deleted.code, 0);

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("No notes")));
}

void TestCli::cancelsDelete()
{
    QCOMPARE(runTool(PN_NEW_BIN, {QStringLiteral("keep me")}).code, 0);
    const Result deleted =
        runTool(PN_BIN, {QStringLiteral("delete"), QStringLiteral("1")}, QStringLiteral("n\n"));
    QCOMPARE(deleted.code, 5);

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QVERIFY(listed.out.contains(QStringLiteral("keep me")));
}

void TestCli::keepsUnicodeAndLongText()
{
    const QString unicode = QStringLiteral("Привет, мир — naïve café ✓ 日本語");
    QCOMPARE(runTool(PN_NEW_BIN, {unicode}).code, 0);

    const QString longText = QString(4000, QLatin1Char('x'));
    QCOMPARE(runTool(PN_NEW_BIN, {QStringLiteral("--tag"), QStringLiteral("green"), longText}).code,
             0);

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QCOMPARE(listed.code, 0);
    QVERIFY(listed.out.contains(unicode.left(40)));
    QVERIFY(listed.out.contains(QStringLiteral("green")));

    QCOMPARE(runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("1"), QStringLiteral("--text"),
                              unicode + QStringLiteral(" again")})
                 .code,
             0);
    QVERIFY(runTool(PN_BIN, {QStringLiteral("list")}).out.contains(QStringLiteral("café")));
}

void TestCli::runsSequentialCommands()
{
    for (int index = 0; index < 5; ++index) {
        const Result created = runTool(PN_NEW_BIN, {QStringLiteral("--tag"), QStringLiteral("blue"),
                                                    QStringLiteral("note %1").arg(index)});
        QCOMPARE(created.code, 0);
    }

    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QCOMPARE(listed.out.count(QStringLiteral("note ")), 5);

    QCOMPARE(
        runTool(PN_BIN, {QStringLiteral("delete"), QStringLiteral("3"), QStringLiteral("--yes")})
            .code,
        0);
    QCOMPARE(runTool(PN_BIN, {QStringLiteral("set"), QStringLiteral("4"), QStringLiteral("--tag"),
                              QStringLiteral("red")})
                 .code,
             0);

    const Result final = runTool(PN_BIN, {QStringLiteral("list")});
    QCOMPARE(final.out.count(QStringLiteral("note ")), 4);
    QVERIFY(final.out.contains(QStringLiteral("red")));
}

void TestCli::reportsDatabaseError()
{
    m_environment.insert(QStringLiteral("PINNOTE_DATA_DIR"), QStringLiteral("/dev/null/pinnote"));
    const Result listed = runTool(PN_BIN, {QStringLiteral("list")});
    QCOMPARE(listed.code, 4);
    QVERIFY(listed.err.startsWith(QStringLiteral("Error:")));
}

QTEST_GUILESS_MAIN(TestCli)

#include "test_cli.moc"
