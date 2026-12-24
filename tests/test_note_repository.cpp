#include "pinnote/database/DatabaseError.h"
#include "pinnote/database/NoteRepository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

class TestNoteRepository : public QObject
{
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void initializesSchema();
    void createsNote();
    void editsNote();
    void rejectsEditOfMissingNote();
    void deletesNote();
    void rejectsDeleteOfMissingNote();
    void persistsNotesAfterReopen();
    void searchesNotesInBody();
    void treatsWildcardsAsText();
    void rejectsUnusableDatabasePath();
    void reportsMissingNote();
    void rejectsUnknownTag();
    void migratesLegacyColorColumn();
    void changesTextAndTagInOneTransaction();
    void refusesAChangeWithAnUnknownTag();
    void storesThePinnedState();
    void protectsTheDatabaseFile();

  private:
    QString freshDatabasePath();

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteRepository> m_repository;
};

QString TestNoteRepository::freshDatabasePath()
{
    return m_dir->path() + QStringLiteral("/data/notes.db");
}

void TestNoteRepository::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_repository = std::make_unique<NoteRepository>(freshDatabasePath());
    m_repository->initialize();
}

void TestNoteRepository::cleanup()
{
    m_repository.reset();
    m_dir.reset();
}

void TestNoteRepository::initializesSchema()
{
    QVERIFY(m_repository->isOpen());
    QCOMPARE(m_repository->noteCount(), 0);
    QVERIFY(m_repository->notes().isEmpty());
    QVERIFY(QFileInfo::exists(freshDatabasePath()));

    // Initializing a second time must be safe.
    m_repository->initialize();
    QCOMPARE(m_repository->noteCount(), 0);
}

void TestNoteRepository::createsNote()
{
    Note note;
    note.body = QStringLiteral("Buy milk\nand bread");
    note.tag = QStringLiteral("green");
    note.pinned = true;
    note.geometry = QRect(120, 80, 400, 320);

    const qint64 id = m_repository->createNote(note);
    QVERIFY(id > 0);

    const auto stored = m_repository->findNote(id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, note.body);
    QCOMPARE(stored->tag, note.tag);
    QCOMPARE(stored->pinned, true);
    QCOMPARE(stored->geometry, note.geometry);
    QCOMPARE(stored->title(), QStringLiteral("Buy milk"));
    QVERIFY(stored->createdAt.isValid());
    QVERIFY(stored->updatedAt.isValid());
    QCOMPARE(m_repository->noteCount(), 1);

    // A note without a tag gets the default tag.
    Note plain;
    plain.body = QStringLiteral("no tag given");
    QCOMPARE(m_repository->findNote(m_repository->createNote(plain))->tag,
             QStringLiteral("yellow"));
}

void TestNoteRepository::editsNote()
{
    Note note;
    note.body = QStringLiteral("First draft");
    const qint64 id = m_repository->createNote(note);
    QVERIFY(id > 0);

    Note stored = m_repository->findNote(id).value();
    const QDateTime before = stored.updatedAt;
    QTest::qWait(5);

    stored.body = QStringLiteral("Second draft\nwith more text");
    stored.tag = QStringLiteral("red");
    stored.pinned = true;
    stored.geometry = QRect(10, 20, 300, 250);

    QVERIFY(m_repository->updateNote(stored));

    const auto updated = m_repository->findNote(id);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->body, stored.body);
    QCOMPARE(updated->tag, QStringLiteral("red"));
    QCOMPARE(updated->pinned, true);
    QCOMPARE(updated->geometry, QRect(10, 20, 300, 250));
    QVERIFY(updated->updatedAt >= before);
}

void TestNoteRepository::rejectsEditOfMissingNote()
{
    Note ghost;
    ghost.id = 9999;
    ghost.body = QStringLiteral("nowhere");
    QVERIFY(!m_repository->updateNote(ghost));

    Note invalid;
    invalid.id = -1;
    QVERIFY(!m_repository->updateNote(invalid));
}

void TestNoteRepository::deletesNote()
{
    Note temporary;
    temporary.body = QStringLiteral("temporary");
    const qint64 id = m_repository->createNote(temporary);
    QVERIFY(id > 0);
    QCOMPARE(m_repository->noteCount(), 1);

    QVERIFY(m_repository->deleteNote(id));
    QCOMPARE(m_repository->noteCount(), 0);
    QVERIFY(!m_repository->findNote(id).has_value());
}

void TestNoteRepository::rejectsDeleteOfMissingNote()
{
    QVERIFY(!m_repository->deleteNote(4242));
    QVERIFY(!m_repository->deleteNote(0));
}

void TestNoteRepository::persistsNotesAfterReopen()
{
    Note note;
    note.body = QStringLiteral("Survives a restart");
    note.tag = QStringLiteral("blue");
    note.geometry = QRect(60, 60, 360, 300);
    const qint64 id = m_repository->createNote(note);

    m_repository.reset();

    auto reopened = std::make_unique<NoteRepository>(freshDatabasePath());
    reopened->initialize();
    const auto stored = reopened->findNote(id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, note.body);
    QCOMPARE(stored->tag, note.tag);
    QCOMPARE(stored->geometry, note.geometry);
    QCOMPARE(reopened->noteCount(), 1);
}

void TestNoteRepository::searchesNotesInBody()
{
    auto addNote = [this](const QString& body) {
        Note note;
        note.body = body;
        return m_repository->createNote(note);
    };
    addNote(QStringLiteral("Pick up the parcel"));
    addNote(QStringLiteral("Call the dentist"));
    addNote(QStringLiteral("PARCEL tracking number"));

    QCOMPARE(m_repository->searchNotes(QStringLiteral("parcel")).size(), 2);
    QCOMPARE(m_repository->searchNotes(QStringLiteral("PARCEL")).size(), 2);
    QCOMPARE(m_repository->searchNotes(QStringLiteral("dentist")).size(), 1);
    QCOMPARE(m_repository->searchNotes(QStringLiteral("")).size(), 3);
    QCOMPARE(m_repository->searchNotes(QStringLiteral("   ")).size(), 3);
    QVERIFY(m_repository->searchNotes(QStringLiteral("nothing here")).isEmpty());
}

void TestNoteRepository::treatsWildcardsAsText()
{
    Note percent;
    percent.body = QStringLiteral("100% done");
    Note plain;
    plain.body = QStringLiteral("plain text");
    m_repository->createNote(percent);
    m_repository->createNote(plain);

    QCOMPARE(m_repository->searchNotes(QStringLiteral("100%")).size(), 1);
    QVERIFY(m_repository->searchNotes(QStringLiteral("%")).size() == 1);
    QVERIFY(m_repository->searchNotes(QStringLiteral("_")).isEmpty());
}

void TestNoteRepository::rejectsUnusableDatabasePath()
{
    QVERIFY_EXCEPTION_THROWN(NoteRepository(QStringLiteral("/dev/null/pinnote/notes.db")),
                             DatabaseError);
}

void TestNoteRepository::reportsMissingNote()
{
    QVERIFY(!m_repository->findNote(12345).has_value());
    QVERIFY(!m_repository->findNote(-3).has_value());
}

void TestNoteRepository::rejectsUnknownTag()
{
    Note note;
    note.body = QStringLiteral("bad tag");
    note.tag = QStringLiteral("0121");

    QVERIFY_EXCEPTION_THROWN(m_repository->createNote(note), DatabaseError);
    QCOMPARE(m_repository->noteCount(), 0);

    Note stored;
    stored.body = QStringLiteral("good");
    const qint64 id = m_repository->createNote(stored);
    stored = m_repository->findNote(id).value();
    stored.tag = QStringLiteral("0121");
    QVERIFY_EXCEPTION_THROWN(m_repository->updateNote(stored), DatabaseError);
    QCOMPARE(m_repository->findNote(id)->tag, QStringLiteral("yellow"));
}

void TestNoteRepository::migratesLegacyColorColumn()
{
    // Build a 0.1.0 style file: no tag column, user_version 1, rows with colors.
    const QString path = m_dir->path() + QStringLiteral("/legacy/notes.db");
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    {
        const QString connection = QStringLiteral("legacy-setup");
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setDatabaseName(path);
        db.open();
        QSqlQuery query(db);
        QVERIFY(query.exec(QStringLiteral(
            "CREATE TABLE notes (id INTEGER PRIMARY KEY AUTOINCREMENT, body TEXT NOT NULL "
            "DEFAULT '', color TEXT NOT NULL DEFAULT 'yellow', pinned INTEGER NOT NULL "
            "DEFAULT 0, x INTEGER NOT NULL DEFAULT 0, y INTEGER NOT NULL DEFAULT 0, "
            "width INTEGER NOT NULL DEFAULT 0, height INTEGER NOT NULL DEFAULT 0, "
            "created_at TEXT NOT NULL, updated_at TEXT NOT NULL)")));
        QVERIFY(query.exec(QStringLiteral(
            "INSERT INTO notes (body, color, created_at, updated_at) VALUES "
            "('mint note', 'mint', '2024-01-01T10:00:00.000Z', '2024-01-01T10:00:00.000Z'),"
            "('odd note', 'chartreuse', '2024-01-02T10:00:00.000Z', '2024-01-02T10:00:00.000Z')")));
        QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 1")));
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("legacy-setup"));

    m_repository.reset();

    auto migrated = std::make_unique<NoteRepository>(path);
    migrated->initialize();
    const QVector<Note> notes = migrated->notes();
    QCOMPARE(notes.size(), 2);

    bool foundMint = false;
    bool foundOdd = false;
    for (const Note& note : notes) {
        if (note.body == QStringLiteral("mint note")) {
            QCOMPARE(note.tag, QStringLiteral("green"));
            foundMint = true;
        } else if (note.body == QStringLiteral("odd note")) {
            QCOMPARE(note.tag, QStringLiteral("yellow"));
            foundOdd = true;
        }
    }
    QVERIFY(foundMint);
    QVERIFY(foundOdd);

    // Running the upgrade again must not change anything.
    migrated->initialize();
    QCOMPARE(migrated->noteCount(), 2);
    migrated.reset();
}

void TestNoteRepository::changesTextAndTagInOneTransaction()
{
    Note note;
    note.body = QStringLiteral("original");
    note.tag = QStringLiteral("yellow");
    const qint64 id = m_repository->createNote(note);

    QVERIFY(m_repository->changeNote(id, QStringLiteral("changed"), QStringLiteral("blue")));
    auto stored = m_repository->findNote(id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, QStringLiteral("changed"));
    QCOMPARE(stored->tag, QStringLiteral("blue"));

    // A null value leaves that field untouched.
    QVERIFY(m_repository->changeNote(id, std::nullopt, QStringLiteral("red")));
    stored = m_repository->findNote(id);
    QCOMPARE(stored->body, QStringLiteral("changed"));
    QCOMPARE(stored->tag, QStringLiteral("red"));

    QVERIFY(m_repository->changeNote(id, QStringLiteral("text only"), std::nullopt));
    stored = m_repository->findNote(id);
    QCOMPARE(stored->body, QStringLiteral("text only"));
    QCOMPARE(stored->tag, QStringLiteral("red"));

    QVERIFY(!m_repository->changeNote(4242, QStringLiteral("nowhere"), QStringLiteral("gray")));
    QVERIFY(!m_repository->changeNote(-1, QStringLiteral("nowhere"), std::nullopt));
}

void TestNoteRepository::refusesAChangeWithAnUnknownTag()
{
    Note note;
    note.body = QStringLiteral("untouched");
    note.tag = QStringLiteral("green");
    const qint64 id = m_repository->createNote(note);

    // The bad tag is rejected before the transaction starts, so the text change
    // is not written on its own.
    QVERIFY_EXCEPTION_THROWN(
        m_repository->changeNote(id, QStringLiteral("new text"), QStringLiteral("pink")),
        DatabaseError);

    const auto stored = m_repository->findNote(id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, QStringLiteral("untouched"));
    QCOMPARE(stored->tag, QStringLiteral("green"));
}

void TestNoteRepository::storesThePinnedState()
{
    Note note;
    note.body = QStringLiteral("pin test");
    const qint64 id = m_repository->createNote(note);
    QVERIFY(!m_repository->findNote(id)->pinned);

    QVERIFY(m_repository->setNotePinned(id, true));
    QVERIFY(m_repository->findNote(id)->pinned);
    QCOMPARE(m_repository->findNote(id)->body, QStringLiteral("pin test"));

    QVERIFY(m_repository->setNotePinned(id, false));
    QVERIFY(!m_repository->findNote(id)->pinned);

    QVERIFY(!m_repository->setNotePinned(4242, true));
}

void TestNoteRepository::protectsTheDatabaseFile()
{
    const QFile::Permissions permissions = QFileInfo(freshDatabasePath()).permissions();
    QVERIFY(permissions.testFlag(QFile::ReadOwner));
    QVERIFY(permissions.testFlag(QFile::WriteOwner));
    QVERIFY(!permissions.testFlag(QFile::ReadGroup));
    QVERIFY(!permissions.testFlag(QFile::ReadOther));
}

QTEST_GUILESS_MAIN(TestNoteRepository)

#include "test_note_repository.moc"
