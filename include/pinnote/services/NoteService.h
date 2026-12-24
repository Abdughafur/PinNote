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

    /// Change text and/or tag in one database transaction. A null value leaves
    /// that field as it is. A failure writes nothing.
    bool changeNote(qint64 id, const std::optional<QString>& text = std::nullopt,
                    const std::optional<QString>& tag = std::nullopt);

    /// Change only the pin state of a stored note.
    bool setNotePinned(qint64 id, bool pinned);

    bool deleteNote(qint64 id);

    /// Read methods. A storage failure never looks like an empty result: it
    /// returns an empty value and sets lastError(). Callers must check hasError().
    std::optional<Note> note(qint64 id);
    QVector<Note> notes();
    QVector<Note> searchNotes(const QString& term);
    int noteCount();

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
