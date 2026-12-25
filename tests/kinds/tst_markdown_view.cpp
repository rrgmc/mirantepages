// Tests MarkdownView: it starts in Preview with text, else in Edit; Edit,
// Preview and Ctrl+E; the save rules and timing, savePending() included; a
// change from elsewhere; and links going to the context.
#include "kinds/markdown/MarkdownView.h"

#include "../support/WebTestMain.h"
#include "FakeItemContext.h"

#include <QAbstractButton>
#include <QAction>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSet>
#include <QSignalSpy>
#include <QTest>
#include <QTextBlock>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <memory>

using namespace mirantepages;

namespace {

const QString kText = QStringLiteral("text");

QAbstractButton *button(MarkdownView &view, const char *name)
{
    return view.toolbar()->findChild<QAbstractButton *>(QString::fromLatin1(name));
}

// Types text at the end of the editor, as the user would.
void type(MarkdownView &view, const QString &text)
{
    view.editor()->moveCursor(QTextCursor::End);
    view.editor()->insertPlainText(text);
}

} // namespace

class TestMarkdownView : public QObject {
    Q_OBJECT

private slots:
    void startsInPreviewWithText()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("# Title\n\nSome *text*.")}});
        MarkdownView view(context);
        QVERIFY(!view.isEditing());
        QVERIFY(view.toolbar());
        QCOMPARE(view.toolbar()->parent(), nullptr);
        QVERIFY(button(view, "previewButton")->isChecked());
        QVERIFY(!button(view, "editButton")->isChecked());
        QCOMPARE(view.editor()->toPlainText(), QStringLiteral("# Title\n\nSome *text*."));
        QVERIFY(view.preview()->toPlainText().contains(QStringLiteral("Title")));
        QVERIFY(!view.preview()->toPlainText().contains(QStringLiteral("#")));
        QVERIFY(!view.isHeavy());
        QVERIFY(view.isLoaded());
    }

    void startsInEditWithoutText()
    {
        FakeItemContext context;
        MarkdownView view(context);
        QVERIFY(view.isEditing());
        QVERIFY(button(view, "editButton")->isChecked());
        QVERIFY(view.editor()->toPlainText().isEmpty());
        // The editor uses a fixed-width font.
        QCOMPARE(view.editor()->font().family(), QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
    }

    // The text size reaches the editor, and the preview's text and code,
    // when the view is made and when Settings changes it; 0 is the system's.
    void fontSizeFromSettings()
    {
        const auto previewSizes = [](const MarkdownView &view) {
            QSet<int> sizes;
            const QTextDocument *document = view.preview()->document();
            for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
                for (auto it = block.begin(); !it.atEnd(); ++it)
                    sizes << it.fragment().charFormat().font().resolve(document->defaultFont()).pointSize();
            }
            return sizes;
        };
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("Text and `code`.\n\n```\nblock\n```\n")}});
        context.fontSize = 20;
        MarkdownView view(context);
        QCOMPARE(view.editor()->font().pointSize(), 20);
        QCOMPARE(view.editor()->font().family(), QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
        QCOMPARE(view.preview()->document()->defaultFont().pointSize(), 20);
        QCOMPARE(previewSizes(view), QSet<int>{20});

        context.fontSize = 28;
        view.settingsChanged();
        QCOMPARE(view.editor()->font().pointSize(), 28);
        QCOMPARE(previewSizes(view), QSet<int>{28});
        QVERIFY(context.updates.isEmpty());

        context.fontSize = 0;
        view.settingsChanged();
        QCOMPARE(view.editor()->font().pointSize(),
                 QFontDatabase::systemFont(QFontDatabase::FixedFont).pointSize());
        QCOMPARE(view.preview()->document()->defaultFont().pointSize(), view.font().pointSize());
    }

    void editPreviewAndShortcut()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("one")}});
        MarkdownView view(context);
        button(view, "editButton")->click();
        QVERIFY(view.isEditing());
        button(view, "previewButton")->click();
        QVERIFY(!view.isEditing());

        auto *toggle = view.findChild<QAction *>(QStringLiteral("toggleModeAction"));
        QVERIFY(toggle);
        QCOMPARE(toggle->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_E));
        QCOMPARE(toggle->shortcutContext(), Qt::WidgetWithChildrenShortcut);
        QVERIFY(view.toolbar()->actions().contains(toggle));
        toggle->trigger();
        QVERIFY(view.isEditing());
        QVERIFY(button(view, "editButton")->isChecked());
        toggle->trigger();
        QVERIFY(!view.isEditing());

        view.setEditing(true);
        QVERIFY(view.isEditing());
        view.setEditing(false);
        QVERIFY(!view.isEditing());
    }

    // The text is saved 800 ms after the last change, keeping other keys.
    // The times are measured, so a slow machine cannot fail the test.
    void savesAfterTheLastChange()
    {
        // A coarse timer may fire up to 5% early.
        constexpr qint64 kEarliestSaveMs = 760;
        FakeItemContext context(QJsonObject{{QStringLiteral("other"), 1}});
        MarkdownView view(context);
        QElapsedTimer sinceFirst;
        sinceFirst.start();
        type(view, QStringLiteral("a"));
        QTest::qWait(300);
        if (sinceFirst.elapsed() >= kEarliestSaveMs || !context.updates.isEmpty())
            QSKIP("The machine is too slow to type the second change in time.");
        QElapsedTimer sinceLast;
        sinceLast.start();
        type(view, QStringLiteral("b"));

        while (context.updates.isEmpty() && sinceLast.elapsed() < 5000)
            QTest::qWait(10);
        const qint64 savedAfter = sinceLast.elapsed();
        // One save, of both changes, at least 800 ms after the last one, so
        // not 800 ms after the first.
        QCOMPARE(context.updates.size(), 1);
        QVERIFY2(savedAfter >= kEarliestSaveMs, qPrintable(QString::number(savedAfter)));
        QCOMPARE(context.stored, (QJsonObject{{QStringLiteral("other"), 1}, {kText, QStringLiteral("ab")}}));
    }

    // savePending() saves at once, and the wait for the timer ends.
    void savePendingSavesNow()
    {
        FakeItemContext context;
        MarkdownView view(context);
        type(view, QStringLiteral("pending"));
        QVERIFY(context.updates.isEmpty());
        view.savePending();
        QCOMPARE(context.updates.size(), 1);
        QCOMPARE(context.stored, (QJsonObject{{kText, QStringLiteral("pending")}}));
        QTest::qWait(1200);
        QCOMPARE(context.updates.size(), 1);
        // Nothing more to save.
        view.savePending();
        QCOMPARE(context.updates.size(), 1);
    }

    void emptyTextRemovesTheKey()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("gone")}, {QStringLiteral("other"), 1}});
        MarkdownView view(context);
        view.setEditing(true);
        view.editor()->clear();
        view.savePending();
        QCOMPARE(context.stored, (QJsonObject{{QStringLiteral("other"), 1}}));
    }

    void savesWhenSwitchingToPreview()
    {
        FakeItemContext context;
        MarkdownView view(context);
        type(view, QStringLiteral("# Head"));
        QVERIFY(context.updates.isEmpty());
        button(view, "previewButton")->click();
        QCOMPARE(context.stored, (QJsonObject{{kText, QStringLiteral("# Head")}}));
        QVERIFY(view.preview()->toPlainText().contains(QStringLiteral("Head")));
    }

    void savesWhenDestroyed()
    {
        FakeItemContext context;
        {
            MarkdownView view(context);
            type(view, QStringLiteral("last words"));
        }
        QCOMPARE(context.stored, (QJsonObject{{kText, QStringLiteral("last words")}}));
        QCOMPARE(context.updates.size(), 1);
    }

    void nothingSavedWithoutChange()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("same")}});
        {
            MarkdownView view(context);
            view.setEditing(true);
            view.setEditing(false);
            view.savePending();
        }
        QVERIFY(context.updates.isEmpty());
    }

    void savesWhenTheEditorLosesFocus()
    {
        FakeItemContext context;
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *view = new MarkdownView(context);
        auto *other = new QLineEdit;
        layout->addWidget(view);
        layout->addWidget(other);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));

        view->editor()->setFocus();
        QTRY_VERIFY(view->editor()->hasFocus());
        type(*view, QStringLiteral("focus"));
        QVERIFY(context.updates.isEmpty());
        other->setFocus();
        QTRY_COMPARE(context.updates.size(), 1);
        QCOMPARE(context.stored, (QJsonObject{{kText, QStringLiteral("focus")}}));
    }

    // A change from elsewhere replaces the text when nothing is unsaved,
    // and keeps the cursor where it can.
    void changeFromElsewhere()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("first line\nsecond")}});
        MarkdownView view(context);
        view.setEditing(true);
        QTextCursor cursor = view.editor()->textCursor();
        cursor.setPosition(5);
        view.editor()->setTextCursor(cursor);

        context.stored.insert(kText, QStringLiteral("first line\nsecond\nthird"));
        view.configChanged();
        QCOMPARE(view.editor()->toPlainText(), QStringLiteral("first line\nsecond\nthird"));
        QCOMPARE(view.editor()->textCursor().position(), 5);
        // Taking a change is not a change to save.
        QTest::qWait(1000);
        QVERIFY(context.updates.isEmpty());

        // A shorter text puts the cursor at its end.
        context.stored.insert(kText, QStringLiteral("abc"));
        view.configChanged();
        QCOMPARE(view.editor()->textCursor().position(), 3);

        // The preview follows.
        view.setEditing(false);
        context.stored.insert(kText, QStringLiteral("# Elsewhere"));
        view.configChanged();
        QVERIFY(view.preview()->toPlainText().contains(QStringLiteral("Elsewhere")));
    }

    // An unsaved change wins, and is saved later over the other one.
    void unsavedChangeWins()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("mine")}});
        MarkdownView view(context);
        view.setEditing(true);
        type(view, QStringLiteral(" and more"));
        context.stored.insert(kText, QStringLiteral("theirs"));
        view.configChanged();
        QCOMPARE(view.editor()->toPlainText(), QStringLiteral("mine and more"));
        view.savePending();
        QCOMPARE(context.stored.value(kText).toString(), QStringLiteral("mine and more"));
    }

    void removedTextFromElsewhere()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("text")}});
        MarkdownView view(context);
        context.stored = QJsonObject();
        view.configChanged();
        QVERIFY(view.editor()->toPlainText().isEmpty());
    }

    // Web links open in a temporary tab; other links do nothing.
    void linksGoToTheContext()
    {
        FakeItemContext context(QJsonObject{{kText, QStringLiteral("[a](https://example.com/a)")}});
        MarkdownView view(context);
        QTextBrowser *preview = view.preview();
        emit preview->anchorClicked(QUrl(QStringLiteral("https://example.com/a")));
        emit preview->anchorClicked(QUrl(QStringLiteral("http://example.com/b")));
        emit preview->anchorClicked(QUrl(QStringLiteral("mailto:someone@example.com")));
        emit preview->anchorClicked(QUrl(QStringLiteral("file:///etc/hosts")));
        emit preview->anchorClicked(QUrl(QStringLiteral("relative/page.md")));
        emit preview->anchorClicked(QUrl(QStringLiteral("javascript:alert(1)")));
        emit preview->anchorClicked(QUrl(QStringLiteral("#section")));
        QCOMPARE(context.temporaryTabs, (QList<QUrl>{QUrl(QStringLiteral("https://example.com/a")),
                                                      QUrl(QStringLiteral("http://example.com/b"))}));
        // The preview opens nothing by itself.
        QCOMPARE(preview->source(), QUrl());
    }

    // The preview loads nothing; an image written without "/>" keeps the
    // text after it.
    void previewLoadsNothing()
    {
        FakeItemContext context(QJsonObject{
            {kText, QStringLiteral("before <img src=\"https://example.com/a.png\" width=\"40\"> after\n\n"
                                   "![x](file:///etc/hosts)\n\n`code` and\n\n```\nblock\n```\n")}});
        MarkdownView view(context);
        const QString shown = view.preview()->toPlainText();
        QVERIFY2(shown.contains(QStringLiteral("after")), qPrintable(shown));
        QVERIFY(shown.contains(QStringLiteral("block")));
        QVERIFY(!shown.contains(QStringLiteral("localhost")));
    }
};

MP_WEB_TEST_MAIN(TestMarkdownView)
#include "tst_markdown_view.moc"
