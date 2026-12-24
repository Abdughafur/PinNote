#include "pinnote/ui/HubWindow.h"

#include "pinnote/services/NoteService.h"
#include "pinnote/ui/NoteWindow.h"
#include "pinnote/ui/ThemeManager.h"

#include <QAbstractItemView>
#include <QCloseEvent>
#include <QDateTime>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace pinnote {

namespace {

enum ItemRole
{
    IdRole = Qt::UserRole + 1,
    TitleRole,
    PreviewRole,
    TagRole,
    TimeRole,
    PinnedRole,
};

QColor blend(const QColor& base, const QColor& tint, int tintPercent)
{
    const int basePercent = 100 - tintPercent;
    return QColor((base.red() * basePercent + tint.red() * tintPercent) / 100,
                  (base.green() * basePercent + tint.green() * tintPercent) / 100,
                  (base.blue() * basePercent + tint.blue() * tintPercent) / 100);
}

QString formatTimestamp(const QDateTime& timestamp)
{
    const QDateTime local = timestamp.toLocalTime();
    const QDate today = QDate::currentDate();
    if (local.date() == today)
        return local.toString(QStringLiteral("HH:mm"));
    if (local.date().year() == today.year())
        return local.toString(QStringLiteral("d MMM"));
    return local.toString(QStringLiteral("d MMM yyyy"));
}

class NoteItemDelegate : public QStyledItemDelegate
{
  public:
    explicit NoteItemDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
    {
        return QSize(option.rect.width(), 84);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        const ThemeManager& theme = ThemeManager::instance();
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;

        const QRect card = option.rect.adjusted(2, 3, -2, -4);
        QColor surface = theme.color(QStringLiteral("surface"));
        if (selected)
            surface = theme.color(QStringLiteral("surfaceAlt"));
        else if (hovered)
            surface = blend(theme.color(QStringLiteral("surface")),
                            theme.color(QStringLiteral("surfaceAlt")), 65);

        painter->setPen(Qt::NoPen);
        painter->setBrush(surface);
        painter->drawRoundedRect(card, 10, 10);

        if (selected) {
            QPen pen(theme.color(QStringLiteral("accent")));
            pen.setWidthF(1.2);
            painter->setPen(pen);
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(card.adjusted(1, 1, -1, -1), 9, 9);
        }

        const QString tagId = index.data(TagRole).toString();
        const QColor barColor = ThemeManager::noteBackground(tagId, theme.theme());
        const QRect bar(card.left() + 14, card.top() + 16, 4, card.height() - 32);
        painter->setPen(Qt::NoPen);
        painter->setBrush(barColor);
        painter->drawRoundedRect(bar, 2, 2);

        QFont timeFont = option.font;
        timeFont.setPixelSize(11);
        const QString timeText = index.data(TimeRole).toString();
        const QFontMetrics timeMetrics(timeFont);
        const int timeWidth = timeMetrics.horizontalAdvance(timeText);
        const QRect timeRect(card.right() - 16 - timeWidth, card.top() + 14, timeWidth, 16);
        painter->setFont(timeFont);
        painter->setPen(theme.color(QStringLiteral("muted")));
        painter->drawText(timeRect, Qt::AlignRight | Qt::AlignVCenter, timeText);

        QFont titleFont = option.font;
        titleFont.setPixelSize(13);
        titleFont.setWeight(QFont::DemiBold);
        const QFontMetrics titleMetrics(titleFont);
        const QString title = index.data(TitleRole).toString();
        const int titleWidth = card.width() - 28 - 16 - timeWidth - 12;
        const QRect titleRect(card.left() + 28, card.top() + 13, qMax(20, titleWidth), 20);
        painter->setFont(titleFont);
        painter->setPen(theme.color(QStringLiteral("text")));
        painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                          titleMetrics.elidedText(title, Qt::ElideRight, titleRect.width()));

        QFont previewFont = option.font;
        previewFont.setPixelSize(12);
        const QFontMetrics previewMetrics(previewFont);
        const QString preview = index.data(PreviewRole).toString();
        const QRect previewRect(card.left() + 28, card.top() + 38, card.width() - 46, 17);
        painter->setFont(previewFont);
        painter->setPen(theme.color(QStringLiteral("muted")));
        painter->drawText(previewRect, Qt::AlignLeft | Qt::AlignVCenter,
                          previewMetrics.elidedText(preview, Qt::ElideRight, previewRect.width()));

        if (index.data(PinnedRole).toBool()) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(theme.color(QStringLiteral("accent")));
            painter->drawEllipse(QPointF(card.right() - 18, card.bottom() - 15), 3, 3);
        }

        painter->restore();
    }
};

} // namespace

HubWindow::HubWindow(NoteService& service, QWidget* parent)
    : QMainWindow(parent), m_service(service)
{
    setObjectName(QStringLiteral("HubWindow"));
    setWindowTitle(QStringLiteral("PinNote"));
    setWindowIcon(ThemeManager::appIcon());
    setMinimumSize(380, 420);
    resize(470, 590);

    buildUi();

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(160);
    connect(m_searchTimer, &QTimer::timeout, this, &HubWindow::refresh);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(120);
    connect(m_refreshTimer, &QTimer::timeout, this, &HubWindow::refresh);

    m_errorTimer = new QTimer(this);
    m_errorTimer->setSingleShot(true);
    m_errorTimer->setInterval(7000);
    connect(m_errorTimer, &QTimer::timeout, m_errorBanner, &QWidget::hide);

    connect(&m_service, &NoteService::noteCreated, this, &HubWindow::scheduleRefresh);
    connect(&m_service, &NoteService::noteUpdated, this, &HubWindow::scheduleRefresh);
    connect(&m_service, &NoteService::noteRemoved, this, &HubWindow::scheduleRefresh);
    connect(&m_service, &NoteService::errorOccurred, this, &HubWindow::showError);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        m_themeButton->setText(ThemeManager::instance().isDark() ? tr("Light theme")
                                                                 : tr("Dark theme"));
        m_list->viewport()->update();
    });

    auto* newShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+N")), this);
    connect(newShortcut, &QShortcut::activated, this, &HubWindow::createNote);

    auto* findShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+F")), this);
    connect(findShortcut, &QShortcut::activated, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });

    auto* deleteShortcut = new QShortcut(QKeySequence::Delete, m_list);
    connect(deleteShortcut, &QShortcut::activated, this, &HubWindow::onDeleteSelected);

    refresh();
}

HubWindow::~HubWindow() = default;

void HubWindow::buildUi()
{
    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("HubWindow"));

    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    root->addWidget(buildHeader());

    m_search = new QLineEdit(central);
    m_search->setObjectName(QStringLiteral("SearchField"));
    m_search->setPlaceholderText(tr("Search notes   (Ctrl+F)"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, [this] { m_searchTimer->start(); });
    root->addWidget(m_search);

    m_errorBanner = new QLabel(central);
    m_errorBanner->setObjectName(QStringLiteral("ErrorBanner"));
    m_errorBanner->setWordWrap(true);
    m_errorBanner->hide();
    root->addWidget(m_errorBanner);

    m_list = new QListWidget(central);
    m_list->setObjectName(QStringLiteral("NoteList"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setItemDelegate(new NoteItemDelegate(m_list));
    m_list->setMouseTracking(true);
    m_list->viewport()->setAttribute(Qt::WA_Hover, true);
    connect(m_list, &QListWidget::itemActivated, this, &HubWindow::onItemActivated);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &HubWindow::onItemActivated);
    root->addWidget(m_list, 1);

    m_empty = new QLabel(central);
    m_empty->setObjectName(QStringLiteral("EmptyState"));
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    root->addWidget(m_empty, 1);

    root->addWidget(buildFooter());

    setCentralWidget(central);
}

QWidget* HubWindow::buildHeader()
{
    auto* header = new QWidget(this);
    auto* row = new QHBoxLayout(header);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);

    auto* logo = new QLabel(header);
    logo->setPixmap(ThemeManager::appIcon().pixmap(QSize(36, 36)));
    logo->setFixedSize(36, 36);

    auto* titles = new QVBoxLayout();
    titles->setContentsMargins(0, 0, 0, 0);
    titles->setSpacing(1);
    auto* title = new QLabel(QStringLiteral("PinNote"), header);
    title->setObjectName(QStringLiteral("HubTitle"));
    auto* subtitle = new QLabel(tr("Sticky notes, kept close"), header);
    subtitle->setObjectName(QStringLiteral("HubSubtitle"));
    titles->addWidget(title);
    titles->addWidget(subtitle);

    m_themeButton = new QToolButton(header);
    m_themeButton->setObjectName(QStringLiteral("GhostButton"));
    m_themeButton->setCursor(Qt::PointingHandCursor);
    m_themeButton->setToolTip(tr("Switch between light and dark theme"));
    m_themeButton->setText(ThemeManager::instance().isDark() ? tr("Light theme")
                                                             : tr("Dark theme"));
    connect(m_themeButton, &QToolButton::clicked, this, &HubWindow::onThemeToggled);

    row->addWidget(logo);
    row->addLayout(titles, 1);
    row->addWidget(m_themeButton, 0, Qt::AlignVCenter);

    return header;
}

QWidget* HubWindow::buildFooter()
{
    auto* footer = new QWidget(this);
    auto* row = new QHBoxLayout(footer);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(10);

    m_count = new QLabel(footer);
    m_count->setObjectName(QStringLiteral("CountLabel"));

    auto* newButton = new QPushButton(tr("New note"), footer);
    newButton->setObjectName(QStringLiteral("PrimaryButton"));
    newButton->setCursor(Qt::PointingHandCursor);
    newButton->setToolTip(tr("Create a note (Ctrl+N)"));
    connect(newButton, &QPushButton::clicked, this, &HubWindow::createNote);

    row->addWidget(m_count, 1);
    row->addWidget(newButton);

    return footer;
}

void HubWindow::createNote()
{
    Note note = m_service.createNote();
    if (note.id < 0) {
        showError(m_service.lastError());
        return;
    }

    placeNewWindow(note);
    m_service.updateNote(note);
    openNoteWindow(note);
    refresh();
}

void HubWindow::placeNewWindow(Note& note)
{
    QScreen* screen = QGuiApplication::screenAt(frameGeometry().center());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;

    const QRect area = screen->availableGeometry();
    const QSize size(380, 340);
    const int step = 26 * (m_windows.size() % 6);
    QPoint topLeft =
        area.center() - QPoint(size.width() / 2, size.height() / 2) + QPoint(step, step);
    topLeft.setX(qBound(area.left(), topLeft.x(), qMax(area.left(), area.right() - size.width())));
    topLeft.setY(qBound(area.top(), topLeft.y(), qMax(area.top(), area.bottom() - size.height())));
    note.geometry = QRect(topLeft, size);
}

void HubWindow::openNote(qint64 id)
{
    if (NoteWindow* existing = m_windows.value(id, nullptr)) {
        existing->showNormal();
        existing->raise();
        existing->activateWindow();
        existing->focusEditor();
        return;
    }

    const auto stored = m_service.note(id);
    if (!stored)
        return;
    openNoteWindow(*stored);
}

void HubWindow::openNoteWindow(const Note& note)
{
    auto* window = new NoteWindow(m_service, note);
    m_windows.insert(note.id, window);
    connect(window, &NoteWindow::noteClosed, this, &HubWindow::onNoteClosed);
    connect(window, &NoteWindow::deleteRequested, this, &HubWindow::onDeleteRequested);

    window->show();
    window->raise();
    window->activateWindow();
    window->focusEditor();
}

void HubWindow::refresh()
{
    const QString term = m_search ? m_search->text().trimmed() : QString();
    const QVector<Note> notes = term.isEmpty() ? m_service.notes() : m_service.searchNotes(term);
    const qint64 selected = selectedId();

    m_list->clear();
    for (const Note& note : notes) {
        auto* item = new QListWidgetItem(m_list);
        item->setData(IdRole, QVariant::fromValue(note.id));
        item->setData(TitleRole, note.title().isEmpty() ? tr("Untitled note") : note.title());
        item->setData(PreviewRole, note.preview().isEmpty() ? tr("Empty note") : note.preview());
        item->setData(TagRole, note.tag);
        item->setData(TimeRole, formatTimestamp(note.updatedAt));
        item->setData(PinnedRole, note.pinned);
        item->setSizeHint(QSize(0, 84));
        if (note.id == selected)
            m_list->setCurrentItem(item);
    }

    const bool empty = notes.isEmpty();
    m_list->setVisible(!empty);
    m_empty->setVisible(empty);
    if (empty) {
        m_empty->setText(term.isEmpty()
                             ? tr("No notes yet.\n\nPress Ctrl+N or use the button below to start.")
                             : tr("No notes match \"%1\".").arg(term));
    }

    updateCountLabel(notes.size(), term);
}

void HubWindow::reloadFromStorage()
{
    refresh();

    const QList<qint64> ids = m_windows.keys();
    for (const qint64 id : ids) {
        NoteWindow* window = m_windows.value(id, nullptr);
        if (!window)
            continue;

        const auto stored = m_service.note(id);
        if (!stored) {
            // The note was deleted by another process. Leave the window open so
            // the user can still copy its text; no error dialog is forced here.
            m_windows.remove(id);
            continue;
        }
        window->reloadFromStorage(*stored);
    }
}

void HubWindow::scheduleRefresh()
{
    if (!m_refreshTimer->isActive())
        m_refreshTimer->start();
}

void HubWindow::updateCountLabel(int count, const QString& term)
{
    if (!term.isEmpty()) {
        m_count->setText(count == 1 ? tr("1 match") : tr("%1 matches").arg(count));
        return;
    }
    if (count == 0)
        m_count->setText(tr("No notes"));
    else if (count == 1)
        m_count->setText(tr("1 note"));
    else
        m_count->setText(tr("%1 notes").arg(count));
}

void HubWindow::onItemActivated(QListWidgetItem* item)
{
    if (!item)
        return;
    const qint64 id = item->data(IdRole).toLongLong();
    if (id > 0)
        openNote(id);
}

qint64 HubWindow::selectedId() const
{
    if (!m_list || !m_list->currentItem())
        return -1;
    return m_list->currentItem()->data(IdRole).toLongLong();
}

void HubWindow::onDeleteSelected()
{
    const qint64 id = selectedId();
    if (id <= 0)
        return;

    const auto answer = QMessageBox::question(
        this, tr("Delete note"), tr("Delete this note? This cannot be undone."),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer == QMessageBox::Yes)
        onDeleteRequested(id);
}

void HubWindow::onDeleteRequested(qint64 id)
{
    if (NoteWindow* window = m_windows.value(id, nullptr))
        window->close();

    if (!m_service.deleteNote(id) && m_service.hasError())
        showError(m_service.lastError());

    m_windows.remove(id);
    refresh();
}

void HubWindow::onNoteClosed(qint64 id)
{
    m_windows.remove(id);
}

void HubWindow::onThemeToggled()
{
    ThemeManager::instance().toggleTheme();
}

void HubWindow::showError(const QString& message)
{
    if (message.isEmpty())
        return;
    m_errorBanner->setText(message);
    m_errorBanner->show();
    m_errorTimer->start();
}

void HubWindow::closeEvent(QCloseEvent* event)
{
    const auto windows = m_windows.values();
    for (NoteWindow* window : windows) {
        if (window)
            window->close();
    }
    m_windows.clear();
    event->accept();
}

void HubWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (property("faded").toBool())
        return;
    setProperty("faded", true);

    auto* animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(130);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace pinnote
