// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "searching.h"
#include <algorithm>
#include <vector>

QString Searching::simplify(const QString &text)
{
    QString result;
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    for (const QChar z : decomposed) {
        if (z.category() != QChar::Mark_NonSpacing)
            result += z.toLower();
    }
    return result.simplified();
}

// Is the query a word prefix allowing one typo (substitute, omit, insert, swap)?
static bool almostBegin(const QString &query, const QString &word)
{
    const int n = query.size(), m = std::min<int>(word.size(), n + 1);
    if (n < 4 || m < n - 1 || query[0] != word[0])
        return false;
    std::vector<std::vector<int>> d(n + 1, std::vector<int>(m + 1));
    for (int i = 0; i <= n; ++i) d[i][0] = i;
    for (int j = 0; j <= m; ++j) d[0][j] = j;
    for (int i = 1; i <= n; ++i)
        for (int j = 1; j <= m; ++j) {
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (query[i - 1] != word[j - 1])});
            if (i > 1 && j > 1 && query[i - 1] == word[j - 2] && query[i - 2] == word[j - 1])
                d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
        }
    return *std::min_element(d[n].begin(), d[n].end()) <= 1;
}

int Searching::matching(const QString &query, const QString &name, const QStringList &following)
{
    const QString q = simplify(query), j = simplify(name);
    if (q.isEmpty())
        return 0;
    if (j == q) return 0;
    if (j.startsWith(q)) return 1;
    const QStringList words = j.split(u' ');
    for (const QString &s : words)
        if (s.startsWith(q)) return 2;
    if (q.size() > 1 && j.contains(q)) return 3;
    for (const QString &d : following) {
        const QStringList parts = simplify(d).split(u' ');
        for (const QString &s : parts)
            if (s.startsWith(q)) return 4;
    }
    for (const QString &s : words)
        if (almostBegin(q, s)) return 5;
    return -1;
}
