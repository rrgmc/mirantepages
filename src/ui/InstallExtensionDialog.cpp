#include "ui/InstallExtensionDialog.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// The dialog's width when it opens, and the narrowest it may be.
constexpr int kDefaultWidth = 520;
constexpr int kMinimumWidth = 420;

const QString kExtensionsAddress = QStringLiteral("chrome://extensions");

QLabel *textLabel(const QString &objectName, const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

// A line that explains, smaller and dimmed, as in Settings.
QLabel *helpLabel(const QString &objectName, const QString &text, QWidget *parent)
{
    QLabel *label = textLabel(objectName, text, parent);
    QFont font = label->font();
    font.setPointSizeF(font.pointSizeF() * 0.9);
    label->setFont(font);
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

} // namespace

struct InstallExtensionDialog::Private {
    QString folder;
    bool found = false;
    bool temporaryPlace = false;
    std::function<void(const QString &)> opener;
    QStringList texts;   // the texts shown, in order, for stepsText()
};

InstallExtensionDialog::InstallExtensionDialog(const QString &folder, bool temporaryPlace, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->folder = folder;
    d->found = !folder.isEmpty() && QFileInfo(QDir(folder).filePath(QStringLiteral("manifest.json"))).isFile();
    d->temporaryPlace = temporaryPlace;
    d->opener = [](const QString &path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); };
    setWindowTitle(tr("Install the Extension"));

    auto *layout = new QVBoxLayout(this);

    auto addText = [&](QLabel *label) {
        layout->addWidget(label);
        d->texts.append(label->text());
    };

    if (temporaryPlace) {
        QLabel *move =
            textLabel(QStringLiteral("moveApp"), tr("Move Mirante Pages to Applications first, then open this again."),
                      this);
        QFont bold = move->font();
        bold.setBold(true);
        move->setFont(bold);
        addText(move);
    }

    addText(textLabel(QStringLiteral("intro"),
                      tr("Mirante Pages comes with its Chrome extension. Load it in Chrome once:"), this));
    addText(textLabel(QStringLiteral("steps"),
                      tr("1. Open chrome://extensions and turn on Developer mode.\n"
                         "2. Choose Load unpacked and pick this folder:"),
                      this));

    auto *path = new QLineEdit(QDir::toNativeSeparators(folder), this);
    path->setObjectName(QStringLiteral("extensionFolder"));
    path->setReadOnly(true);
    path->setCursorPosition(0);
    layout->addWidget(path);
    d->texts.append(path->text());

    auto *showButton = new QPushButton(tr("Show Folder"), this);
    showButton->setObjectName(QStringLiteral("showFolder"));
    showButton->setAutoDefault(false);
    showButton->setEnabled(d->found);
    connect(showButton, &QPushButton::clicked, this, &InstallExtensionDialog::showFolder);
    auto *copyButton = new QPushButton(tr("Copy Address"), this);
    copyButton->setObjectName(QStringLiteral("copyAddress"));
    copyButton->setAutoDefault(false);
    copyButton->setToolTip(tr("Copies chrome://extensions, to paste in Chrome's address bar"));
    connect(copyButton, &QPushButton::clicked, this, &InstallExtensionDialog::copyAddress);
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(showButton);
    buttons->addWidget(copyButton);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    if (!d->found)
        addText(textLabel(QStringLiteral("notFound"),
                          tr("The extension was not found in this folder. In a build from the source code, run "
                             "task extension."),
                          this));

    addText(helpLabel(QStringLiteral("note"),
                      tr("Chrome loads the extension from this folder each time it starts, so an update of Mirante "
                         "Pages updates the extension too. Chrome may remind you that developer mode extensions "
                         "are on."),
                      this));

    layout->addStretch(1);
    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(close);

    setMinimumWidth(qMax(kMinimumWidth, layout->minimumSize().width()));
    resize(qMax(kDefaultWidth, minimumWidth()), layout->totalHeightForWidth(qMax(kDefaultWidth, minimumWidth())));
}

InstallExtensionDialog::~InstallExtensionDialog() = default;

QString InstallExtensionDialog::folder() const { return d->folder; }

bool InstallExtensionDialog::folderFound() const { return d->found; }

QString InstallExtensionDialog::stepsText() const { return d->texts.join(QLatin1Char('\n')); }

void InstallExtensionDialog::setFolderOpener(std::function<void(const QString &)> opener)
{
    d->opener = std::move(opener);
}

void InstallExtensionDialog::showFolder()
{
    if (d->found && d->opener)
        d->opener(d->folder);
}

void InstallExtensionDialog::copyAddress()
{
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(kExtensionsAddress);
}

} // namespace mirantepages
