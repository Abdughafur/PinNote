#pragma once

#include <QString>
#include <QStringList>

namespace pinnote::cli {

/// Exit codes are part of the command line contract.
enum ExitCode
{
    Success = 0,
    UnexpectedError = 1,
    UsageError = 2,
    NoteNotFound = 3,
    DatabaseFailure = 4,
    Cancelled = 5,
};

/// The one help text used by "pn --help", "pn help" and "pn-help".
QString helpText();

/// The "pn" command: list, set, delete, help.
int run(const QStringList& arguments);

/// The "pn-new" command: create a note with an optional tag.
int runNew(const QStringList& arguments);

/// The "pn-help" command.
int runHelp(const QStringList& arguments);

} // namespace pinnote::cli
