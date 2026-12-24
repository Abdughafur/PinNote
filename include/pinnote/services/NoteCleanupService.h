#pragma once

#include <QDateTime>
#include <QSet>
#include <QString>
#include <QVector>

namespace pinnote {

class NoteService;

/// What one empty note cleanup did.
struct EmptyNoteCleanup
{
    bool ok = true;
    QString error;
    QVector<qint64> removedIds;
};

/// Delete notes that hold no text. A note counts as empty when its body is
/// empty or only whitespace.
///
/// A note is kept when:
/// - it is open in a window (its id is in protectedIds), so it is being edited;
/// - it was created less than graceSeconds ago;
/// - its last change is not later than changedAfter, which is the moment the
///   user turned the option on. Notes that existed before that moment stay.
///
/// An invalid changedAfter deletes nothing. The function is deterministic: the
/// caller passes the current time, so tests control it.
EmptyNoteCleanup removeEmptyNotes(NoteService& service, const QSet<qint64>& protectedIds,
                                  const QDateTime& changedAfter, const QDateTime& now,
                                  int graceSeconds = 60);

} // namespace pinnote
