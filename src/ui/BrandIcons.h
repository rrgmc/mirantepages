#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

#include <vector>

class QPalette;

namespace mirantepages {

// The brand logos of Simple Icons (https://simpleicons.org, CC0), compiled
// into the app from resources/brands/simple-icons.json, which
// tools/make-brand-icons.mjs builds (task brand-icons). Each logo is one SVG
// path in a 24 by 24 box, drawn in the brand's colour. See decision 0049.
struct Brand {
    QString slug;    // Simple Icons' id, such as "jira" or "gitlab"
    QString title;   // the brand's name, such as "Jira"
    QColor colour;   // the brand's colour
    QString path;    // the SVG path data, in a 0 0 24 24 view box
};

class BrandIcons {
public:
    // The logos, read once from the resource on first use.
    static const BrandIcons &instance();

    // Sorted by title, ignoring case.
    const std::vector<Brand> &all() const;
    // nullptr for an unknown slug.
    const Brand *find(const QString &slug) const;

    // The logo in its brand's colour, drawn sharp at any size. When that
    // colour stands out too little from the palette's window colour, as a
    // black logo in dark mode, it is drawn in the palette's text colour. A
    // null icon for an unknown slug.
    QIcon icon(const QString &slug, const QPalette &palette) const;

private:
    BrandIcons();
    std::vector<Brand> m_brands;
};

} // namespace mirantepages
