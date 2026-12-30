// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "receiving.h"
#include "bus.h"
#include <KIO/OpenFileManagerWindowJob>
#include <KIO/OpenUrlJob>
#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QClipboard>
#include <QMimeDatabase>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <algorithm>

using namespace Qt::StringLiterals;

static const Bus::Goal Notification{u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s};

Receiving::Receiving(QObject *parent) : QObject(parent)
{
    auto s = QDBusConnection::sessionBus();
    s.connect(Notification.service, Notification.path, Notification.iface, u"ActionInvoked"_s, this, SLOT(action(uint,QString)));
    s.connect(Notification.service, Notification.path, Notification.iface, u"NotificationClosed"_s, this, SLOT(closed(uint,uint)));
    connect(&m_sharing, &Sharing::arrived, this, [this](const QVariantMap &v) { reveal(v); });
    connect(&m_sharing, &Sharing::changed, this, &Receiving::alignProtection);
    connect(&m_sharing, &Sharing::sending, this, &Receiving::sending);
    connect(&m_sharing, &Sharing::changed, this, [this] {
        // What arrived without a panel or was unhandled before logout, up to a day old
        if (!std::exchange(m_afterStartup, false))
            return;
        const auto outgoing = m_sharing.outgoing();
        for (const auto &o : outgoing)
            if (o.toMap().value(u"status"_s) == u"error"_s)
                sending(o.toMap());
        const auto things = m_sharing.things();
        const auto den = QDateTime::currentSecsSinceEpoch() - 24 * 3600;
        for (const auto &v : things)
            if (v.toMap().value(u"when"_s).toLongLong() > den)
                reveal(v.toMap());
            else
                m_sharing.is_handled(v.toMap().value(u"id"_s).toULongLong());
    });
    // Do not wake the service without a paired phone; delayed so login is not slowed
    QTimer::singleShot(3000, this, [this] {
        if (Sharing::needed())
            m_sharing.restore();
        else
            m_afterStartup = false;
    });
}

// The firewall would block the phone; the helper finds the port itself
void Receiving::alignProtection()
{
    if (m_sharing.ports() == m_ports || !QFile::exists(QStringLiteral(PHONE_PROTECTION)))
        return;
    m_ports = m_sharing.ports();
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, p, [p](int code) {
        if (code)
            qWarning("Network protection will not let the phone through (%d): %s", code, p->readAllStandardError().constData());
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) p->deleteLater(); });
    p->start(u"pkexec"_s, {QStringLiteral(PHONE_PROTECTION)});
}

Receiving::Card Receiving::card(const QVariantMap &v, bool uncovered)
{
    const QString kind = v.value(u"kind"_s).toString(), text = v.value(u"text"_s).toString();
    if (kind == "text"_L1) {
        QStringList a{u"copy"_s, tr("Copy")};
        if (!uncovered)
            a << u"shouldReveal"_s << tr("Show");
        return {tr("Text"), uncovered ? text.left(600).toHtmlEscaped() : tr("%n character(s), the content is hidden", nullptr, int(text.size())), u"edit-paste"_s, a};
    }
    if (kind == "link"_L1) {
        const QUrl u(text);
        return {tr("Link: %1").arg(u.host()), text.left(200).toHtmlEscaped(), u"internet-web-browser"_s, {u"default"_s, tr("Open"), u"openButton"_s, tr("Open"), u"copy"_s, tr("Copy")}};
    }
    if (kind == "missed"_L1)
        return {tr("Sending wasn't accepted"), tr("%1 wanted to send something to this computer.").arg(v.value(u"name"_s).toString().toHtmlEscaped()), u"dialog-information"_s, {}};
    if (kind == "nospace"_L1)
        return {tr("Not enough space"), tr("%1 wanted to send more than fits on the disk.").arg(v.value(u"name"_s).toString().toHtmlEscaped()), u"dialog-warning"_s, {}};
    const auto files = v.value(u"files"_s).toList();
    const bool program = std::any_of(files.begin(), files.end(), [](const auto &s) { return s.toMap().value(u"program"_s).toBool(); });
    const QStringList folder{u"folder"_s, tr("Show in folder")};
    if (files.size() == 1) {
        const QFileInfo f(files.first().toMap().value(u"path"_s).toString());
        // Never offer to run a program, not even by clicking the card
        if (program)
            return {f.fileName(), tr("It's a program. Open it only if you were expecting it."), u"dialog-warning"_s, QStringList{u"default"_s, tr("Show in folder")} + folder};
        return {f.fileName(), tr("Saved in Downloads"), QMimeDatabase().mimeTypeForFile(f, QMimeDatabase::MatchExtension).iconName(), QStringList{u"default"_s, tr("Open"), u"openButton"_s, tr("Open")} + folder};
    }
    QMimeDatabase db;
    const bool photos = std::all_of(files.begin(), files.end(), [&](const auto &s) { return db.mimeTypeForFile(s.toMap().value(u"path"_s).toString(), QMimeDatabase::MatchExtension).name().startsWith("image/"_L1); });
    const int n = int(files.size());
    return {photos ? tr("%n photo(s)", nullptr, n) : tr("%n file(s)", nullptr, n), program ? tr("Saved in Downloads. One of them is a program, open it only if you were expecting it.") : tr("Saved in Downloads"),
            photos ? u"image-x-generic"_s : u"folder-download"_s, QStringList{u"default"_s, tr("Show in folder")} + folder};
}

void Receiving::reveal(const QVariantMap &vec, bool uncovered)
{
    const Card k = card(vec, uncovered);
    // Another photo replaces the shown card instead of adding one
    uint spot = 0;
    for (auto i = m_revealed.cbegin(); i != m_revealed.cend(); ++i)
        if (i->value(u"id"_s) == vec.value(u"id"_s))
            spot = i.key();
    Bus::call(this, Notification, u"Notify"_s, {vec.value(u"name"_s).toString(), spot, k.icon, k.headline.toHtmlEscaped(), k.text, k.action, QVariantMap{}, -1}, [this, vec](const QDBusMessage &o) {
        if (!Bus::failed(o))
            m_revealed.insert(o.arguments().value(0).toUInt(), vec);
        else
            QTimer::singleShot(5000, this, [this, vec] { reveal(vec); });
    }, QDBusConnection::sessionBus());
}

Receiving::Card Receiving::outgoingCard(const QVariantMap &v)
{
    const auto files = v.value(u"files"_s).toStringList();
    const QString co = files.isEmpty() ? tr("Text") : files.size() == 1 ? QFileInfo(files.first()).fileName() : tr("%n file(s)", nullptr, int(files.size()));
    const QString status = v.value(u"status"_s).toString(), reason = v.value(u"reason"_s).toString();
    const QStringList cancelButton{u"cancelButton"_s, tr("Cancel")};
    if (status == "sent"_L1)
        return {co, tr("Sent"), u"emblem-ok-symbolic"_s, {}};
    if (status == "asking"_L1)
        return {co, tr("Waiting for the other device to confirm"), u"document-send"_s, cancelButton};
    if (status == "waiting"_L1)
        return {co, tr("The device can't be reached now. It will be sent as soon as it appears, this computer just has to be on."), u"document-send"_s, cancelButton};
    if (status == "error"_L1) {
        const QString proc = reason == "disappeared"_L1 ? tr("It wasn't sent, the file isn't there any more.") : reason == "drive_full"_L1 ? tr("It wasn't sent, there is no room on the device.")
            : reason == "expired"_L1 ? tr("It wasn't sent, the device didn't appear for 7 days.") : reason == "read_aloud"_L1 ? tr("It wasn't sent, the file can't be read.")
            : reason == "declined"_L1 ? tr("It wasn't sent, the other side refused it.") : reason == "busy"_L1 ? tr("It wasn't sent, the device is receiving something else right now.")
            : reason == "unavailable"_L1 ? tr("It wasn't sent, the device can't be reached.") : reason == "pin"_L1 ? tr("It wasn't sent, the device asks for a code.")
            : reason == "interrupted"_L1 ? tr("It wasn't sent, the computer was turned off.")
            : tr("The device refused it. It may have to be allowed in the app on the phone.");
        return {co, proc, u"dialog-warning"_s, {}};
    }
    return {co, files.size() > 1 ? tr("Sending, %1 of %2 done").arg(v.value(u"done"_s).toInt()).arg(files.size()) : tr("Sending"), u"document-send"_s, cancelButton};
}

void Receiving::sending(const QVariantMap &v)
{
    const auto id = v.value(u"id"_s).toULongLong();
    m_isSending[id] = v;
    if (v.value(u"status"_s) != u"is_sending"_s) {
        showOutgoing(v);
    } else if (!m_outgoing.contains(id)) {
        m_outgoing.insert(id, 0);
        QTimer::singleShot(2000, this, [this, id] {
            if (m_isSending.value(id).value(u"status"_s) == u"is_sending"_s)
                showOutgoing(m_isSending.value(id));
        });
    } else if (m_outgoing.value(id)) {
        showOutgoing(v);
    }
}

void Receiving::showOutgoing(const QVariantMap &v)
{
    const Card k = outgoingCard(v);
    const auto id = v.value(u"id"_s).toULongLong();
    const QString status = v.value(u"status"_s).toString();
    const bool end = status == "sent"_L1 || status == "error"_L1;
    const QVariantMap options{{u"transient"_s, status != "error"_L1}};
    Bus::call(this, Notification, u"Notify"_s, {v.value(u"name"_s).toString(), m_outgoing.value(id), k.icon, k.headline.toHtmlEscaped(), k.text, k.action, options, status == "is_sending"_L1 ? 0 : -1}, [this, id, end](const QDBusMessage &o) {
        if (!end && m_isSending.contains(id))
            m_outgoing[id] = o.arguments().value(0).toUInt();
    }, QDBusConnection::sessionBus());
    if (end) {
        m_outgoing.remove(id);
        m_isSending.remove(id);
        if (status == "error"_L1)
            m_sharing.is_handled(id);
    }
}

void Receiving::action(uint notification, const QString &whichOne)
{
    if (const auto shipment = whichOne == u"cancelButton"_s && notification ? m_outgoing.key(notification, 0) : 0) {
        m_sharing.is_handled(shipment);
        m_outgoing.remove(shipment);
        m_isSending.remove(shipment);
        Bus::call(this, Notification, u"CloseNotification"_s, {notification}, {}, QDBusConnection::sessionBus());
        return;
    }
    if (!m_revealed.contains(notification))
        return;
    const auto v = m_revealed.value(notification);
    if (whichOne == u"shouldReveal"_s) {
        m_revealed.remove(notification);
        reveal(v, true);
        return;
    }
    const QString text = v.value(u"text"_s).toString();
    QList<QUrl> files;
    bool program = false;
    for (const auto &s : v.value(u"files"_s).toList()) {
        files << QUrl::fromLocalFile(s.toMap().value(u"path"_s).toString());
        program = program || s.toMap().value(u"program"_s).toBool();
    }
    if (whichOne == u"copy"_s) {
        QGuiApplication::clipboard()->setText(text);
    } else if (files.isEmpty()) {
        const QUrl u(text);
        if (u.scheme() == "https"_L1 || u.scheme() == "http"_L1)
            (new KIO::OpenUrlJob(u))->start();
    } else if (whichOne == u"folder"_s || files.size() > 1 || program) {
        KIO::highlightInFileManager(files);
    } else {
        auto *u = new KIO::OpenUrlJob(files.first());
        u->setRunExecutables(false);
        u->start();
    }
    handle(notification);
    Bus::call(this, Notification, u"CloseNotification"_s, {notification}, {}, QDBusConnection::sessionBus());
}

// 1 = expired by itself and waits in the list
void Receiving::closed(uint notification, uint proc)
{
    if (proc != 1)
        QTimer::singleShot(1500, this, [=, this] { handle(notification); });
    else if (m_revealed.value(notification).value(u"kind"_s) == u"files"_s)
        m_sharing.is_handled(m_revealed.value(notification).value(u"id"_s).toULongLong());
}

void Receiving::handle(uint notification)
{
    if (const auto v = m_revealed.take(notification); !v.isEmpty())
        m_sharing.is_handled(v.value(u"id"_s).toULongLong());
}
