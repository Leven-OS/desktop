// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "alarm.h"
#include "computer.h"
#include "property-value.h"
#include "design.h"
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QtQml/qqmlextensionplugin.h>

using namespace Qt::StringLiterals;
Q_IMPORT_QML_PLUGIN(DesignPlugin)

// Our look inside KDE's locker; if it fails to load, the built-in screen shows
class LockscreenPlugin : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType(QUrl(u"qrc:/HeldLock/qml/HeldLock.qml"_s), uri, 1, 0, "HeldLock");
        qmlRegisterType<Computer>(uri, 1, 0, "Computer");
        qmlRegisterType<Alarm>(uri, 1, 0, "Alarm");
        qmlRegisterType<PropertyValue>(uri, 1, 0, "PropertyValue");
    }
    void initializeEngine(QQmlEngine *, const char *) override
    {
        // No addImportPath here, Qt would kill the loading thread and crash; set up once
        static const auto *settings = Design::prepare(*qGuiApp, "lockscreen");
        Q_UNUSED(settings)
    }
};
#include "lockscreen.moc"
