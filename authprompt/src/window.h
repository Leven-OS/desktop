// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class QQmlEngine;
class QQuickWindow;
class Request;

// Shows the request above everything, only this window gets the keyboard
QQuickWindow *revealRequest(QQmlEngine &machine, Request &request);
