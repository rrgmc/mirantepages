#pragma once

#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <compare>
#include <optional>

namespace mirantepages {

// A SemVer 2.0.0 version, at most 64 characters. Compared by SemVer's
// precedence; build metadata is kept in toString() and ignored in
// comparisons. See docs/research/plugin-system.md#versions and decision 0070.
class PluginVersion {
public:
    // nullopt when text is not SemVer 2.0.0, or is longer than 64 characters.
    static std::optional<PluginVersion> parse(const QString &text);
    QString toString() const;   // as written, build metadata included

    friend std::strong_ordering operator<=>(const PluginVersion &a, const PluginVersion &b);
    friend bool operator==(const PluginVersion &a, const PluginVersion &b);

private:
    quint64 m_major = 0, m_minor = 0, m_patch = 0;
    QStringList m_preRelease;   // identifiers, empty for a release
    QString m_text;
};

} // namespace mirantepages
