#include "pinnote/services/NoteService.h"
#include "pinnote/ui/HubWindow.h"
#include "pinnote/ui/NoteWindow.h"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QListWidget>
#include <QMenu>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

namespace {

// Mirror of the roles the hub stores on every list item.
enum ItemRole
{
    IdRole = Qt::UserRole + 1,
    TitleRole,
    PreviewRole,
    TagRole,
    TimeRole,
    PinnedRole,
};

} // namespace

/// Checks the right-click menu of the note list against a real database.
class TestContextMenu : public QObject
{
    Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void cleanup();

    void rightClickSelectsTheClickedNote();
    void pinAndUnpinFromTheMenu();
    void deleteAfterConfirmation();
    void cancelKeepsTheNote();
    void openActionOpensTheNote();

  private:
    QMenu* openMenuAt(HubWindow& hub, QListWidget* list, int row);
    void triggerAction(HubWindow& hub, QListWidget* list, int row, const QString& actionName);

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteService> m_service;
    std::unique_ptr<HubWindow> m_hub;
    QListWidget* m_list = nullptr;
};

void TestContextMenu::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("PinNote"));
    QCoreApplication::setApplicationName(QStringLiteral("pinnote"));
}

void TestContextMenu::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_service = std::make_unique<NoteService>(m_dir->path() + QStringLiteral("/notes.db"));
    m_hub = std::make_unique<HubWindow>(*m_service);
    m_list = m_hub->findChild<QListWidget*>(QStringLiteral("NoteList"));
    QVERIFY(m_list);

    // The list needs a real size before items can be hit with a position.
    m_hub->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_hub.get()));
}

void TestContextMenu::cleanup()
{
    m_hub.reset();
    m_service.reset();
    m_dir.reset();
}

QMenu* TestContextMenu::openMenuAt(HubWindow& hub, QListWidget* list, int row)
{
    QListWidgetItem* item = list->item(row);
    if (!item)
        return nullptr;

    const QRect rect = list->visualItemRect(item);
    if (!list->itemAt(rect.center()))
        return nullptr;

    QContextMenuEvent event(QContextMenuEvent::Mouse, rect.center(),
                            list->viewport()->mapToGlobal(rect.center()));
    QApplication::sendEvent(list->viewport(), &event);

    return hub.findChild<QMenu*>(QStringLiteral("NoteContextMenu"));
}

void TestContextMenu::triggerAction(HubWindow& hub, QListWidget* list, int row,
                                    const QString& actionName)
{
    QMenu* menu = openMenuAt(hub, list, row);
    QVERIFY(menu);
    QAction* target = nullptr;
    for (QAction* action : menu->actions()) {
        if (action->objectName() == actionName)
            target = action;
    }
    QVERIFY2(target, qPrintable(actionName));
    target->trigger();
    menu->hide();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void TestContextMenu::rightClickSelectsTheClickedNote()
{
    const Note first = m_service->createNote(QStringLiteral("first note"));
    const Note second = m_service->createNote(QStringLiteral("second note"));
    QVERIFY(first.id > 0);
    QVERIFY(second.id > 0);
    m_hub->reloadFromStorage();
    QCOMPARE(m_list->count(), 2);

    // Right-click on the row that is not current.
    m_list->setCurrentRow(0);
    const int clickedRow = m_list->item(0)->data(IdRole).toLongLong() == first.id ? 1 : 0;

    QMenu* menu = openMenuAt(*m_hub, m_list, clickedRow);
    QVERIFY(menu);
    QVERIFY(m_list->currentItem());
    QCOMPARE(m_list->currentItem()->data(IdRole).toLongLong(),
             m_list->item(clickedRow)->data(IdRole).toLongLong());
    menu->hide();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void TestContextMenu::pinAndUnpinFromTheMenu()
{
    const Note note = m_service->createNote(QStringLiteral("pin me"));
    QVERIFY(note.id > 0);
    m_hub->reloadFromStorage();
    QCOMPARE(m_list->count(), 1);
    QCOMPARE(m_list->item(0)->data(PinnedRole).toBool(), false);

    triggerAction(*m_hub, m_list, 0, QStringLiteral("ContextPin"));
    QCOMPARE(m_service->note(note.id)->pinned, true);
    QCOMPARE(m_list->item(0)->data(PinnedRole).toBool(), true);

    // The action now reads Unpin and clears the flag again.
    QMenu* menu = openMenuAt(*m_hub, m_list, 0);
    QVERIFY(menu);
    bool sawUnpin = false;
    for (QAction* action : menu->actions()) {
        if (action->objectName() == QStringLiteral("ContextPin"))
            sawUnpin = action->text() == QStringLiteral("Unpin");
    }
    QVERIFY(sawUnpin);
    menu->hide();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    triggerAction(*m_hub, m_list, 0, QStringLiteral("ContextPin"));
    QCOMPARE(m_service->note(note.id)->pinned, false);
}

void TestContextMenu::deleteAfterConfirmation()
{
    const Note keep = m_service->createNote(QStringLiteral("keep"));
    const Note remove = m_service->createNote(QStringLiteral("remove"));
    QVERIFY(keep.id > 0);
    QVERIFY(remove.id > 0);

    m_hub->setDeleteConfirmation([](qint64) { return true; });
    m_hub->reloadFromStorage();
    QCOMPARE(m_list->count(), 2);

    int row = 0;
    for (int index = 0; index < m_list->count(); ++index) {
        if (m_list->item(index)->data(IdRole).toLongLong() == remove.id)
            row = index;
    }

    triggerAction(*m_hub, m_list, row, QStringLiteral("ContextDelete"));

    QVERIFY(!m_service->note(remove.id).has_value());
    QVERIFY(m_service->note(keep.id).has_value());
    QCOMPARE(m_list->count(), 1);
}

void TestContextMenu::cancelKeepsTheNote()
{
    const Note note = m_service->createNote(QStringLiteral("stay alive"));
    QVERIFY(note.id > 0);

    bool asked = false;
    m_hub->setDeleteConfirmation([&asked](qint64) {
        asked = true;
        return false;
    });
    m_hub->reloadFromStorage();

    triggerAction(*m_hub, m_list, 0, QStringLiteral("ContextDelete"));

    QVERIFY(asked);
    QVERIFY(m_service->note(note.id).has_value());
    QCOMPARE(m_list->count(), 1);
}

void TestContextMenu::openActionOpensTheNote()
{
    const Note note = m_service->createNote(QStringLiteral("open me"));
    QVERIFY(note.id > 0);
    m_hub->reloadFromStorage();

    triggerAction(*m_hub, m_list, 0, QStringLiteral("ContextOpen"));

    NoteWindow* window = nullptr;
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* candidate = qobject_cast<NoteWindow*>(widget)) {
            if (candidate->noteId() == note.id)
                window = candidate;
        }
    }
    QVERIFY(window);
    window->closeAfterDelete();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

QTEST_MAIN(TestContextMenu)

#include "test_context_menu.moc"
