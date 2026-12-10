#include "plugins/PluginVersion.h"

#include <QStringView>

#include <algorithm>
#include <limits>

namespace mirantepages {

namespace {

constexpr qsizetype kMaxLength = 64;

bool isIdentifierChar(QChar c)
{
    const char16_t u = c.unicode();
    return (u >= u'0' && u <= u'9') || (u >= u'a' && u <= u'z') || (u >= u'A' && u <= u'Z') || u == u'-';
}

bool isDigits(QStringView text)
{
    if (text.isEmpty())
        return false;
    for (QChar c : text) {
        if (c.unicode() < u'0' || c.unicode() > u'9')
            return false;
    }
    return true;
}

// A number without a leading zero that fits quint64.
std::optional<quint64> parseNumber(QStringView text)
{
    if (!isDigits(text) || (text.size() > 1 && text.front() == u'0'))
        return std::nullopt;
    quint64 value = 0;
    for (QChar c : text) {
        const quint64 digit = c.unicode() - u'0';
        if (value > (std::numeric_limits<quint64>::max() - digit) / 10)
            return std::nullopt;
        value = value * 10 + digit;
    }
    return value;
}

// Dot-separated identifiers of [0-9A-Za-z-], none empty.
std::optional<QStringList> parseIdentifiers(QStringView text)
{
    QStringList identifiers;
    for (QStringView part : text.split(u'.')) {
        if (part.isEmpty())
            return std::nullopt;
        for (QChar c : part) {
            if (!isIdentifierChar(c))
                return std::nullopt;
        }
        identifiers.append(part.toString());
    }
    return identifiers;
}

std::strong_ordering toOrdering(int compared)
{
    if (compared < 0)
        return std::strong_ordering::less;
    if (compared > 0)
        return std::strong_ordering::greater;
    return std::strong_ordering::equal;
}

// SemVer's precedence of two pre-release identifiers: numbers as numbers and
// before text, text in ASCII order. Numeric ones fit quint64, as parse()
// checks.
std::strong_ordering compareIdentifiers(const QString &a, const QString &b)
{
    const bool aNumber = isDigits(a);
    const bool bNumber = isDigits(b);
    if (aNumber && bNumber)
        return a.toULongLong() <=> b.toULongLong();
    if (aNumber != bNumber)
        return aNumber ? std::strong_ordering::less : std::strong_ordering::greater;
    // Identifiers are ASCII, so comparing UTF-16 code units is ASCII order.
    return toOrdering(QString::compare(a, b, Qt::CaseSensitive));
}

} // namespace

std::optional<PluginVersion> PluginVersion::parse(const QString &text)
{
    if (text.isEmpty() || text.size() > kMaxLength)
        return std::nullopt;

    QStringView rest(text);
    const qsizetype plus = rest.indexOf(u'+');
    if (plus >= 0) {
        // Build metadata: checked, kept in the text, ignored in comparisons.
        if (!parseIdentifiers(rest.mid(plus + 1)))
            return std::nullopt;
        rest = rest.left(plus);
    }

    PluginVersion version;
    const qsizetype minus = rest.indexOf(u'-');
    if (minus >= 0) {
        const std::optional<QStringList> preRelease = parseIdentifiers(rest.mid(minus + 1));
        if (!preRelease)
            return std::nullopt;
        for (const QString &identifier : *preRelease) {
            if (isDigits(identifier) && !parseNumber(identifier))
                return std::nullopt;
        }
        version.m_preRelease = *preRelease;
        rest = rest.left(minus);
    }

    const QList<QStringView> parts = rest.split(u'.');
    if (parts.size() != 3)
        return std::nullopt;
    const std::optional<quint64> major = parseNumber(parts.at(0));
    const std::optional<quint64> minor = parseNumber(parts.at(1));
    const std::optional<quint64> patch = parseNumber(parts.at(2));
    if (!major || !minor || !patch)
        return std::nullopt;
    version.m_major = *major;
    version.m_minor = *minor;
    version.m_patch = *patch;
    version.m_text = text;
    return version;
}

QString PluginVersion::toString() const { return m_text; }

std::strong_ordering operator<=>(const PluginVersion &a, const PluginVersion &b)
{
    if (const auto c = a.m_major <=> b.m_major; c != 0)
        return c;
    if (const auto c = a.m_minor <=> b.m_minor; c != 0)
        return c;
    if (const auto c = a.m_patch <=> b.m_patch; c != 0)
        return c;

    // A version with a pre-release part comes before the same version
    // without one.
    if (a.m_preRelease.isEmpty() || b.m_preRelease.isEmpty()) {
        if (a.m_preRelease.isEmpty() == b.m_preRelease.isEmpty())
            return std::strong_ordering::equal;
        return a.m_preRelease.isEmpty() ? std::strong_ordering::greater : std::strong_ordering::less;
    }

    const qsizetype common = std::min(a.m_preRelease.size(), b.m_preRelease.size());
    for (qsizetype i = 0; i < common; ++i) {
        if (const auto c = compareIdentifiers(a.m_preRelease.at(i), b.m_preRelease.at(i)); c != 0)
            return c;
    }
    return a.m_preRelease.size() <=> b.m_preRelease.size();
}

bool operator==(const PluginVersion &a, const PluginVersion &b) { return (a <=> b) == 0; }

} // namespace mirantepages
