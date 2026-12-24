#include "pinnote/core/AppPaths.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <stdexcept>

namespace pinnote::paths {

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
    if (QFileInfo::exists(dir))
        return;

    if (!QDir().mkpath(dir)) {
        throw std::runtime_error(
            QStringLiteral("Cannot create the PinNote data directory: %1").arg(dir).toStdString());
    }
}

} // namespace pinnote::paths
