#include "pinnote/tags/TagRegistry.h"

namespace pinnote::tags {

namespace {

const QVector<TagDefinition>& registry()
{
    static const QVector<TagDefinition> definitions = {
        {QStringLiteral("red"), QStringLiteral("Red"), QStringLiteral("#F7DBE3"),
         QStringLiteral("#4A2333"), QStringLiteral("#3B2229"), QStringLiteral("#F7DBE3"),
         QStringLiteral("#C2698B"), QStringLiteral("rose")},
        {QStringLiteral("orange"), QStringLiteral("Orange"), QStringLiteral("#FADFD0"),
         QStringLiteral("#4A2A1B"), QStringLiteral("#3E2B22"), QStringLiteral("#F7DECF"),
         QStringLiteral("#D9825A"), QStringLiteral("peach")},
        {QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#FBEFB8"),
         QStringLiteral("#3D3520"), QStringLiteral("#3B3520"), QStringLiteral("#F5E9C3"),
         QStringLiteral("#D9A93B"), QStringLiteral("yellow")},
        {QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#DCEFD9"),
         QStringLiteral("#213D2A"), QStringLiteral("#223529"), QStringLiteral("#D9EEDC"),
         QStringLiteral("#5FA37A"), QStringLiteral("mint")},
        {QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#D9E8F5"),
         QStringLiteral("#1D3446"), QStringLiteral("#1F2E3B"), QStringLiteral("#D7E7F5"),
         QStringLiteral("#5A93BF"), QStringLiteral("sky")},
        {QStringLiteral("purple"), QStringLiteral("Purple"), QStringLiteral("#E6DEF3"),
         QStringLiteral("#322A47"), QStringLiteral("#2E273B"), QStringLiteral("#E6DEF3"),
         QStringLiteral("#8C79BD"), QStringLiteral("lilac")},
        {QStringLiteral("gray"), QStringLiteral("Gray"), QStringLiteral("#E5E2DC"),
         QStringLiteral("#33302A"), QStringLiteral("#34312C"), QStringLiteral("#E9E4DC"),
         QStringLiteral("#8C8377"), QStringLiteral("gray")},
    };
    return definitions;
}

} // namespace

const QVector<TagDefinition>& all()
{
    return registry();
}

const TagDefinition& defaultTag()
{
    return registry().at(2);
}

QString defaultId()
{
    return defaultTag().id;
}

bool exists(const QString& id)
{
    for (const TagDefinition& tag : registry()) {
        if (tag.id == id)
            return true;
    }
    return false;
}

std::optional<TagDefinition> find(const QString& id)
{
    for (const TagDefinition& tag : registry()) {
        if (tag.id == id)
            return tag;
    }
    return std::nullopt;
}

QStringList ids()
{
    QStringList result;
    result.reserve(registry().size());
    for (const TagDefinition& tag : registry())
        result << tag.id;
    return result;
}

QString displayName(const QString& id)
{
    const auto tag = find(id);
    return tag ? tag->displayName : id;
}

QString availableTagList()
{
    return ids().join(QStringLiteral(", "));
}

QString background(const QString& id, bool darkTheme)
{
    const auto tag = find(id);
    const TagDefinition& selected = tag ? *tag : defaultTag();
    return darkTheme ? selected.darkBackground : selected.lightBackground;
}

QString foreground(const QString& id, bool darkTheme)
{
    const auto tag = find(id);
    const TagDefinition& selected = tag ? *tag : defaultTag();
    return darkTheme ? selected.darkForeground : selected.lightForeground;
}

QString swatch(const QString& id)
{
    const auto tag = find(id);
    return (tag ? *tag : defaultTag()).swatch;
}

QString tagForLegacyColor(const QString& legacyColor)
{
    for (const TagDefinition& tag : registry()) {
        if (tag.legacyColor == legacyColor)
            return tag.id;
    }
    return defaultId();
}

QString legacyColorFor(const QString& id)
{
    const auto tag = find(id);
    return (tag ? *tag : defaultTag()).legacyColor;
}

} // namespace pinnote::tags
