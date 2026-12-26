// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QVariantMap>

// Parses lpstat output, formats from CUPS 2.4 systemv/lpstat.c; run it in English
namespace Printing
{
// From "lpstat -l -e" and "-l -p": id, label, spot, status (waiting, isPrinting, isStalled), problem
QVariantList printers(const QString &found, const QString &statuses);
// From "lpstat -d", empty = none
QString defaults(const QString &listing);
// From "lpstat -o": id, printer, number, who, extent
QVariantList queue(const QString &listing);
}
