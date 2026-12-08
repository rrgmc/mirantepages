#include "ui/LogoPicker.h"

#include "ui/BrandIcons.h"

#include <QAbstractListModel>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QHash>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

constexpr int iconSize = 16;
constexpr int SearchTextRole = Qt::UserRole + 1;
constexpr int SlugRole = Qt::UserRole + 2;

// Lower case, with accents dropped, so "Citroën" matches "citroen".
QString foldForSearch(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString folded;
    folded.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        const auto category = c.category();
        if (category == QChar::Mark_NonSpacing || category == QChar::Mark_SpacingCombining ||
            category == QChar::Mark_Enclosing)
            continue;
        folded.append(c.toCaseFolded());
    }
    return folded;
}

// Every logo of BrandIcons, in its order. Icons are drawn when a row is first
// shown and kept, as there are thousands of logos.
class BrandModel : public QAbstractListModel
{
public:
    BrandModel(const QPalette &palette, QObject *parent) : QAbstractListModel(parent), m_palette(palette)
    {
        const auto &brands = BrandIcons::instance().all();
        m_search.reserve(qsizetype(brands.size()));
        for (const Brand &brand : brands)
            m_search.append(foldForSearch(brand.title) + QLatin1Char('\n') + foldForSearch(brand.slug));
    }

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : int(BrandIcons::instance().all().size());
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        const auto &brands = BrandIcons::instance().all();
        if (!index.isValid() || index.row() >= int(brands.size()))
            return {};
        const Brand &brand = brands[size_t(index.row())];
        switch (role) {
        case Qt::DisplayRole:
        case Qt::ToolTipRole:
            return brand.title;
        case Qt::DecorationRole: {
            auto it = m_icons.find(index.row());
            if (it == m_icons.end())
                it = m_icons.insert(index.row(), BrandIcons::instance().icon(brand.slug, m_palette));
            return *it;
        }
        case SearchTextRole:
            return m_search.at(index.row());
        case SlugRole:
            return brand.slug;
        default:
            return {};
        }
    }

private:
    QPalette m_palette;
    QStringList m_search;
    mutable QHash<int, QIcon> m_icons;
};

// Keeps the rows whose title or slug contains the search text.
class BrandFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setText(const QString &text)
    {
        beginFilterChange();
        m_text = foldForSearch(text.trimmed());
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        if (m_text.isEmpty())
            return true;
        const QModelIndex index = sourceModel()->index(row, 0, parent);
        return index.data(SearchTextRole).toString().contains(m_text);
    }

private:
    QString m_text;
};

// Moves the list's selection with Up and Down while the search field has the
// focus, so the logos can be picked without leaving the keyboard.
class SearchKeys : public QObject
{
public:
    SearchKeys(QListView *list, QObject *parent) : QObject(parent), m_list(list) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::KeyPress)
            return QObject::eventFilter(watched, event);
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key != Qt::Key_Up && key != Qt::Key_Down && key != Qt::Key_PageUp && key != Qt::Key_PageDown)
            return QObject::eventFilter(watched, event);
        QCoreApplication::sendEvent(m_list, event);
        return true;
    }

private:
    QListView *m_list;
};

} // namespace

struct LogoPicker::Private {
    QLineEdit *search = nullptr;
    QListView *list = nullptr;
    BrandModel *model = nullptr;
    BrandFilter *filter = nullptr;
    QPushButton *ok = nullptr;

    void selectRow(int row)
    {
        if (row < 0 || row >= filter->rowCount()) {
            list->selectionModel()->clear();
            return;
        }
        const QModelIndex index = filter->index(row, 0);
        list->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        list->scrollTo(index);
    }

    void updateOk() { ok->setEnabled(list->selectionModel()->hasSelection()); }
};

LogoPicker::LogoPicker(const QString &current, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>())
{
    setWindowTitle(tr("Choose Logo"));

    d->search = new QLineEdit(this);
    d->search->setObjectName(QStringLiteral("search"));
    d->search->setPlaceholderText(tr("Search logos"));
    d->search->setClearButtonEnabled(true);

    d->model = new BrandModel(palette(), this);
    d->filter = new BrandFilter(this);
    d->filter->setSourceModel(d->model);

    d->list = new QListView(this);
    d->list->setObjectName(QStringLiteral("logos"));
    d->list->setViewMode(QListView::ListMode);
    d->list->setIconSize(QSize(iconSize, iconSize));
    d->list->setUniformItemSizes(true);
    d->list->setSelectionMode(QAbstractItemView::SingleSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setModel(d->filter);
    d->list->setMinimumSize(320, 360);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    d->ok = buttons->button(QDialogButtonBox::Ok);
    d->ok->setEnabled(false);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(d->search);
    layout->addWidget(d->list, 1);
    layout->addWidget(buttons);

    d->search->installEventFilter(new SearchKeys(d->list, this));

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(d->search, &QLineEdit::textChanged, this, [this](const QString &text) {
        d->filter->setText(text);
        d->selectRow(0);
        d->updateOk();
    });
    connect(d->search, &QLineEdit::returnPressed, this, [this] {
        if (d->ok->isEnabled())
            accept();
    });
    connect(d->list, &QListView::doubleClicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            accept();
    });
    connect(d->list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { d->updateOk(); });

    // Select the current logo, if known.
    const auto &brands = BrandIcons::instance().all();
    for (size_t i = 0; i < brands.size(); ++i) {
        if (brands[i].slug == current) {
            d->selectRow(d->filter->mapFromSource(d->model->index(int(i), 0)).row());
            // The list has no size until it is shown.
            QTimer::singleShot(0, this, [this] {
                d->list->scrollTo(d->list->currentIndex(), QAbstractItemView::PositionAtCenter);
            });
            break;
        }
    }
    d->updateOk();
    d->search->setFocus();
}

LogoPicker::~LogoPicker() = default;

QString LogoPicker::slug() const
{
    const QModelIndexList selected = d->list->selectionModel()->selectedIndexes();
    return selected.isEmpty() ? QString() : selected.first().data(SlugRole).toString();
}

void LogoPicker::setFilter(const QString &text)
{
    d->search->setText(text);
}

int LogoPicker::shownCount() const
{
    return d->filter->rowCount();
}

} // namespace mirantepages
