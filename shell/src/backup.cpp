// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "backup.h"
#include "drives.h"
#include <KIO/CommandLauncherJob>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>
#include <algorithm>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString Iface = QStringLiteral(PROJECT_ID ".Backups");
static const Bus::Goal Notification{u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s};
static constexpr int DaysWithoutBackup = 14;

static QString file(QStandardPaths::StandardLocation kde, const QString &name)
{
    const QString s = QStandardPaths::writableLocation(kde) + u"/"_s + QStringLiteral(PROJECT_ID);
    QDir().mkpath(s);
    return s + u"/"_s + name;
}
static QString optionsFile() { return file(QStandardPaths::GenericConfigLocation, u"backup.json"_s); }
static QString statusFolder() { return file(QStandardPaths::GenericStateLocation, u"backup"_s); }
static QJsonObject cti(const QString &kde)
{
    QFile f(kde);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}
static bool writeOut(const QString &kde, const QJsonObject &co)
{
    QSaveFile f(kde);
    return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(co).toJson()) > 0 && f.commit();
}
static QDateTime time(const QJsonValue &v) { return QDateTime::fromString(v.toString(), Qt::ISODate); }

Backups::Backups(Drives *drives, QObject *parent) : QObject(parent), m_drives(drives)
{
    QDir().mkpath(statusFolder());
    m_options = cti(optionsFile());
    m_status = cti(statusFolder() + u"/status.json"_s);
    supplementFolders();
    m_report.setSingleShot(true);
    m_report.setInterval(100);
    connect(&m_report, &QTimer::timeout, this, [this] {
        auto z = QDBusMessage::createSignal(u"/Backups"_s, Iface, u"changed"_s);
        z << status();
        QDBusConnection::sessionBus().send(z);
    });
    connect(m_drives, &Drives::changed, this, &Backups::drivesChanged);
    connect(&m_tick, &QTimer::timeout, this, [this] { schedule(false); });
    m_tick.start(std::chrono::minutes(10));
    auto s = QDBusConnection::sessionBus();
    s.registerObject(u"/Backups"_s, Iface, this, QDBusConnection::ExportScriptableSlots);
    s.connect(Notification.service, Notification.path, Notification.iface, u"ActionInvoked"_s, this, SLOT(action(uint,QString)));
}

// --- When

bool Backups::isTime(const QDateTime &isComplete, const QDateTime &attempt, const QDateTime &ted, bool pluggedIn)
{
    const auto older = [&](const QDateTime &t, qint64 hours) { return !t.isValid() || t > ted || t.secsTo(ted) >= hours * 3600; };
    return pluggedIn ? older(isComplete, 1) : older(isComplete, 24) && older(attempt, 6);
}

QVariantMap Backups::disk() const
{
    if (is_on())
        for (const auto &d : m_drives->list())
            if (d.toMap()[u"uuid"_s].toString() == m_options["uuid"_L1].toString())
                return d.toMap();
    return {};
}

// Each disk has its own backup number that names the file list on the computer
QString Backups::number() const { return m_options["numbersShown"_L1].toObject()[m_options["uuid"_L1].toString()].toString(); }

void Backups::drivesChanged()
{
    const bool je = !disk().isEmpty();
    if (!je)
        m_idleTime = false;
    if (je && !m_hadSelection)
        QTimer::singleShot(2000, this, [this] { schedule(true); });
    m_hadSelection = je;
    report();
}

void Backups::schedule(bool pluggedIn)
{
    const auto ted = QDateTime::currentDateTime();
    if (!is_on() || !m_work.isEmpty())
        return;
    if (m_idleTime || disk().isEmpty() || !isTime(time(m_status["isComplete"_L1]), time(m_status["attempt"_L1]), ted, pluggedIn))
        return remind();
    // Do not spend the last battery percent on a backup
    Bus::read(this, {u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower/devices/DisplayDevice"_s, u"org.freedesktop.UPower.Device"_s}, [this](const QVariantMap &v, bool) {
        if (v[u"State"_s].toUInt() == 2 && v[u"Percentage"_s].toDouble() < 20)
            return;
        backUp(false);
    });
}

void Backups::remind()
{
    const auto ted = QDateTime::currentDateTime();
    const auto longAgo = [&](const QString &k) { const auto t = time(m_status[k]); return !t.isValid() || t.daysTo(ted) >= DaysWithoutBackup; };
    if (!longAgo(u"od"_s) || !longAgo(u"isComplete"_s) || !longAgo(u"reminded"_s))
        return;
    m_status["reminded"_L1] = ted.toString(Qt::ISODate);
    notify(u"longAgo"_s, tr("Your files haven't been backed up for a long time"), tr("Plug in the drive %1, the rest happens by itself.").arg(m_options["label"_L1].toString()), true);
    save();
}

// --- Jobs

void Backups::doWork(const QString &work, const QString &volume, const std::function<QStringList(const QString &)> &arguments, const Done &done)
{
    if (!m_work.isEmpty())
        return;
    m_work = work;
    m_progress = {};
    m_error.clear();
    m_interrupted = false;
    report();
    const auto end = [this, done](const QJsonObject &v) {
        m_work.clear();
        m_path.clear();
        done(v);
        report();
    };
    const auto launch = [=, this](const QByteArray &path) {
        if (path.isEmpty() && !volume.isEmpty())
            return end({{"end"_L1, u"DiskGone"_s}});
        m_path = QFile::decodeName(path);
        auto *p = m_process = new QProcess(this);
        // Low CPU and IO priority
        p->setChildProcessModifier([] { setpriority(PRIO_PROCESS, 0, 15); syscall(SYS_ioprio_set, 1, 0, (2 << 13) | 7); });
        auto result = std::make_shared<QJsonObject>(QJsonObject{{"end"_L1, u"Disk"_s}});
        const auto read = [this, p, result] {
            while (p->canReadLine()) {
                const auto o = QJsonDocument::fromJson(p->readLine()).object();
                if (o.contains("result"_L1))
                    *result = o["result"_L1].toObject();
                else if (o.contains("progress"_L1)) {
                    m_progress = o["progress"_L1].toArray();
                    report();
                }
            }
        };
        connect(p, &QProcess::readyReadStandardOutput, this, read);
        const auto cleanup = [=, this] {
            if (m_process != p)
                return;
            m_process = nullptr;
            read();
            p->deleteLater();
            end(*result);
        };
        connect(p, &QProcess::finished, this, cleanup);
        connect(p, &QProcess::errorOccurred, this, [cleanup](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) cleanup(); });
        p->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        p->start(u"leven-backup"_s, arguments(m_path));
    };
    volume.isEmpty() ? launch({}) : m_drives->attach(volume, launch);
}

void Backups::stopPlayback()
{
    if (m_process)
        m_process->closeWriteChannel();
}

void Backups::turn_on(const QString &volume)
{
    QVariantMap d;
    for (const auto &s : m_drives->list())
        if (s.toMap()[u"id"_s].toString() == volume)
            d = s.toMap();
    const QString uuid = d[u"uuid"_s].toString();
    // FAT32 cannot hold files over 4 GB
    if (uuid.isEmpty() || d[u"typ"_s].toString() == "vfat"_L1)
        return;
    auto numbersShown = m_options["numbersShown"_L1].toObject();
    if (!numbersShown.contains(uuid))
        numbersShown[uuid] = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString number = numbersShown[uuid].toString();
    doWork(u"establishing"_s, volume, [=](const QString &path) { return QStringList{u"establish"_s, path, QSysInfo::machineHostName(), number}; }, [=, this](const QJsonObject &v) {
        if (m_error = v["end"_L1].toString(); !m_error.isEmpty())
            return;
        m_options["numbersShown"_L1] = numbersShown;
        m_options["uuid"_L1] = uuid;
        m_options["label"_L1] = d[u"label"_s].toString();
        m_status = {{"od"_L1, QDateTime::currentDateTime().toString(Qt::ISODate)}};
        m_hadSelection = true;
        save();
        QTimer::singleShot(0, this, [this] { backUp(false); });
    });
}

void Backups::turnOff()
{
    stopPlayback();
    m_options.remove("uuid"_L1);
    m_options.remove("label"_L1);
    m_status = {};
    save();
}

void Backups::backUp(bool erasedOnPurpose)
{
    const auto d = disk();
    if (d.isEmpty())
        return;
    m_idleTime = false;
    doWork(u"backup"_s, d[u"id"_s].toString(), [=, this](const QString &path) {
        QStringList a{u"run"_s, path, number(), statusFolder(), QDateTime::currentDateTime().toString(u"yyyy-MM-dd HH.mm.ss"_s), erasedOnPurpose ? u"1"_s : u"0"_s, QString::number(m_status["roundNumber"_L1].toInt())};
        const auto folders = m_options["folders"_L1].toArray();
        for (const auto &s : folders)
            if (s["isOn"_L1].toBool())
                a << s["label"_L1].toString() << s["path"_L1].toString();
        return a;
    }, [this](const QJsonObject &v) { afterBackup(v); });
}

void Backups::afterBackup(const QJsonObject &v)
{
    if (!is_on())
        return;
    const QString ted = QDateTime::currentDateTime().toString(Qt::ISODate), end = v["end"_L1].toString(), label = m_options["label"_L1].toString();
    m_status["attempt"_L1] = ted;
    m_status["result"_L1] = v;
    if (end.isEmpty())
        m_status["roundNumber"_L1] = m_status["roundNumber"_L1].toInt() + 1;
    const bool first = !m_status.contains("isComplete"_L1);
    if (v["isFull"_L1].toBool()) {
        m_status["isComplete"_L1] = ted;
        m_status.remove("reported"_L1);
        if (first)
            notify({}, tr("Your files are backed up"), tr("From now on it happens by itself whenever %1 is plugged in.").arg(label), false);
    } else if (end == "Spot"_L1) {
        notify(u"spot"_s, tr("The backup drive is full"), tr("About %1 more is needed on %2. Nothing on the drive was deleted.").arg(QLocale().formattedDataSize(qint64(v["remaining"_L1].toDouble()), 1, QLocale::DataSizeSIFormat), label), true);
    } else if (end == "ReadOnly"_L1) {
        notify(u"reading"_s, tr("Files can't be saved to %1").arg(label), tr("The drive is open for reading only. If you use it with Windows, plug it in there and remove it safely."), true);
    } else if (end == "DiskGone"_L1 && !m_interrupted) {
        notify(u"gone"_s, tr("The backup isn't finished"), tr("The drive %1 got disconnected. Plug it in again and the backup will continue.").arg(label), true);
    } else if (const auto waiting = v["waiting"_L1].toArray(); !waiting.isEmpty()) {
        notify(u"waiting"_s, tr("Did you delete a lot of files?"), tr("Many files disappeared from the folder %1. They stay in the backup until you say it was on purpose.").arg(waiting[0][0].toString()), true);
    }
    save();
}

void Backups::find(const QString &volume)
{
    m_found = {};
    m_recovery = {};
    doWork(u"searching"_s, volume, [](const QString &path) { return QStringList{u"listing"_s, path}; }, [this](const QJsonObject &v) {
        m_error = v["end"_L1].toString();
        m_found = v["backup"_L1].toArray();
        if (m_error.isEmpty() && m_found.isEmpty())
            m_error = u"NoBackup"_s;
    });
}

void Backups::restore(const QString &backup, const QStringList &folders)
{
    QStringList a{u"restore"_s, backup};
    const QString volume = volumeWith(backup);
    const auto ours = m_options["folders"_L1].toArray();
    for (const auto &z : std::as_const(m_found)) {
        const auto its = z["folders"_L1].toArray();
        for (const auto &s : z["path"_L1].toString() == backup ? its : QJsonArray())
            if (const QString label = s[1].toString(); folders.contains(s[0].toString())) {
                // A backup from another language has the calendar folder under another name
                QString destination = label == u"Calendar"_s || label == u"Kalendář"_s ? calendarFolder() : QDir::homePath() + u'/' + label;
                for (const auto &n : ours)
                    if (n["label"_L1].toString() == label)
                        destination = n["path"_L1].toString();
                a << s[0].toString() << destination;
            }
    }
    if (volume.isEmpty() || a.size() < 4)
        return;
    doWork(u"recovery"_s, volume, [a](const QString &) { return a; }, [this](const QJsonObject &v) { m_recovery = v; });
}

QString Backups::volumeWith(const QString &path) const
{
    const auto everything = m_drives->list();
    for (const auto &d : everything)
        if (const auto c = QFile::decodeName(d.toMap()[u"path"_s].toByteArray()); !c.isEmpty() && (path + u'/').startsWith(c + u'/'))
            return d.toMap()[u"id"_s].toString();
    return {};
}

// --- From the old computer

QString Backups::oldFolder() { return QDir::homePath() + u'/' + tr("From the old computer"); }

void Backups::browse(const QString &folder)
{
    m_overview = m_takeover = {};
    using P = QStandardPaths;
    QStringList a{u"browse"_s, folder};
    for (auto kde : {P::DocumentsLocation, P::PicturesLocation, P::MusicLocation, P::MoviesLocation, P::DownloadLocation, P::DesktopLocation}) {
        // An unset folder would mean the whole home
        const QString c = QDir::cleanPath(P::writableLocation(kde));
        a << (c == QDir::homePath() ? oldFolder() : c);
    }
    a << oldFolder();
    doWork(u"browsing"_s, volumeWith(folder), [a](const QString &) { return a; }, [this, folder](const QJsonObject &v) {
        m_error = v["end"_L1].toString();
        if (m_error.isEmpty() && v["pieces"_L1].toArray().isEmpty())
            m_error = u"NothingThere"_s;
        if (m_error.isEmpty()) {
            m_overview = v;
            // Show only the path below the user's folder
            auto pieces = v["pieces"_L1].toArray();
            for (auto &&k : pieces) {
                auto o = k.toObject();
                o["homeTarget"_L1] = QDir::home().relativeFilePath(o["destination"_L1].toString());
                k = o;
            }
            m_overview["pieces"_L1] = pieces;
            m_overview["folder"_L1] = folder;
        }
    });
}

void Backups::take_over(const QStringList &origin)
{
    QStringList a{u"take_over"_s, statusFolder() + u"/imported"_s};
    const auto pieces = m_overview["pieces"_L1].toArray();
    for (const auto &k : pieces)
        if (origin.contains(k["origin"_L1].toString()))
            a << k["origin"_L1].toString() << k["destination"_L1].toString();
    if (a.size() < 4)
        return;
    m_takeover = {};
    doWork(u"takeover"_s, volumeWith(m_overview["folder"_L1].toString()), [a](const QString &) { return a; }, [this](const QJsonObject &v) { afterTakeover(v); });
}

// The full list of not transferred goes to a file, the page shows only the start
void Backups::afterTakeover(QJsonObject v)
{
    const auto faults = v["faults"_L1].toArray();
    const QString list = oldFolder() + u'/' + tr("What was not copied") + u".txt"_s;
    if (faults.isEmpty()) {
        QFile::remove(list);
    } else {
        const auto proc = [](const QString &d) {
            return d == "Access"_L1 ? tr("can't be read") : d == "Zeros"_L1 ? tr("is empty inside, the content is probably only in OneDrive") : d == "LinkItem"_L1 ? tr("is only a link to another place")
                : d == "LongTitle"_L1 ? tr("was copied under a shorter name") : d == "BrokenOne"_L1 ? tr("can't be copied without errors, the drive may be damaged") : tr("couldn't be copied");
        };
        QString t;
        for (const auto &z : faults)
            t += z["path"_L1].toString() + u": "_s + proc(z["reason"_L1].toString()) + u'\n';
        QDir().mkpath(oldFolder());
        QSaveFile f(list);
        if (f.open(QIODevice::WriteOnly) && f.write(t.toUtf8()) > 0 && f.commit())
            v["list"_L1] = list;
    }
    // Defects that mean a missing file, a shortened name is not one
    v["missing"_L1] = int(std::count_if(faults.begin(), faults.end(), [](const auto &z) { return z["reason"_L1].toString() != "LongTitle"_L1; }));
    v.remove("faults"_L1);
    m_takeover = v;
    m_overview = {};
}

QString Backups::release(const QString &path)
{
    if (QFile::decodeName(disk()[u"path"_s].toByteArray()) == path)
        m_idleTime = true;
    if (m_work.isEmpty() || m_path != path) {
        const bool incomplete = std::exchange(m_interrupted, false) && !m_status["result"_L1]["isFull"_L1].toBool();
        return incomplete ? u"incomplete"_s : QString();
    }
    m_interrupted = true;
    stopPlayback();
    return u"is_running"_s;
}

// --- Folders

void Backups::supplementFolders()
{
    auto s = m_options["folders"_L1].toArray();
    const auto known = [&](const QString &key, const QString &co) { return std::any_of(s.cbegin(), s.cend(), [&](const auto &v) { return v[key].toString() == co; }); };
    using P = QStandardPaths;
    for (auto kde : {P::DocumentsLocation, P::PicturesLocation, P::DesktopLocation, P::MusicLocation, P::MoviesLocation, P::DownloadLocation}) {
        const QString path = QDir::cleanPath(P::writableLocation(kde));
        // Without configured folders the system returns the whole home
        if (path.isEmpty() || path == QDir::homePath() || known(u"path"_s, path) || known(u"label"_s, QFileInfo(path).fileName()))
            continue;
        s << QJsonObject{{"path"_L1, path}, {"label"_L1, QFileInfo(path).fileName()}, {"isOn"_L1, true}, {"added"_L1, false}};
    }
    // Events live only here, so the calendar is always backed up
    if (const QString path = calendarFolder(); !known(u"path"_s, path)) {
        QString label = tr("Calendar");
        for (int i = 2; known(u"label"_s, label); ++i)
            label = u"%1 (%2)"_s.arg(tr("Calendar")).arg(i);
        s << QJsonObject{{"path"_L1, path}, {"label"_L1, label}, {"isOn"_L1, true}, {"added"_L1, false}, {"mandatory"_L1, true}};
    }
    m_options["folders"_L1] = s;
}

QString Backups::calendarFolder() { return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/" PROJECT_ID "/calendar"_s); }

void Backups::setFolder(const QString &path, bool yes)
{
    auto s = m_options["folders"_L1].toArray();
    for (auto &&v : s)
        if (v["path"_L1].toString() == path && !v["mandatory"_L1].toBool()) {
            auto o = v.toObject();
            o["isOn"_L1] = yes;
            v = o;
        }
    m_options["folders"_L1] = s;
    save();
}

void Backups::addFolder(const QString &freshOne)
{
    const QString path = QDir::cleanPath(freshOne);
    auto s = m_options["folders"_L1].toArray();
    QStringList titles;
    for (const auto &v : std::as_const(s)) {
        const QString c = v["path"_L1].toString();
        titles << v["label"_L1].toString();
        if (c == path || c.startsWith(path + u'/') || path.startsWith(c + u'/') || path == "/"_L1) {
            m_error = u"OverlayLayer"_s;
            return report();
        }
    }
    // The name in the backup is unique and never changes
    const QString base = QFileInfo(path).fileName();
    QString label = base;
    for (int i = 2; titles.contains(label, Qt::CaseInsensitive); ++i)
        label = u"%1 (%2)"_s.arg(base).arg(i);
    s << QJsonObject{{"path"_L1, path}, {"label"_L1, label}, {"isOn"_L1, true}, {"added"_L1, true}};
    m_options["folders"_L1] = s;
    save();
}

void Backups::removeFolder(const QString &path)
{
    auto s = m_options["folders"_L1].toArray();
    for (int i = s.size() - 1; i >= 0; --i)
        if (s[i]["path"_L1].toString() == path && s[i]["added"_L1].toBool())
            s.removeAt(i);
    m_options["folders"_L1] = s;
    save();
}

// --- What is shown

QString Backups::status() const
{
    QJsonArray drives;
    const auto everything = m_drives->list();
    for (const auto &d : everything) {
        const auto m = d.toMap();
        drives << QJsonObject{{"id"_L1, m[u"id"_s].toString()}, {"label"_L1, m[u"label"_s].toString()}, {"fat"_L1, m[u"typ"_s].toString() == "vfat"_L1}, {"uuid"_L1, m[u"uuid"_s].toString()}, {"extent"_L1, m[u"extent"_s].toDouble()}};
    }
    const auto d = disk();
    QJsonObject o{{"drives"_L1, drives}, {"is_on"_L1, is_on()}, {"label"_L1, m_options["label"_L1]}, {"volume"_L1, d[u"id"_s].toString()}, {"work"_L1, m_work}, {"progress"_L1, m_progress}, {"error"_L1, m_error},
                  {"folders"_L1, m_options["folders"_L1]}, {"isComplete"_L1, m_status["isComplete"_L1]}, {"attempt"_L1, m_status["attempt"_L1]}, {"result"_L1, m_status["result"_L1]}, {"found"_L1, m_found}, {"recovery"_L1, m_recovery}, {"overview"_L1, m_overview}, {"takeover"_L1, m_takeover}};
    if (const QString z = m_status["result"_L1]["path"_L1].toString(); !z.isEmpty() && !d[u"path"_s].toByteArray().isEmpty() && QFile::exists(z))
        o["backupLocation"_L1] = z;
    const auto isComplete = time(m_status["isComplete"_L1]);
    o["former"_L1] = isComplete.isValid() && isComplete.daysTo(QDateTime::currentDateTime()) >= DaysWithoutBackup;
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void Backups::closeError()
{
    m_error.clear();
    m_recovery = m_overview = m_takeover = {};
    report();
}

void Backups::report()
{
    if (!m_report.isActive())
        m_report.start();
}

void Backups::save()
{
    if (!writeOut(optionsFile(), m_options) || !writeOut(statusFolder() + u"/status.json"_s, m_status))
        m_error = u"SaveDialog"_s;
    report();
}

// The same problem only once until fixed; without kind every time
void Backups::notify(const QString &kind, const QString &text, const QString &body, bool persistent)
{
    if (!kind.isEmpty() && m_status["reported"_L1].toString() == kind)
        return;
    if (!kind.isEmpty() && kind != "longAgo"_L1)
        m_status["reported"_L1] = kind;
    Bus::call(this, Notification, u"Notify"_s, {tr("Backups"), m_notification, u"drive-harddisk"_s, text, body, QStringList{u"default"_s, tr("Show"), u"reveal"_s, tr("Show")},
        QVariantMap{{u"desktop-entry"_s, QStringLiteral(PROJECT_ID ".settings")}, {u"transient"_s, !persistent}}, -1}, [this](const QDBusMessage &o) {
        if (!Bus::failed(o))
            m_notification = o.arguments().value(0).toUInt();
    }, QDBusConnection::sessionBus());
}

void Backups::action(uint notification, const QString &)
{
    if (notification != m_notification || !notification)
        return;
    auto *job = new KIO::CommandLauncherJob(u"leven-settings"_s, {u"backup"_s});
    job->setDesktopName(QStringLiteral(PROJECT_ID ".settings"));
    job->start();
}
