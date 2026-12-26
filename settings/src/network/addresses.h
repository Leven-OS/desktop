// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QStringList>

// IPv4 address arithmetic, separate for tests
namespace Addresses
{
// Strictly four numbers 0-255 without leading zeros
bool isValid4(const QString &text);
// "255.255.255.0", "24" or "/24" to prefix length, invalid = -1
int maskLength(const QString &text);
QString mask(int len);
bool inSameNetwork(const QString &a, const QString &b, int len);
// Network and broadcast addresses cannot belong to a device
bool usable(const QString &address, int len);
QStringList list(const QString &text);
}
