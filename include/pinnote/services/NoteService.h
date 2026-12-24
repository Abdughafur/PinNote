#pragma once

#include "pinnote/database/DatabaseError.h"
#include "pinnote/models/Note.h"

#include <QObject>
#include <QString>
#include <QVector>

#include <memory>
#include <optional>

namespace pinnote {

class NoteRepository;

/// Business layer between the UI, the CLI and the repository. Catches storage
/// errors, keeps the last error message for the caller and reports changes
/// with signals.
class NoteService : public QObject
{
    Q_OBJECT

  public:
    explicit NoteService(QString databasePath, QObject* parent = nullptr);
    ~NoteService() override;

    NoteService(const NoteService&) = delete;
    NoteService& operator=(const NoteService&) = delete;

    QString databasePath() const;

    /// Create and store a note. An empty tag means the default tag.
    /// Returns a note with id -1 when storage or validation fails.
    Note createNote(const QString& body = QString(), const QString& tag = QString());

    /// Update every stored field of the note. Unknown tags are rejected.
    bool updateNote(const Note& note);

    /// Change only the text of a stored note.
    bool setNoteText(qint64 id, const QString& text);

    /// Change only the tag of a stored note.
    bool setNoteTag(qint64 id, const QString& tag);

    bool deleteNote(qint64 id);
    std::optional<Note> note(qint64 id) const;
    QVector<Note> notes() const;
    QVector<Note> searchNotes(const QString& term) const;
    int noteCount() const;

    QString lastError() const { return m_lastError; }
    bool hasError() const { return !m_lastError.isEmpty(); }

  signals:
    void noteCreated(qint64 id);
    void noteUpdated(qint64 id);
    void noteRemoved(qint64 id);
    void errorOccurred(const QString& message);

  private:
    void fail(const QString& message);
    void clearError();
    bool validateTag(const QString& tag);

    std::unique_ptr<NoteRepository> m_repository;
    QString m_lastError;
};

} // namespace pinnote
