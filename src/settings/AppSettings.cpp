#include "pinnote/settings/AppSettings.h"

#include <QSettings>

namespace pinnote::settings {

namespace {

const char* const kDeleteEmptyNotes = "notes/deleteEmptyNotes";
const char* const kEmptyCleanupSince = "notes/emptyCleanupSince";

} // namespace

bool deleteEmptyNotes()
{
    QSettings settings;
    return settings.value(QLatin1String(kDeleteEmptyNotes), false).toBool();
}

void setDeleteEmptyNotes(bool enabled)
{
    QSettings settings;
    settings.setValue(QLatin1String(kDeleteEmptyNotes), enabled);
    if (enabled) {
        settings.setValue(QLatin1String(kEmptyCleanupSince),
                          QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    } else {
        settings.remove(QLatin1String(kEmptyCleanupSince));
    }
}

QDateTime emptyCleanupSince()
{
    QSettings settings;
    const QString stored = settings.value(QLatin1String(kEmptyCleanupSince)).toString();
    if (stored.isEmpty())
        return {};
    QDateTime value = QDateTime::fromString(stored, Qt::ISODateWithMs);
    if (!value.isValid())
        return {};
    value.setTimeSpec(Qt::UTC);
    return value;
}

} // namespace pinnote::settings
