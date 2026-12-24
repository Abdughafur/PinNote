#include "pinnote/services/NoteService.h"

#include "pinnote/database/NoteRepository.h"
#include "pinnote/tags/TagRegistry.h"

namespace pinnote {

NoteService::NoteService(QString databasePath, QObject* parent)
    : QObject(parent), m_repository(std::make_unique<NoteRepository>(std::move(databasePath)))
{
    m_repository->initialize();
}

NoteService::~NoteService() = default;

QString NoteService::databasePath() const
{
    return m_repository ? m_repository->databasePath() : QString();
}

bool NoteService::validateTag(const QString& tag)
{
    if (tags::exists(tag))
        return true;
    fail(
        QStringLiteral("Unknown tag '%1'. Available tags: %2.").arg(tag, tags::availableTagList()));
    return false;
}

Note NoteService::createNote(const QString& body, const QString& tag)
{
    Note note;
    note.body = body;
    note.tag = tag.isEmpty() ? tags::defaultId() : tag;

    if (!validateTag(note.tag)) {
        Note failed;
        failed.body = body;
        failed.tag = note.tag;
        return failed;
    }

    try {
        note.id = m_repository->createNote(note);
        note = m_repository->findNote(note.id).value_or(note);
        clearError();
        emit noteCreated(note.id);
        return note;
    } catch (const DatabaseError& error) {
        fail(error.message());
        Note failed;
        failed.body = body;
        failed.tag = note.tag;
        return failed;
    }
}

bool NoteService::updateNote(const Note& note)
{
    if (!validateTag(note.tag))
        return false;

    try {
        const bool found = m_repository->updateNote(note);
        if (!found) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        clearError();
        emit noteUpdated(note.id);
        return true;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return false;
    }
}

bool NoteService::setNoteText(qint64 id, const QString& text)
{
    return changeNote(id, text, std::nullopt);
}

bool NoteService::setNoteTag(qint64 id, const QString& tag)
{
    return changeNote(id, std::nullopt, tag);
}

bool NoteService::changeNote(qint64 id, const std::optional<QString>& text,
                             const std::optional<QString>& tag)
{
    if (tag && !validateTag(*tag))
        return false;

    try {
        if (!m_repository->changeNote(id, text, tag)) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        clearError();
        emit noteUpdated(id);
        return true;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return false;
    }
}

bool NoteService::setNotePinned(qint64 id, bool pinned)
{
    try {
        if (!m_repository->setNotePinned(id, pinned)) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        clearError();
        emit noteUpdated(id);
        return true;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return false;
    }
}

bool NoteService::deleteNote(qint64 id)
{
    try {
        const bool deleted = m_repository->deleteNote(id);
        if (!deleted) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        clearError();
        emit noteRemoved(id);
        return true;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return false;
    }
}

std::optional<Note> NoteService::note(qint64 id)
{
    try {
        auto stored = m_repository->findNote(id);
        clearError();
        return stored;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return std::nullopt;
    }
}

QVector<Note> NoteService::notes()
{
    try {
        QVector<Note> stored = m_repository->notes();
        clearError();
        return stored;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return {};
    }
}

QVector<Note> NoteService::searchNotes(const QString& term)
{
    try {
        QVector<Note> stored = m_repository->searchNotes(term);
        clearError();
        return stored;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return {};
    }
}

int NoteService::noteCount()
{
    try {
        const int count = m_repository->noteCount();
        clearError();
        return count;
    } catch (const DatabaseError& error) {
        fail(error.message());
        return 0;
    }
}

void NoteService::fail(const QString& message)
{
    m_lastError = message;
    emit errorOccurred(message);
}

void NoteService::clearError()
{
    m_lastError.clear();
}

} // namespace pinnote
