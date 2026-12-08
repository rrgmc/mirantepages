// Adapted from mirante-core src/platform/DialogScreens.cpp, its part for every
// system. The filter that uses it is in DialogScreens_windows.cpp.
#include "platform/DialogScreens.h"

#include <algorithm>

namespace mirantepages::platform {

QPoint centredOnWindow(const QRect &window, const QSize &size, const QMargins &frame, const QRect &available)
{
    const int width = size.width() + frame.left() + frame.right();
    const int height = size.height() + frame.top() + frame.bottom();
    const QPoint centre = window.center();
    int x = centre.x() - width / 2;
    int y = centre.y() - height / 2;
    // The far edges first, so a dialog larger than the screen keeps its title
    // bar and its top-left corner on it.
    x = std::max(std::min(x, available.x() + available.width() - width), available.x());
    y = std::max(std::min(y, available.y() + available.height() - height), available.y());
    return {x, y};
}

} // namespace mirantepages::platform
