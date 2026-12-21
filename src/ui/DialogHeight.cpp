#include "ui/DialogHeight.h"

#include <QEvent>
#include <QLayout>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace mirantepages {

namespace {

void fit(QWidget *window)
{
    QLayout *layout = window->layout();
    if (!layout || !layout->hasHeightForWidth())
        return;
    const int needed = layout->totalHeightForWidth(window->width());
    if (needed <= 0)
        return;
    if (window->minimumHeight() != needed)
        window->setMinimumHeight(needed);
    if (window->height() < needed)
        window->resize(window->width(), needed);
}

// Fits the window again once a change of its layout or width has settled.
class HeightFitter : public QObject {
public:
    explicit HeightFitter(QWidget *window) : QObject(window), m_window(window), m_width(window->width()) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_window) {
            const bool widthChanged = event->type() == QEvent::Resize && m_window->width() != m_width;
            if (widthChanged || event->type() == QEvent::LayoutRequest) {
                m_width = m_window->width();
                QTimer::singleShot(0, this, [window = m_window] {
                    if (window)
                        fit(window);
                });
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QPointer<QWidget> m_window;
    int m_width;
};

} // namespace

void fitHeightToWidth(QWidget *window)
{
    if (!window)
        return;
    window->installEventFilter(new HeightFitter(window));
    fit(window);
}

} // namespace mirantepages
