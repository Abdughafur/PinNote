#include "pinnote/core/AppPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <stdexcept>

namespace pinnote::paths {

namespace {

/// The data directory holds only PinNote user data, so only the owner may read it.
void restrictDirectory(const QString& directory)
{
    QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

} // namespace

QString dataDirectory()
{
    const QString overridePath = qEnvironmentVariable("PINNOTE_DATA_DIR").trimmed();
    if (!overridePath.isEmpty())
        return QDir::cleanPath(overridePath);

    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString fallback = QDir::homePath() + QStringLiteral("/.local/share");
    return QDir::cleanPath((base.isEmpty() ? fallback : base) + QStringLiteral("/pinnote"));
}

QString databaseFile()
{
    return dataDirectory() + QStringLiteral("/notes.db");
}

void ensureDataDirectory()
{
    const QString dir = dataDirectory();

    if (!QFileInfo::exists(dir) && !QDir().mkpath(dir)) {
        throw std::runtime_error(
            QStringLiteral("Cannot create the PinNote data directory: %1").arg(dir).toStdString());
    }

    // New and existing directories get 0700. A tighter mode for user data never
    // breaks an existing database: SQLite only needs the owner to read and write.
    restrictDirectory(dir);
}

} // namespace pinnote::paths
