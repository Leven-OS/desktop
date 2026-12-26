// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "welcome.h"
#include "looks.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QThreadPool>

using namespace Qt::StringLiterals;

namespace {
QString contents(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.read(1024 * 1024)) : QString();
}

// Program greetd runs as the login screen
QString launches(const QString &settings)
{
    static const QRegularExpression partition(u"^\\s*\\[default_session\\]\\s*$(.*?)(?=^\\s*\\[|\\z)"_s, QRegularExpression::MultilineOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression command(u"^\\s*command\\s*=\\s*[\"'](.*)[\"']\\s*(?:#.*)?$"_s, QRegularExpression::MultilineOption);
    return command.match(partition.match(settings).captured(1)).captured(1);
}
}

Welcome::Welcome(QObject *parent)
    : QObject(parent), m_root(qEnvironmentVariable("LEVEN_ROOT"))
{
    m_again.setSingleShot(true);
    m_again.setInterval(200);
    connect(&m_again, &QTimer::timeout, this, &Welcome::load);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_again, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_again, qOverload<>(&QTimer::start));
    load();
}

void Welcome::load()
{
    const QString etc = m_root + "/etc"_L1, services = etc + "/systemd/system"_L1, ours = etc + "/"_L1 + QStringLiteral(PROJECT_ID);
    // Files are replaced by rename, so watch folders too
    for (const QString &c : {etc, services, etc + "/greetd"_L1, ours, etc + "/greetd/config.toml"_L1, ours + "/greeter.json"_L1, Looks::folder(m_root)}) {
        if (QFileInfo::exists(c) && !m_watcher.files().contains(c) && !m_watcher.directories().contains(c))
            m_watcher.addPath(c);
    }
    const QString design = QJsonDocument::fromJson(contents(ours + "/greeter.json"_L1).toUtf8()).object()["design"_L1].toString();
    // A broken style is replaced by the centered login, show the same here
    m_design = Looks::look(m_root, design).isEmpty() ? u"centered"_s : design;
    m_custom = Looks::custom(m_root);
    m_canTurnOn = QFileInfo::exists(m_root + "/usr/lib/systemd/system/greetd.service"_L1);

    QString service = QFileInfo(QFile::symLinkTarget(services + "/display-manager.service"_L1)).completeBaseName();
    m_ours = false;
    if (service == "greetd"_L1) {
        const QString command = launches(contents(etc + "/greetd/config.toml"_L1));
        m_ours = command.contains("leven-greeter"_L1);
        const auto parts = QProcess::splitCommand(command);
        service = parts.isEmpty() ? QString() : QFileInfo(parts.constFirst()).fileName();
    }
    static const QHash<QString, QString> names{{u"sddm"_s, u"SDDM"_s}, {u"gdm"_s, u"GNOME"_s}, {u"gdm3"_s, u"GNOME"_s}, {u"lightdm"_s, u"LightDM"_s}, {u"plasmalogin"_s, u"Plasma"_s}};
    m_foreign = m_ours ? QString() : names.value(service, service);
    Q_EMIT changed();
}

void Welcome::choose(const QString &design)
{
    if (design != m_design)
        launch({u"selection"_s, design});
}

void Welcome::add(const QUrl &picture, const QString &label, const QString &arrangement, int darkening)
{
    if (m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    QThreadPool::globalInstance()->start([this, path = picture.toLocalFile(), label, arrangement, darkening] {
        QImageReader r(path);
        r.setAutoTransform(true);
        if (const QSize v = r.size(); v.width() > 3840)
            r.setScaledSize(v.scaled(3840, 100000, Qt::KeepAspectRatio));
        const QImage o = r.read();
        QByteArray jpg;
        QBuffer b(&jpg);
        const bool ok = !o.isNull() && b.open(QIODevice::WriteOnly) && o.convertToFormat(QImage::Format_RGB32).save(&b, "JPG", 90);
        QMetaObject::invokeMethod(this, [=, this] {
            m_working = false;
            if (ok)
                return launch({u"add"_s, label.trimmed().left(60), arrangement, QString::number(darkening)}, jpg);
            m_error = tr("The picture can't be opened. Choose another one.");
            Q_EMIT changed();
        });
    });
}

void Welcome::launch(const QStringList &co, const QByteArray &input)
{
    if (m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    auto *p = new QProcess(this);
    const auto end = [this, p](bool ok) {
        p->deleteLater();
        m_working = false;
        if (!ok)
            m_error = tr("The sign-in screen couldn't be changed. It stays as it was.");
        load();
    };
    connect(p, &QProcess::finished, this, [end](int code, QProcess::ExitStatus how) {
        // 126 = user closed the password dialog, not an error
        end(how == QProcess::NormalExit && (code == 0 || code == 126));
    });
    connect(p, &QProcess::errorOccurred, this, [end](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(false); });
    const QString helper = m_root.isEmpty() ? QStringLiteral(GREETER_HELPER) : qEnvironmentVariable("LEVEN_HELPER");
    m_root.isEmpty() ? p->start(u"pkexec"_s, QStringList{helper} + co) : p->start(helper, co);
    if (!input.isEmpty())
        p->write(input);
    p->closeWriteChannel();
}
