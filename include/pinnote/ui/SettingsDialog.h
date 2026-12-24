#pragma once

#include <QDialog>

#include <functional>

class QCheckBox;
class QRadioButton;

namespace pinnote {

/// Small settings window with appearance and note management. Every change
/// applies at once and is stored in QSettings.
class SettingsDialog : public QDialog
{
    Q_OBJECT

  public:
    explicit SettingsDialog(QWidget* parent = nullptr);

    /// Replace the warning that is shown before empty note cleanup is turned
    /// on. Tests use it; the real dialog asks the user.
    void setEnableConfirmation(std::function<bool()> confirm);

  signals:
    /// True when the user turned empty note cleanup on, false when off.
    void emptyNotesSettingChanged(bool enabled);

  private:
    bool confirmEnable();
    void onDeleteEmptyNotesToggled(bool enabled);

    QRadioButton* m_light = nullptr;
    QRadioButton* m_dark = nullptr;
    QCheckBox* m_deleteEmpty = nullptr;
    std::function<bool()> m_confirmEnable;
    bool m_updating = false;
};

} // namespace pinnote
