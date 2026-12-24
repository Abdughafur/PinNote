#pragma once

#include <QHash>
#include <QMainWindow>

#include <functional>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPoint;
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

    /// Build the context menu for one note. The caller owns the menu.
    QMenu* createNoteMenu(qint64 id);

    /// Replace the delete confirmation. Tests use it; the real window asks.
    void setDeleteConfirmation(std::function<bool(qint64)> confirm);

  public slots:
    /// Reload the list and open note windows after another process changed the
    /// database. Windows with unsaved text keep that text.
    void reloadFromStorage();

    /// Delete empty notes when the user enabled that option.
    void runEmptyNoteCleanup();

    void openSettings();

  protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private slots:
    void createNote();
    void refresh();
    void scheduleRefresh();
    void onItemActivated(QListWidgetItem* item);
    void onListContextMenu(const QPoint& pos);
    void onDeleteSelected();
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
    void togglePinned(qint64 id);
    bool confirmDelete(qint64 id);
    void requestDelete(qint64 id);
    void deleteNote(qint64 id);

    NoteService& m_service;
    QLineEdit* m_search = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_empty = nullptr;
    QLabel* m_count = nullptr;
    QLabel* m_errorBanner = nullptr;
    QToolButton* m_settingsButton = nullptr;
    QTimer* m_searchTimer = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QTimer* m_errorTimer = nullptr;
    QHash<qint64, NoteWindow*> m_windows;
    std::function<bool(qint64)> m_confirmDelete;
};

} // namespace pinnote
