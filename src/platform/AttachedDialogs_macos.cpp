// Adapted from mirante-core src/platform/AttachedDialogs.cpp, its macOS part.
#include "platform/AttachedDialogs.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QPointer>
#include <QTimer>

namespace mirantepages::platform {

// In AttachedDialogs_macos.mm.
void attachChildWindow(QWidget *child, QWidget *parent);
void detachChildWindow(QWidget *child, QWidget *parent);

namespace {

// Attaches a dialog once its native window is on screen, and detaches it when
// it hides. Qt makes the native window during show, so the attachment waits
// for the event loop.
class AttachFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        auto *dialog = qobject_cast<QDialog *>(watched);
        if (!dialog)
            return QObject::eventFilter(watched, event);
        if (event->type() == QEvent::Show) {
            if (QWidget *target = attachTarget(dialog)) {
                QPointer<QDialog> child(dialog);
                QPointer<QWidget> parent(target);
                QTimer::singleShot(0, this, [child, parent] {
                    if (child && parent && child->isVisible() && !child->testAttribute(Qt::WA_DontShowOnScreen)) {
                        attachChildWindow(child, parent);
                        child->setProperty("mirantepages_attachedTo", QVariant::fromValue<QObject *>(parent));
                    }
                });
            }
        } else if (event->type() == QEvent::Hide) {
            if (auto *parent = qobject_cast<QWidget *>(dialog->property("mirantepages_attachedTo").value<QObject *>())) {
                detachChildWindow(dialog, parent);
                dialog->setProperty("mirantepages_attachedTo", QVariant());
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

} // namespace

QWidget *attachTarget(const QDialog *dialog)
{
    if (!dialog)
        return nullptr;
    // exec() marks a dialog modal with WA_ShowModal before it sets the modality.
    const bool modal = dialog->windowModality() != Qt::NonModal || dialog->testAttribute(Qt::WA_ShowModal);
    QWidget *parent = dialog->parentWidget();
    QWidget *owner = parent ? parent->window() : nullptr;
    // A dialog that shows a native dialog, such as QFileDialog with the save
    // panel, is shown as a widget only, off screen. Attaching its own window
    // would bring that empty window on screen beside the native one.
    if (dialog->testAttribute(Qt::WA_DontShowOnScreen))
        return nullptr;
    // A dialog of a dialog stays as it is: its parent dialog is attached already.
    if (!modal || !owner || qobject_cast<QDialog *>(owner) || !owner->isVisible())
        return nullptr;
    return owner;
}

void installAttachedDialogs() { qApp->installEventFilter(new AttachFilter(qApp)); }

} // namespace mirantepages::platform
