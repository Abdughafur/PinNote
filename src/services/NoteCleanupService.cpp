#include "pinnote/services/NoteCleanupService.h"

#include "pinnote/services/NoteService.h"

namespace pinnote {

EmptyNoteCleanup removeEmptyNotes(NoteService& service, const QSet<qint64>& protectedIds,
                                  const QDateTime& changedAfter, const QDateTime& now,
                                  int graceSeconds)
{
    EmptyNoteCleanup result;

    // Without a start point, PinNote cannot tell new empty notes from old ones.
    if (!changedAfter.isValid())
        return result;

    const QDateTime graceStart = now.addSecs(-qMax(0, graceSeconds));

    const QVector<Note> notes = service.notes();
    if (service.hasError()) {
        result.ok = false;
        result.error = service.lastError();
        return result;
    }

    for (const Note& note : notes) {
        if (note.id <= 0 || protectedIds.contains(note.id))
            continue;
        if (!note.body.trimmed().isEmpty())
            continue;
        if (note.createdAt.isValid() && note.createdAt > graceStart)
            continue;
        if (!note.updatedAt.isValid() || note.updatedAt <= changedAfter)
            continue;

        if (!service.deleteNote(note.id)) {
            result.ok = false;
            result.error = service.lastError();
            break;
        }
        result.removedIds.append(note.id);
    }

    return result;
}

} // namespace pinnote
