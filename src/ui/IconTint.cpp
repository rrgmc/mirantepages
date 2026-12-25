#include "ui/IconTint.h"

#include <QImage>
#include <QPainter>
#include <QPixmap>

namespace mirantepages {

std::optional<QColor> singleColour(const QPixmap &pixmap)
{
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    constexpr int minimumAlpha = 96;
    constexpr int tolerance = 24;
    std::optional<QRgb> first;
    for (int y = 0; y < image.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            if (qAlpha(pixel) < minimumAlpha)
                continue;
            if (!first) {
                first = pixel;
                continue;
            }
            if (qAbs(qRed(pixel) - qRed(*first)) > tolerance || qAbs(qGreen(pixel) - qGreen(*first)) > tolerance
                || qAbs(qBlue(pixel) - qBlue(*first)) > tolerance)
                return std::nullopt;
        }
    }
    return first ? std::optional<QColor>(QColor(*first)) : std::nullopt;
}

QIcon tinted(const QIcon &icon, const QSize &size, qreal dpr, const QColor &colour)
{
    QPixmap pixmap = icon.pixmap(size, dpr);
    QPainter painter(&pixmap);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(QRect(QPoint(), pixmap.size()), colour);
    painter.end();
    return QIcon(pixmap);
}

} // namespace mirantepages
