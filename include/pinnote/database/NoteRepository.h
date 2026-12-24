#pragma once

#include "pinnote/database/DatabaseError.h"
#include "pinnote/models/Note.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

#include <optional>

namespace pinnote {

/// SQLite storage for notes. Every public method is synchronous and throws
/// DatabaseError when the database cannot be read or written.
class NoteRepository
{
  public:
    explicit NoteRepository(QString databasePath);
    ~NoteRepository();

    NoteRepository(const NoteRepository&) = delete;
    NoteRepository& operator=(const NoteRepository&) = delete;

    QString databasePath() const { return m_databasePath; }
    bool isOpen() const { return m_db.isOpen(); }

    /// Create tables when missing. Safe to call on every start.
    void initialize();

    /// Insert a note and return its new id.
    qint64 createNote(const Note& note);

    /// Update an existing note. Returns false when the id does not exist.
    bool updateNote(const Note& note);

    /// Change the text and/or the tag of a note in one transaction. A null
    /// value leaves that field as it is. Returns false when the id does not
    /// exist. Nothing is written when either change fails.
    bool changeNote(qint64 id, const std::optional<QString>& text,
                    const std::optional<QString>& tag);

    /// Set only the pinned flag. Returns false when the id does not exist.
    bool setNotePinned(qint64 id, bool pinned);

    /// Delete a note. Returns false when the id does not exist.
    bool deleteNote(qint64 id);

    std::optional<Note> findNote(qint64 id) const;

    /// All notes, pinned first, newest first.
    QVector<Note> notes() const;

    /// Case-insensitive body search. An empty term returns all notes.
    QVector<Note> searchNotes(const QString& term) const;

    int noteCount() const;

  private:
    void open();
    void checkOpen() const;
    /// Owner read and write only, for the database and its WAL/SHM files.
    void protectFiles() const;
    static QString newConnectionName();
    static QStringList columnNames();
    static Note readNote(const class QSqlQuery& query);

    QSqlDatabase m_db;
    QString m_connectionName;
    QString m_databasePath;
};

} // namespace pinnote
