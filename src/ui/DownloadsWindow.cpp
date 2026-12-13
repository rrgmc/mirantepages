#include "ui/DownloadsWindow.h"

#include "platform/ShowInFolder.h"

#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHash>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStandardPaths>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace mirantepages {

namespace {

constexpr int kIconSize = 32;

QString dataSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

// "1 minute left" or "3 minutes left"; there are no translation files yet,
// so %n plurals would show "(s)".
QString timeLeft(qint64 seconds)
{
    const auto left = [](qint64 count, const char *one, const char *many) {
        return count == 1 ? DownloadsWindow::tr(one) : DownloadsWindow::tr(many).arg(count);
    };
    if (seconds < 60)
        return left(std::max<qint64>(1, seconds), QT_TR_NOOP("1 second left"), QT_TR_NOOP("%1 seconds left"));
    if (seconds < 3600)
        return left(seconds / 60, QT_TR_NOOP("1 minute left"), QT_TR_NOOP("%1 minutes left"));
    if (seconds < 86400)
        return left(seconds / 3600, QT_TR_NOOP("1 hour left"), QT_TR_NOOP("%1 hours left"));
    return left(seconds / 86400, QT_TR_NOOP("1 day left"), QT_TR_NOOP("%1 days left"));
}

// A label that cuts its text with "…" when it is too wide, as Chrome shows a
// long address.
class ElidedLabel : public QLabel {
public:
    using QLabel::QLabel;

    void setFullText(const QString &text)
    {
        full = text;
        setToolTip(text);
        update();
    }

    QSize minimumSizeHint() const override { return {0, QLabel::minimumSizeHint().height()}; }
    QSize sizeHint() const override { return {0, QLabel::sizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(foregroundRole()));
        const QRect area = contentsRect();
        painter.drawText(area, int(alignment()), fontMetrics().elidedText(full, Qt::ElideMiddle, area.width()));
    }

private:
    QString full;
};

QPushButton *linkButton(const QString &text, const char *name, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(QString::fromLatin1(name));
    button->setFlat(true);
    button->setCursor(Qt::PointingHandCursor);
    QPalette palette = button->palette();
    palette.setColor(QPalette::ButtonText, palette.color(QPalette::Link));
    button->setPalette(palette);
    return button;
}

// One download, as a card.
class DownloadRow : public QFrame {
public:
    DownloadRow(int rowId, DownloadList &downloads, const DownloadsWindow::Actions &asked, QFileIconProvider &iconProvider,
                QWidget *parent)
        : QFrame(parent), id(rowId), list(downloads), actions(asked), icons(iconProvider)
    {
        setObjectName(QStringLiteral("downloadRow"));
        setFrameShape(QFrame::StyledPanel);
        setAutoFillBackground(true);
        setBackgroundRole(QPalette::Base);

        icon = new QLabel(this);
        icon->setFixedSize(kIconSize, kIconSize);

        name = new QLabel(this);
        name->setObjectName(QStringLiteral("name"));
        name->setTextFormat(Qt::RichText);
        name->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
        QObject::connect(name, &QLabel::linkActivated, this, [this] {
            if (const auto entry = this->list.entry(this->id); entry && this->actions.openFile)
                this->actions.openFile(entry->path);
        });

        address = new ElidedLabel(this);
        address->setObjectName(QStringLiteral("address"));
        address->setForegroundRole(QPalette::PlaceholderText);

        status = new QLabel(this);
        status->setObjectName(QStringLiteral("status"));
        status->setForegroundRole(QPalette::PlaceholderText);

        progress = new QProgressBar(this);
        progress->setObjectName(QStringLiteral("progress"));
        progress->setTextVisible(false);
        progress->setMaximumHeight(6);

        pause = linkButton(DownloadsWindow::tr("Pause"), "pause", this);
        resume = linkButton(DownloadsWindow::tr("Resume"), "resume", this);
        retry = linkButton(DownloadsWindow::tr("Retry"), "retry", this);
        cancel = linkButton(DownloadsWindow::tr("Cancel"), "cancel", this);
        showInFolder = linkButton(DownloadsWindow::tr("Show in Folder"), "showInFolder", this);
        QObject::connect(pause, &QPushButton::clicked, this, [this] { this->list.pause(this->id); });
        QObject::connect(resume, &QPushButton::clicked, this, [this] { this->list.resume(this->id); });
        QObject::connect(retry, &QPushButton::clicked, this, [this] { this->list.resume(this->id); });
        QObject::connect(cancel, &QPushButton::clicked, this, [this] { this->list.cancel(this->id); });
        QObject::connect(showInFolder, &QPushButton::clicked, this, [this] {
            if (const auto entry = this->list.entry(this->id); entry && this->actions.showInFolder)
                this->actions.showInFolder(entry->path);
        });

        remove = new QToolButton(this);
        remove->setObjectName(QStringLiteral("remove"));
        remove->setText(QStringLiteral("×"));
        remove->setAutoRaise(true);
        remove->setToolTip(DownloadsWindow::tr("Remove from List"));
        // Removing from the list cancels a running download; its own button
        // is Cancel.
        // The window deletes the row later, so it may call the list here.
        QObject::connect(remove, &QToolButton::clicked, this, [this] { this->list.remove(this->id); });

        auto *buttons = new QHBoxLayout;
        buttons->setContentsMargins(0, 0, 0, 0);
        buttons->setSpacing(4);
        for (QPushButton *button : {pause, resume, retry, cancel, showInFolder})
            buttons->addWidget(button);
        buttons->addStretch();

        auto *text = new QVBoxLayout;
        text->setSpacing(2);
        text->addWidget(name);
        text->addWidget(address);
        text->addWidget(status);
        text->addWidget(progress);
        text->addLayout(buttons);

        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(12, 10, 6, 10);
        layout->setSpacing(12);
        layout->addWidget(icon, 0, Qt::AlignTop);
        layout->addLayout(text, 1);
        layout->addWidget(remove, 0, Qt::AlignTop);
    }

    void show(const DownloadList::Entry &entry)
    {
        using State = DownloadList::State;
        const QFileInfo file(entry.path);
        const bool exists = entry.state != State::Completed || file.exists();
        const bool completed = entry.state == State::Completed && exists;
        const bool active = entry.state == State::InProgress || entry.state == State::Paused;

        const QString fileName = file.fileName().toHtmlEscaped();
        if (completed)
            name->setText(QStringLiteral("<a href=\"open\">%1</a>").arg(fileName));
        else if (entry.state == State::Cancelled || entry.state == State::Failed || !exists)
            name->setText(QStringLiteral("<s>%1</s>").arg(fileName));
        else
            name->setText(fileName);
        name->setToolTip(QDir::toNativeSeparators(entry.path));
        address->setFullText(entry.url.toDisplayString());

        const QString line = DownloadsWindow::statusText(entry, exists);
        status->setText(line);
        status->setVisible(!line.isEmpty());

        progress->setVisible(active);
        if (entry.total > 0) {
            progress->setRange(0, 1000);
            progress->setValue(int(entry.received * 1000 / entry.total));
        } else {
            progress->setRange(0, 0);   // busy
        }

        const bool canResume = list.canResume(entry.id);
        pause->setVisible(entry.state == State::InProgress);
        resume->setVisible(entry.state == State::Paused && canResume);
        retry->setVisible(entry.state == State::Failed && canResume);
        cancel->setVisible(active);
        showInFolder->setVisible(completed);

        // The system's icon for the file, once it is there.
        if (iconShown != completed || icon->pixmap().isNull()) {
            iconShown = completed;
            const QIcon fileIcon = completed ? icons.icon(file) : icons.icon(QAbstractFileIconProvider::File);
            icon->setPixmap(fileIcon.pixmap(kIconSize, kIconSize));
        }
    }

    const int id;

private:
    DownloadList &list;
    const DownloadsWindow::Actions &actions;
    QFileIconProvider &icons;
    QLabel *icon = nullptr;
    QLabel *name = nullptr;
    ElidedLabel *address = nullptr;
    QLabel *status = nullptr;
    QProgressBar *progress = nullptr;
    QPushButton *pause = nullptr;
    QPushButton *resume = nullptr;
    QPushButton *retry = nullptr;
    QPushButton *cancel = nullptr;
    QPushButton *showInFolder = nullptr;
    QToolButton *remove = nullptr;
    bool iconShown = false;
};

} // namespace

struct DownloadsWindow::Private {
    DownloadsWindow *q = nullptr;
    DownloadList &list;
    Actions actions;
    std::function<QString()> folderSource;
    QLineEdit *search = nullptr;
    QPushButton *clearAll = nullptr;
    QWidget *content = nullptr;
    QVBoxLayout *rows = nullptr;
    QLabel *empty = nullptr;
    // Owned by the window, so its icons go before the application.
    QFileIconProvider icons;
    bool rebuildPending = false;
    QHash<int, DownloadRow *> shown;
    QList<int> order;
    QList<QLabel *> headingLabels;

    explicit Private(DownloadList &list) : list(list) {}

    static QString heading(const QDate &date)
    {
        const QDate today = QDate::currentDate();
        if (date == today)
            return DownloadsWindow::tr("Today");
        if (date == today.addDays(-1))
            return DownloadsWindow::tr("Yesterday");
        return QLocale().toString(date, QLocale::LongFormat);
    }

    bool matches(const DownloadList::Entry &entry, const QString &text) const
    {
        if (text.isEmpty())
            return true;
        return QFileInfo(entry.path).fileName().contains(text, Qt::CaseInsensitive)
            || entry.url.toDisplayString().contains(text, Qt::CaseInsensitive);
    }

    // Builds the rows again, after a download was added or removed, or the
    // search changed.
    // Several additions and removals in a row, as Clear All makes, rebuild
    // once.
    void rebuildSoon()
    {
        if (rebuildPending)
            return;
        rebuildPending = true;
        QMetaObject::invokeMethod(
            q,
            [this] {
                if (rebuildPending)
                    rebuild();
            },
            Qt::QueuedConnection);
    }

    void rebuild()
    {
        rebuildPending = false;
        while (QLayoutItem *item = rows->takeAt(0)) {
            // A row may be the sender of the signal that rebuilds, so it is
            // deleted later, and hidden at once.
            if (QWidget *widget = item->widget()) {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }
        shown.clear();
        order.clear();
        headingLabels.clear();

        const QString text = search->text().trimmed();
        const QList<DownloadList::Entry> entries = list.entries();
        QDate day;
        bool anyInactive = false;
        for (const DownloadList::Entry &entry : entries) {
            const bool active = entry.state == DownloadList::State::InProgress
                || entry.state == DownloadList::State::Paused;
            anyInactive = anyInactive || !active;
            if (!matches(entry, text))
                continue;
            const QDate date = entry.started.date();
            if (headingLabels.isEmpty() || date != day) {
                day = date;
                auto *label = new QLabel(heading(date), content);
                label->setObjectName(QStringLiteral("downloadsHeading"));
                QFont font = label->font();
                font.setBold(true);
                label->setFont(font);
                label->setContentsMargins(2, headingLabels.isEmpty() ? 0 : 12, 0, 2);
                rows->addWidget(label);
                headingLabels.append(label);
            }
            auto *row = new DownloadRow(entry.id, list, actions, icons, content);
            row->show(entry);
            rows->addWidget(row);
            shown.insert(entry.id, row);
            order.append(entry.id);
        }
        rows->addStretch();

        clearAll->setEnabled(anyInactive);
        empty->setText(entries.isEmpty() ? DownloadsWindow::tr("Files you download appear here.")
                                         : DownloadsWindow::tr("No downloads match your search."));
        empty->setVisible(order.isEmpty());
    }

    void update(int id)
    {
        DownloadRow *row = shown.value(id);
        const auto entry = list.entry(id);
        if (row && entry)
            row->show(*entry);
        // Clear All follows whether any download stopped.
        if (entry && entry->state != DownloadList::State::InProgress && entry->state != DownloadList::State::Paused)
            clearAll->setEnabled(true);
    }
};

DownloadsWindow::DownloadsWindow(DownloadList &list, QWidget *parent)
    : QWidget(parent, Qt::Window), d(std::make_unique<Private>(list))
{
    d->q = this;
    setObjectName(QStringLiteral("downloadsWindow"));
    setWindowTitle(tr("Downloads"));
    resize(720, 560);

    d->actions.openFile = [](const QString &path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); };
    d->actions.showInFolder = [](const QString &path) { platform::showInFolder(path); };
    d->actions.openFolder = [](const QString &folder) { QDesktopServices::openUrl(QUrl::fromLocalFile(folder)); };

    d->search = new QLineEdit(this);
    d->search->setObjectName(QStringLiteral("downloadsSearch"));
    d->search->setPlaceholderText(tr("Search downloads"));
    d->search->setClearButtonEnabled(true);
    d->search->setMaximumWidth(360);

    auto *openFolder = new QPushButton(tr("Open Downloads Folder"), this);
    openFolder->setObjectName(QStringLiteral("openDownloadsFolder"));
    connect(openFolder, &QPushButton::clicked, this, [this] {
        QString folder = d->folderSource ? d->folderSource() : QString();
        if (folder.isEmpty())
            folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (folder.isEmpty())
            folder = QDir::homePath();
        if (d->actions.openFolder)
            d->actions.openFolder(folder);
    });
    d->clearAll = new QPushButton(tr("Clear All"), this);
    d->clearAll->setObjectName(QStringLiteral("clearAllDownloads"));
    d->clearAll->setToolTip(tr("Remove every download that is not running from the list. The files stay."));
    connect(d->clearAll, &QPushButton::clicked, this, [this] { d->list.clear(); });

    auto *top = new QHBoxLayout;
    top->addWidget(d->search, 1);
    top->addStretch();
    top->addWidget(openFolder);
    top->addWidget(d->clearAll);

    d->content = new QWidget;
    d->rows = new QVBoxLayout(d->content);
    d->rows->setContentsMargins(0, 0, 0, 0);
    d->rows->setSpacing(6);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(d->content);
    // The cards, on the Base colour, stand out on the window's colour.
    scroll->viewport()->setBackgroundRole(QPalette::Window);

    d->empty = new QLabel(this);
    d->empty->setObjectName(QStringLiteral("downloadsEmpty"));
    d->empty->setAlignment(Qt::AlignCenter);
    d->empty->setForegroundRole(QPalette::PlaceholderText);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(d->empty);
    layout->addWidget(scroll, 1);

    connect(d->search, &QLineEdit::textChanged, this, [this] { d->rebuild(); });
    connect(&list, &DownloadList::added, this, [this] { d->rebuildSoon(); });
    connect(&list, &DownloadList::removed, this, [this] { d->rebuildSoon(); });
    connect(&list, &DownloadList::changed, this, [this](int id) { d->update(id); });

    for (const QKeySequence &keys : {QKeySequence(Qt::Key_Escape), QKeySequence(QKeySequence::Close)})
        connect(new QShortcut(keys, this), &QShortcut::activated, this, &QWidget::close);

    d->rebuild();
}

DownloadsWindow::~DownloadsWindow() = default;

// The day headings and the files that were deleted may have changed while
// the window was closed.
void DownloadsWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    d->rebuild();
}

void DownloadsWindow::setActions(Actions actions) { d->actions = std::move(actions); }

void DownloadsWindow::setFolderSource(std::function<QString()> folder) { d->folderSource = std::move(folder); }

QString DownloadsWindow::statusText(const DownloadList::Entry &entry, bool fileExists)
{
    using State = DownloadList::State;
    switch (entry.state) {
    case State::Completed:
        return fileExists ? QString() : tr("Deleted");
    case State::Cancelled:
        return tr("Cancelled");
    case State::Failed:
        return entry.failure.isEmpty() ? tr("Failed") : tr("Failed: %1").arg(entry.failure);
    case State::Paused:
        return entry.total > 0 ? tr("Paused, %1 of %2").arg(dataSize(entry.received), dataSize(entry.total))
                               : tr("Paused, %1").arg(dataSize(entry.received));
    case State::InProgress:
        break;
    }
    QStringList parts;
    if (entry.bytesPerSecond > 0)
        parts << tr("%1/s").arg(dataSize(entry.bytesPerSecond));
    parts << (entry.total > 0 ? tr("%1 of %2").arg(dataSize(entry.received), dataSize(entry.total)) : dataSize(entry.received));
    if (entry.bytesPerSecond > 0 && entry.total > entry.received)
        parts << timeLeft((entry.total - entry.received + entry.bytesPerSecond - 1) / entry.bytesPerSecond);
    return parts.join(tr(", "));
}

QLineEdit *DownloadsWindow::searchField() const { return d->search; }
QPushButton *DownloadsWindow::clearAllButton() const { return d->clearAll; }
QList<int> DownloadsWindow::shownIds() const { return d->order; }
QWidget *DownloadsWindow::rowOf(int id) const { return d->shown.value(id); }

QStringList DownloadsWindow::headings() const
{
    QStringList result;
    for (const QLabel *label : d->headingLabels)
        result << label->text();
    return result;
}

} // namespace mirantepages
