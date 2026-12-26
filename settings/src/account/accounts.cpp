// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts.h"
#include "beside.h"
#include "secret.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <memory>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString Service = u"org.freedesktop.Accounts"_s, PathBar = u"/org/freedesktop/Accounts"_s, Person = u"org.freedesktop.Accounts.User"_s;
static constexpr int PictureSize = 256;

Accounts::Accounts(QObject *parent) : QObject(parent)
{
    m_reading.setSingleShot(true);
    m_reading.setInterval(40);
    connect(&m_reading, &QTimer::timeout, this, &Accounts::load);
    Bus::watch(this, Service, [this](bool isHere) {
        // The service exits when idle, no reason to hide the page
        if (isHere || !m_isRunning)
            again();
    });
    auto s = QDBusConnection::systemBus();
    s.connect(Service, PathBar, Service, u"UserAdded"_s, this, SLOT(again()));
    s.connect(Service, PathBar, Service, u"UserDeleted"_s, this, SLOT(again()));
    s.connect(Service, QString(), Person, u"Changed"_s, this, SLOT(again()));
}

bool Accounts::canBeAutomatic()
{
    // The service can only write GDM and LightDM settings
    const QString screen = QFile::symLinkTarget(u"/etc/systemd/system/display-manager.service"_s);
    return !screen.contains("sddm"_L1) && !screen.contains("plasmalogin"_L1);
}

void Accounts::load()
{
    const int roundNumber = ++m_roundNumber;
    // Look up ourselves separately, the service does not list low uid accounts
    m_waiting = 2;
    auto paths = std::make_shared<QSet<QString>>();
    const auto further = [this, roundNumber, paths](bool success) {
        if (roundNumber != m_roundNumber)
            return;
        m_isRunning = success;
        if (!success) {
            ++m_roundNumber;
            m_loaded = true;
            Q_EMIT changed();
            return;
        }
        if (--m_waiting)
            return;
        m_people.removeIf([&](const auto &p) { return !paths->contains(p.key()); });
        m_waiting = paths->size();
        for (const auto &c : *paths)
            loadPerson(c, roundNumber);
    };
    Bus::call(this, {Service, PathBar, Service}, u"ListCachedUsers"_s, {}, [paths, further](const QDBusMessage &o) {
        for (const auto &c : qdbus_cast<QList<QDBusObjectPath>>(o.arguments().value(0)))
            paths->insert(c.path());
        further(!Bus::failed(o));
    });
    Bus::call(this, {Service, PathBar, Service}, u"FindUserById"_s, {qlonglong(getuid())}, [paths, further](const QDBusMessage &o) {
        if (!Bus::failed(o))
            paths->insert(o.arguments().value(0).value<QDBusObjectPath>().path());
        further(!Bus::serviceMissing(o));
    });
}

void Accounts::loadPerson(const QString &path, int roundNumber)
{
    Bus::read(this, {Service, path, Person}, [this, path, roundNumber](const QVariantMap &v, bool success) {
        if (roundNumber != m_roundNumber)
            return;
        if (success && !v[u"SystemAccount"_s].toBool())
            m_people[path] = v;
        else
            m_people.remove(path);
        if (--m_waiting == 0)
            build();
    });
}

QVariantMap Accounts::person(const QString &path) const
{
    const auto v = m_people.value(path);
    const QString name = v[u"RealName"_s].toString(), login = v[u"UserName"_s].toString(), picture = v[u"IconFile"_s].toString();
    return {{u"path"_s, path}, {u"uid"_s, v[u"Uid"_s]}, {u"login"_s, login}, {u"name"_s, name.isEmpty() ? login : name},
            // Change time appended, or a new picture with the same name would not show
            {u"picture"_s, QFile::exists(picture) ? QUrl::fromLocalFile(picture).toString() + u'#' + QString::number(QFileInfo(picture).lastModified().toMSecsSinceEpoch()) : QString()},
            {u"administrator"_s, v[u"AccountType"_s].toInt() == 1}, {u"automatic"_s, v[u"AutomaticLogin"_s]}};
}

void Accounts::build()
{
    m_myself.clear();
    m_others.clear();
    for (auto it = m_people.cbegin(); it != m_people.cend(); ++it) {
        if (it.value()[u"Uid"_s].toULongLong() == getuid())
            m_myself = person(it.key());
        else
            m_others << person(it.key());
    }
    std::sort(m_others.begin(), m_others.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"name"_s].toString().localeAwareCompare(b.toMap()[u"name"_s].toString()) < 0; });
    m_loaded = true;
    Q_EMIT changed();
}

QString Accounts::suggest(const QString &name) const
{
    // First name only, without diacritics: "Šárka Nová" -> sarka
    const QString decomposed = name.trimmed().section(u' ', 0, 0).normalized(QString::NormalizationForm_D).toLower();
    QString base;
    for (const QChar z : decomposed)
        if ((z >= u'a' && z <= u'z') || (!base.isEmpty() && z >= u'0' && z <= u'9'))
            base += z;
    if (base.isEmpty())
        return {};
    base.truncate(28);
    QString proposal = base;
    for (int i = 2; !inspectLogin(proposal).isEmpty() && i < 100; ++i)
        proposal = base + QString::number(i);
    return proposal;
}

QString Accounts::inspectLogin(const QString &name) const
{
    static const QRegularExpression tvar(u"^[a-z_][a-z0-9_-]{0,31}$"_s);
    if (!tvar.match(name).hasMatch())
        return tr("Lowercase letters without accents, digits, - and _. It has to start with a letter.");
    for (const auto &v : m_people)
        if (v[u"UserName"_s] == name)
            return tr("Somebody already uses this name.");
    return {};
}

void Accounts::begin()
{
    m_working = true;
    m_error.clear();
    m_message.clear();
    Q_EMIT changed();
}

void Accounts::end(const QString &error, const QString &message)
{
    m_working = false;
    m_error = error;
    m_message = message;
    Q_EMIT changed();
    again();
}

void Accounts::call(const QString &path, const QString &method_name, const QVariantList &values, const QString &error, const QString &message, const std::function<void(bool)> &then)
{
    if (!m_working)
        begin();
    Bus::call(this, {Service, path, path == PathBar ? Service : Person}, method_name, values, [=, this](const QDBusMessage &o) {
        const bool success = !Bus::failed(o);
        if (then)
            then(success);
        success ? end({}, message) : end(error + u' ' + Bus::proc(o));
    });
}

void Accounts::setLabel(const QString &path, const QString &name)
{
    if (const QString j = name.trimmed(); !j.isEmpty() && j != m_people.value(path)[u"RealName"_s])
        call(path, u"SetRealName"_s, {j}, tr("The name couldn't be changed."));
}

void Accounts::setPicture(const QString &path, const QUrl &file, const QRectF &cutout)
{
    begin();
    beside(this, [file, cutout] {
        QImageReader imageReader(file.toLocalFile());
        // Phone photos are often stored sideways with a rotation tag
        imageReader.setAutoTransform(true);
        const QImage entire = imageReader.read();
        if (entire.isNull())
            return QString();
        const int side = qMax(1, qMin(qRound(cutout.width() * entire.width()), qMin(entire.width(), entire.height())));
        const int x = qBound(0, qRound(cutout.x() * entire.width()), entire.width() - side), y = qBound(0, qRound(cutout.y() * entire.height()), entire.height() - side);
        QTemporaryFile f(QDir::tempPath() + u"/picture-XXXXXX.png"_s);
        f.setAutoRemove(false);
        if (!f.open() || !entire.copy(x, y, side, side).scaled(PictureSize, PictureSize, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&f, "PNG"))
            return QString();
        return f.fileName();
    }, [this, path](const QString &finished) {
        if (finished.isEmpty())
            return end(tr("The picture can't be opened. Choose another one."));
        call(path, u"SetIconFile"_s, {finished}, tr("The picture couldn't be changed."), {}, [finished](bool) { QFile::remove(finished); });
    });
}

void Accounts::removePicture(const QString &path) { call(path, u"SetIconFile"_s, {QString()}, tr("The picture couldn't be changed.")); }

void Accounts::setPassword(const QString &path, const QString &secret)
{
    begin();
    beside(this, [h = secret.toUtf8()] { return QString::fromLatin1(Secret::encrypt(h)); }, [this, path](const QString &cipher) {
        if (cipher.isEmpty())
            return end(tr("The password couldn't be changed."));
        call(path, u"SetPassword"_s, {cipher, QString()}, tr("The password couldn't be changed."), tr("The password is changed."));
    });
}

void Accounts::setAdministrator(const QString &path, bool yes)
{
    if (!yes && std::none_of(m_people.cbegin(), m_people.cend(), [&](const QVariantMap &v) { return v[u"AccountType"_s].toInt() == 1 && v != m_people.value(path); }))
        return end(tr("The computer needs at least one administrator. Make somebody else an administrator first."));
    call(path, u"SetAccountType"_s, {yes ? 1 : 0}, tr("The account type couldn't be changed."));
}

void Accounts::setAutomatic(const QString &path, bool yes) { call(path, u"SetAutomaticLogin"_s, {yes}, tr("Automatic sign-in couldn't be changed.")); }

void Accounts::add(const QString &name, const QString &login, bool administrator, const QString &secret)
{
    if (!inspectLogin(login).isEmpty() || secret.isEmpty())
        return;
    begin();
    const QString unavailable = tr("The account couldn't be added.");
    beside(this, [h = secret.toUtf8()] { return QString::fromLatin1(Secret::encrypt(h)); }, [=, this](const QString &cipher) {
        if (cipher.isEmpty())
            return end(unavailable);
        Bus::call(this, {Service, PathBar, Service}, u"CreateUser"_s, {login, name.trimmed(), administrator ? 1 : 0}, [=, this](const QDBusMessage &o) {
            if (Bus::failed(o))
                return end(unavailable + u' ' + Bus::proc(o));
            const QString path = o.arguments().value(0).value<QDBusObjectPath>().path();
            Bus::call(this, {Service, path, Person}, u"SetPassword"_s, {cipher, QString()}, [=, this](const QDBusMessage &o) {
                if (!Bus::failed(o))
                    return end({}, tr("%1 can sign in now.").arg(name.trimmed()));
                // An account without a password could not log in; it is brand new and empty
                const QString proc = Bus::proc(o);
                Bus::read(this, {Service, path, Person}, [=, this](const QVariantMap &v, bool) {
                    // Without a uid the request would target account 0, root
                    if (v[u"Uid"_s].toLongLong() <= 0 || v[u"UserName"_s] != login)
                        return end(unavailable + u' ' + proc);
                    Bus::call(this, {Service, PathBar, Service}, u"DeleteUser"_s, {v[u"Uid"_s].toLongLong(), true}, [=, this](const QDBusMessage &) { end(unavailable + u' ' + proc); });
                });
            });
        });
    });
}

void Accounts::remove(const QString &path, bool eraseFiles)
{
    const auto v = m_people.value(path);
    // Safety: uid 0 is root and nobody may remove themselves
    const qlonglong uid = v[u"Uid"_s].toLongLong();
    if (uid <= 0 || uid == qlonglong(getuid()))
        return;
    call(PathBar, u"DeleteUser"_s, {uid, eraseFiles}, tr("The account couldn't be removed."),
            eraseFiles ? QString() : tr("The account is removed. Its files stay in %1.").arg(v[u"HomeDirectory"_s].toString()));
}
