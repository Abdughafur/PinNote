#include "pinnote/database/NoteRepository.h"

#include "pinnote/tags/TagRegistry.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPair>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>

#include <atomic>

namespace pinnote {

namespace {

/// Databases before 0.2.0 stored a note color. Version 2 adds the tag column.
constexpr int kSchemaVersion = 2;

const char* const kColumns =
    "id, body, color, tag, pinned, x, y, width, height, created_at, updated_at";

QString serializeDate(const QDateTime& dateTime)
{
    return dateTime.toUTC().toString(Qt::ISODateWithMs);
}

QDateTime parseDate(const QString& text)
{
    QDateTime value = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!value.isValid())
        value = QDateTime::fromString(text, Qt::ISODate);
    if (!value.isValid())
        return QDateTime::currentDateTimeUtc();
    value.setTimeSpec(Qt::UTC);
    return value;
}

void throwQueryError(const QSqlQuery& query, const QString& action)
{
    throw DatabaseError(QStringLiteral("%1 failed: %2").arg(action, query.lastError().text()));
}

QString unknownTagMessage(const QString& tag)
{
    return QStringLiteral("Unknown tag '%1'. Available tags: %2.")
        .arg(tag, tags::availableTagList());
}

QString validatedTag(const QString& tag)
{
    if (!tags::exists(tag))
        throw DatabaseError(unknownTagMessage(tag));
    return tag;
}

int readUserVersion(QSqlDatabase& db)
{
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next())
        throwQueryError(query, QStringLiteral("Reading the schema version"));
    return query.value(0).toInt();
}

bool hasColumn(QSqlDatabase& db, const QString& table, const QString& column)
{
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table)))
        throwQueryError(query, QStringLiteral("Reading the table layout"));
    while (query.next()) {
        if (query.value(1).toString() == column)
            return true;
    }
    return false;
}

} // namespace

NoteRepository::NoteRepository(QString databasePath)
    : m_connectionName(newConnectionName()),
      m_databasePath(QDir::cleanPath(std::move(databasePath)))
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        throw DatabaseError(QStringLiteral(
            "The Qt SQLite driver is not available. Install the libqt6sql6-sqlite package."));
    }

    const QFileInfo fileInfo(m_databasePath);
    const QString directory = fileInfo.absolutePath();
    if (!QDir().exists(directory) && !QDir().mkpath(directory)) {
        throw DatabaseError(
            QStringLiteral("Cannot create the database directory: %1").arg(directory));
    }

    open();
}

NoteRepository::~NoteRepository()
{
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

QString NoteRepository::newConnectionName()
{
    static std::atomic<int> counter{0};
    return QStringLiteral("pinnote-%1").arg(counter.fetch_add(1) + 1);
}

void NoteRepository::open()
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(m_databasePath);

    if (!m_db.open()) {
        const QString reason = m_db.lastError().text();
        m_db = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
        throw DatabaseError(
            QStringLiteral("Cannot open the database %1: %2").arg(m_databasePath, reason));
    }

    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    pragma.exec(QStringLiteral("PRAGMA synchronous = NORMAL"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout = 5000"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));

    protectFiles();
}

void NoteRepository::protectFiles() const
{
    // Notes are private. The database, the write ahead log and the shared memory
    // file stay readable and writable for the owner only. A failure (for example
    // on an exotic file system) must never stop the application.
    const QFile::Permissions ownerOnly = QFile::ReadOwner | QFile::WriteOwner;
    for (const QString& suffix : {QString(), QStringLiteral("-wal"), QStringLiteral("-shm")}) {
        const QString path = m_databasePath + suffix;
        if (QFileInfo::exists(path))
            QFile::setPermissions(path, ownerOnly);
    }
}

void NoteRepository::checkOpen() const
{
    if (!m_db.isOpen())
        throw DatabaseError(QStringLiteral("The database is not open: %1").arg(m_databasePath));
}

void NoteRepository::initialize()
{
    checkOpen();

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS notes ("
                                   "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                   "body TEXT NOT NULL DEFAULT '',"
                                   "color TEXT NOT NULL DEFAULT 'yellow',"
                                   "tag TEXT NOT NULL DEFAULT 'yellow',"
                                   "pinned INTEGER NOT NULL DEFAULT 0,"
                                   "x INTEGER NOT NULL DEFAULT 0,"
                                   "y INTEGER NOT NULL DEFAULT 0,"
                                   "width INTEGER NOT NULL DEFAULT 0,"
                                   "height INTEGER NOT NULL DEFAULT 0,"
                                   "created_at TEXT NOT NULL,"
                                   "updated_at TEXT NOT NULL)"))) {
        throwQueryError(query, QStringLiteral("Creating the notes table"));
    }

    if (!query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_notes_updated_at "
                                   "ON notes(updated_at)"))) {
        throwQueryError(query, QStringLiteral("Creating the notes index"));
    }

    if (readUserVersion(m_db) >= kSchemaVersion)
        return;

    // Upgrade in one transaction so a failure cannot leave a half-migrated file.
    if (!m_db.transaction())
        throw DatabaseError(
            QStringLiteral("Cannot start the schema upgrade: %1").arg(m_db.lastError().text()));
    try {
        if (!hasColumn(m_db, QStringLiteral("notes"), QStringLiteral("tag"))) {
            QSqlQuery alter(m_db);
            if (!alter.exec(QStringLiteral("ALTER TABLE notes ADD COLUMN tag TEXT NOT NULL "
                                           "DEFAULT 'yellow'"))) {
                throwQueryError(alter, QStringLiteral("Adding the tag column"));
            }
        }

        for (const tags::TagDefinition& tag : tags::all()) {
            QSqlQuery backfill(m_db);
            backfill.prepare(QStringLiteral("UPDATE notes SET tag = :tag "
                                            "WHERE lower(color) = :color"));
            backfill.bindValue(QStringLiteral(":tag"), tag.id);
            backfill.bindValue(QStringLiteral(":color"), tag.legacyColor);
            if (!backfill.exec())
                throwQueryError(backfill, QStringLiteral("Upgrading note tags"));
        }

        // Rows with an unusable tag fall back to the tag of their stored color.
        QSqlQuery audit(m_db);
        if (!audit.exec(QStringLiteral("SELECT id, color, tag FROM notes")))
            throwQueryError(audit, QStringLiteral("Checking note tags"));
        QVector<QPair<qint64, QString>> repairs;
        while (audit.next()) {
            const QString tag = audit.value(2).toString();
            if (!tags::exists(tag))
                repairs.append({audit.value(0).toLongLong(),
                                tags::tagForLegacyColor(audit.value(1).toString())});
        }
        for (const auto& repair : repairs) {
            QSqlQuery fix(m_db);
            fix.prepare(QStringLiteral("UPDATE notes SET tag = :tag WHERE id = :id"));
            fix.bindValue(QStringLiteral(":tag"), repair.second);
            fix.bindValue(QStringLiteral(":id"), repair.first);
            if (!fix.exec())
                throwQueryError(fix, QStringLiteral("Repairing a note tag"));
        }

        QSqlQuery version(m_db);
        if (!version.exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion)))
            throwQueryError(version, QStringLiteral("Setting the schema version"));

        if (!m_db.commit()) {
            throw DatabaseError(QStringLiteral("Cannot commit the schema upgrade: %1")
                                    .arg(m_db.lastError().text()));
        }
    } catch (...) {
        m_db.rollback();
        throw;
    }

    protectFiles();
}

qint64 NoteRepository::createNote(const Note& note)
{
    checkOpen();

    const QString tag = validatedTag(note.tag);

    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime created = note.createdAt.isValid() ? note.createdAt : now;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO notes (body, color, tag, pinned, x, y, width, height, created_at, updated_at) "
        "VALUES (:body, :color, :tag, :pinned, :x, :y, :width, :height, :created, :updated)"));
    query.bindValue(QStringLiteral(":body"), note.body.isNull() ? QStringLiteral("") : note.body);
    query.bindValue(QStringLiteral(":color"), tags::legacyColorFor(tag));
    query.bindValue(QStringLiteral(":tag"), tag);
    query.bindValue(QStringLiteral(":pinned"), note.pinned ? 1 : 0);
    query.bindValue(QStringLiteral(":x"), note.geometry.x());
    query.bindValue(QStringLiteral(":y"), note.geometry.y());
    query.bindValue(QStringLiteral(":width"), note.geometry.width());
    query.bindValue(QStringLiteral(":height"), note.geometry.height());
    query.bindValue(QStringLiteral(":created"), serializeDate(created));
    query.bindValue(QStringLiteral(":updated"), serializeDate(now));

    if (!query.exec())
        throwQueryError(query, QStringLiteral("Inserting the note"));

    bool ok = false;
    const qint64 id = query.lastInsertId().toLongLong(&ok);
    if (!ok || id <= 0)
        throw DatabaseError(QStringLiteral("Inserting the note returned no valid id"));
    protectFiles();
    return id;
}

bool NoteRepository::updateNote(const Note& note)
{
    checkOpen();
    if (note.id <= 0)
        return false;

    QSqlQuery exists(m_db);
    exists.prepare(QStringLiteral("SELECT 1 FROM notes WHERE id = :id"));
    exists.bindValue(QStringLiteral(":id"), note.id);
    if (!exists.exec())
        throwQueryError(exists, QStringLiteral("Looking up the note"));
    if (!exists.next())
        return false;

    const QString tag = validatedTag(note.tag);

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE notes SET body = :body, color = :color, tag = :tag, "
                                 "pinned = :pinned, "
                                 "x = :x, y = :y, width = :width, height = :height, "
                                 "updated_at = :updated WHERE id = :id"));
    query.bindValue(QStringLiteral(":body"), note.body.isNull() ? QStringLiteral("") : note.body);
    query.bindValue(QStringLiteral(":color"), tags::legacyColorFor(tag));
    query.bindValue(QStringLiteral(":tag"), tag);
    query.bindValue(QStringLiteral(":pinned"), note.pinned ? 1 : 0);
    query.bindValue(QStringLiteral(":x"), note.geometry.x());
    query.bindValue(QStringLiteral(":y"), note.geometry.y());
    query.bindValue(QStringLiteral(":width"), note.geometry.width());
    query.bindValue(QStringLiteral(":height"), note.geometry.height());
    query.bindValue(QStringLiteral(":updated"), serializeDate(QDateTime::currentDateTimeUtc()));
    query.bindValue(QStringLiteral(":id"), note.id);

    if (!query.exec())
        throwQueryError(query, QStringLiteral("Updating the note"));
    protectFiles();
    return true;
}

bool NoteRepository::changeNote(qint64 id, const std::optional<QString>& text,
                                const std::optional<QString>& tag)
{
    checkOpen();
    if (id <= 0)
        return false;

    // Validate before the transaction, so a bad tag cannot even start a write.
    if (tag)
        validatedTag(*tag);

    if (!m_db.transaction())
        throw DatabaseError(
            QStringLiteral("Cannot start the note change: %1").arg(m_db.lastError().text()));

    bool found = false;
    try {
        auto stored = findNote(id);
        if (!stored) {
            m_db.rollback();
            return false;
        }

        if (text)
            stored->body = *text;
        if (tag)
            stored->tag = *tag;

        found = updateNote(*stored);
        if (!found) {
            m_db.rollback();
            return false;
        }

        if (!m_db.commit()) {
            throw DatabaseError(
                QStringLiteral("Cannot save the note change: %1").arg(m_db.lastError().text()));
        }
    } catch (...) {
        m_db.rollback();
        throw;
    }

    protectFiles();
    return true;
}

bool NoteRepository::setNotePinned(qint64 id, bool pinned)
{
    checkOpen();
    if (id <= 0)
        return false;

    QSqlQuery query(m_db);
    query.prepare(
        QStringLiteral("UPDATE notes SET pinned = :pinned, updated_at = :updated WHERE id = :id"));
    query.bindValue(QStringLiteral(":pinned"), pinned ? 1 : 0);
    query.bindValue(QStringLiteral(":updated"), serializeDate(QDateTime::currentDateTimeUtc()));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec())
        throwQueryError(query, QStringLiteral("Changing the pin state"));
    protectFiles();
    return query.numRowsAffected() > 0;
}

bool NoteRepository::deleteNote(qint64 id)
{
    checkOpen();
    if (id <= 0)
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM notes WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec())
        throwQueryError(query, QStringLiteral("Deleting the note"));
    protectFiles();
    return query.numRowsAffected() > 0;
}

std::optional<Note> NoteRepository::findNote(qint64 id) const
{
    checkOpen();
    if (id <= 0)
        return std::nullopt;

    QSqlQuery query(m_db);
    query.prepare(
        QStringLiteral("SELECT %1 FROM notes WHERE id = :id").arg(QLatin1String(kColumns)));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec())
        throwQueryError(query, QStringLiteral("Reading the note"));
    if (!query.next())
        return std::nullopt;
    return readNote(query);
}

QVector<Note> NoteRepository::notes() const
{
    checkOpen();

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT %1 FROM notes ORDER BY pinned DESC, updated_at DESC")
                        .arg(QLatin1String(kColumns)))) {
        throwQueryError(query, QStringLiteral("Listing notes"));
    }

    QVector<Note> result;
    while (query.next())
        result.push_back(readNote(query));
    return result;
}

QVector<Note> NoteRepository::searchNotes(const QString& term) const
{
    checkOpen();

    const QString needle = term.trimmed();
    if (needle.isEmpty())
        return notes();

    QString escaped = needle;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT %1 FROM notes WHERE body LIKE :pattern ESCAPE '\\' "
                                 "ORDER BY pinned DESC, updated_at DESC LIMIT 500")
                      .arg(QLatin1String(kColumns)));
    query.bindValue(QStringLiteral(":pattern"),
                    QStringLiteral("%") + escaped + QStringLiteral("%"));
    if (!query.exec())
        throwQueryError(query, QStringLiteral("Searching notes"));

    QVector<Note> result;
    while (query.next())
        result.push_back(readNote(query));
    return result;
}

int NoteRepository::noteCount() const
{
    checkOpen();

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM notes")) || !query.next())
        throwQueryError(query, QStringLiteral("Counting notes"));
    return query.value(0).toInt();
}

Note NoteRepository::readNote(const QSqlQuery& query)
{
    Note note;
    note.id = query.value(0).toLongLong();
    note.body = query.value(1).toString();
    note.tag = query.value(3).toString();
    if (!tags::exists(note.tag))
        note.tag = tags::tagForLegacyColor(query.value(2).toString());
    note.pinned = query.value(4).toInt() != 0;
    note.geometry = QRect(query.value(5).toInt(), query.value(6).toInt(), query.value(7).toInt(),
                          query.value(8).toInt());
    note.createdAt = parseDate(query.value(9).toString());
    note.updatedAt = parseDate(query.value(10).toString());
    return note;
}

} // namespace pinnote
