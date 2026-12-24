#pragma once

#include <QString>

namespace pinnote::paths {

/// Directory that holds all persistent user data: ~/.local/share/pinnote.
/// Set PINNOTE_DATA_DIR to override it (used by tests and portable setups).
QString dataDirectory();

/// Full path of the SQLite database file.
QString databaseFile();

/// Create the data directory if it does not exist.
/// Throws std::runtime_error with a readable message when creation fails.
void ensureDataDirectory();

} // namespace pinnote::paths
