#pragma once

#include "pinnote/models/Note.h"

#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QTimer;
class QToolButton;

namespace pinnote {

class NoteService;

/// One independent, decorated sticky note window with autosave.
class NoteWindow : public QWidget
{
    Q_OBJECT

  public:
    NoteWindow(NoteService& service, Note note, QWidget* parent = nullptr);

    qint64 noteId() const { return m_note.id; }
    void focusEditor();

    /// True while the editor holds text or a tag that is not stored yet.
    bool hasUnsavedChanges() const { return m_dirty; }

    /// Save at once. Returns true when the note no longer has unsaved changes.
    bool flush();

    /// Close without saving or asking. The note was deleted in storage.
    void closeAfterDelete();

    /// Take the stored note after another process changed it. Text the user is
    /// still editing stays in the editor.
    void reloadFromStorage(const Note& note);

  signals:
    void noteClosed(qint64 id);
    void deleteRequested(qint64 id);

  protected:
    void closeEvent(QCloseEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private slots:
    void onTextChanged();
    void saveNow();
    void onThemeChanged();
    void showTagMenu();
    void togglePinned(bool pinned);
    void confirmDelete();
    void updateWindowTitle();

  private:
    void buildUi();
    void applyTheme();
    void markDirty();
    void placeAtSavedGeometry();

    NoteService& m_service;
    Note m_note;

    QPlainTextEdit* m_editor = nullptr;
    QWidget* m_accentBar = nullptr;
    QToolButton* m_tagButton = nullptr;
    QToolButton* m_pinButton = nullptr;
    QToolButton* m_menuButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QTimer* m_saveTimer = nullptr;
    QTimer* m_geometryTimer = nullptr;
    bool m_dirty = false;
    bool m_ready = false;
    bool m_animated = false;
    bool m_deleted = false;
};

} // namespace pinnote
