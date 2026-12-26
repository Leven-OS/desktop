// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "for-look.h"
#include "settings.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QThreadPool>
#include <unistd.h>

using namespace Qt::StringLiterals;

static bool write(const QString &file, const std::function<bool(QSaveFile &)> &contents)
{
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly) || !contents(f))
        return false;
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    return f.commit();
}

ForLook::ForLook(Settings *n, QObject *parent)
    : QObject(parent), m_n(n)
{
    // Must not slow slider dragging or desktop startup
    m_waitTimer.setSingleShot(true);
    m_waitTimer.setInterval(qEnvironmentVariableIsSet("LEVEN_ROOT") ? 300 : 4000);
    connect(&m_waitTimer, &QTimer::timeout, this, &ForLook::save);
    connect(n, &Settings::changed, &m_waitTimer, qOverload<>(&QTimer::start));
    m_waitTimer.start();
}

void ForLook::save()
{
    const QString s = qEnvironmentVariable("LEVEN_ROOT") + QStringLiteral("/var/lib/" PROJECT_ID "/people");
    if (!QFileInfo(s).isWritable())
        return;
    if (m_working) {
        m_waitTimer.start();
        return;
    }
    const QString base = s + u'/' + QString::number(getuid()), wallpaper = m_n->wallpaper().toLocalFile();
    const QFileInfo t(wallpaper);
    // A hash, not a path: other users read the file too
    const QString fingerprint = wallpaper.isEmpty() || !t.isFile() ? QString()
        : QString::fromLatin1(QCryptographicHash::hash((wallpaper + u'|' + QString::number(t.size()) + u'|' + QString::number(t.lastModified().toMSecsSinceEpoch())).toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
    const QJsonObject newer{{u"tint"_s, m_n->palette()}, {u"textFont"_s, m_n->textFont()}, {u"contrast"_s, m_n->contrast()}, {u"reduceMotion"_s, m_n->reduceMotion()}, {u"picture"_s, fingerprint}};
    QFile f(base + u".json"_s);
    const QJsonObject prior = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    if (prior == newer && (fingerprint.isEmpty() || QFile::exists(base + u".jpg"_s)))
        return;
    m_working = true;
    QThreadPool::globalInstance()->start([this, base, wallpaper, newer, fingerprint, same = prior[u"picture"_s].toString() == fingerprint && QFile::exists(base + u".jpg"_s)] {
        bool ok = true;
        if (fingerprint.isEmpty()) {
            QFile::remove(base + u".jpg"_s);
        } else if (!same) {
            QImageReader r(wallpaper);
            r.setAutoTransform(true);
            if (const QSize v = r.size(); v.width() > 2560)
                r.setScaledSize(v.scaled(2560, 100000, Qt::KeepAspectRatio));
            const QImage o = r.read();
            ok = !o.isNull() && write(base + u".jpg"_s, [&o](QSaveFile &goal) { return o.convertToFormat(QImage::Format_RGB32).save(&goal, "JPG", 88); });
        }
        if (ok)
            write(base + u".json"_s, [&newer](QSaveFile &goal) { return goal.write(QJsonDocument(newer).toJson()) > 0; });
        QMetaObject::invokeMethod(this, [this] { m_working = false; });
    });
}
