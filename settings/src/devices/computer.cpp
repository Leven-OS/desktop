// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "computer.h"
#include "beside.h"
#include <QDir>
#include <QFile>
#include <QCoreApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>
#include <cmath>

using namespace Qt::StringLiterals;

static const Bus::Goal Hostname1{u"org.freedesktop.hostname1"_s, u"/org/freedesktop/hostname1"_s, u"org.freedesktop.hostname1"_s};

static QString read(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

Computer::Computer(QObject *parent) : QObject(parent)
{
    Bus::watch(this, Hostname1.service, [this](bool isHere) { if (isHere) load(); });
    QDBusConnection::systemBus().connect(Hostname1.service, Hostname1.path, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(load()));
    restore();
}

void Computer::restore()
{
    // A disconnected network drive would freeze the window, so run off the main thread
    beside(this, detect, [this](const Detected &z) {
        m_detected = z;
        build();
    });
}

void Computer::load()
{
    Bus::read(this, Hostname1, [this](const QVariantMap &v, bool success) {
        m_isRunning = success;
        m_hostnameInfo = v;
        m_networkHostname = v[u"StaticHostname"_s].toString();
        if (m_networkHostname.isEmpty())
            m_networkHostname = QSysInfo::machineHostName();
        m_name = v[u"PrettyHostname"_s].toString();
        if (m_name.isEmpty())
            m_name = m_networkHostname;
        build();
    });
}

QStringList Computer::graphicsCards()
{
    // Translates vendor and model ids to names via pci.ids
    QStringList tabs;
    const QDir drm(u"/sys/class/drm"_s);
    static const QRegularExpression card(u"^card\\d+$"_s);
    for (const auto &k : drm.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString z = drm.filePath(k) + u"/device/"_s;
        const QString vendor = read(z + u"vendor"_s).mid(2), model = read(z + u"device"_s).mid(2);
        if (card.match(k).hasMatch() && !vendor.isEmpty())
            tabs << vendor + u':' + model;
    }
    QStringList names;
    QFile f(u"/usr/share/misc/pci.ids"_s);
    if (tabs.isEmpty() || !f.open(QIODevice::ReadOnly))
        return names;
    QString vendor, vendorName;
    while (!f.atEnd()) {
        const QString r = QString::fromUtf8(f.readLine());
        if (r.startsWith(u'C')) // Only device classes follow
            break;
        if (!r.startsWith(u'\t') && !r.startsWith(u'#')) {
            vendor = r.left(4);
            vendorName = r.mid(4).trimmed();
        } else if (r.startsWith(u'\t') && !r.startsWith("\t\t"_L1) && tabs.contains(vendor + u':' + r.mid(1, 4))) {
            // "AD104 [GeForce RTX 4070]" -> only the bracketed part
            const QString whole = r.mid(5).trimmed();
            static const QRegularExpression bracket(u"\\[([^\\]]+)\\]"_s);
            const auto tradeName = bracket.match(whole), marker = bracket.match(vendorName);
            QString company = marker.hasMatch() ? marker.captured(1).section(u'/', 0, 0) : vendorName.section(u' ', 0, 0);
            names << company + u' ' + (tradeName.hasMatch() ? tradeName.captured(1) : whole);
        }
    }
    return names;
}

Computer::Detected Computer::detect()
{
    Detected z;
    static const QRegularExpression processor(u"model name\\s*:\\s*(.+)"_s), memory(u"MemTotal:\\s*(\\d+)"_s), markers(u"\\((R|TM)\\)|\\s+(CPU|Processor)\\b|\\s@.*$|\\s+\\d+-Core\\b"_s);
    z.processor = processor.match(read(u"/proc/cpuinfo"_s)).captured(1).remove(markers).simplified();
    if (z.processor.isEmpty())
        z.processor = QSysInfo::currentCpuArchitecture();
    z.cores = QThread::idealThreadCount();
    z.memory = memory.match(read(u"/proc/meminfo"_s)).captured(1).toULongLong() * 1024;
    z.graphicsList = graphicsCards();
    z.system = QSysInfo::prettyProductName();
    const QLocale l = QLocale::system();
    QSet<QByteArray> seen;
    for (const auto &d : QStorageInfo::mountedVolumes()) {
        if (!d.isValid() || !d.isReady() || !d.device().startsWith("/dev/") || d.device().startsWith("/dev/loop") || seen.contains(d.device())
            || d.rootPath().startsWith("/boot"_L1) || d.rootPath().startsWith("/snap"_L1) || d.bytesTotal() < 1'000'000'000)
            continue;
        seen << d.device();
        const bool main = d.isRoot() || d.rootPath() == "/"_L1;
        z.drives << QVariantMap{{u"main"_s, main}, {u"label"_s, d.name().isEmpty() ? QDir(d.rootPath()).dirName() : d.name()}, {u"spot"_s, d.rootPath()},
                               {u"total"_s, l.formattedDataSize(d.bytesTotal(), 0, QLocale::DataSizeSIFormat)}, {u"is_vacant"_s, l.formattedDataSize(d.bytesAvailable(), 0, QLocale::DataSizeSIFormat)},
                               {u"ratio"_s, 1 - double(d.bytesAvailable()) / d.bytesTotal()}};
    }
    std::stable_partition(z.drives.begin(), z.drives.end(), [](const QVariant &d) { return d.toMap()[u"main"_s].toBool(); });
    return z;
}

void Computer::build()
{
    const auto line = [](const QString &label, const QString &value) { return QVariantMap{{u"label"_s, label}, {u"value"_s, value}}; };
    const auto h = [this](const QString &j) { return m_hostnameInfo[j].toString(); };
    m_hardwareParts.clear();
    m_version.clear();
    if (const QString model = (h(u"HardwareVendor"_s) + u' ' + h(u"HardwareModel"_s)).trimmed(); !model.isEmpty())
        m_hardwareParts << line(tr("Model"), model);
    if (!m_detected.processor.isEmpty()) {
        m_hardwareParts << line(tr("Processor"), tr("%1, %n thread(s)", nullptr, m_detected.cores).arg(m_detected.processor));
        // Graphics and firmware reserve some memory: 15.5 GB means 16
        const double gib = double(m_detected.memory) / (1 << 30);
        m_hardwareParts << line(tr("Memory"), tr("%1 GB").arg(gib > 4 ? std::ceil(gib / 2) * 2 : std::ceil(gib)));
    }
    for (const auto &g : std::as_const(m_detected.graphicsList))
        m_hardwareParts << line(tr("Graphics"), g);
    m_version << line(tr("System"), h(u"OperatingSystemPrettyName"_s).isEmpty() ? m_detected.system : h(u"OperatingSystemPrettyName"_s))
            << line(tr("Desktop"), QCoreApplication::applicationVersion()) << line(tr("Kernel"), u"Linux "_s + QSysInfo::kernelVersion())
            << line(tr("Qt"), QString::fromLatin1(qVersion()));
    m_drives = m_detected.drives;
    Q_EMIT changed();
}

QString Computer::forNetwork(const QString &name)
{
    QString s;
    for (const QChar z : name.normalized(QString::NormalizationForm_D).toLower()) {
        if ((z >= u'a' && z <= u'z') || (z >= u'0' && z <= u'9'))
            s += z;
        else if (!z.isMark() && !s.isEmpty() && !s.endsWith(u'-') && z != u'\'' && z != u'’')
            s += u'-';
    }
    s.truncate(63);
    while (s.endsWith(u'-'))
        s.chop(1);
    return s;
}

void Computer::rename(const QString &name)
{
    const QString j = name.trimmed(), network = forNetwork(j), original = m_hostnameInfo[u"PrettyHostname"_s].toString();
    if (network.isEmpty() || (j == m_name && network == m_networkHostname))
        return;
    m_error.clear();
    const auto unavailable = [this](const QDBusMessage &o) {
        m_error = tr("The computer couldn't be renamed.") + u' ' + Bus::proc(o);
        load();
    };
    // true = may ask for the admin password
    Bus::call(this, Hostname1, u"SetPrettyHostname"_s, {j, true}, [=, this](const QDBusMessage &o) {
        if (Bus::failed(o))
            return unavailable(o);
        Bus::call(this, Hostname1, u"SetStaticHostname"_s, {network, true}, [=, this](const QDBusMessage &o) {
            if (!Bus::failed(o))
                return load();
            Bus::call(this, Hostname1, u"SetPrettyHostname"_s, {original, true}, [=](const QDBusMessage &) { unavailable(o); });
        });
    });
}
