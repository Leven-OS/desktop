// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "fingerprint.h"
#include <QDBusObjectPath>

using namespace Qt::StringLiterals;

static const QString Fprint = u"net.reactivated.Fprint"_s, ManagerPath = u"/net/reactivated/Fprint/Manager"_s,
                     ManagerIface = u"net.reactivated.Fprint.Manager"_s, DeviceIface = u"net.reactivated.Fprint.Device"_s;

Fingerprint::Fingerprint(QObject *parent) : QObject(parent)
{
    load();
}

void Fingerprint::load()
{
    Bus::call(this, {Fprint, ManagerPath, ManagerIface}, u"GetDefaultDevice"_s, {}, [this](const QDBusMessage &o) {
        if (Bus::failed(o)) {
            m_hasReader = false;
            m_devicePath.clear();
            Q_EMIT changed();
            return;
        }
        m_devicePath = o.arguments().value(0).value<QDBusObjectPath>().path();
        m_hasReader = !m_devicePath.isEmpty();
        if (m_hasReader) {
            QDBusConnection::systemBus().connect(Fprint, m_devicePath, DeviceIface, u"EnrollStatus"_s, this, SLOT(onEnrollStatus(QString,bool)));
            loadEnrolled();
        }
        Q_EMIT changed();
    });
}

void Fingerprint::loadEnrolled()
{
    if (m_devicePath.isEmpty())
        return;
    Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"ListEnrolledFingers"_s, {QString()}, [this](const QDBusMessage &o) {
        m_enrolled = Bus::failed(o) ? QStringList{} : o.arguments().value(0).toStringList();
        Q_EMIT changed();
    });
}

void Fingerprint::enroll(const QString &finger)
{
    if (m_devicePath.isEmpty() || m_enrolling)
        return;
    m_error.clear();
    m_enrolling = true;
    m_status = tr("Touch the fingerprint sensor repeatedly…");
    Q_EMIT changed();
    Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Claim"_s, {QString()}, [this, finger](const QDBusMessage &o) {
        if (Bus::failed(o)) {
            m_enrolling = false;
            m_error = tr("Couldn't start fingerprint enrollment.") + u' ' + Bus::proc(o);
            Q_EMIT changed();
            return;
        }
        Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"EnrollStart"_s, {finger}, [this](const QDBusMessage &o2) {
            if (Bus::failed(o2)) {
                m_enrolling = false;
                Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Release"_s, {}, {});
                m_error = tr("Couldn't start fingerprint enrollment.") + u' ' + Bus::proc(o2);
                Q_EMIT changed();
            }
        });
    });
}

void Fingerprint::onEnrollStatus(const QString &result, bool done)
{
    if (result == u"enroll-completed"_s)
        m_status = tr("Fingerprint saved.");
    else if (result == u"enroll-stage-passed"_s)
        m_status = tr("Good, touch the sensor again…");
    else if (result.startsWith("enroll-retry"_L1))
        m_status = tr("Try touching the sensor again.");
    else if (done)
        m_error = tr("Fingerprint enrollment failed (%1).").arg(result);
    if (done) {
        m_enrolling = false;
        Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Release"_s, {}, {});
        loadEnrolled();
    }
    Q_EMIT changed();
}

void Fingerprint::cancelEnroll()
{
    if (!m_enrolling || m_devicePath.isEmpty())
        return;
    Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"EnrollStop"_s, {}, [this](const QDBusMessage &) {
        Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Release"_s, {}, {});
        m_enrolling = false;
        m_status.clear();
        Q_EMIT changed();
    });
}

void Fingerprint::clearAll()
{
    if (m_devicePath.isEmpty())
        return;
    // The reader deletes only for whoever claimed it
    Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Claim"_s, {QString()}, [this](const QDBusMessage &claim) {
        if (Bus::failed(claim)) {
            m_error = tr("Couldn't remove fingerprints.") + u' ' + Bus::proc(claim);
            Q_EMIT changed();
            return;
        }
        Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"DeleteEnrolledFingers2"_s, {}, [this](const QDBusMessage &o) {
            if (Bus::failed(o))
                m_error = tr("Couldn't remove fingerprints.") + u' ' + Bus::proc(o);
            Bus::call(this, {Fprint, m_devicePath, DeviceIface}, u"Release"_s, {}, {});
            loadEnrolled();
            Q_EMIT changed();
        });
    });
}
