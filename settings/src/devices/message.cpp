// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "message.h"
#include "beside.h"
#include <KIO/OpenFileManagerWindowJob>
#include <KUser>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>
#include <algorithm>

using namespace Qt::StringLiterals;

static constexpr int MaxProblems = 12, MaxCharacters = 300;

QString Message::sanitize(QString z, const Who &who)
{
    using R = QRegularExpression;
    static const R mac(u"\\b[0-9a-f]{2}([:-][0-9a-f]{2}){5}\\b"_s, R::CaseInsensitiveOption), mail(u"[\\w.+-]+@[\\w-]+\\.[\\w.-]+"_s, R::UseUnicodePropertiesOption),
        ip4(u"\\b\\d{1,3}(\\.\\d{1,3}){3}\\b"_s), ip6(u"(?<![\\w:])(?=[0-9a-f:]*[0-9a-f])(?:[0-9a-f]{0,4}:){3,7}[0-9a-f]{0,4}(?![\\w:])"_s, R::CaseInsensitiveOption),
        network(u"\\bSSID([ =:]+)('[^']*'|\"[^\"]*\"|\\S+)"_s, R::CaseInsensitiveOption), query(u"(https?://[^/\\s?#\"']+)[^\\s\"']*"_s);
    // File names reveal more than the user's name; quoted text is removed whole
    if (who.home_place.size() > 1) {
        const QString d = R::escape(who.home_place);
        z.replace(R(u"(['\"])(file://)?"_s + d + u"/[^'\"]*\\1"_s), u"\\1~/…\\1"_s);
        z.replace(R(u"(file://)?"_s + d + u"(/[^\\s'\":,;)]*)?(?![\\w])"_s, R::UseUnicodePropertiesOption), u"~/…"_s);
    }
    z.replace(query, u"\\1/…"_s);
    z.replace(mail, u"<e-mail>"_s);
    z.replace(network, u"SSID <network>"_s);
    z.replace(mac, u"<address>"_s).replace(ip4, u"<address>"_s).replace(ip6, u"<address>"_s);
    const auto word = [&](const QString &co, const QString &instead) {
        if (co.size() > 1)
            z.replace(R(u"(?<!\\w)"_s + R::escape(co) + u"(?!\\w)"_s, R::UseUnicodePropertiesOption | R::CaseInsensitiveOption), instead);
    };
    word(who.name, u"<user>"_s);
    word(who.account, u"<user>"_s);
    word(who.computer, u"<computer>"_s);
    z = z.simplified();
    return z.size() > MaxCharacters ? z.left(MaxCharacters) + u'…' : z;
}

QList<Message::Problem> Message::groupEntries(const QByteArray &record, const Who &who)
{
    QList<Problem> v;
    QHash<QString, qsizetype> kde;
    static const QRegularExpression numbersShown(u"0x[0-9a-f]+|\\d+"_s, QRegularExpression::CaseInsensitiveOption);
    for (const auto &line : record.split('\n')) {
        const auto o = QJsonDocument::fromJson(line).object();
        QString message = o["MESSAGE"_L1].toString();
        // The journal stores messages with unusual characters as byte arrays
        if (const auto bytes = o["MESSAGE"_L1].toArray(); !bytes.isEmpty()) {
            QByteArray b;
            for (const auto &x : bytes)
                b += char(x.toInt());
            message = QString::fromUtf8(b);
        }
        QString program = o["SYSLOG_IDENTIFIER"_L1].toString();
        if (program.isEmpty())
            program = o["_COMM"_L1].toString();
        message = sanitize(message, who);
        if (message.isEmpty())
            continue;
        program = sanitize(program, who);
        // Differing only in process id or time = the same problem
        const QString key = program + u'\n' + QString(message).replace(numbersShown, u"#"_s);
        if (const auto i = kde.constFind(key); i != kde.cend()) {
            ++v[*i].how_many;
        } else {
            kde.insert(key, v.size());
            v.append({program, message, 1});
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const Problem &a, const Problem &b) { return a.how_many > b.how_many; });
    return v;
}

// Empty = program missing, failed or timed out
static std::optional<QByteArray> launch(const QString &program, const QStringList &params)
{
    QProcess p;
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(program, params, QIODevice::ReadOnly);
    if (!p.waitForFinished(15000)) {
        p.kill();
        p.waitForFinished(1000);
        return {};
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        return {};
    return p.readAllStandardOutput();
}

void Message::detect()
{
    if (m_isDetecting)
        return;
    m_isDetecting = true;
    m_saved.clear();
    Q_EMIT changed();
    const KUser ja;
    const Who who{QDir::homePath(), ja.loginName(), ja.property(KUser::FullName).toString(), QSysInfo::machineHostName()};
    struct Outcome { std::optional<QByteArray> record, system, mine; };
    beside(this, [] {
        return Outcome{launch(u"journalctl"_s, {u"-q"_s, u"--no-pager"_s, u"-o"_s, u"json"_s, u"--output-fields=MESSAGE,SYSLOG_IDENTIFIER,_COMM"_s, u"-p"_s, u"err"_s, u"--since=-24h"_s, u"-n"_s, u"3000"_s}),
                        launch(u"systemctl"_s, {u"--failed"_s, u"--plain"_s, u"--no-legend"_s, u"--no-pager"_s}),
                        launch(u"systemctl"_s, {u"--user"_s, u"--failed"_s, u"--plain"_s, u"--no-legend"_s, u"--no-pager"_s})};
    }, [this, who](const Outcome &v) {
        const auto line = [](const QString &label, const QString &value) { return QVariantMap{{u"label"_s, label}, {u"value"_s, value}}; };
        const auto file = [](const QString &j) { QFile f(j); return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()) : QString(); };
        m_isDetecting = false;
        m_status.clear();
        m_problems.clear();
        const int minutes = int(file(u"/proc/uptime"_s).section(u'.', 0, 0).toLongLong() / 60);
        m_status << line(tr("Running for"), minutes < 60 ? tr("%n minute(s)", nullptr, minutes) : minutes < 48 * 60 ? tr("%n hour(s)", nullptr, minutes / 60) : tr("%n day(s)", nullptr, minutes / 1440));
        const QString memory = file(u"/proc/meminfo"_s);
        static const QRegularExpression vacant(u"MemAvailable:\\s*(\\d+)"_s);
        if (const auto m = vacant.match(memory); m.hasMatch())
            m_status << line(tr("Free memory"), QLocale().formattedDataSize(m.captured(1).toLongLong() * 1024, 1, QLocale::DataSizeTraditionalFormat));
        for (const auto *s : QGuiApplication::screens()) {
            const QSizeF r = QSizeF(s->size()) * s->devicePixelRatio();
            m_status << line(tr("Screen"), tr("%1 × %2, scale %3 %").arg(qRound(r.width())).arg(qRound(r.height())).arg(qRound(s->devicePixelRatio() * 100)));
        }
        m_withoutLog = !v.record;
        for (const auto &services : {v.system, v.mine})
            for (const auto &r : services.value_or(QByteArray()).split('\n'))
                if (const QString j = QString::fromUtf8(r.simplified()).section(u' ', 0, 0); !j.isEmpty())
                    m_problems << line(sanitize(j, who), tr("This service failed to start or stopped."));
        const auto problems = groupEntries(v.record.value_or(QByteArray()), who);
        for (const auto &p : problems.first(std::min<qsizetype>(problems.size(), MaxProblems)))
            m_problems << line(p.program, p.how_many > 1 ? tr("%1 (%2×)").arg(p.message).arg(p.how_many) : p.message);
        if (problems.size() > MaxProblems)
            m_problems << line(tr("And also"), tr("%n other kind(s) of errors", nullptr, int(problems.size()) - MaxProblems));
        Q_EMIT changed();
    });
}

QString Message::text(const QString &description, const QVariantList &partitions)
{
    QString t = tr("Report about the computer, %1").arg(QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat)) + u'\n';
    if (const QString p = description.trimmed(); !p.isEmpty())
        t += u'\n' + tr("What is happening: %1").arg(p) + u'\n';
    for (const auto &x : partitions) {
        const auto o = x.toMap();
        const auto lines = o[u"lines"_s].toList();
        if (lines.isEmpty())
            continue;
        t += u'\n' + o[u"label"_s].toString() + u'\n';
        for (const auto &r : lines) {
            const auto m = r.toMap();
            t += u"- "_s + (m[u"label"_s].toString().isEmpty() ? QString() : m[u"label"_s].toString() + u": "_s) + m[u"value"_s].toString() + u'\n';
        }
    }
    return t;
}

void Message::copyOver(const QString &text) const { QGuiApplication::clipboard()->setText(text); }

void Message::save(const QString &text)
{
    m_error.clear();
    m_saved.clear();
    const QDir destination(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    const QString base = tr("Computer report %1").arg(QDate::currentDate().toString(Qt::ISODate));
    const QByteArray b = text.toUtf8();
    for (int i = 1; i < 100; ++i) {
        QFile f(destination.filePath(base + (i > 1 ? u" (%1)"_s.arg(i) : QString()) + u".txt"_s));
        // NewOnly: never overwrites an older report
        if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            if (f.exists())
                continue;
            break;
        }
        if (f.write(b) == b.size() && f.flush()) {
            m_file = f.fileName();
            m_saved = QFileInfo(m_file).fileName();
        } else {
            f.remove();
        }
        break;
    }
    if (m_saved.isEmpty())
        m_error = tr("The report couldn't be saved to Documents. Copy it instead.");
    Q_EMIT changed();
}

void Message::revealFile() const { KIO::highlightInFileManager({QUrl::fromLocalFile(m_file)}); }
