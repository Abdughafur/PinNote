#include "pinnote/cli/CliRunner.h"

#include "pinnote/core/AppPaths.h"
#include "pinnote/database/DatabaseError.h"
#include "pinnote/ipc/ChangeNotifier.h"
#include "pinnote/models/Note.h"
#include "pinnote/services/NoteService.h"
#include "pinnote/tags/TagRegistry.h"

#include <QTextStream>

#include <exception>
#include <memory>

namespace pinnote::cli {

namespace {

void writeOut(const QString& text)
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);
    out << text;
    out.flush();
}

void writeErr(const QString& text)
{
    QTextStream err(stderr);
    err.setEncoding(QStringConverter::Utf8);
    err << text;
    err.flush();
}

/// The exact block the specification asks for when a tag is unknown.
void printUnknownTag(const QString& tag)
{
    writeErr(QStringLiteral("Error: Unknown tag '%1'.\n\n"
                            "Available tags:\n%2.\n\n"
                            "Example:\n"
                            "pn-new --tag red \"Hello\"\n")
                 .arg(tag, tags::availableTagList()));
}

void printMissingTagValue()
{
    writeErr(QStringLiteral("Error: The --tag option needs a tag name.\n\n"
                            "Available tags:\n%1.\n\n"
                            "Example:\n"
                            "pn-new --tag red \"Hello\"\n")
                 .arg(tags::availableTagList()));
}

void printUsageHint(const QString& tool)
{
    writeErr(QStringLiteral("Run '%1 --help' for usage.\n").arg(tool));
}

std::unique_ptr<NoteService> openService(QString* error)
{
    try {
        paths::ensureDataDirectory();
        return std::make_unique<NoteService>(paths::databaseFile());
    } catch (const DatabaseError& failure) {
        *error = failure.message();
    } catch (const std::exception& failure) {
        *error = QString::fromUtf8(failure.what());
    }
    return nullptr;
}

/// Parse a note id. Returns false for anything that is not a positive number.
bool parseNoteId(const QString& text, qint64* id)
{
    bool ok = false;
    const qint64 value = text.toLongLong(&ok);
    if (!ok || value <= 0)
        return false;
    *id = value;
    return true;
}

int reportServiceError(const NoteService& service)
{
    writeErr(QStringLiteral("Error: %1\n").arg(service.lastError()));
    return DatabaseFailure;
}

int runList(const QStringList& arguments)
{
    if (!arguments.isEmpty()) {
        writeErr(QStringLiteral("Error: 'pn list' takes no arguments.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    QString error;
    const auto service = openService(&error);
    if (!service) {
        writeErr(QStringLiteral("Error: %1\n").arg(error));
        return DatabaseFailure;
    }

    const QVector<Note> notes = service->notes();
    if (service->hasError())
        return reportServiceError(*service);

    if (notes.isEmpty()) {
        writeOut(QStringLiteral("No notes.\n"));
        return Success;
    }

    for (const Note& note : notes) {
        const QString title =
            note.title().isEmpty() ? QStringLiteral("(empty note)") : note.title();
        writeOut(QStringLiteral("%1\t%2\t%3\n").arg(QString::number(note.id), note.tag, title));
    }
    return Success;
}

int runSet(const QStringList& arguments)
{
    if (arguments.isEmpty()) {
        writeErr(QStringLiteral("Error: 'pn set' needs a note ID.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    qint64 id = -1;
    if (!parseNoteId(arguments.first(), &id)) {
        writeErr(QStringLiteral("Error: '%1' is not a valid note ID.\n\n").arg(arguments.first()));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    QString tag;
    QString text;
    bool hasTag = false;
    bool hasText = false;

    for (int index = 1; index < arguments.size(); ++index) {
        const QString option = arguments.at(index);
        if (option == QStringLiteral("--tag")) {
            if (index + 1 >= arguments.size() || arguments.at(index + 1).isEmpty()) {
                printMissingTagValue();
                return UsageError;
            }
            tag = arguments.at(++index);
            hasTag = true;
        } else if (option == QStringLiteral("--text")) {
            if (index + 1 >= arguments.size()) {
                writeErr(QStringLiteral("Error: The --text option needs a value.\n\n"));
                printUsageHint(QStringLiteral("pn"));
                return UsageError;
            }
            text = arguments.at(++index);
            hasText = true;
        } else if (option == QStringLiteral("--help") || option == QStringLiteral("-h")) {
            writeOut(helpText());
            return Success;
        } else {
            writeErr(QStringLiteral("Error: Unknown option '%1'.\n\n").arg(option));
            printUsageHint(QStringLiteral("pn"));
            return UsageError;
        }
    }

    if (!hasTag && !hasText) {
        writeErr(QStringLiteral("Error: Nothing to change. Use --tag and/or --text.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    if (hasTag && !tags::exists(tag)) {
        printUnknownTag(tag);
        return UsageError;
    }

    if (hasText && text.trimmed().isEmpty()) {
        writeErr(QStringLiteral("Error: The note text is empty.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    QString error;
    const auto service = openService(&error);
    if (!service) {
        writeErr(QStringLiteral("Error: %1\n").arg(error));
        return DatabaseFailure;
    }

    const auto stored = service->note(id);
    if (!stored) {
        if (service->hasError())
            return reportServiceError(*service);
        writeErr(QStringLiteral("Error: Note %1 was not found.\n").arg(id));
        return NoteNotFound;
    }

    // Both changes go through one transaction, so the note never keeps only
    // half of a requested change.
    const std::optional<QString> newText = hasText ? std::optional<QString>(text) : std::nullopt;
    const std::optional<QString> newTag = hasTag ? std::optional<QString>(tag) : std::nullopt;
    if (!service->changeNote(id, newText, newTag))
        return reportServiceError(*service);

    const auto updated = service->note(id);
    const QString shownTag = updated ? updated->tag : tag;
    writeOut(QStringLiteral("Updated note %1 (tag: %2).\n").arg(id).arg(shownTag));
    ipc::notifyChange(service->databasePath());
    return Success;
}

int runDelete(const QStringList& arguments)
{
    if (arguments.isEmpty()) {
        writeErr(QStringLiteral("Error: 'pn delete' needs a note ID.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    qint64 id = -1;
    if (!parseNoteId(arguments.first(), &id)) {
        writeErr(QStringLiteral("Error: '%1' is not a valid note ID.\n\n").arg(arguments.first()));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }

    bool assumeYes = false;
    for (int index = 1; index < arguments.size(); ++index) {
        const QString option = arguments.at(index);
        if (option == QStringLiteral("--yes")) {
            assumeYes = true;
        } else if (option == QStringLiteral("--help") || option == QStringLiteral("-h")) {
            writeOut(helpText());
            return Success;
        } else {
            writeErr(QStringLiteral("Error: Unknown option '%1'.\n\n").arg(option));
            printUsageHint(QStringLiteral("pn"));
            return UsageError;
        }
    }

    QString error;
    const auto service = openService(&error);
    if (!service) {
        writeErr(QStringLiteral("Error: %1\n").arg(error));
        return DatabaseFailure;
    }

    const auto note = service->note(id);
    if (!note) {
        if (service->hasError())
            return reportServiceError(*service);
        writeErr(QStringLiteral("Error: Note %1 was not found.\n").arg(id));
        return NoteNotFound;
    }

    if (!assumeYes) {
        const QString title =
            note->title().isEmpty() ? QStringLiteral("(empty note)") : note->title();
        writeOut(QStringLiteral("Delete note %1 \"%2\"? [y/N] ").arg(id).arg(title));
        QTextStream input(stdin);
        const QString answer = input.readLine().trimmed();
        const bool confirmed = answer.compare(QStringLiteral("y"), Qt::CaseInsensitive) == 0 ||
                               answer.compare(QStringLiteral("yes"), Qt::CaseInsensitive) == 0;
        if (!confirmed) {
            writeOut(QStringLiteral("Cancelled.\n"));
            return Cancelled;
        }
    }

    if (!service->deleteNote(id))
        return reportServiceError(*service);

    writeOut(QStringLiteral("Deleted note %1.\n").arg(id));
    ipc::notifyChange(service->databasePath());
    return Success;
}

} // namespace

QString helpText()
{
    return QStringLiteral("PinNote %1 command line\n\n"
                          "Usage:\n"
                          "  pn-new [--tag <tag>] \"text\"          Create a note.\n"
                          "  pn list                              Show all notes.\n"
                          "  pn set <ID> [--tag <tag>] [--text \"text\"]\n"
                          "                                       Change one note.\n"
                          "  pn delete <ID> [--yes]               Delete a note.\n"
                          "  pn --help, pn help, pn-help          Show this help.\n\n"
                          "Tags: %2\n"
                          "A new note gets the tag \"yellow\" unless --tag is given.\n\n"
                          "Examples:\n"
                          "  pn-new \"Hello\"\n"
                          "  pn-new --tag red \"Buy milk\"\n"
                          "  pn set 3 --tag blue --text \"New text\"\n"
                          "  pn delete 3 --yes\n\n"
                          "Exit codes:\n"
                          "  0  success            1  unexpected error\n"
                          "  2  usage error        3  note not found\n"
                          "  4  database error     5  cancelled\n")
        .arg(QStringLiteral(PINNOTE_VERSION), tags::availableTagList());
}

int run(const QStringList& arguments)
{
    if (arguments.isEmpty()) {
        writeErr(QStringLiteral("Error: No command given.\n\n") + helpText());
        return UsageError;
    }

    const QString command = arguments.first();
    if (command == QStringLiteral("--help") || command == QStringLiteral("-h") ||
        command == QStringLiteral("help")) {
        writeOut(helpText());
        return Success;
    }

    const QStringList rest = arguments.mid(1);
    if (command == QStringLiteral("list"))
        return runList(rest);
    if (command == QStringLiteral("set"))
        return runSet(rest);
    if (command == QStringLiteral("delete"))
        return runDelete(rest);

    writeErr(QStringLiteral("Error: Unknown command '%1'.\n\n").arg(command));
    printUsageHint(QStringLiteral("pn"));
    return UsageError;
}

int runNew(const QStringList& arguments)
{
    QString tag;
    QStringList words;

    for (int index = 0; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        if (argument == QStringLiteral("--tag")) {
            if (index + 1 >= arguments.size() || arguments.at(index + 1).isEmpty()) {
                printMissingTagValue();
                return UsageError;
            }
            tag = arguments.at(++index);
        } else if (argument == QStringLiteral("--help") || argument == QStringLiteral("-h")) {
            writeOut(helpText());
            return Success;
        } else if (argument.startsWith(QStringLiteral("--"))) {
            writeErr(QStringLiteral("Error: Unknown option '%1'.\n\n").arg(argument));
            printUsageHint(QStringLiteral("pn-new"));
            return UsageError;
        } else {
            words << argument;
        }
    }

    if (!tag.isEmpty() && !tags::exists(tag)) {
        printUnknownTag(tag);
        return UsageError;
    }

    const QString text = words.join(QLatin1Char(' '));
    if (text.trimmed().isEmpty()) {
        writeErr(QStringLiteral("Error: The note text is empty.\n\n"
                                "Example:\n"
                                "pn-new --tag red \"Hello\"\n"));
        return UsageError;
    }

    QString error;
    const auto service = openService(&error);
    if (!service) {
        writeErr(QStringLiteral("Error: %1\n").arg(error));
        return DatabaseFailure;
    }

    const Note note = service->createNote(text, tag);
    if (note.id < 0) {
        writeErr(QStringLiteral("Error: %1\n").arg(service->lastError()));
        return DatabaseFailure;
    }

    writeOut(QStringLiteral("Created note %1 (tag: %2).\n").arg(note.id).arg(note.tag));
    ipc::notifyChange(service->databasePath());
    return Success;
}

int runHelp(const QStringList& arguments)
{
    if (!arguments.isEmpty()) {
        writeErr(QStringLiteral("Error: 'pn-help' takes no arguments.\n\n"));
        printUsageHint(QStringLiteral("pn"));
        return UsageError;
    }
    writeOut(helpText());
    return Success;
}

} // namespace pinnote::cli
