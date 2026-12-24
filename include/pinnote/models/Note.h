#pragma once

#include <QDateTime>
#include <QRect>
#include <QString>

namespace pinnote {

/// One sticky note. The title is not stored: it is the first non-empty line.
struct Note
{
    qint64 id = -1;
    QString body;
    /// Tag id from pinnote::tags. Defaults to the yellow tag.
    QString tag = QStringLiteral("yellow");
    bool pinned = false;
    QRect geometry; // saved window position and size; invalid when width/height are small
    QDateTime createdAt;
    QDateTime updatedAt;

    /// First non-empty line of the body, trimmed and limited to 80 characters.
    QString title() const;

    /// Remaining lines, flattened into one short preview string.
    QString preview() const;

    /// Window geometry is usable when it has a sane size.
    bool hasUsableGeometry() const { return geometry.width() >= 240 && geometry.height() >= 200; }
};

} // namespace pinnote
