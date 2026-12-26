// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "office.h"
#include <KService>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

using namespace Qt::StringLiterals;

void Office::prepare()
{
    const QString id = u"org.libreoffice.LibreOffice"_s;
    // Leave the Ubuntu package alone, it has a different name and settings location
    if (!KService::serviceByDesktopName(id))
        return;
    const QString folder = QDir::homePath() + u"/.var/app/"_s + id + u"/config/libreoffice"_s;
    if (QFileInfo::exists(folder))
        return;
    const QString destination = folder + u"/4/user"_s;
    QDir().mkpath(destination);
    QSaveFile f(destination + u"/registrymodifications.xcu"_s);
    // A high version number suppresses the LibreOffice welcome and news
    if (!f.open(QIODevice::WriteOnly) || f.write(R"(<?xml version="1.0" encoding="UTF-8"?>
<oor:items xmlns:oor="http://openoffice.org/2001/registry" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">
<item oor:path="/org.openoffice.Setup/Product"><prop oor:name="ooSetupLastVersion" oor:op="fuse"><value>99.0</value></prop></item>
<item oor:path="/org.openoffice.Office.Common/Misc"><prop oor:name="FirstRun" oor:op="fuse"><value>false</value></prop></item>
<item oor:path="/org.openoffice.Office.Common/Misc"><prop oor:name="ShowTipOfTheDay" oor:op="fuse"><value>false</value></prop></item>
</oor:items>
)") < 0 || !f.commit())
        qWarning("Could not save office suite defaults");
}
