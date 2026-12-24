#include "pinnote/services/NoteService.h"
#include "pinnote/ui/NoteWindow.h"

#include <QPlainTextEdit>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <memory>

using namespace pinnote;

/// Checks the live reload of an open note window against a real database.
class TestNoteWindow : public QObject
{
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void takesTextAndTagFromStorage();
    void keepsUnsavedTextOnReload();
    void takesTheNewTagOnReload();

  private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteService> m_service;
};

void TestNoteWindow::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_service = std::make_unique<NoteService>(m_dir->path() + QStringLiteral("/notes.db"));
}

void TestNoteWindow::cleanup()
{
    m_service.reset();
    m_dir.reset();
}

void TestNoteWindow::takesTextAndTagFromStorage()
{
    const Note stored = m_service->createNote(QStringLiteral("first"), QStringLiteral("green"));
    NoteWindow window(*m_service, stored);

    Note changed = stored;
    changed.body = QStringLiteral("second");
    changed.tag = QStringLiteral("purple");
    window.reloadFromStorage(changed);

    auto* editor = window.findChild<QPlainTextEdit*>(QStringLiteral("NoteEditor"));
    QVERIFY(editor);
    QCOMPARE(editor->toPlainText(), QStringLiteral("second"));
    QVERIFY(window.styleSheet().toLower().contains(QStringLiteral("#e6def3")));
}

void TestNoteWindow::keepsUnsavedTextOnReload()
{
    const Note stored = m_service->createNote(QStringLiteral("stored"), QStringLiteral("blue"));
    NoteWindow window(*m_service, stored);

    auto* editor = window.findChild<QPlainTextEdit*>(QStringLiteral("NoteEditor"));
    QVERIFY(editor);
    editor->setPlainText(QStringLiteral("still typing"));

    Note changed = stored;
    changed.body = QStringLiteral("changed by the command line");
    window.reloadFromStorage(changed);

    QCOMPARE(editor->toPlainText(), QStringLiteral("still typing"));
}

void TestNoteWindow::takesTheNewTagOnReload()
{
    const Note stored = m_service->createNote(QStringLiteral("note"), QStringLiteral("red"));
    NoteWindow window(*m_service, stored);

    Note changed = stored;
    changed.tag = QStringLiteral("gray");
    window.reloadFromStorage(changed);

    QVERIFY(window.styleSheet().toLower().contains(QStringLiteral("#e5e2dc")));
}

QTEST_MAIN(TestNoteWindow)

#include "test_note_window.moc"
