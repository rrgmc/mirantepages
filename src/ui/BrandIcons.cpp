#include "ui/BrandIcons.h"

#include "ui/BrandColour.h"
#include "ui/PaintedIconEngine.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QSvgRenderer>
#include <QtMath>

#include <algorithm>

namespace mirantepages {

namespace {

// The relative luminance of WCAG 2, from 0 (black) to 1 (white).
double luminance(const QColor &colour)
{
    const auto channel = [](double value) {
        return value <= 0.04045 ? value / 12.92 : qPow((value + 0.055) / 1.055, 2.4);
    };
    const QColor rgb = colour.toRgb();
    return 0.2126 * channel(rgb.redF()) + 0.7152 * channel(rgb.greenF()) + 0.0722 * channel(rgb.blueF());
}

// One logo: its path filled in one colour, drawn from SVG so it is sharp at
// any size and scale.
class BrandIconEngine : public PaintedIconEngine
{
public:
    BrandIconEngine(const QString &path, const QColor &colour) : m_path(path), m_colour(colour) {}

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        if (!m_renderer) {
            const QString svg = QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">)"
                                               R"(<path fill="%1" d="%2"/></svg>)")
                                    .arg(m_colour.name(QColor::HexRgb), m_path);
            m_renderer = std::make_unique<QSvgRenderer>(svg.toUtf8());
        }
        const qreal side = qMin(rect.width(), rect.height());
        const QRectF square(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0, side,
                            side);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        // Dimmed as other icons are, such as the tab of an unloaded page.
        if (mode == QIcon::Disabled)
            painter->setOpacity(painter->opacity() * 0.4);
        m_renderer->render(painter, square);
        painter->restore();
    }

    QIconEngine *clone() const override { return new BrandIconEngine(m_path, m_colour); }

private:
    QString m_path;
    QColor m_colour;
    std::unique_ptr<QSvgRenderer> m_renderer;
};

} // namespace

double contrastRatio(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

QColor logoColour(const QColor &brand, const QPalette &palette)
{
    if (contrastRatio(brand, palette.color(QPalette::Window)) < minimumLogoContrast)
        return palette.color(QPalette::WindowText);
    return brand;
}

BrandIcons::BrandIcons()
{
    QFile file(QStringLiteral(":/brands/simple-icons.json"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray icons = QJsonDocument::fromJson(file.readAll()).object().value(QLatin1String("icons")).toArray();
    m_brands.reserve(icons.size());
    for (const QJsonValue &value : icons) {
        const QJsonArray icon = value.toArray();
        if (icon.size() < 4)
            continue;
        Brand brand{icon.at(0).toString(), icon.at(1).toString(),
                    QColor(QLatin1Char('#') + icon.at(2).toString()), icon.at(3).toString()};
        if (brand.slug.isEmpty() || brand.path.isEmpty() || !brand.colour.isValid())
            continue;
        m_brands.push_back(std::move(brand));
    }
    std::stable_sort(m_brands.begin(), m_brands.end(), [](const Brand &a, const Brand &b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
}

const BrandIcons &BrandIcons::instance()
{
    static const BrandIcons icons;
    return icons;
}

const std::vector<Brand> &BrandIcons::all() const
{
    return m_brands;
}

const Brand *BrandIcons::find(const QString &slug) const
{
    // all() is sorted by title, so look the slug up in an index built once.
    // There is only one BrandIcons, instance(), so a static index is its own.
    static const QHash<QString, const Brand *> bySlug = [this] {
        QHash<QString, const Brand *> index;
        index.reserve(qsizetype(m_brands.size()));
        for (const Brand &brand : m_brands)
            index.insert(brand.slug, &brand);
        return index;
    }();
    return bySlug.value(slug);
}

QIcon BrandIcons::icon(const QString &slug, const QPalette &palette) const
{
    const Brand *brand = find(slug);
    if (!brand)
        return {};
    return QIcon(new BrandIconEngine(brand->path, logoColour(brand->colour, palette)));
}

} // namespace mirantepages
