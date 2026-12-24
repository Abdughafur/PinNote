#include "pinnote/models/Note.h"

namespace pinnote {

QString Note::title() const
{
    const QStringList lines = body.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            if (trimmed.size() > 80)
                return trimmed.left(77) + QStringLiteral("...");
            return trimmed;
        }
    }
    return {};
}

QString Note::preview() const
{
    const QStringList lines = body.split(QLatin1Char('\n'));
    int first = 0;
    while (first < lines.size() && lines.at(first).trimmed().isEmpty())
        ++first;

    QStringList rest;
    for (int i = first + 1; i < lines.size() && rest.size() < 2; ++i) {
        const QString trimmed = lines.at(i).trimmed();
        if (!trimmed.isEmpty())
            rest << trimmed;
    }

    QString text = rest.join(QLatin1Char(' '));
    if (text.size() > 140)
        text = text.left(137) + QStringLiteral("...");
    return text;
}

} // namespace pinnote
