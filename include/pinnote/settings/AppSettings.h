#pragma once

#include <QDateTime>

namespace pinnote::settings {

/// True when PinNote may delete empty notes. Off by default.
bool deleteEmptyNotes();

/// Turn the empty note cleanup on or off. Turning it on stores the current time
/// as the cleanup start. Notes whose last change is older than that are never
/// removed automatically, so enabling the option cannot delete existing notes.
void setDeleteEmptyNotes(bool enabled);

/// Start of the current empty note cleanup. Invalid when the option is off.
QDateTime emptyCleanupSince();

} // namespace pinnote::settings
