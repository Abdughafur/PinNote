#pragma once

#include <QColor>
#include <QHash>
#include <QIcon>
#include <QObject>
#include <QString>
#include <QStringList>

namespace pinnote {

/// Applies the light or dark stylesheet and hands out theme colors.
class ThemeManager : public QObject
{
    Q_OBJECT

  public:
    enum class Theme
    {
        Light,
        Dark
    };
    Q_ENUM(Theme)

    static ThemeManager& instance();

    Theme theme() const { return m_theme; }
    bool isDark() const { return m_theme == Theme::Dark; }

    /// Apply a theme, remember it and notify open windows.
    void setTheme(Theme theme);
    void toggleTheme();

    /// Build the application stylesheet for the current theme.
    QString stylesheet() const;

    /// Set the application stylesheet from the current theme.
    void apply();

    /// Look up one palette value by token name, for example "surface".
    QColor color(const QString& token) const;

    /// Application icon built from bundled PNG sizes.
    static QIcon appIcon();

    /// Tag ids in display order, from the central tag registry.
    static QStringList noteTags();
    static QString noteTagLabel(const QString& tag);
    static QColor noteBackground(const QString& tag, Theme theme);
    static QColor noteForeground(const QString& tag, Theme theme);

  signals:
    void themeChanged();

  private:
    explicit ThemeManager(QObject* parent = nullptr);

    static QHash<QString, QString> tokens(Theme theme);
    static QString settingsValue(Theme theme);

    Theme m_theme = Theme::Light;
};

} // namespace pinnote
