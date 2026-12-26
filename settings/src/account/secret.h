// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>

// Password is sent to the service already hashed; slow by design, call off the main thread
namespace Secret
{
// Empty = failed
QByteArray encrypt(QByteArray secret);
}
