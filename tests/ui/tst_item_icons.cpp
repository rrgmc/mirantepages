// Tests the icons items show (decision 0047): ImageIcons, which copies image
// files into the workspace's icons/ folder; ItemIcons, which picks an item's
// own icon, its host's, its page's or its kind's line icon; the item dialog's
// Icon row and the host icons it changes; the sidebar's item rows; and the
// page icons check box of Settings.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/ImageIcons.h"
#include "ui/ItemDialog.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/SettingsDialog.h"
#include "ui/SidebarModel.h"
#include "web/IconCache.h"

#include <QBuffer>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QLineEdit>
#include <QPixmap>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

namespace {

const QString webKind = QStringLiteral("web");
const QString jiraHost = QStringLiteral("jira.example.com");

// The icon drawn at 16 by 16, to compare icons that are different objects.
QImage image(const QIcon &icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage().convertToFormat(QImage::Format_ARGB32); }

QByteArray png(const QColor &colour, int size = 8)
{
    QImage picture(size, size, QImage::Format_ARGB32);
    picture.fill(colour);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, "PNG");
    return bytes;
}

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
        return {};
    return path;
}

QIcon filled(const QColor &colour)
{
    QPixmap pixmap(32, 32);
    pixmap.fill(colour);
    return QIcon(pixmap);
}

Item webItem(const QString &id, const QString &url, const QString &icon = {})
{
    Item item;
    item.id = id;
    item.kind = webKind;
    item.title = id;
    item.config = QJsonObject{{QStringLiteral("url"), url}};
    item.icon = icon;
    return item;
}

// One group, project, task and tab group holding the items.
ModelData data(const std::vector<Item> &items, const QJsonObject &hostIcons = {})
{
    ModelData result;
    result.workspace.id = QStringLiteral("w-1");
    result.workspace.hostIcons = hostIcons;
    Group group;
    group.id = QStringLiteral("g-1");
    group.name = QStringLiteral("Work");
    Project project;
    project.id = QStringLiteral("p-1");
    project.groupId = group.id;
    project.name = QStringLiteral("Backend");
    Task task;
    task.id = QStringLiteral("t-1");
    task.projectId = project.id;
    task.title = QStringLiteral("SW-1");
    TabGroup tabGroup;
    tabGroup.id = QStringLiteral("tg-1");
    tabGroup.name = QStringLiteral("Pages");
    tabGroup.items = items;
    task.tabGroups = {tabGroup};
    result.groups = {group};
    result.projects = {project};
    result.tasks = {task};
    return result;
}

} // namespace

class TestItemIcons : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { registerKinds(kinds); }

    // ImageIcons

    void imageNames()
    {
        const QString name = ImageIcons::nameFor(QByteArray("abc"), QStringLiteral("PNG"));
        // The first 32 hexadecimal digits of SHA-256("abc").
        QCOMPARE(name, QStringLiteral("ba7816bf8f01cfea414140de5dae2223.png"));
        QVERIFY(ImageIcons::isValidName(name));
        QVERIFY(!ImageIcons::isValidName(QStringLiteral("../ba7816bf8f01cfea414140de5dae2223.png")));
        QVERIFY(!ImageIcons::isValidName(QStringLiteral("ba7816bf8f01cfea414140de5dae2223")));
        QVERIFY(!ImageIcons::isValidName(QStringLiteral("BA7816BF8F01CFEA414140DE5DAE2223.png")));
        QVERIFY(!ImageIcons::isValidName(QStringLiteral("x.png")));
    }

    void importAndRead()
    {
        QTemporaryDir source;
        QTemporaryDir workspace;
        ImageIcons images;
        QVERIFY(!images.canImport());
        const QString red = writeFile(source, QStringLiteral("red.png"), png(Qt::red));
        QString error;
        QVERIFY(images.import(red, &error).isEmpty());
        QVERIFY(!error.isEmpty());

        images.setWorkspace(workspace.path());
        QVERIFY(images.canImport());
        error.clear();
        const QString name = images.import(red, &error);
        QVERIFY2(!name.isEmpty(), qPrintable(error));
        QCOMPARE(name, ImageIcons::nameFor(png(Qt::red), QStringLiteral("png")));
        QVERIFY(QFileInfo::exists(workspace.filePath(QStringLiteral("icons/") + name)));
        QCOMPARE(images.icon(name).pixmap(QSize(8, 8), 1.0).toImage().pixelColor(4, 4), QColor(Qt::red));

        // The same content again, under another name, makes the same file.
        const QString copy = writeFile(source, QStringLiteral("copy.png"), png(Qt::red));
        QCOMPARE(images.import(copy), name);
        QCOMPARE(QDir(workspace.filePath(QStringLiteral("icons"))).entryList(QDir::Files).size(), 1);

        // Unknown names, and names of missing files, give no icon.
        QVERIFY(images.icon(QStringLiteral("../red.png")).isNull());
        QVERIFY(images.icon(ImageIcons::nameFor("missing", QStringLiteral("png"))).isNull());
    }

    void importRefuses()
    {
        QTemporaryDir source;
        QTemporaryDir workspace;
        ImageIcons images;
        images.setWorkspace(workspace.path());
        QString error;
        QVERIFY(images.import(writeFile(source, QStringLiteral("text.png"), "not an image"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
        error.clear();
        QVERIFY(images.import(source.filePath(QStringLiteral("missing.png")), &error).isEmpty());
        QVERIFY(!error.isEmpty());
        error.clear();
        const QByteArray large = png(Qt::red) + QByteArray(ImageIcons::maxFileSize, 'x');
        QVERIFY(images.import(writeFile(source, QStringLiteral("large.png"), large), &error).isEmpty());
        QVERIFY(!error.isEmpty());
        QVERIFY(!QDir(workspace.filePath(QStringLiteral("icons"))).exists());

        // The sample takes no files.
        images.setWorkspace(QStringLiteral(":/sample"));
        QVERIFY(!images.canImport());
    }

    // A file that was missing shows once it arrives, as through a sync tool.
    void missingFileArrives()
    {
        QTemporaryDir workspace;
        ImageIcons images;
        images.setWorkspace(workspace.path());
        const QString name = ImageIcons::nameFor(png(Qt::blue), QStringLiteral("png"));
        QVERIFY(images.icon(name).isNull());
        QSignalSpy spy(&images, &ImageIcons::changed);
        QVERIFY(QDir(workspace.path()).mkpath(QStringLiteral("icons")));
        QFile file(workspace.filePath(QStringLiteral("icons/") + name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(png(Qt::blue));
        file.close();
        QTRY_VERIFY(!images.icon(name).isNull());
        QVERIFY(spy.size() >= 1);
    }

    // ItemIcons

    // Own icon, then host icon, then page icon, then the kind's line icon.
    void order()
    {
        QTemporaryDir cacheDir;
        IconCache cache(cacheDir.path());
        Model model;
        const Item plain = webItem(QStringLiteral("i-1"), QStringLiteral("https://other.example.com/"));
        const Item own = webItem(QStringLiteral("i-2"), QStringLiteral("https://jira.example.com/1"),
                                 ItemIcons::logoValue(QStringLiteral("gitlab")));
        const Item hosted = webItem(QStringLiteral("i-3"), QStringLiteral("https://JIRA.example.com/2"));
        model.reset(data({plain, own, hosted}, QJsonObject{{jiraHost, ItemIcons::logoValue(QStringLiteral("jira"))}}));
        ItemIcons icons(model, kinds, &cache);

        const QImage gitlab = image(icons.customIcon(ItemIcons::logoValue(QStringLiteral("gitlab"))));
        const QImage jira = image(icons.customIcon(ItemIcons::logoValue(QStringLiteral("jira"))));
        const QImage line = image(lineIcon(kinds.find(webKind)->iconName()));
        QVERIFY(gitlab != jira);
        QCOMPARE(image(icons.icon(own)), gitlab);
        QCOMPARE(image(icons.icon(hosted)), jira);
        QCOMPARE(image(icons.icon(plain)), line);

        // A cached page icon comes before the line icon, and a loaded one
        // before the cached one; the host icon still comes first.
        cache.store(QStringLiteral("other.example.com"), filled(Qt::red));
        QCOMPARE(image(icons.icon(plain)), image(filled(Qt::red)));
        QCOMPARE(image(icons.icon(plain, {}, filled(Qt::green))), image(filled(Qt::green)));
        cache.store(jiraHost, filled(Qt::red));
        QCOMPARE(image(icons.icon(hosted, {}, filled(Qt::green))), jira);

        // The address now, not the saved one, picks the host.
        QCOMPARE(image(icons.icon(plain, QUrl(QStringLiteral("https://jira.example.com/x")))), jira);

        // An icon that cannot be drawn is skipped.
        Item unknown = plain;
        unknown.icon = QStringLiteral("logo:no-such-brand");
        QCOMPARE(image(icons.icon(unknown)), image(filled(Qt::red)));
        unknown.icon = QStringLiteral("emoji:x");
        QCOMPARE(image(icons.icon(unknown)), image(filled(Qt::red)));

        // Without page icons, the line icon.
        QSignalSpy spy(&icons, &ItemIcons::changed);
        icons.setPageIconsShown(false);
        QCOMPARE(spy.size(), 1);
        QCOMPARE(image(icons.icon(plain, {}, filled(Qt::green))), line);
        QCOMPARE(image(icons.icon(hosted)), jira);
        QCOMPARE(image(icons.pageIcon(webKind, QUrl(QStringLiteral("https://other.example.com/")))), line);
    }

    void names()
    {
        Model model;
        ItemIcons icons(model, kinds, nullptr);
        QCOMPARE(icons.customIconName(ItemIcons::logoValue(QStringLiteral("jira"))), QStringLiteral("Jira"));
        QVERIFY(icons.customIconName(ItemIcons::logoValue(QStringLiteral("no-such-brand"))).isEmpty());
        QVERIFY(icons.customIconName(QString()).isEmpty());
        QCOMPARE(ItemIcons::imageValue(QStringLiteral("a.png")), QStringLiteral("image:a.png"));
    }

    // changed() follows host icons, but not other workspace changes, and
    // the page icon cache.
    void changes()
    {
        QTemporaryDir cacheDir;
        IconCache cache(cacheDir.path());
        Model model;
        model.reset(data({}));
        ItemIcons icons(model, kinds, &cache);
        QSignalSpy spy(&icons, &ItemIcons::changed);

        WorkspaceInfo workspace = model.workspace();
        workspace.name = QStringLiteral("Renamed");
        model.setWorkspace(workspace);
        QCOMPARE(spy.size(), 0);
        workspace.hostIcons.insert(jiraHost, ItemIcons::logoValue(QStringLiteral("jira")));
        model.setWorkspace(workspace);
        QCOMPARE(spy.size(), 1);

        cache.store(jiraHost, filled(Qt::red));
        QCOMPARE(spy.size(), 2);
        icons.setPageIconsShown(false);
        QCOMPARE(spy.size(), 3);
        cache.store(jiraHost, filled(Qt::blue));
        QCOMPARE(spy.size(), 3);
    }

    // The item dialog

    void dialogOwnIcon()
    {
        Model model;
        model.reset(data({}));
        ItemIcons icons(model, kinds, nullptr);
        const Item item = webItem(QStringLiteral("i-1"), QStringLiteral("https://jira.example.com/1"));
        ItemDialog dialog(item, kinds, false);
        dialog.setItemIcons(&icons, {});
        QVERIFY(dialog.iconChoice().isEmpty());
        QCOMPARE(dialog.iconText(), QStringLiteral("Default Icon"));
        QVERIFY(dialog.hasIconForHost());
        QVERIFY(!dialog.iconForHost());
        QCOMPARE(dialog.findChild<QCheckBox *>(QStringLiteral("iconForHost"))->text(),
                 QStringLiteral("Use for every page of jira.example.com"));

        QString asked = QStringLiteral("unset");
        dialog.setChooseLogo([&asked](const QString &current) {
            asked = current;
            return QStringLiteral("jira");
        });
        dialog.chooseLogo();
        QVERIFY(asked.isEmpty());
        QCOMPARE(dialog.iconChoice(), QStringLiteral("logo:jira"));
        QCOMPARE(dialog.iconText(), QStringLiteral("Jira"));
        // The current logo is offered next time; cancelling keeps it.
        dialog.setChooseLogo([&asked](const QString &current) {
            asked = current;
            return QString();
        });
        dialog.chooseLogo();
        QCOMPARE(asked, QStringLiteral("jira"));
        QCOMPARE(dialog.value().icon, QStringLiteral("logo:jira"));
        QVERIFY(dialog.hostIcons().isEmpty());

        dialog.chooseDefaultIcon();
        QVERIFY(dialog.value().icon.isEmpty());
    }

    void dialogHostIcon()
    {
        Model model;
        model.reset(data({}));
        ItemIcons icons(model, kinds, nullptr);
        const QJsonObject before{{jiraHost, QStringLiteral("logo:jira")},
                                 {QStringLiteral("gitlab.example.com"), QStringLiteral("logo:gitlab")}};
        const Item item = webItem(QStringLiteral("i-1"), QStringLiteral("https://jira.example.com/1"));

        // An item without an icon, whose host has one, opens with it, and
        // the box on. OK leaves everything as it was.
        {
            ItemDialog dialog(item, kinds, false);
            dialog.setItemIcons(&icons, before);
            QCOMPARE(dialog.iconChoice(), QStringLiteral("logo:jira"));
            QVERIFY(dialog.iconForHost());
            QVERIFY(dialog.value().icon.isEmpty());
            QCOMPARE(dialog.hostIcons(), before);
        }
        // Turning the box off gives the icon to the item and removes the host's.
        {
            ItemDialog dialog(item, kinds, false);
            dialog.setItemIcons(&icons, before);
            dialog.setIconForHost(false);
            QCOMPARE(dialog.value().icon, QStringLiteral("logo:jira"));
            QJsonObject expected = before;
            expected.remove(jiraHost);
            QCOMPARE(dialog.hostIcons(), expected);
        }
        // Default Icon with the box on removes the host's icon.
        {
            ItemDialog dialog(item, kinds, false);
            dialog.setItemIcons(&icons, before);
            dialog.chooseDefaultIcon();
            QJsonObject expected = before;
            expected.remove(jiraHost);
            QCOMPARE(dialog.hostIcons(), expected);
            QVERIFY(dialog.value().icon.isEmpty());
        }
        // An item with its own icon opens with it, and the box off; turning
        // the box on gives the icon to the host.
        {
            Item own = item;
            own.icon = QStringLiteral("logo:gitlab");
            ItemDialog dialog(own, kinds, false);
            dialog.setItemIcons(&icons, before);
            QCOMPARE(dialog.iconChoice(), QStringLiteral("logo:gitlab"));
            QVERIFY(!dialog.iconForHost());
            dialog.setIconForHost(true);
            QVERIFY(dialog.value().icon.isEmpty());
            QJsonObject expected = before;
            expected.insert(jiraHost, QStringLiteral("logo:gitlab"));
            QCOMPARE(dialog.hostIcons(), expected);
        }
        // The box follows the typed address, and hides without a host.
        {
            ItemDialog dialog(item, kinds, false);
            dialog.setItemIcons(&icons, {});
            auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("iconForHost"));
            dialog.setAddress(QStringLiteral("https://Docs.Example.com/a"));
            QCOMPARE(box->text(), QStringLiteral("Use for every page of docs.example.com"));
            dialog.setIconForHost(true);
            dialog.setChooseLogo([](const QString &) { return QStringLiteral("confluence"); });
            dialog.chooseLogo();
            QCOMPARE(dialog.hostIcons(),
                     (QJsonObject{{QStringLiteral("docs.example.com"), QStringLiteral("logo:confluence")}}));
        }
    }

    void dialogImage()
    {
        QTemporaryDir source;
        QTemporaryDir workspace;
        Model model;
        model.reset(data({}));
        ItemIcons icons(model, kinds, nullptr);
        icons.images().setWorkspace(workspace.path());
        ItemDialog dialog(webItem(QStringLiteral("i-1"), QStringLiteral("https://example.com/")), kinds, false);
        dialog.setItemIcons(&icons, {});

        dialog.setChooseImage([&source] { return writeFile(source, QStringLiteral("bad.png"), "not an image"); });
        dialog.chooseImage();
        QVERIFY(dialog.iconChoice().isEmpty());
        QVERIFY(!dialog.findChild<QLabel *>(QStringLiteral("message"))->isHidden());

        dialog.setChooseImage([&source] { return writeFile(source, QStringLiteral("red.png"), png(Qt::red)); });
        dialog.chooseImage();
        QCOMPARE(dialog.iconChoice(), ItemIcons::imageValue(ImageIcons::nameFor(png(Qt::red), QStringLiteral("png"))));
        QCOMPARE(dialog.iconText(), QStringLiteral("Image"));
        QVERIFY(dialog.findChild<QLabel *>(QStringLiteral("message"))->isHidden());
    }

    // A Markdown note has no host, so no box.
    void dialogNote()
    {
        Model model;
        ItemIcons icons(model, kinds, nullptr);
        Item note;
        note.id = QStringLiteral("n-1");
        note.kind = QStringLiteral("markdown");
        note.title = QStringLiteral("Notes");
        ItemDialog dialog(note, kinds, false);
        dialog.setItemIcons(&icons, {});
        QVERIFY(!dialog.hasIconForHost());
        QCOMPARE(dialog.iconText(), QStringLiteral("Default Icon"));
    }

    // Without setItemIcons the dialog has no Icon row and keeps the icon.
    void dialogWithoutIcons()
    {
        const Item item = webItem(QStringLiteral("i-1"), QStringLiteral("https://example.com/"),
                                  QStringLiteral("logo:jira"));
        ItemDialog dialog(item, kinds, false);
        QVERIFY(!dialog.findChild<QWidget *>(QStringLiteral("icon")));
        QCOMPARE(dialog.value().icon, QStringLiteral("logo:jira"));
        QCOMPARE(dialog.hostIcons(), QJsonObject());
    }

    // The sidebar

    void sidebarRows()
    {
        Model model;
        const Item jira = webItem(QStringLiteral("i-1"), QStringLiteral("https://jira.example.com/1"));
        model.reset(data({jira}));
        ItemIcons icons(model, kinds, nullptr);
        SidebarModel sidebar(model, kinds);
        const QImage line = image(lineIcon(kinds.find(webKind)->iconName()));
        QCOMPARE(image(sidebar.indexOf(jira.id).data(Qt::DecorationRole).value<QIcon>()), line);

        sidebar.setItemIcons(&icons);
        QSignalSpy spy(&sidebar, &QAbstractItemModel::dataChanged);
        WorkspaceInfo workspace = model.workspace();
        workspace.hostIcons.insert(jiraHost, QStringLiteral("logo:jira"));
        model.setWorkspace(workspace);
        QVERIFY(!spy.isEmpty());
        QCOMPARE(image(sidebar.indexOf(jira.id).data(Qt::DecorationRole).value<QIcon>()),
                 image(icons.customIcon(QStringLiteral("logo:jira"))));
    }

    // Settings

    void settingsPageIcons()
    {
        QTemporaryDir dir;
        DeviceSettings settings(dir.filePath(QStringLiteral("settings.ini")));
        {
            SettingsDialog dialog(settings);
            QVERIFY(dialog.pageIcons());
            dialog.setPageIcons(false);
            dialog.reject();
        }
        QVERIFY(settings.pageIcons());
        {
            SettingsDialog dialog(settings);
            dialog.setPageIcons(false);
            dialog.accept();
        }
        QVERIFY(!settings.pageIcons());
        SettingsDialog dialog(settings);
        QVERIFY(!dialog.pageIcons());
    }

private:
    KindRegistry kinds;
};

QTEST_MAIN(TestItemIcons)
#include "tst_item_icons.moc"
