#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace pinnote::tags {

/// One note tag. The id is stored in the database and never changes.
/// The legacyColor value keeps older PinNote releases able to read the file.
struct TagDefinition
{
    QString id;
    QString displayName;
    QString lightBackground;
    QString lightForeground;
    QString darkBackground;
    QString darkForeground;
    QString swatch;
    QString legacyColor;
};

/// Every tag, in display order: red, orange, yellow, green, blue, purple, gray.
const QVector<TagDefinition>& all();

/// The tag that new notes get when the user gives no tag.
const TagDefinition& defaultTag();
QString defaultId();

/// Exact, case-sensitive lookup. Unknown tags are never replaced by the default.
bool exists(const QString& id);
std::optional<TagDefinition> find(const QString& id);

QStringList ids();

/// Display name of a known tag, or the raw id when the tag is unknown.
QString displayName(const QString& id);

/// Comma separated list for messages: "red, orange, yellow, green, blue, purple, gray".
QString availableTagList();

/// Background and foreground color of a tag for the light or dark theme,
/// as "#RRGGBB". The GUI turns the text into a QColor.
QString background(const QString& id, bool darkTheme);
QString foreground(const QString& id, bool darkTheme);

/// Accent color of a tag, used for small UI dots, as "#RRGGBB".
QString swatch(const QString& id);

/// Tag that older releases stored as a note color. Unknown input maps to the default tag.
QString tagForLegacyColor(const QString& legacyColor);

/// Note color that older releases understand for this tag.
QString legacyColorFor(const QString& id);

} // namespace pinnote::tags
