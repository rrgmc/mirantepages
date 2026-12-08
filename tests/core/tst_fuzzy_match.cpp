// Adapted from mirante-core tests/core/tst_fuzzy.cpp.
//
// Tests fuzzy matching for the switcher: matches, positions and ranking.
#include "core/FuzzyMatch.h"

#include <QDebug>
#include <QTest>

#include <optional>
#include <vector>

using namespace mirantepages;

namespace {

std::vector<int> positions(const QString &query, const QString &text)
{
    const std::optional<FuzzyMatch> match = fuzzyMatch(query, text);
    return match ? match->positions : std::vector<int>{-1};
}

// True if both texts match and the first scores higher.
bool ranksAbove(const QString &query, const QString &better, const QString &worse)
{
    const std::optional<FuzzyMatch> a = fuzzyMatch(query, better);
    const std::optional<FuzzyMatch> b = fuzzyMatch(query, worse);
    if (!a || !b) {
        qWarning() << "no match:" << query << (a ? worse : better);
        return false;
    }
    if (a->score <= b->score)
        qWarning() << query << better << a->score << "is not above" << worse << b->score;
    return a->score > b->score;
}

QString utf16(const char16_t *text) { return QString::fromUtf16(text); }

} // namespace

class TestFuzzyMatch : public QObject
{
    Q_OBJECT

private slots:
    void emptyQuery();
    void noMatch();
    void inOrderMatch();
    void ignoresCase();
    void prefersWordStarts();
    void prefersConsecutive();
    void ranking();
    void shorterTextWins();
    void unicodeLetters();
};

void TestFuzzyMatch::emptyQuery()
{
    for (const QString &text : {QString(), QStringLiteral("anything")}) {
        const std::optional<FuzzyMatch> match = fuzzyMatch(QString(), text);
        QVERIFY(match);
        QCOMPARE(match->score, 0);
        QVERIFY(match->positions.empty());
    }
}

void TestFuzzyMatch::noMatch()
{
    QVERIFY(!fuzzyMatch(QStringLiteral("xyz"), QStringLiteral("backend")));
    QVERIFY(!fuzzyMatch(QStringLiteral("dkb"), QStringLiteral("backend")));       // out of order
    QVERIFY(!fuzzyMatch(QStringLiteral("backends"), QStringLiteral("backend")));  // longer than the text
    QVERIFY(!fuzzyMatch(QStringLiteral("a"), QString()));
    QVERIFY(!fuzzyMatch(QStringLiteral("bb"), QStringLiteral("b")));              // each text character matches once
}

void TestFuzzyMatch::inOrderMatch()
{
    QCOMPARE(positions(QStringLiteral("bkd"), QStringLiteral("backend")), std::vector<int>({0, 3, 6}));
    QCOMPARE(positions(QStringLiteral("backend"), QStringLiteral("backend")),
             std::vector<int>({0, 1, 2, 3, 4, 5, 6}));
}

void TestFuzzyMatch::ignoresCase()
{
    QCOMPARE(positions(QStringLiteral("MR"), QStringLiteral("mr review")), std::vector<int>({0, 1}));
    QCOMPARE(positions(QStringLiteral("mr"), QStringLiteral("MR REVIEW")), std::vector<int>({0, 1}));
    QCOMPARE(fuzzyMatch(QStringLiteral("MR"), QStringLiteral("mr review"))->score,
             fuzzyMatch(QStringLiteral("mr"), QStringLiteral("mr review"))->score);
}

void TestFuzzyMatch::prefersWordStarts()
{
    // The "r" of "report", not the earlier one in "summary".
    QCOMPARE(positions(QStringLiteral("mr"), QStringLiteral("summary report")), std::vector<int>({3, 8}));
    QCOMPARE(positions(QStringLiteral("gp"), QStringLiteral("gitlab-pipeline")), std::vector<int>({0, 7}));
    QCOMPARE(positions(QStringLiteral("dm"), QStringLiteral("data.model")), std::vector<int>({0, 5}));
    QCOMPARE(positions(QStringLiteral("us"), QStringLiteral("src/ui_store")), std::vector<int>({4, 7}));
    QCOMPARE(positions(QStringLiteral("fb"), QStringLiteral("fooBar")), std::vector<int>({0, 3}));
}

void TestFuzzyMatch::prefersConsecutive()
{
    QCOMPARE(positions(QStringLiteral("rev"), QStringLiteral("MR review")), std::vector<int>({3, 4, 5}));
    QCOMPARE(positions(QStringLiteral("view"), QStringLiteral("MR review")), std::vector<int>({5, 6, 7, 8}));
}

void TestFuzzyMatch::ranking()
{
    QVERIFY(ranksAbove(QStringLiteral("mr"), QStringLiteral("MR review"), QStringLiteral("summary report")));
    QVERIFY(ranksAbove(QStringLiteral("gp"), QStringLiteral("GitLab Pipeline"), QStringLiteral("group")));
    QVERIFY(ranksAbove(QStringLiteral("rep"), QStringLiteral("Report"), QStringLiteral("Prepare")));
    QVERIFY(ranksAbove(QStringLiteral("dash"), QStringLiteral("Dashboard"), QStringLiteral("Root dashboard")));
    QVERIFY(ranksAbove(QStringLiteral("ci"), QStringLiteral("CI status"), QStringLiteral("Archive")));
    QVERIFY(ranksAbove(QStringLiteral("pipe"), QStringLiteral("pipeline"),
                       QStringLiteral("pick up the remaining work")));
}

void TestFuzzyMatch::shorterTextWins()
{
    QVERIFY(ranksAbove(QStringLiteral("api"), QStringLiteral("API"), QStringLiteral("API gateway")));
    QVERIFY(ranksAbove(QStringLiteral("task"), QStringLiteral("Task"), QStringLiteral("Tasks")));
}

void TestFuzzyMatch::unicodeLetters()
{
    // "ÇÃO" against "configuração": accented letters fold their case.
    QCOMPARE(positions(utf16(u"ÇÃO"), utf16(u"configuração")), std::vector<int>({9, 10, 11}));
    // Accents are not stripped: "c" does not match "ç".
    QVERIFY(!fuzzyMatch(QStringLiteral("cao"), utf16(u"ação")));
    // Greek "ΣΟΦ" against "σοφία".
    QCOMPARE(positions(utf16(u"ΣΟΦ"), utf16(u"σοφία")), std::vector<int>({0, 1, 2}));
    // A letter outside the Basic Multilingual Plane takes two UTF-16 units.
    // Deseret capital U+10400 matches small U+10428, and positions are
    // UTF-16 indices.
    QCOMPARE(positions(utf16(u"\U00010400b"), utf16(u"a\U00010428b")), std::vector<int>({1, 3}));
    QCOMPARE(positions(QStringLiteral("B"), utf16(u"\U00010428b")), std::vector<int>({2}));
}

QTEST_GUILESS_MAIN(TestFuzzyMatch)
#include "tst_fuzzy_match.moc"
