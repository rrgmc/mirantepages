// Tests fitHeightToWidth(): a window with wrapped text keeps the height its
// layout needs at its width, when built, when the text grows or a hidden
// label shows, and less again when it is made wider.
#include "ui/DialogHeight.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QTest>
#include <QVBoxLayout>

using namespace mirantepages;

namespace {

QString longText(int sentences)
{
    QStringList parts;
    for (int i = 0; i < sentences; ++i)
        parts << QStringLiteral("This sentence wraps over several lines in a narrow dialog.");
    return parts.join(QLatin1Char(' '));
}

int needed(QWidget &window) { return window.layout()->totalHeightForWidth(window.width()); }

} // namespace

class TestDialogHeight : public QObject {
    Q_OBJECT

    // A dialog sized too short, as by a fixed height or sizeHint(), with a
    // wrapped label, a hidden message and buttons.
    struct Dialog {
        QDialog window;
        QLabel *text = nullptr;
        QLabel *message = nullptr;

        Dialog()
        {
            auto *layout = new QVBoxLayout(&window);
            text = new QLabel(longText(6), &window);
            text->setWordWrap(true);
            message = new QLabel(longText(4), &window);
            message->setWordWrap(true);
            message->hide();
            layout->addWidget(text);
            layout->addWidget(message);
            layout->addWidget(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &window));
            window.resize(300, 60);
        }
    };

private slots:
    void growsToTheWrappedText()
    {
        Dialog dialog;
        QVERIFY(dialog.window.height() < needed(dialog.window));
        fitHeightToWidth(&dialog.window);
        QCOMPARE(dialog.window.width(), 300);
        QVERIFY(dialog.window.height() >= needed(dialog.window));
        QCOMPARE(dialog.window.minimumHeight(), needed(dialog.window));
    }

    // A message shown after the dialog was built still has room.
    void growsWhenAWrappedLabelShows()
    {
        Dialog dialog;
        fitHeightToWidth(&dialog.window);
        dialog.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog.window));
        const int before = dialog.window.height();
        dialog.message->show();
        QTRY_VERIFY(dialog.window.height() >= needed(dialog.window));
        QVERIFY(dialog.window.height() > before);
    }

    // Wider, the text takes fewer lines, so the window may be shorter.
    void needsLessWhenWider()
    {
        Dialog dialog;
        fitHeightToWidth(&dialog.window);
        dialog.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog.window));
        const int narrow = dialog.window.minimumHeight();
        dialog.window.resize(700, dialog.window.height());
        QTRY_VERIFY(dialog.window.minimumHeight() < narrow);
        QCOMPARE(dialog.window.minimumHeight(), needed(dialog.window));
    }
};

QTEST_MAIN(TestDialogHeight)
#include "tst_dialog_height.moc"
