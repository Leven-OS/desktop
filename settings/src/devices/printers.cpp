// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "printers.h"
#include "printing.h"
#include <KUser>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QTemporaryFile>
#include <memory>

using namespace Qt::StringLiterals;

Printers::Printers(QObject *parent) : QObject(parent)
{
    // CUPS reports no changes via commands; poll only while the page is open
    m_setupTicker.setInterval(5000);
    connect(&m_setupTicker, &QTimer::timeout, this, &Printers::load);
}

void Printers::launch(const QString &program, const QStringList &arguments, const std::function<void(bool, const QString &)> &done)
{
    auto *p = new QProcess(this);
    auto desktop = QProcessEnvironment::systemEnvironment();
    // Otherwise the output is translated and cannot be parsed
    desktop.insert(u"LC_ALL"_s, u"C.UTF-8"_s);
    desktop.remove(u"LANGUAGE"_s);
    p->setProcessEnvironment(desktop);
    connect(p, &QProcess::finished, this, [p, done](int code, QProcess::ExitStatus status) {
        done(status == QProcess::NormalExit && code == 0, QString::fromUtf8(p->readAllStandardOutput()));
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, this, [p, done](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        done(false, {});
        p->deleteLater();
    });
    QTimer::singleShot(15000, p, &QProcess::kill);
    p->start(program, arguments);
}

void Printers::track(bool yes)
{
    if (yes) {
        m_setupTicker.start();
        load();
    } else {
        m_setupTicker.stop();
    }
}

void Printers::load()
{
    if (m_isSearching)
        return;
    m_isSearching = true;
    Q_EMIT changed();
    struct Listings { QString is_running, found, statuses, defaults; int remaining = 4; };
    auto v = std::make_shared<Listings>();
    const auto cti = [this, v](const QStringList &arguments, QString Listings::*destination) {
        launch(u"lpstat"_s, arguments, [this, v, destination](bool, const QString &text) {
            (*v).*destination = text;
            if (--v->remaining)
                return;
            m_isSearching = false;
            m_loaded = true;
            m_isRunning = v->is_running.contains(u"scheduler is running"_s);
            m_list = m_isRunning ? Printing::printers(v->found, v->statuses) : QVariantList();
            m_defaults = m_isRunning ? Printing::defaults(v->defaults) : QString();
            Q_EMIT changed();
        });
    };
    cti({u"-r"_s}, &Listings::is_running);
    // Option order matters, -l must be first
    cti({u"-l"_s, u"-e"_s}, &Listings::found);
    cti({u"-l"_s, u"-p"_s}, &Listings::statuses);
    cti({u"-d"_s}, &Listings::defaults);
    loadQueue();
}

void Printers::loadQueue()
{
    launch(u"lpstat"_s, {u"-o"_s}, [this](bool, const QString &text) {
        const QString ja = KUser().loginName();
        m_queue = Printing::queue(text);
        m_queue.removeIf([&ja](const QVariant &u) { return u.toMap()[u"who"_s].toString() != ja; });
        Q_EMIT changed();
    });
}

void Printers::setDefault(const QString &id)
{
    if (id == m_defaults)
        return;
    const QString original = std::exchange(m_defaults, id);
    Q_EMIT changed();
    launch(u"lpoptions"_s, {u"-d"_s, id}, [this, original](bool ok, const QString &) {
        if (!ok) {
            m_defaults = original;
            m_error = tr("The printer couldn't be chosen. Check that it's turned on and try again.");
        }
        Q_EMIT changed();
    });
}

void Printers::addManual(const QString &name, const QString &uri)
{
    QString clean;
    for (const QChar c : name.trimmed())
        clean += c.isLetterOrNumber() || c == u'-' || c == u'_' ? c : u'_';
    if (clean.isEmpty() || uri.trimmed().isEmpty())
        return;
    m_error.clear();
    Q_EMIT changed();
    launch(u"lpadmin"_s, {u"-p"_s, clean, u"-E"_s, u"-v"_s, uri.trimmed(), u"-m"_s, u"everywhere"_s}, [this](bool ok, const QString &out) {
        if (!ok)
            m_error = tr("The printer couldn't be added.") + (out.trimmed().isEmpty() ? QString() : u' ' + out.trimmed());
        load();
    });
}

void Printers::tryOut(const QString &id)
{
    if (!m_beingTested.isEmpty())
        return;
    // CUPS ships no test page, so we make our own
    QTemporaryFile file(QDir::tempPath() + u"/test-page-XXXXXX.pdf"_s);
    file.setAutoRemove(false);
    if (!file.open()) {
        m_error = tr("The test page couldn't be prepared. The disk may be full.");
        return Q_EMIT changed();
    }
    const QString path = file.fileName();
    file.close();
    {
        QPdfWriter pdf(path);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setTitle(tr("Test page"));
        QPainter k(&pdf);
        const int s = pdf.width(), d = s / 40;
        QFont f = k.font();
        f.setPointSize(28);
        k.setFont(f);
        k.drawText(QRect(0, 0, s, 4 * d), Qt::AlignLeft | Qt::AlignVCenter, tr("Your printer works."));
        f.setPointSize(12);
        k.setFont(f);
        k.drawText(QRect(0, 4 * d, s, 4 * d), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, tr("The strips below should be even and without gaps. If a color is missing, check the ink or toner."));
        // Ink colors, not our theme colors
        const Qt::GlobalColor colors[] = {Qt::black, Qt::cyan, Qt::magenta, Qt::yellow, Qt::red, Qt::green, Qt::blue};
        for (int i = 0; i < 7; ++i)
            k.fillRect(0, (9 + 4 * i) * d, s, 3 * d, colors[i]);
    }
    m_beingTested = id;
    Q_EMIT changed();
    launch(u"lp"_s, {u"-d"_s, id, u"-t"_s, tr("Test page"), u"--"_s, path}, [this, path](bool ok, const QString &) {
        QFile::remove(path);
        m_beingTested.clear();
        if (!ok)
            m_error = tr("The test page wasn't sent. Check that the printer is turned on and connected.");
        Q_EMIT changed();
        loadQueue();
    });
}

void Printers::cancel(const QString &job)
{
    launch(u"cancel"_s, {job}, [this](bool ok, const QString &) {
        if (!ok)
            m_error = tr("The document couldn't be canceled. It may already be printed.");
        loadQueue();
    });
}
