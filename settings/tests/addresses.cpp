// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/apps/permissions.h"
#include "../src/apps/privacy.h"
#include "../src/network/addresses.h"
#include "../src/account/secret.h"
#include "../src/devices/printing.h"
#include "../src/devices/cleanup.h"
#include "../src/devices/message.h"
#include "../src/arrangement.h"
#include <filesystem>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class Trial : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void screensStayEdgeToEdge()
    {
        const QRect main(0, 0, 1920, 1080);
        // Dropped with a gap on the left, sticks to the edge and aligns the top
        QCOMPARE(arranged({main, QRect(-2600, 40, 1920, 1080)}, 1), (QList<QRect>{{1920, 0, 1920, 1080}, {0, 0, 1920, 1080}}));
        // Dropped over the other one, goes to the nearest free side
        QCOMPARE(arranged({main, QRect(150, 700, 1280, 720)}, 1)[1], QRect(150, 1080, 1280, 720));
        // The main one can be moved too
        QCOMPARE(arranged({QRect(2100, 0, 1920, 1080), QRect(0, 0, 1920, 1080)}, 0)[0], QRect(1920, 0, 1920, 1080));
        // Taking the middle one away does not leave a hole
        const auto three = arranged({main, QRect(1920, 2000, 1920, 1080), QRect(3840, 0, 1920, 1080)}, 1);
        QVERIFY(three[2].x() == 1920 || three[2].x() == three[1].x() + three[1].width() || three[2].y() == three[1].y() + three[1].height());
        for (int i = 0; i < 3; ++i)
            for (int j = i + 1; j < 3; ++j)
                QVERIFY(!three[i].intersects(three[j]));
    }
    void reportWithoutPersonalDetails()
    {
        const Message::Who k{u"/home/jan"_s, u"jan"_s, u"Jan Novák"_s, u"obyvak"_s};
        const auto o = [&](const QString &t) { return Message::sanitize(t, k); };
        QCOMPARE(o(u"nejde otevřít /home/jan/Dokumenty/lekar.pdf: chybí"_s), u"nejde otevřít ~/…: chybí"_s);
        QCOMPARE(o(u"open '/home/jan/Moje zdraví/zpráva od lékaře.pdf' failed"_s), u"open '~/…' failed"_s);
        QCOMPARE(o(u"/home/jan má plno, /home/jana ne"_s), u"~/… má plno, /home/jana ne"_s);
        QCOMPARE(o(u"obyvak: uživatel jan (Jan Novák), leden je january"_s), u"<computer>: uživatel <user> (<user>), leden je january"_s);
        QCOMPARE(o(u"od 192.168.1.20 a fe80::1ff:fe23:4567:890a, karta 00:1A:2b:3c:4d:5e v 12:34:56"_s), u"od <address> a <address>, karta <address> v 12:34:56"_s);
        QCOMPARE(o(u"SSID='Novákovi doma' jan.novak@seznam.cz"_s), u"SSID <network> <e-mail>"_s);
        QCOMPARE(o(u"GET https://banka.cz/ucet?token=abc selhalo"_s), u"GET https://banka.cz/… selhalo"_s);
        QVERIFY(o(QString(5000, u'x')).size() < 400);
    }
    void reportGroups()
    {
        const auto v = Message::groupEntries("{\"MESSAGE\":\"jednou\",\"_COMM\":\"a\"}\nnesmysl\n{\"MESSAGE\":\"pid 12 spadl\",\"SYSLOG_IDENTIFIER\":\"b\"}\n"
                                      "{\"MESSAGE\":\"pid 345 spadl\",\"SYSLOG_IDENTIFIER\":\"b\"}\n{\"MESSAGE\":[197,175],\"_COMM\":\"c\"}\n{\"MESSAGE\":null}\n", {});
        QCOMPARE(v.size(), 3);
        QCOMPARE(v[0].program, u"b"_s);
        QCOMPARE(v[0].how_many, 2);
        QCOMPARE(v[2].message, u"ů"_s);
    }
    void appPermissions()
    {
        Access::Layers originally;
        originally.add("[Application]\nname=x\n[Context]\nshared=network;ipc;\nsockets=x11;pulseaudio;\ndevices=dri;\nfilesystems=home:ro;xdg-download/app;/tmp;xdg-run/pipewire-0;\n[Session Bus Policy]\norg.kde.*=talk\n");
        QCOMPARE(originally.permissions(), (QStringList{u"files"_s, u"downloads"_s, u"internet"_s, u"sound"_s}));
        // Off is really off, even if the app asked for several paths
        auto ted = originally;
        ted.add("[Context]\nshared=!network;\nfilesystems=!home;!host;!xdg-download/app;!xdg-download;\n");
        QCOMPARE(ted.permissions(), QStringList{u"sound"_s});
        QCOMPARE(Access::change(u"internet"_s, false, ted, originally), QStringList{u"--unshare=network"_s});
        QCOMPARE(Access::change(u"files"_s, false, originally, originally), (QStringList{u"--nofilesystem=home"_s, u"--nofilesystem=host"_s}));
        QCOMPARE(Access::change(u"sound"_s, false, originally, originally), (QStringList{u"--nosocket=pulseaudio"_s, u"--nofilesystem=xdg-run/pipewire-0"_s}));
        QCOMPARE(Access::change(u"files"_s, true, ted, originally), QStringList{u"--filesystem=home:ro"_s});
        QCOMPARE(Access::change(u"downloads"_s, true, ted, originally), QStringList{u"--filesystem=xdg-download/app"_s});
        QCOMPARE(Access::change(u"music"_s, true, ted, originally), QStringList{u"--filesystem=xdg-music"_s});
        Access::Layers computer;
        computer.add("[Context]\nfilesystems=host;\ndevices=all;\n[Session Bus Policy]\norg.freedesktop.Flatpak=talk\n");
        QCOMPARE(computer.permissions(), (QStringList{u"system"_s, u"files"_s, u"devices"_s}));
        computer.add("[Context]\nfilesystems=!host:reset;\n[Session Bus Policy]\norg.freedesktop.Flatpak=none\n");
        QCOMPARE(computer.permissions(), QStringList{u"devices"_s});
    }
    void camera()
    {
        // Fake /proc: one is watching, the other has a different device open
        QTemporaryDir d;
        const auto process = [&](const QString &pid, const QByteArray &name, const QString &file) {
            QDir(d.path()).mkpath(pid + u"/fd"_s);
            QFile f(d.filePath(pid + u"/comm"_s));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(name + '\n');
            QVERIFY(QFile::link(file, d.filePath(pid + u"/fd/7"_s)));
        };
        process(u"12"_s, "hovor", u"/dev/video0"_s);
        process(u"13"_s, "music", u"/dev/null"_s);
        process(u"self"_s, "navic", u"/dev/video0"_s);
        QCOMPARE(Camera::holds(d.path(), u"/dev/video"_s), QStringList{u"hovor"_s});
    }
    void cleanup()
    {
        QTemporaryDir d;
        const auto writeOut = [&](const QString &c, int byte_count) { QDir().mkpath(QFileInfo(d.filePath(c)).path()); QFile f(d.filePath(c)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(QByteArray(byte_count, 'x')); };
        const std::atomic_bool stop = false;
        writeOut(u"venku/dulezite"_s, 400000);
        writeOut(u"n/large/a.png"_s, 200000);
        const auto one = Cleanup::extent({d.filePath(u"n"_s)}, stop);
        QVERIFY(one >= 200000 && one < 260000);
        std::filesystem::create_hard_link(d.filePath(u"n/large/a.png"_s).toStdString(), d.filePath(u"n/b.png"_s).toStdString());
        QVERIFY(QFile::link(d.filePath(u"outside"_s), d.filePath(u"n/odkaz"_s)));
        QVERIFY(Cleanup::extent({d.filePath(u"n"_s)}, stop) < one + 10000);
        QVERIFY(Cleanup::emptyOut(d.filePath(u"n"_s)));
        QVERIFY(QDir(d.filePath(u"n"_s)).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot));
        QVERIFY(QFile::link(d.filePath(u"outside"_s), d.filePath(u"m"_s)));
        QVERIFY(!Cleanup::emptyOut(d.filePath(u"m"_s)));
        QVERIFY(QFile::exists(d.filePath(u"venku/dulezite"_s)));
        QVERIFY(Cleanup::emptyOut(d.filePath(u"missing"_s)));
    }
    void printers()
    {
        const auto v = Printing::printers(u"HP-1 permanent ipp://localhost/printers/HP-1 usb://HP\nCanon_TS network none ipp://Canon\nStara permanent ipp://x y\n"_s,
            u"printer HP-1 now printing HP-1-12.  enabled since Thu\n\tDescription: HP: doma\n\tAlerts: toner-low-warning media-empty-error\n\tLocation: Pracovna\nprinter Stara disabled since Thu -\n\treason unknown\n\tAlerts: none\n"_s);
        QCOMPARE(v.size(), 3);
        QCOMPARE(v[0].toMap()[u"label"_s], u"HP: doma"_s);
        QCOMPARE(v[0].toMap()[u"spot"_s], u"Pracovna"_s);
        QCOMPARE(v[0].toMap()[u"status"_s], u"isPrinting"_s);
        QCOMPARE(v[0].toMap()[u"problem"_s], u"paperApp"_s);
        QCOMPARE(v[1].toMap()[u"label"_s], u"Canon TS"_s);
        QCOMPARE(v[1].toMap()[u"status"_s], u"waiting"_s);
        QCOMPARE(v[2].toMap()[u"status"_s], u"isStalled"_s);
        QCOMPARE(v[2].toMap()[u"problem"_s], QString());
        QCOMPARE(Printing::defaults(u"system default destination: HP-1\n"_s), u"HP-1"_s);
        QCOMPARE(Printing::defaults(u"no system default destination\n"_s), QString());
        const auto f = Printing::queue(u"HP-1-12                 mama              348160   Thu Dec 24\n"_s);
        QCOMPARE(f.size(), 1);
        QCOMPARE(f[0].toMap()[u"printer"_s], u"HP-1"_s);
        QCOMPARE(f[0].toMap()[u"number"_s], u"12"_s);
        QCOMPARE(f[0].toMap()[u"extent"_s].toLongLong(), 348160);
    }
    void address()
    {
        QVERIFY(Addresses::isValid4(u"192.168.1.20"_s));
        QVERIFY(Addresses::isValid4(u"0.0.0.0"_s));
        for (const auto &badOne : {u"192.168.1"_s, u"192.168.1.256"_s, u"192.168.01.1"_s, u"1.2.3.4.5"_s, u" 1.2.3.4"_s, u"a.b.c.d"_s, u""_s, u"1..2.3"_s, u"-1.2.3.4"_s, u"+1.2.3.4"_s})
            QVERIFY2(!Addresses::isValid4(badOne), qPrintable(badOne));
    }
    void mask()
    {
        QCOMPARE(Addresses::maskLength(u"255.255.255.0"_s), 24);
        QCOMPARE(Addresses::maskLength(u"24"_s), 24);
        QCOMPARE(Addresses::maskLength(u"/16"_s), 16);
        QCOMPARE(Addresses::maskLength(u"255.0.255.0"_s), -1);
        QCOMPARE(Addresses::maskLength(u"33"_s), -1);
        QCOMPARE(Addresses::maskLength(u"255.255.255.255"_s), 32);
        for (int i = 0; i <= 32; ++i)
            QCOMPARE(Addresses::maskLength(Addresses::mask(i)), i);
    }
    void network()
    {
        QVERIFY(Addresses::inSameNetwork(u"192.168.1.20"_s, u"192.168.1.1"_s, 24));
        QVERIFY(!Addresses::inSameNetwork(u"192.168.1.20"_s, u"192.168.2.1"_s, 24));
        QVERIFY(Addresses::inSameNetwork(u"192.168.1.20"_s, u"192.168.2.1"_s, 16));
        QVERIFY(!Addresses::usable(u"192.168.1.0"_s, 24));
        QVERIFY(!Addresses::usable(u"192.168.1.255"_s, 24));
        QVERIFY(Addresses::usable(u"192.168.1.254"_s, 24));
        QVERIFY(Addresses::usable(u"10.0.0.0"_s, 31));
    }
    void list() { QCOMPARE(Addresses::list(u" 1.1.1.1, 9.9.9.9;8.8.8.8 "_s), (QStringList{u"1.1.1.1"_s, u"9.9.9.9"_s, u"8.8.8.8"_s})); }
    void secret()
    {
        const QByteArray a = Secret::encrypt("tajne heslo"), b = Secret::encrypt("tajne heslo");
        QVERIFY2(a.startsWith("$y$"), a.constData());
        QVERIFY(a != b);
        QVERIFY(!a.contains("tajne"));
    }
};
QTEST_GUILESS_MAIN(Trial)
#include "addresses.moc"
