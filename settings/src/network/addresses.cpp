// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "addresses.h"
#include <QRegularExpression>
#include <bit>
#include <optional>

using namespace Qt::StringLiterals;

static std::optional<quint32> number(const QString &text)
{
    const auto parts = text.split(u'.');
    if (parts.size() != 4)
        return {};
    quint32 v = 0;
    for (const auto &c : parts) {
        bool ok = false;
        const uint n = c.toUInt(&ok);
        // A leading zero could be read as octal
        if (!ok || n > 255 || QString::number(n) != c)
            return {};
        v = v << 8 | n;
    }
    return v;
}

static quint32 bits(int len) { return len <= 0 ? 0 : ~quint32(0) << (32 - len); }

bool Addresses::isValid4(const QString &text) { return number(text).has_value(); }

int Addresses::maskLength(const QString &text)
{
    if (const auto m = number(text)) {
        const int len = std::popcount(*m);
        return *m == bits(len) ? len : -1;
    }
    const QString c = text.startsWith(u'/') ? text.mid(1) : text;
    bool ok = false;
    const int n = c.toInt(&ok);
    return ok && n >= 0 && n <= 32 && QString::number(n) == c ? n : -1;
}

QString Addresses::mask(int len)
{
    const quint32 m = bits(len);
    return u"%1.%2.%3.%4"_s.arg(m >> 24).arg(m >> 16 & 255).arg(m >> 8 & 255).arg(m & 255);
}

bool Addresses::inSameNetwork(const QString &a, const QString &b, int len)
{
    const auto x = number(a), y = number(b);
    return x && y && (*x & bits(len)) == (*y & bits(len));
}

bool Addresses::usable(const QString &address, int len)
{
    const auto a = number(address);
    // /31 and /32 networks have no special addresses
    if (!a || *a == 0 || len > 30)
        return a && *a != 0;
    const quint32 remainder = *a & ~bits(len);
    return remainder != 0 && remainder != ~bits(len);
}

QStringList Addresses::list(const QString &text)
{
    static const QRegularExpression separator(u"[,;\\s]+"_s);
    return text.split(separator, Qt::SkipEmptyParts);
}
