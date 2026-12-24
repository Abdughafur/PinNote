#include "pinnote/core/AppPaths.h"
#include "pinnote/services/NoteCleanupService.h"
#include "pinnote/services/NoteService.h"
#include "pinnote/settings/AppSettings.h"
#include "pinnote/ui/SettingsDialog.h"
#include "pinnote/ui/ThemeManager.h"

#include <QCheckBox>
#include <QFile>
#include <QFileInfo>
#include <QRadioButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

/// Checks the settings service, its persistence and the empty note cleanup.
class TestSettings : public QObject
{
    Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void cleanup();

    void emptyNoteCleanupIsOffByDefault();
    void enablingStoresTheStartTime();
    void turningItOffClearsTheStartTime();
    void themeIsPersisted();
    void dialogTurnsCleanupOnAfterConfirmation();
    void dialogKeepsTheOptionOffWhenCancelled();
    void deletesOnlyWhitespaceNotes();
    void keepsNotesWithRealText();
    void keepsOpenNotes();
    void keepsNotesChangedBeforeTheStartTime();
    void keepsNotesInsideTheGracePeriod();
    void doesNothingWithoutAStartTime();
    void dataDirectoryAndDatabaseAreOwnerOnly();

  private:
    NoteService* makeService();

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteService> m_service;
};

void TestSettings::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("PinNote"));
    QCoreApplication::setApplicationName(QStringLiteral("pinnote"));
}

void TestSettings::init()
{
    QSettings().clear();
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_service = std::make_unique<NoteService>(m_dir->path() + QStringLiteral("/notes.db"));
}

void TestSettings::cleanup()
{
    ThemeManager::instance().setTheme(ThemeManager::Theme::Light);
    m_service.reset();
    m_dir.reset();
    QSettings().clear();
}

NoteService* TestSettings::makeService()
{
    return m_service.get();
}

void TestSettings::emptyNoteCleanupIsOffByDefault()
{
    QVERIFY(!settings::deleteEmptyNotes());
    QVERIFY(!settings::emptyCleanupSince().isValid());
}

void TestSettings::enablingStoresTheStartTime()
{
    const QDateTime before = QDateTime::currentDateTimeUtc();
    settings::setDeleteEmptyNotes(true);
    QVERIFY(settings::deleteEmptyNotes());

    const QDateTime since = settings::emptyCleanupSince();
    QVERIFY(since.isValid());
    QVERIFY(since >= before.addSecs(-2));
    QVERIFY(since <= QDateTime::currentDateTimeUtc().addSecs(2));

    // The value survives a fresh read of the settings store.
    QSettings stored;
    QVERIFY(stored.value(QStringLiteral("notes/deleteEmptyNotes")).toBool());
}

void TestSettings::turningItOffClearsTheStartTime()
{
    settings::setDeleteEmptyNotes(true);
    QVERIFY(settings::emptyCleanupSince().isValid());

    settings::setDeleteEmptyNotes(false);
    QVERIFY(!settings::deleteEmptyNotes());
    QVERIFY(!settings::emptyCleanupSince().isValid());
}

void TestSettings::themeIsPersisted()
{
    ThemeManager& theme = ThemeManager::instance();
    theme.setTheme(ThemeManager::Theme::Dark);
    QCOMPARE(QSettings().value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("dark"));

    theme.setTheme(ThemeManager::Theme::Light);
    QCOMPARE(QSettings().value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("light"));
}

void TestSettings::dialogTurnsCleanupOnAfterConfirmation()
{
    SettingsDialog dialog;
    bool asked = false;
    dialog.setEnableConfirmation([&asked] {
        asked = true;
        return true;
    });

    auto* box = dialog.findChild<QCheckBox*>(QStringLiteral("DeleteEmptyNotes"));
    QVERIFY(box);
    QVERIFY(!box->isChecked());

    box->setChecked(true);
    QVERIFY(asked);
    QVERIFY(settings::deleteEmptyNotes());
    QVERIFY(settings::emptyCleanupSince().isValid());
}

void TestSettings::dialogKeepsTheOptionOffWhenCancelled()
{
    SettingsDialog dialog;
    dialog.setEnableConfirmation([] { return false; });

    auto* box = dialog.findChild<QCheckBox*>(QStringLiteral("DeleteEmptyNotes"));
    QVERIFY(box);
    box->setChecked(true);

    QVERIFY(!box->isChecked());
    QVERIFY(!settings::deleteEmptyNotes());
    QVERIFY(!settings::emptyCleanupSince().isValid());
}

void TestSettings::deletesOnlyWhitespaceNotes()
{
    NoteService* service = makeService();
    const Note empty = service->createNote(QString());
    const Note spaces = service->createNote(QStringLiteral("   \n\t  "));
    const Note real = service->createNote(QStringLiteral("keep me"));

    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {}, QDateTime::currentDateTimeUtc().addSecs(-3600),
                         QDateTime::currentDateTimeUtc(), 0);

    QVERIFY(result.ok);
    QVERIFY(!result.removedIds.contains(real.id));
    QCOMPARE(static_cast<int>(result.removedIds.size()), 2);
    QVERIFY(!service->note(empty.id).has_value());
    QVERIFY(!service->note(spaces.id).has_value());
    QVERIFY(service->note(real.id).has_value());
}

void TestSettings::keepsNotesWithRealText()
{
    NoteService* service = makeService();
    const Note note = service->createNote(QStringLiteral("Buy milk"));

    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {}, QDateTime::currentDateTimeUtc().addSecs(-3600),
                         QDateTime::currentDateTimeUtc(), 0);

    QVERIFY(result.ok);
    QVERIFY(result.removedIds.isEmpty());
    QVERIFY(service->note(note.id).has_value());
}

void TestSettings::keepsOpenNotes()
{
    NoteService* service = makeService();
    const Note open = service->createNote(QString());
    const Note closed = service->createNote(QString());

    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {open.id}, QDateTime::currentDateTimeUtc().addSecs(-3600),
                         QDateTime::currentDateTimeUtc(), 0);

    QVERIFY(result.ok);
    QVERIFY(service->note(open.id).has_value());
    QVERIFY(!service->note(closed.id).has_value());
}

void TestSettings::keepsNotesChangedBeforeTheStartTime()
{
    NoteService* service = makeService();
    const Note note = service->createNote(QString());

    // The note was changed before the user turned the option on, so it stays.
    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {}, QDateTime::currentDateTimeUtc().addSecs(60),
                         QDateTime::currentDateTimeUtc(), 0);

    QVERIFY(result.ok);
    QVERIFY(result.removedIds.isEmpty());
    QVERIFY(service->note(note.id).has_value());
}

void TestSettings::keepsNotesInsideTheGracePeriod()
{
    NoteService* service = makeService();
    const Note note = service->createNote(QString());

    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {}, QDateTime::currentDateTimeUtc().addSecs(-3600),
                         QDateTime::currentDateTimeUtc(), 3600);

    QVERIFY(result.ok);
    QVERIFY(result.removedIds.isEmpty());
    QVERIFY(service->note(note.id).has_value());
}

void TestSettings::doesNothingWithoutAStartTime()
{
    NoteService* service = makeService();
    const Note note = service->createNote(QString());

    const EmptyNoteCleanup result =
        removeEmptyNotes(*service, {}, QDateTime(), QDateTime::currentDateTimeUtc(), 0);

    QVERIFY(result.ok);
    QVERIFY(result.removedIds.isEmpty());
    QVERIFY(service->note(note.id).has_value());
}

void TestSettings::dataDirectoryAndDatabaseAreOwnerOnly()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString directory = root.path() + QStringLiteral("/data");
    qputenv("PINNOTE_DATA_DIR", directory.toUtf8());

    paths::ensureDataDirectory();

    QFileInfo directoryInfo(directory);
    QVERIFY(directoryInfo.isDir());
    const QFile::Permissions directoryPermissions = directoryInfo.permissions();
    QVERIFY(directoryPermissions.testFlag(QFile::ReadOwner));
    QVERIFY(directoryPermissions.testFlag(QFile::WriteOwner));
    QVERIFY(directoryPermissions.testFlag(QFile::ExeOwner));
    QVERIFY(!directoryPermissions.testFlag(QFile::ReadGroup));
    QVERIFY(!directoryPermissions.testFlag(QFile::ReadOther));

    {
        NoteService service(paths::databaseFile());
        QVERIFY(service.createNote(QStringLiteral("private")).id > 0);
    }

    QFileInfo fileInfo(paths::databaseFile());
    QVERIFY(fileInfo.exists());
    const QFile::Permissions filePermissions = fileInfo.permissions();
    QVERIFY(filePermissions.testFlag(QFile::ReadOwner));
    QVERIFY(filePermissions.testFlag(QFile::WriteOwner));
    QVERIFY(!filePermissions.testFlag(QFile::ReadGroup));
    QVERIFY(!filePermissions.testFlag(QFile::ReadOther));
    QVERIFY(!filePermissions.testFlag(QFile::ExeOwner));

    qunsetenv("PINNOTE_DATA_DIR");
}

QTEST_MAIN(TestSettings)

#include "test_settings.moc"
