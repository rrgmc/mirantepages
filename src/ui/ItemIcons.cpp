#include "ui/ItemIcons.h"

#include "core/Model.h"
#include "kinds/ItemKind.h"
#include "kinds/KindRegistry.h"
#include "plugins/PluginLibrary.h"
#include "ui/BrandIcons.h"
#include "ui/ImageIcons.h"
#include "ui/LineIcons.h"
#include "web/IconCache.h"

#include <QApplication>
#include <QEvent>
#include <QPixmap>
#include <QTimer>

namespace mirantepages {

namespace {

const QString kLogo = QStringLiteral("logo:");
const QString kImage = QStringLiteral("image:");
const QString kPluginKind = QStringLiteral("plugin");

} // namespace

// The running plugin's manifest icon, decoded once per plugin.
QIcon ItemIcons::pluginIcon(const QString &id) const
{
    if (!m_plugins || id.isEmpty())
        return {};
    const auto it = m_pluginIcons.constFind(id);
    if (it != m_pluginIcons.constEnd())
        return it.value();
    QIcon icon;
    const std::optional<PluginEntry> entry = m_plugins->find(id);
    if (entry && entry->state == PluginState::Runs && entry->snapshot && !entry->snapshot->iconData.isEmpty()) {
        QPixmap pixmap;
        if (pixmap.loadFromData(entry->snapshot->iconData))
            icon = QIcon(pixmap);
    }
    m_pluginIcons.insert(id, icon);
    return icon;
}

void ItemIcons::setPluginLibrary(PluginLibrary *library)
{
    if (m_plugins == library)
        return;
    if (m_plugins)
        disconnect(m_plugins, nullptr, this, nullptr);
    m_plugins = library;
    m_pluginIcons.clear();
    if (m_plugins) {
        connect(m_plugins, &PluginLibrary::changed, this, [this] {
            m_pluginIcons.clear();
            scheduleChanged();
        });
    }
    scheduleChanged();
}

ItemIcons::ItemIcons(const Model &model, const KindRegistry &kinds, IconCache *pageIcons, QObject *parent)
    : QObject(parent), m_model(model), m_kinds(kinds), m_pageIcons(pageIcons), m_images(new ImageIcons(this))
{
    connect(m_images, &ImageIcons::changed, this, &ItemIcons::scheduleChanged);
    if (m_pageIcons) {
        connect(m_pageIcons, &IconCache::iconChanged, this, [this] {
            if (m_pageIconsShown)
                scheduleChanged();
        });
    }
    m_hostIcons = m_model.workspace().hostIcons;
    connect(&m_model, &Model::modelReset, this, [this] {
        m_hostIcons = m_model.workspace().hostIcons;
        scheduleChanged();
    });
    // Only a change of the host icons changes icons; the workspace file
    // also holds the name and the profiles.
    connect(&m_model, &Model::workspaceChanged, this, [this] {
        if (m_model.workspace().hostIcons == m_hostIcons)
            return;
        m_hostIcons = m_model.workspace().hostIcons;
        scheduleChanged();
    });
    // Logos are drawn for the palette, which changes with light and dark mode.
    if (qApp)
        qApp->installEventFilter(this);
}

ItemIcons::~ItemIcons() = default;

ImageIcons &ItemIcons::images() { return *m_images; }

bool ItemIcons::pageIconsShown() const { return m_pageIconsShown; }

void ItemIcons::setPageIconsShown(bool shown)
{
    if (m_pageIconsShown == shown)
        return;
    m_pageIconsShown = shown;
    scheduleChanged();
}

// Many changes come together, such as the icons of a tab group's pages as
// they load: the views are refreshed once for them all.
void ItemIcons::scheduleChanged()
{
    if (m_changePending)
        return;
    m_changePending = true;
    QTimer::singleShot(0, this, [this] {
        m_changePending = false;
        emit changed();
    });
}

QIcon ItemIcons::icon(const Item &item, const QUrl &address, const QIcon &loaded) const
{
    QIcon custom = customIcon(item.icon);
    if (!custom.isNull())
        return custom;
    if (m_plugins && item.kind == kPluginKind) {
        const QIcon plugin = pluginIcon(item.config.value(QStringLiteral("plugin")).toString());
        if (!plugin.isNull())
            return plugin;
    }
    const ItemKind *kind = m_kinds.find(item.kind);
    const QUrl url = !address.isEmpty() ? address : kind ? QUrl(kind->address(item.config)) : QUrl();
    custom = customIcon(m_model.workspace().hostIcon(url.host()));
    if (!custom.isNull())
        return custom;
    if (!kind)
        return lineIcon(QStringLiteral("unknown"));
    return pageIcon(item.kind, url, loaded);
}

QIcon ItemIcons::pageIcon(const QString &kindId, const QUrl &address, const QIcon &loaded) const
{
    if (m_pageIconsShown) {
        if (!loaded.isNull())
            return loaded;
        if (m_pageIcons) {
            const QIcon cached = m_pageIcons->icon(address.host());
            if (!cached.isNull())
                return cached;
        }
    }
    const ItemKind *kind = m_kinds.find(kindId);
    return lineIcon(kind ? kind->iconName() : QStringLiteral("unknown"));
}

QIcon ItemIcons::customIcon(const QString &value) const
{
    if (value.startsWith(kLogo)) {
        const QString slug = value.mid(kLogo.size());
        const auto it = m_logos.constFind(slug);
        if (it != m_logos.constEnd())
            return it.value();
        const QIcon icon = BrandIcons::instance().icon(slug, QApplication::palette());
        m_logos.insert(slug, icon);
        return icon;
    }
    if (value.startsWith(kImage))
        return m_images->icon(value.mid(kImage.size()));
    return {};
}

QString ItemIcons::customIconName(const QString &value) const
{
    if (customIcon(value).isNull())
        return {};
    if (value.startsWith(kLogo)) {
        const Brand *brand = BrandIcons::instance().find(value.mid(kLogo.size()));
        return brand ? brand->title : QString();
    }
    return tr("Image");
}

QString ItemIcons::logoValue(const QString &slug) { return kLogo + slug; }

QString ItemIcons::imageValue(const QString &fileName) { return kImage + fileName; }

bool ItemIcons::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange && !m_logos.isEmpty()) {
        m_logos.clear();
        scheduleChanged();
    }
    return QObject::eventFilter(watched, event);
}

} // namespace mirantepages
