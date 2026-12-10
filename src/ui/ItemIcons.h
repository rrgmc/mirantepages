#pragma once

#include "core/Entities.h"

#include <QHash>
#include <QJsonObject>
#include <QIcon>
#include <QObject>
#include <QString>
#include <QUrl>

namespace mirantepages {

class IconCache;
class ImageIcons;
class KindRegistry;
class Model;
class PluginLibrary;

// The icon each item shows, in the sidebar, on its tab, in the switcher and
// in the Inbox: its own icon, else its host's, else its page's icon when
// page icons are shown, else its kind's line icon. A plugin item shows its
// running plugin's icon before the kind's line icon. See
// docs/data-model.md#icons and decision 0049.
class ItemIcons : public QObject {
    Q_OBJECT
public:
    // pageIcons may be null: then pages' icons come only from the views.
    ItemIcons(const Model &model, const KindRegistry &kinds, IconCache *pageIcons, QObject *parent = nullptr);
    ~ItemIcons() override;

    ImageIcons &images();

    // The plugins of this computer: a plugin item without an icon of its
    // own shows its running plugin's icon. Null, the default, shows the
    // kind's line icon. It must outlive this object.
    void setPluginLibrary(PluginLibrary *library);

    // Whether pages' own icons show: the setting "Show the pages' own
    // icons". True until set.
    bool pageIconsShown() const;
    void setPageIconsShown(bool shown);

    // The icon item shows. address is its page's address now, which may
    // differ from the saved one; empty means the saved one. loaded is the
    // icon its loaded page reported, if any.
    QIcon icon(const Item &item, const QUrl &address = {}, const QIcon &loaded = {}) const;
    // The same for a page without an item, such as a temporary tab: its
    // page's icon, else the kind's line icon.
    QIcon pageIcon(const QString &kindId, const QUrl &address, const QIcon &loaded = {}) const;

    // The icon of a stored icon value, "logo:<slug>" or "image:<file>"; a
    // null icon for any other value, or one that cannot be drawn.
    QIcon customIcon(const QString &value) const;
    // A name for it, for the item dialog: the brand's name, such as "Jira",
    // or "Image". Empty when customIcon() would be null.
    QString customIconName(const QString &value) const;

    // The stored values of a logo and of an image file.
    static QString logoValue(const QString &slug);        // "logo:<slug>"
    static QString imageValue(const QString &fileName);   // "image:<file>"

signals:
    // Any icon may have changed: host icons, the setting, a page's cached
    // icon, an image file that arrived, or the palette. Emitted once after
    // the changes of one pass of the event loop.
    void changed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void scheduleChanged();
    QIcon pluginIcon(const QString &id) const;

    const Model &m_model;
    const KindRegistry &m_kinds;
    IconCache *m_pageIcons;
    ImageIcons *m_images;
    bool m_pageIconsShown = true;
    QJsonObject m_hostIcons;                 // as last seen, to tell a change
    bool m_changePending = false;
    mutable QHash<QString, QIcon> m_logos;   // by slug, in the current palette
    PluginLibrary *m_plugins = nullptr;
    // Decoded manifest icons by plugin id; a null icon for one that has
    // none or cannot be decoded. Cleared when the library changes.
    mutable QHash<QString, QIcon> m_pluginIcons;
};

} // namespace mirantepages
