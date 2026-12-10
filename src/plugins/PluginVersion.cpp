#include "plugins/PluginVersion.h"

namespace mirantepages {

// Part A fills this in.
std::optional<PluginVersion> PluginVersion::parse(const QString &text)
{
    (void)text;
    return std::nullopt;
}

QString PluginVersion::toString() const { return m_text; }

std::strong_ordering operator<=>(const PluginVersion &a, const PluginVersion &b)
{
    (void)a;
    (void)b;
    return std::strong_ordering::equal;
}

bool operator==(const PluginVersion &a, const PluginVersion &b) { return (a <=> b) == 0; }

} // namespace mirantepages
