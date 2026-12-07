// Adapted from mirante-core src/core/FuzzyMatch.cpp.
#include "core/FuzzyMatch.h"

namespace mirantepages {

// Stub for T0; T1 copies Mirante's implementation.
std::optional<FuzzyMatch> fuzzyMatch(const QString &query, const QString &text)
{
    if (query.isEmpty())
        return FuzzyMatch{};
    if (text.contains(query, Qt::CaseInsensitive))
        return FuzzyMatch{};
    return std::nullopt;
}

} // namespace mirantepages
