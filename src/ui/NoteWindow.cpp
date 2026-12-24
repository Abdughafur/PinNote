#include "pinnote/ui/NoteWindow.h"

#include "pinnote/services/NoteService.h"
#include "pinnote/tags/TagRegistry.h"
#include "pinnote/ui/ThemeManager.h"

#include <QAction>
#include <QCloseEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QScreen>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace pinnote {

namespace {

QIcon tagSwatchIcon(const QString& tag)
{
    const auto theme = ThemeManager::instance().theme();
    QColor fill = ThemeManager::noteBackground(tag, theme);
    QColor edge = ThemeManager::noteForeground(tag, theme);
    edge.setAlpha(140);

    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(edge);
    painter.setBrush(fill);
    painter.drawEllipse(QRectF(1.5, 1.5, 13, 13));
    painter.end();
    return QIcon(pixmap);
}

} // namespace

NoteWindow::NoteWindow(NoteService& service, Note note, QWidget* parent)
    : QWidget(parent), m_service(service), m_note(std::move(note))
{
    setObjectName(QStringLiteral("NoteWindow"));
    setAttribute(Qt::WA_DeleteOnClose, true);
    setWindowTitle(tr("Note"));
    setWindowIcon(ThemeManager::appIcon());
    setMinimumSize(240, 200);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(450);
    connect(m_saveTimer, &QTimer::timeout, this, &NoteWindow::saveNow);

    m_geometryTimer = new QTimer(this);
    m_geometryTimer->setSingleShot(true);
    m_geometryTimer->setInterval(700);
    connect(m_geometryTimer, &QTimer::timeout, this, &NoteWindow::markDirty);

    buildUi();
    applyTheme();
    placeAtSavedGeometry();
    updateWindowTitle();

    if (m_note.pinned)
        setWindowFlag(Qt::WindowStaysOnTopHint, true);

    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this,
            &NoteWindow::onThemeChanged);

    auto* pinShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+P")), this);
    connect(pinShortcut, &QShortcut::activated, this, [this] { m_pinButton->toggle(); });

    auto* closeShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+W")), this);
    connect(closeShortcut, &QShortcut::activated, this, &QWidget::close);
}

void NoteWindow::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(8);

    // Accent strip in the note tag color. Linux window managers do not let an
    // application tint native decorations, so this strip is the reliable place
    // for the tag accent. It follows every tag change at once.
    m_accentBar = new QWidget(this);
    m_accentBar->setObjectName(QStringLiteral("NoteAccent"));
    m_accentBar->setFixedHeight(4);
    m_accentBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    root->addWidget(m_accentBar);

    auto* toolbar = new QWidget(this);
    toolbar->setObjectName(QStringLiteral("NoteToolbar"));
    auto* bar = new QHBoxLayout(toolbar);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(4);

    m_tagButton = new QToolButton(toolbar);
    m_tagButton->setObjectName(QStringLiteral("NoteTool"));
    m_tagButton->setFixedSize(18, 18);
    m_tagButton->setCursor(Qt::PointingHandCursor);
    m_tagButton->setToolTip(tr("Change the note tag"));
    connect(m_tagButton, &QToolButton::clicked, this, &NoteWindow::showTagMenu);
    bar->addWidget(m_tagButton);
    bar->addStretch(1);

    m_pinButton = new QToolButton(toolbar);
    m_pinButton->setObjectName(QStringLiteral("NoteTool"));
    m_pinButton->setText(tr("Pin"));
    m_pinButton->setCheckable(true);
    m_pinButton->setChecked(m_note.pinned);
    m_pinButton->setCursor(Qt::PointingHandCursor);
    m_pinButton->setToolTip(tr("Keep this note on top (Ctrl+P)"));
    connect(m_pinButton, &QToolButton::toggled, this, &NoteWindow::togglePinned);
    bar->addWidget(m_pinButton);

    m_menuButton = new QToolButton(toolbar);
    m_menuButton->setObjectName(QStringLiteral("NoteMenuButton"));
    m_menuButton->setText(QStringLiteral("..."));
    m_menuButton->setArrowType(Qt::NoArrow);
    m_menuButton->setCursor(Qt::PointingHandCursor);
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    m_menuButton->setToolTip(tr("More actions"));
    auto* menu = new QMenu(m_menuButton);
    auto* closeAction = menu->addAction(tr("Close"));
    closeAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+W")));
    connect(closeAction, &QAction::triggered, this, &QWidget::close);
    menu->addSeparator();
    auto* deleteAction = menu->addAction(tr("Delete note"));
    connect(deleteAction, &QAction::triggered, this, &NoteWindow::confirmDelete);
    m_menuButton->setMenu(menu);
    bar->addWidget(m_menuButton);

    root->addWidget(toolbar);

    m_editor = new QPlainTextEdit(this);
    m_editor->setObjectName(QStringLiteral("NoteEditor"));
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->setPlaceholderText(tr("Write a note..."));
    m_editor->setTabChangesFocus(false);
    m_editor->document()->setDocumentMargin(0);
    m_editor->setPlainText(m_note.body);
    connect(m_editor, &QPlainTextEdit::textChanged, this, &NoteWindow::onTextChanged);
    root->addWidget(m_editor, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("NoteStatus"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->hide();
    root->addWidget(m_statusLabel);
}

void NoteWindow::applyTheme()
{
    const auto theme = ThemeManager::instance().theme();
    const QColor background = ThemeManager::noteBackground(m_note.tag, theme);
    const QColor foreground = ThemeManager::noteForeground(m_note.tag, theme);
    const QColor swatch(tags::swatch(m_note.tag));

    setStyleSheet(QStringLiteral(R"(
#NoteWindow { background-color: %1; }
#NoteToolbar { background: transparent; }
QWidget#NoteAccent { background-color: %6; border-radius: 2px; }
QToolButton#NoteTool, QToolButton#NoteMenuButton {
    color: %2; background: transparent; border: none; border-radius: 7px;
    padding: 3px 7px; font-size: 11px; font-weight: 600;
}
QToolButton#NoteTool:hover, QToolButton#NoteMenuButton:hover {
    background: rgba(%3, %4, %5, 38);
}
QToolButton#NoteTool:checked { background: rgba(%3, %4, %5, 92); }
QToolButton#NoteMenuButton::menu-indicator { image: none; width: 0px; height: 0px; }
QToolButton#NoteTool:focus, QToolButton#NoteMenuButton:focus {
    border: 1px solid rgba(%3, %4, %5, 120);
}
QPlainTextEdit#NoteEditor {
    background: transparent; border: none; color: %2; font-size: 14px;
    selection-background-color: rgba(%3, %4, %5, 85); selection-color: %2;
}
QLabel#NoteStatus { color: %2; font-size: 11px; }
)")
                      .arg(background.name(), foreground.name())
                      .arg(foreground.red())
                      .arg(foreground.green())
                      .arg(foreground.blue())
                      .arg(swatch.name()));

    if (m_tagButton) {
        m_tagButton->setStyleSheet(
            QStringLiteral("QToolButton { background-color: %1; border: 1px solid rgba(%2, %3, %4, "
                           "150); border-radius: 9px; }"
                           "QToolButton::menu-indicator { image: none; }")
                .arg(swatch.name())
                .arg(foreground.red())
                .arg(foreground.green())
                .arg(foreground.blue()));
    }
}

void NoteWindow::placeAtSavedGeometry()
{
    QRect target = m_note.geometry;

    QScreen* screen = target.isValid() ? QGuiApplication::screenAt(target.center()) : nullptr;
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;

    const QRect area = screen->availableGeometry();
    if (!m_note.hasUsableGeometry())
        target = QRect(QPoint(0, 0), QSize(380, 340));

    if (!area.intersects(target))
        target.moveCenter(area.center());

    target.setWidth(qMin(target.width(), area.width()));
    target.setHeight(qMin(target.height(), area.height()));
    target.moveLeft(qBound(area.left(), target.left(), area.right() - target.width()));
    target.moveTop(qBound(area.top(), target.top(), area.bottom() - target.height()));
    setGeometry(target);
}

void NoteWindow::onTextChanged()
{
    updateWindowTitle();
    markDirty();
}

void NoteWindow::markDirty()
{
    m_dirty = true;
    // Debounce: every new edit restarts the wait, so a fast typist causes one
    // write at the end instead of one write per keystroke.
    m_saveTimer->start();
}

bool NoteWindow::flush()
{
    m_saveTimer->stop();
    saveNow();
    return !m_dirty;
}

void NoteWindow::closeAfterDelete()
{
    m_deleted = true;
    close();
}

void NoteWindow::saveNow()
{
    if (!m_dirty)
        return;

    if (m_note.id < 0) {
        m_statusLabel->setText(tr("This note is not stored in the database."));
        m_statusLabel->show();
        return;
    }

    m_note.body = m_editor->toPlainText();
    m_note.geometry = geometry();

    if (m_service.updateNote(m_note)) {
        m_dirty = false;
        m_statusLabel->hide();
        return;
    }

    const QString reason =
        m_service.lastError().isEmpty() ? tr("unknown storage error") : m_service.lastError();
    m_statusLabel->setText(tr("Not saved: %1").arg(reason));
    m_statusLabel->show();
    m_saveTimer->start(3000);
}

void NoteWindow::reloadFromStorage(const Note& note)
{
    if (note.id != m_note.id)
        return;

    // A window with unsaved text keeps its text and its tag until it is saved.
    const bool localEdit = m_dirty || m_editor->toPlainText() != m_note.body;
    if (!localEdit) {
        if (m_editor->toPlainText() != note.body) {
            const QSignalBlocker blocker(m_editor);
            m_editor->setPlainText(note.body);
            m_note.body = note.body;
            updateWindowTitle();
        }
    }

    if (note.tag != m_note.tag) {
        m_note.tag = note.tag;
        applyTheme();
    }

    if (note.pinned != m_note.pinned) {
        m_note.pinned = note.pinned;
        const QSignalBlocker blocker(m_pinButton);
        setWindowFlag(Qt::WindowStaysOnTopHint, note.pinned);
        m_pinButton->setChecked(note.pinned);
        show();
    }
}

void NoteWindow::updateWindowTitle()
{
    const QString title =
        m_note.title().isEmpty() ? m_editor->toPlainText().trimmed().left(80) : m_note.title();
    setWindowTitle(title.isEmpty() ? tr("Untitled note") : title);
}

void NoteWindow::showTagMenu()
{
    QMenu menu(this);
    for (const QString& tag : ThemeManager::noteTags()) {
        QAction* action = menu.addAction(tagSwatchIcon(tag), ThemeManager::noteTagLabel(tag));
        action->setCheckable(true);
        action->setChecked(tag == m_note.tag);
        connect(action, &QAction::triggered, this, [this, tag] {
            if (m_note.tag == tag)
                return;
            m_note.tag = tag;
            applyTheme();
            markDirty();
        });
    }
    menu.exec(m_tagButton->mapToGlobal(QPoint(0, m_tagButton->height() + 4)));
}

void NoteWindow::togglePinned(bool pinned)
{
    m_note.pinned = pinned;
    setWindowFlag(Qt::WindowStaysOnTopHint, pinned);
    show();
    markDirty();
}

void NoteWindow::confirmDelete()
{
    const auto answer = QMessageBox::question(
        this, tr("Delete note"), tr("Delete this note? This cannot be undone."),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer == QMessageBox::Yes)
        emit deleteRequested(m_note.id);
}

void NoteWindow::onThemeChanged()
{
    applyTheme();
}

void NoteWindow::focusEditor()
{
    m_editor->setFocus();
    QTextCursor cursor = m_editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_editor->setTextCursor(cursor);
}

void NoteWindow::closeEvent(QCloseEvent* event)
{
    if (!m_deleted)
        saveNow();

    if (m_dirty && !m_deleted) {
        const auto answer = QMessageBox::warning(
            this, tr("PinNote"),
            tr("This note could not be saved.\n%1\n\nClose it anyway?").arg(m_service.lastError()),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Discard) {
            event->ignore();
            return;
        }
    }

    m_geometryTimer->stop();
    m_saveTimer->stop();
    emit noteClosed(m_note.id);
    event->accept();
}

void NoteWindow::moveEvent(QMoveEvent* event)
{
    QWidget::moveEvent(event);
    if (m_ready && !m_geometryTimer->isActive())
        m_geometryTimer->start();
}

void NoteWindow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_ready && !m_geometryTimer->isActive())
        m_geometryTimer->start();
}

void NoteWindow::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_ready = true;

    if (m_animated)
        return;
    m_animated = true;

    auto* animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(140);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace pinnote
