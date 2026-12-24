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
    try {
        auto stored = m_repository->findNote(id);
        if (!stored) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        stored->body = text;
        if (!m_repository->updateNote(*stored)) {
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

bool NoteService::setNoteTag(qint64 id, const QString& tag)
{
    if (!validateTag(tag))
        return false;

    try {
        auto stored = m_repository->findNote(id);
        if (!stored) {
            fail(QStringLiteral("This note no longer exists."));
            return false;
        }
        stored->tag = tag;
        if (!m_repository->updateNote(*stored)) {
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

std::optional<Note> NoteService::note(qint64 id) const
{
    try {
        return m_repository->findNote(id);
    } catch (const DatabaseError&) {
        return std::nullopt;
    }
}

QVector<Note> NoteService::notes() const
{
    try {
        return m_repository->notes();
    } catch (const DatabaseError&) {
        return {};
    }
}

QVector<Note> NoteService::searchNotes(const QString& term) const
{
    try {
        return m_repository->searchNotes(term);
    } catch (const DatabaseError&) {
        return {};
    }
}

int NoteService::noteCount() const
{
    try {
        return m_repository->noteCount();
    } catch (const DatabaseError&) {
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
