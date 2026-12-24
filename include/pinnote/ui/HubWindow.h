#pragma once

#include <QHash>
#include <QMainWindow>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QTimer;
class QToolButton;

namespace pinnote {

class NoteService;
class NoteWindow;

/// Main window: create notes, find them with search and manage them.
class HubWindow : public QMainWindow
{
    Q_OBJECT

  public:
    explicit HubWindow(NoteService& service, QWidget* parent = nullptr);
    ~HubWindow() override;

    void openNote(qint64 id);

  public slots:
    /// Reload the list and open note windows after another process changed the
    /// database. Windows with unsaved text keep that text.
    void reloadFromStorage();

  protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private slots:
    void createNote();
    void refresh();
    void scheduleRefresh();
    void onItemActivated(QListWidgetItem* item);
    void onDeleteSelected();
    void onThemeToggled();
    void onNoteClosed(qint64 id);
    void onDeleteRequested(qint64 id);
    void showError(const QString& message);

  private:
    void buildUi();
    QWidget* buildHeader();
    QWidget* buildFooter();
    qint64 selectedId() const;
    void openNoteWindow(const class Note& note);
    void updateCountLabel(int count, const QString& term);
    void placeNewWindow(Note& note);

    NoteService& m_service;
    QLineEdit* m_search = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_empty = nullptr;
    QLabel* m_count = nullptr;
    QLabel* m_errorBanner = nullptr;
    QToolButton* m_themeButton = nullptr;
    QTimer* m_searchTimer = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QTimer* m_errorTimer = nullptr;
    QHash<qint64, NoteWindow*> m_windows;
};

} // namespace pinnote
