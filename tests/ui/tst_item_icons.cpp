// Tests the icons items show (decision 0049): ImageIcons, which copies image
// files into the workspace's icons/ folder; ItemIcons, which picks an item's
// own icon, its host's, its page's or its kind's line icon; the item dialog's
// Icon row and the host icons it changes; the sidebar's item rows; a plugin
// item's plugin icon; and the page icons check box of Settings.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "plugins/PluginLibrary.h"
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
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QApplication>
#include <QPalette>
#include <QToolButton>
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

    // Every format the icon chooser offers has its plugin: SVG and WebP
    // come from qtsvg and qtimageformats, and without them such a file reads
    // as a null image, with no error.
    void offeredFormatsCanBeRead()
    {
        const QList<QByteArray> supported = QImageReader::supportedImageFormats();
        const QStringList formats = ImageIcons::fileFormats();
        for (const QString &format : formats)
            QVERIFY2(supported.contains(format.toLatin1()), qPrintable(format));
    }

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
        // A broken file counts as missing.
        const QString broken = ImageIcons::nameFor("broken", QStringLiteral("svg"));
        QVERIFY(QDir(workspace.path()).mkpath(QStringLiteral("icons")));
        QFile brokenFile(workspace.filePath(QStringLiteral("icons/") + broken));
        QVERIFY(brokenFile.open(QIODevice::WriteOnly));
        brokenFile.write("<svg");
        brokenFile.close();
        QVERIFY(images.icon(broken).isNull());
        QVERIFY(images.icon(name).isNull());
        QSignalSpy spy(&images, &ImageIcons::changed);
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
        cache.store(QUrl(QStringLiteral("https://other.example.com/")), filled(Qt::red));
        QCOMPARE(image(icons.icon(plain)), image(filled(Qt::red)));
        QCOMPARE(image(icons.icon(plain, {}, filled(Qt::green))), image(filled(Qt::green)));
        cache.store(QUrl(QStringLiteral("https://jira.example.com/")), filled(Qt::red));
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
        QTRY_COMPARE(spy.size(), 1);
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
    // the page icon cache; changes that come together are told once.
    void changes()
    {
        QTemporaryDir cacheDir;
        IconCache cache(cacheDir.path());
        Model model;
        // Made before the workspace loads, as the main window does.
        ItemIcons icons(model, kinds, &cache);
        model.reset(data({}, QJsonObject{{jiraHost, QStringLiteral("logo:jira")}}));
        QSignalSpy spy(&icons, &ItemIcons::changed);
        QTRY_COMPARE(spy.size(), 1);

        WorkspaceInfo workspace = model.workspace();
        workspace.name = QStringLiteral("Renamed");
        model.setWorkspace(workspace);
        QTest::qWait(20);
        QCOMPARE(spy.size(), 1);
        // Removing the last host icon is a change.
        workspace.hostIcons = {};
        model.setWorkspace(workspace);
        QTRY_COMPARE(spy.size(), 2);

        cache.store(QUrl(QStringLiteral("https://jira.example.com/")), filled(Qt::red));
        cache.store(QUrl(QStringLiteral("https://other.example.com/")), filled(Qt::red));
        QTRY_COMPARE(spy.size(), 3);
        QTest::qWait(20);
        QCOMPARE(spy.size(), 3);
        icons.setPageIconsShown(false);
        QTRY_COMPARE(spy.size(), 4);
        cache.store(QUrl(QStringLiteral("https://jira.example.com/")), filled(Qt::blue));
        QTest::qWait(20);
        QCOMPARE(spy.size(), 4);

        // Light and dark mode draw logos again.
        QPalette dark = QApplication::palette();
        dark.setColor(QPalette::Window, Qt::black);
        dark.setColor(QPalette::WindowText, Qt::white);
        icons.customIcon(QStringLiteral("logo:jira"));
        const QPalette before = QApplication::palette();
        QApplication::setPalette(dark);
        QTRY_COMPARE(spy.size(), 5);
        QApplication::setPalette(before);

        // So does another workspace's folder of images.
        QTemporaryDir workspaceDir;
        icons.images().setWorkspace(workspaceDir.path());
        QTRY_VERIFY(spy.size() >= 6);
    }

    // An unloaded tab dims its icon through QIcon::Disabled; logos too.
    void logosDim()
    {
        Model model;
        ItemIcons icons(model, kinds, nullptr);
        const QIcon jira = icons.customIcon(QStringLiteral("logo:jira"));
        const QImage normal = jira.pixmap(QSize(16, 16), 1.0, QIcon::Normal).toImage();
        const QImage disabled = jira.pixmap(QSize(16, 16), 1.0, QIcon::Disabled).toImage();
        int normalAlpha = 0;
        int disabledAlpha = 0;
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                normalAlpha += normal.pixelColor(x, y).alpha();
                disabledAlpha += disabled.pixelColor(x, y).alpha();
            }
        }
        QVERIFY(normalAlpha > 0);
        QVERIFY(disabledAlpha < normalAlpha * 3 / 5);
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
        // Untouched, the row follows the typed host: correcting the address
        // shows the new host's icon, and moves no icon between hosts.
        {
            ItemDialog dialog(item, kinds, false);
            dialog.setItemIcons(&icons, before);
            dialog.setAddress(QStringLiteral("https://gitlab.example.com/mr/1"));
            QCOMPARE(dialog.iconChoice(), QStringLiteral("logo:gitlab"));
            QVERIFY(dialog.iconForHost());
            QCOMPARE(dialog.hostIcons(), before);
            dialog.setAddress(QStringLiteral("https://docs.example.com/"));
            QVERIFY(dialog.iconChoice().isEmpty());
            QVERIFY(!dialog.iconForHost());
            QCOMPARE(dialog.hostIcons(), before);
            QVERIFY(dialog.value().icon.isEmpty());
        }
        // Default Icon shows the host's icon the item will show.
        {
            Item own = item;
            own.icon = QStringLiteral("logo:gitlab");
            ItemDialog dialog(own, kinds, false);
            dialog.setItemIcons(&icons, before);
            dialog.chooseDefaultIcon();
            const auto *button = dialog.findChild<QToolButton *>(QStringLiteral("icon"));
            QCOMPARE(image(button->icon()), image(icons.customIcon(QStringLiteral("logo:jira"))));
            QCOMPARE(dialog.iconText(), QStringLiteral("Default Icon"));
        }
        // Once the row is changed by hand, the box follows the typed
        // address, and hides without a host.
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
        QTRY_VERIFY(!spy.isEmpty());
        QCOMPARE(image(sidebar.indexOf(jira.id).data(Qt::DecorationRole).value<QIcon>()),
                 image(icons.customIcon(QStringLiteral("logo:jira"))));
    }

    // Plugins

    // A plugin item without an icon of its own shows its running plugin's
    // manifest icon; its own icon comes first; a plugin that stops running
    // gives the kind's line icon again, after changed().
    void pluginItemTakesItsPluginsIcon()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceSettings settings(dir.filePath(QStringLiteral("settings.ini")));
        PluginLibrary library(dir.filePath(QStringLiteral("plugins.d")), settings,
                              *PluginVersion::parse(QStringLiteral("1.0.0")));
        library.setDeveloperMode(true);
        library.setEnabled(true);
        const QString hello = QStringLiteral(MP_TEST_DATA_DIR "/plugins/hello");
        QCOMPARE(library.addDebugFolder(hello), QString());
        QFile svg(hello + QStringLiteral("/icon.svg"));
        QVERIFY(svg.open(QIODevice::ReadOnly));
        QPixmap expected;
        QVERIFY(expected.loadFromData(svg.readAll()));

        Item item;
        item.id = QStringLiteral("i-1");
        item.kind = QStringLiteral("plugin");
        item.title = QStringLiteral("Hello");
        item.config = QJsonObject{{QStringLiteral("plugin"), QStringLiteral("hello")}};
        Model model;
        model.reset(data({item}));
        ItemIcons icons(model, kinds, nullptr);
        const QImage line = image(lineIcon(QStringLiteral("plugin")));
        QCOMPARE(image(icons.icon(item)), line);

        icons.setPluginLibrary(&library);
        QCOMPARE(image(icons.icon(item)), image(QIcon(expected)));
        Item own = item;
        own.icon = QStringLiteral("logo:jira");
        QCOMPARE(image(icons.icon(own)), image(icons.customIcon(own.icon)));

        QSignalSpy spy(&icons, &ItemIcons::changed);
        library.removeDebugFolder(library.debugFolders().value(0));
        QTRY_VERIFY(!spy.isEmpty());
        QCOMPARE(image(icons.icon(item)), line);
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
