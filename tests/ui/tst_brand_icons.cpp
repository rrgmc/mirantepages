// Tests BrandIcons and LogoPicker: the Simple Icons logos load from the
// resource, are sorted by title and found by slug; their icons draw at any
// size, in the brand colour or, when that stands out too little from the
// window, in the text colour. LogoPicker filters the logos by name and slug,
// selects the first match, and starts on the current logo.
#include "ui/BrandColour.h"
#include "ui/BrandIcons.h"
#include "ui/LogoPicker.h"

#include <QDialogButtonBox>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QTest>

using namespace mirantepages;

namespace {

QPalette paletteOf(const QColor &window, const QColor &text)
{
    QPalette palette;
    palette.setColor(QPalette::Window, window);
    palette.setColor(QPalette::WindowText, text);
    return palette;
}

int opaquePixels(const QPixmap &pixmap)
{
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    int count = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(image.pixel(x, y)) == 255)
                ++count;
    return count;
}

QPushButton *okButton(LogoPicker &picker)
{
    auto *buttons = picker.findChild<QDialogButtonBox *>();
    return buttons ? buttons->button(QDialogButtonBox::Ok) : nullptr;
}

} // namespace

class TestBrandIcons : public QObject {
    Q_OBJECT

private slots:
    void loadsTheLogos()
    {
        const auto &brands = BrandIcons::instance().all();
        QVERIFY(brands.size() > 3000);

        const Brand *jira = BrandIcons::instance().find(QStringLiteral("jira"));
        QVERIFY(jira);
        QCOMPARE(jira->title, QStringLiteral("Jira"));
        QVERIFY(jira->colour.isValid());
        QVERIFY(!jira->path.isEmpty());

        const Brand *gitlab = BrandIcons::instance().find(QStringLiteral("gitlab"));
        QVERIFY(gitlab);
        QCOMPARE(gitlab->title, QStringLiteral("GitLab"));
        QVERIFY(gitlab->colour.isValid());
    }

    void unknownSlug()
    {
        QCOMPARE(BrandIcons::instance().find(QStringLiteral("no-such-brand")), nullptr);
        QVERIFY(BrandIcons::instance().icon(QStringLiteral("no-such-brand"), QPalette()).isNull());
    }

    void sortedByTitle()
    {
        const auto &brands = BrandIcons::instance().all();
        for (size_t i = 1; i < brands.size(); ++i)
            QVERIFY2(brands[i - 1].title.compare(brands[i].title, Qt::CaseInsensitive) <= 0,
                     qPrintable(brands[i - 1].title + QStringLiteral(" > ") + brands[i].title));
    }

    void drawsAtAnySize()
    {
        const QIcon icon = BrandIcons::instance().icon(QStringLiteral("gitlab"), QPalette());
        QVERIFY(!icon.isNull());
        for (int size : {16, 32}) {
            const QPixmap pixmap = icon.pixmap(QSize(size, size));
            QVERIFY(!pixmap.isNull());
            QVERIFY2(opaquePixels(pixmap) > 0, qPrintable(QString::number(size)));
        }
        // At a scale of 2 the pixmap has twice the pixels.
        const QPixmap sharp = icon.pixmap(QSize(16, 16), 2.0);
        QCOMPARE(sharp.size(), QSize(32, 32));
        QVERIFY(opaquePixels(sharp) > 0);
    }

    void contrastRule()
    {
        QCOMPARE(qRound(contrastRatio(Qt::black, Qt::white)), 21);
        QCOMPARE(contrastRatio(Qt::red, Qt::red), 1.0);

        const QColor black(0, 0, 0);
        const QPalette dark = paletteOf(QColor(0x1e, 0x1e, 0x1e), QColor(0xe0, 0xe0, 0xe0));
        const QPalette light = paletteOf(QColor(0xf5, 0xf5, 0xf5), QColor(0x20, 0x20, 0x20));
        QCOMPARE(logoColour(black, dark), dark.color(QPalette::WindowText));
        QCOMPARE(logoColour(black, light), black);
        const QColor orange(0xfc, 0x6d, 0x26);
        QCOMPARE(logoColour(orange, dark), orange);
        QCOMPARE(logoColour(orange, light), orange);
    }

    void pickerFilters()
    {
        LogoPicker picker;
        const int all = picker.shownCount();
        QCOMPARE(all, int(BrandIcons::instance().all().size()));

        picker.setFilter(QStringLiteral("gitl"));
        QVERIFY(picker.shownCount() >= 1);
        QVERIFY(picker.shownCount() < 10);
        auto *list = picker.findChild<QListView *>();
        QVERIFY(list);
        QStringList titles;
        for (int row = 0; row < list->model()->rowCount(); ++row)
            titles << list->model()->index(row, 0).data().toString();
        QVERIFY2(titles.contains(QStringLiteral("GitLab")), qPrintable(titles.join(QStringLiteral(", "))));
        // The first match is selected.
        QCOMPARE(picker.slug(), list->model()->index(0, 0).data(Qt::UserRole + 2).toString());
        QVERIFY(okButton(picker)->isEnabled());

        // Case and accents are ignored.
        picker.setFilter(QStringLiteral("GITLÄB"));
        QVERIFY(picker.shownCount() >= 1);

        picker.setFilter(QStringLiteral("zzzzqqq"));
        QCOMPARE(picker.shownCount(), 0);
        QVERIFY(picker.slug().isEmpty());
        QVERIFY(!okButton(picker)->isEnabled());

        picker.setFilter(QString());
        QCOMPARE(picker.shownCount(), all);
    }

    void pickerStartsOnCurrent()
    {
        LogoPicker picker(QStringLiteral("gitlab"));
        QCOMPARE(picker.slug(), QStringLiteral("gitlab"));
        QVERIFY(okButton(picker)->isEnabled());

        LogoPicker none;
        QVERIFY(none.slug().isEmpty());
        QVERIFY(!okButton(none)->isEnabled());
    }

    void pickerArrowsMoveTheSelection()
    {
        LogoPicker picker;
        picker.setFilter(QStringLiteral("git"));
        QVERIFY(picker.shownCount() >= 2);
        const QString first = picker.slug();
        auto *search = picker.findChild<QLineEdit *>(QStringLiteral("search"));
        QVERIFY(search);
        QTest::keyClick(search, Qt::Key_Down);
        QVERIFY(picker.slug() != first);
        QTest::keyClick(search, Qt::Key_Up);
        QCOMPARE(picker.slug(), first);
    }

    void pickerAcceptsOnReturn()
    {
        LogoPicker picker;
        picker.setFilter(QStringLiteral("jira"));
        auto *search = picker.findChild<QLineEdit *>(QStringLiteral("search"));
        QVERIFY(search);
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(picker.result(), int(QDialog::Accepted));
        QCOMPARE(picker.slug(), QStringLiteral("jira"));
    }
};

QTEST_MAIN(TestBrandIcons)
#include "tst_brand_icons.moc"
