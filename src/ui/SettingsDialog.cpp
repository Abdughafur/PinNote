#include "pinnote/ui/SettingsDialog.h"

#include "pinnote/settings/AppSettings.h"
#include "pinnote/ui/ThemeManager.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace pinnote {

namespace {

QLabel* sectionTitle(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("SectionTitle"));
    return label;
}

QLabel* sectionHint(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("SectionHint"));
    label->setWordWrap(true);
    return label;
}

} // namespace

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("SettingsDialog"));
    setWindowTitle(tr("Settings"));
    setWindowIcon(ThemeManager::appIcon());
    setMinimumWidth(400);
    setSizeGripEnabled(false);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 18);
    root->setSpacing(14);

    auto* title = new QLabel(tr("Settings"), this);
    title->setObjectName(QStringLiteral("SettingsTitle"));
    root->addWidget(title);

    // Appearance -----------------------------------------------------------------
    root->addSpacing(4);
    root->addWidget(sectionTitle(tr("Appearance"), this));

    m_light = new QRadioButton(tr("&Light mode"), this);
    m_light->setObjectName(QStringLiteral("ThemeLight"));
    m_dark = new QRadioButton(tr("&Dark mode"), this);
    m_dark->setObjectName(QStringLiteral("ThemeDark"));

    auto* themeGroup = new QButtonGroup(this);
    themeGroup->addButton(m_light);
    themeGroup->addButton(m_dark);

    if (ThemeManager::instance().isDark())
        m_dark->setChecked(true);
    else
        m_light->setChecked(true);

    connect(m_light, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            ThemeManager::instance().setTheme(ThemeManager::Theme::Light);
    });
    connect(m_dark, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            ThemeManager::instance().setTheme(ThemeManager::Theme::Dark);
    });

    root->addWidget(m_light);
    root->addWidget(m_dark);
    root->addWidget(sectionHint(tr("The theme applies to every window and is remembered."), this));

    // Note management ------------------------------------------------------------
    root->addSpacing(8);
    root->addWidget(sectionTitle(tr("Note management"), this));

    m_deleteEmpty = new QCheckBox(tr("Automatically delete e&mpty notes"), this);
    m_deleteEmpty->setObjectName(QStringLiteral("DeleteEmptyNotes"));
    m_deleteEmpty->setChecked(settings::deleteEmptyNotes());
    connect(m_deleteEmpty, &QCheckBox::toggled, this, &SettingsDialog::onDeleteEmptyNotesToggled);
    root->addWidget(m_deleteEmpty);

    root->addWidget(
        sectionHint(tr("A note with no text, or only spaces, is deleted when it closes. Notes you "
                       "have open are never deleted. Notes that existed before you turn this on "
                       "are kept. This setting is off by default."),
                    this));

    root->addStretch(1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (auto* close = buttons->button(QDialogButtonBox::Close)) {
        close->setObjectName(QStringLiteral("SecondaryButton"));
        close->setDefault(true);
    }
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    root->addWidget(buttons);

    // Tab order for keyboard use: theme, then note management, then close.
    setTabOrder(m_light, m_dark);
    setTabOrder(m_dark, m_deleteEmpty);
    setTabOrder(m_deleteEmpty, buttons);
    m_light->setFocus();
}

void SettingsDialog::setEnableConfirmation(std::function<bool()> confirm)
{
    m_confirmEnable = std::move(confirm);
}

bool SettingsDialog::confirmEnable()
{
    if (m_confirmEnable)
        return m_confirmEnable();

    const auto answer = QMessageBox::warning(
        this, tr("Delete empty notes"),
        tr("PinNote will delete notes that have no text when they close.\n\n"
           "Notes you still have open and notes that already exist are safe.\n\n"
           "Turn on automatic deletion?"),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    return answer == QMessageBox::Yes;
}

void SettingsDialog::onDeleteEmptyNotesToggled(bool enabled)
{
    if (m_updating)
        return;

    if (enabled && !confirmEnable()) {
        m_updating = true;
        m_deleteEmpty->setChecked(false);
        m_updating = false;
        return;
    }

    settings::setDeleteEmptyNotes(enabled);
    emit emptyNotesSettingChanged(enabled);
}

} // namespace pinnote
