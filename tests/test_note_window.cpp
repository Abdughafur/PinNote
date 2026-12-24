#include "pinnote/services/NoteService.h"
#include "pinnote/ui/NoteWindow.h"

#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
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
    void debouncesSaving();
    void showsOnlyThreeDotsInTheMenu();
    void updatesTheAccentWithTheTag();
    void keepsTextWhenTheNoteIsGone();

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

void TestNoteWindow::debouncesSaving()
{
    const Note stored = m_service->createNote(QStringLiteral("start"));
    NoteWindow window(*m_service, stored);

    auto* editor = window.findChild<QPlainTextEdit*>(QStringLiteral("NoteEditor"));
    QVERIFY(editor);

    editor->setPlainText(QStringLiteral("a"));
    QTest::qWait(120);
    editor->setPlainText(QStringLiteral("ab"));
    QTest::qWait(120);
    editor->setPlainText(QStringLiteral("abc"));

    // Every edit restarted the timer, so nothing is stored yet.
    QVERIFY(window.hasUnsavedChanges());
    QCOMPARE(m_service->note(stored.id)->body, QStringLiteral("start"));

    QTRY_COMPARE_WITH_TIMEOUT(m_service->note(stored.id)->body, QStringLiteral("abc"), 4000);
    QVERIFY(!window.hasUnsavedChanges());
    QVERIFY(window.flush());
}

void TestNoteWindow::showsOnlyThreeDotsInTheMenu()
{
    const Note stored = m_service->createNote(QStringLiteral("menu"));
    NoteWindow window(*m_service, stored);

    auto* button = window.findChild<QToolButton*>(QStringLiteral("NoteMenuButton"));
    QVERIFY(button);
    QCOMPARE(button->text(), QStringLiteral("..."));
    QCOMPARE(button->arrowType(), Qt::NoArrow);
    QVERIFY(button->menu());
    QCOMPARE(button->menu()->actions().size(), 3);
}

void TestNoteWindow::updatesTheAccentWithTheTag()
{
    const Note stored = m_service->createNote(QStringLiteral("accent"), QStringLiteral("red"));
    NoteWindow window(*m_service, stored);

    QVERIFY(window.findChild<QWidget*>(QStringLiteral("NoteAccent")));
    QVERIFY(window.styleSheet().toLower().contains(QStringLiteral("#c2698b")));

    Note changed = stored;
    changed.tag = QStringLiteral("green");
    window.reloadFromStorage(changed);

    QVERIFY(window.styleSheet().toLower().contains(QStringLiteral("#5fa37a")));
    QVERIFY(!window.styleSheet().toLower().contains(QStringLiteral("#c2698b")));
}

void TestNoteWindow::keepsTextWhenTheNoteIsGone()
{
    const Note stored = m_service->createNote(QStringLiteral("lost"));

    // The window deletes itself on close, so it lives on the heap.
    auto* window = new NoteWindow(*m_service, stored);
    auto* editor = window->findChild<QPlainTextEdit*>(QStringLiteral("NoteEditor"));
    auto* status = window->findChild<QLabel*>(QStringLiteral("NoteStatus"));
    QVERIFY(editor);
    QVERIFY(status);

    QVERIFY(m_service->deleteNote(stored.id));
    editor->setPlainText(QStringLiteral("still here"));

    QVERIFY(!window->flush());
    QVERIFY(window->hasUnsavedChanges());
    QCOMPARE(editor->toPlainText(), QStringLiteral("still here"));
    QVERIFY(!status->text().isEmpty());

    // Close without a save prompt: the note is already deleted.
    window->closeAfterDelete();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

QTEST_MAIN(TestNoteWindow)

#include "test_note_window.moc"
