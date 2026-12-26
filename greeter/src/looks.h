// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QVariantMap>

// Login screen looks: a folder with image and description, never code; written by the helper
namespace Looks
{
QString folder(const QString &root);
QVariantMap look(const QString &root, const QString &id);
QVariantList custom(const QString &root);
bool validId(const QString &id);
}
