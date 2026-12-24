#include "pinnote/ui/ThemeManager.h"

#include "pinnote/tags/TagRegistry.h"

#include <QApplication>
#include <QFile>
#include <QSettings>

namespace pinnote {

ThemeManager::ThemeManager(QObject* parent) : QObject(parent)
{
    QSettings settings;
    const QString stored =
        settings.value(QStringLiteral("appearance/theme"), QStringLiteral("light")).toString();
    m_theme = (stored == QStringLiteral("dark")) ? Theme::Dark : Theme::Light;
}

ThemeManager& ThemeManager::instance()
{
    static ThemeManager manager;
    return manager;
}

QString ThemeManager::settingsValue(Theme theme)
{
    return theme == Theme::Dark ? QStringLiteral("dark") : QStringLiteral("light");
}

void ThemeManager::setTheme(Theme theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/theme"), settingsValue(m_theme));
    apply();
    emit themeChanged();
}

void ThemeManager::toggleTheme()
{
    setTheme(m_theme == Theme::Dark ? Theme::Light : Theme::Dark);
}

QHash<QString, QString> ThemeManager::tokens(Theme theme)
{
    if (theme == Theme::Dark) {
        return {
            {QStringLiteral("bg"), QStringLiteral("#171614")},
            {QStringLiteral("surface"), QStringLiteral("#211F1C")},
            {QStringLiteral("surfaceAlt"), QStringLiteral("#2B2824")},
            {QStringLiteral("text"), QStringLiteral("#F2ECE2")},
            {QStringLiteral("muted"), QStringLiteral("#A59A8A")},
            {QStringLiteral("accent"), QStringLiteral("#D9925A")},
            {QStringLiteral("accentText"), QStringLiteral("#1B1712")},
            {QStringLiteral("accentHover"), QStringLiteral("#E4A26C")},
            {QStringLiteral("accentPressed"), QStringLiteral("#C07E4B")},
            {QStringLiteral("border"), QStringLiteral("#353029")},
            {QStringLiteral("scroll"), QStringLiteral("#413B33")},
            {QStringLiteral("tooltipBg"), QStringLiteral("#2E2A25")},
            {QStringLiteral("tooltipText"), QStringLiteral("#F2ECE2")},
            {QStringLiteral("danger"), QStringLiteral("#E58E84")},
            {QStringLiteral("dangerBg"), QStringLiteral("#3A2320")},
        };
    }

    return {
        {QStringLiteral("bg"), QStringLiteral("#F4F1EB")},
        {QStringLiteral("surface"), QStringLiteral("#FFFFFF")},
        {QStringLiteral("surfaceAlt"), QStringLiteral("#EAE4DA")},
        {QStringLiteral("text"), QStringLiteral("#26221C")},
        {QStringLiteral("muted"), QStringLiteral("#857C6F")},
        {QStringLiteral("accent"), QStringLiteral("#C1723A")},
        {QStringLiteral("accentText"), QStringLiteral("#FFF8F1")},
        {QStringLiteral("accentHover"), QStringLiteral("#AD6231")},
        {QStringLiteral("accentPressed"), QStringLiteral("#935028")},
        {QStringLiteral("border"), QStringLiteral("#DCD5C9")},
        {QStringLiteral("scroll"), QStringLiteral("#C9C0B2")},
        {QStringLiteral("tooltipBg"), QStringLiteral("#26221C")},
        {QStringLiteral("tooltipText"), QStringLiteral("#FDF9F3")},
        {QStringLiteral("danger"), QStringLiteral("#A33B2E")},
        {QStringLiteral("dangerBg"), QStringLiteral("#F7E4E0")},
    };
}

QColor ThemeManager::color(const QString& token) const
{
    const QString value = tokens(m_theme).value(token);
    return value.isEmpty() ? QColor() : QColor(value);
}

QIcon ThemeManager::appIcon()
{
    static const QIcon icon = [] {
        QIcon result;
        for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
            result.addFile(QStringLiteral(":/icons/png/pinnote-%1.png").arg(size),
                           QSize(size, size));
        }
        return result;
    }();
    return icon;
}

QString ThemeManager::stylesheet() const
{
    QFile file(QStringLiteral(":/styles/app.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};

    QString qss = QString::fromUtf8(file.readAll());
    const QHash<QString, QString> values = tokens(m_theme);
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        qss.replace(QStringLiteral("@%1@").arg(it.key()), it.value());
    return qss;
}

void ThemeManager::apply()
{
    if (qApp)
        qApp->setStyleSheet(stylesheet());
}

QStringList ThemeManager::noteTags()
{
    return tags::ids();
}

QString ThemeManager::noteTagLabel(const QString& tag)
{
    return tags::displayName(tag);
}

QColor ThemeManager::noteBackground(const QString& tag, Theme theme)
{
    return QColor(tags::background(tag, theme == Theme::Dark));
}

QColor ThemeManager::noteForeground(const QString& tag, Theme theme)
{
    return QColor(tags::foreground(tag, theme == Theme::Dark));
}

} // namespace pinnote
