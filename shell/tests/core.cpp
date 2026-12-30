// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "minutes.h"
#include "by-clock.h"
#include "ringing.h"
#include "receiving.h"
#include "file-manager.h"
#include "reminders.h"
#include "progresses.h"
#include "apps.h"
#include "searching.h"
#include "settings.h"
#include "hue.h"
#include <QImage>
#include "stash.h"
#include "clipboard.h"
#include <QImage>
#include <QMimeData>
#include "proxies.h"
#include "property-value.h"
#include "results.h"
#include "backup.h"
#include <QDBusMessage>
#include <QFile>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QDir>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class Radio : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "trial.Radio")
    Q_PROPERTY(bool is_on MEMBER is_on)
    Q_PROPERTY(uint exists MEMBER exists)
public:
    bool is_on = true;
    uint exists = 3;
};

class Core : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void minutes()
    {
        Minutes m;
        QSignalSpy changes(&m, &Minutes::changed);
        QVERIFY(qAbs(m.ted().msecsTo(QDateTime::currentDateTime())) < 1000);
        // Silent without seconds unless a new minute just started
        const int minute = QTime::currentTime().minute();
        QTest::qWait(1300);
        if (QTime::currentTime().minute() == minute)
            QCOMPARE(changes.count(), 0);
        m.setSeconds(true);
        changes.clear();
        QTest::qWait(2300);
        QVERIFY(changes.count() == 2 || changes.count() == 3);
        // Right at the start of a second, the clock must not skip one
        QVERIFY(m.ted().time().msec() < 300);
    }
    void reminders()
    {
        using P = Reminders;
        const auto t = [](const char *s) { return QDateTime::fromString(QLatin1String(s), u"yyyy-MM-dd H:mm"_s); };
        const auto prior = t("2026-01-01 0:00");
        const P::Vec dentist{u"z"_s, u"Zubař"_s, {}, false, t("2027-01-12 13:30"), prior, t("2027-01-12 14:30"), t("2027-01-12 15:00")};
        const P::Vec eva{u"e"_s, u"Eva"_s, {}, true, t("2027-01-11 18:00"), prior, t("2027-01-12 0:00"), t("2027-01-12 0:00")};
        const auto how_many = [](const P::Decision &r) { return std::pair(r.ted.size(), r.missed.size()); };
        using K = std::pair<qsizetype, qsizetype>;
        QHash<QString, P::Status> s;
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-11 17:59"), false)), K(0, 0));
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-11 18:00"), false)), K(1, 0));
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-12 13:30"), false)), K(2, 0));
        // Do Not Disturb delays until the event starts, all-day ones longer
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-12 14:00"), true)), K(0, 0));
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-12 14:30"), true)), K(1, 0));
        // After a weekend powered off, not after a week
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-14 8:00"), false)), K(0, 2));
        QVERIFY(s.isEmpty());
        QCOMPARE(how_many(P::decide({dentist, eva}, s, t("2027-01-25 8:00"), false)), K(0, 0));
        QCOMPARE(s.size(), 2);
        // An imported old calendar reports nothing, an event added today does
        s.clear();
        auto freshOne = dentist; freshOne.changed = t("2027-01-13 9:00");
        QCOMPARE(how_many(P::decide({freshOne}, s, t("2027-01-13 9:00"), false)), K(0, 0));
        s.clear(); freshOne.changed = t("2027-01-12 14:00");
        QCOMPARE(how_many(P::decide({freshOne}, s, t("2027-01-12 14:00"), false)), K(1, 0));
        // A snoozed one fires in ten minutes even if the event started
        s = {{u"z"_s, {{}, t("2027-01-12 14:35")}}};
        QCOMPARE(how_many(P::decide({dentist}, s, t("2027-01-12 14:34"), false)), K(0, 0));
        QCOMPARE(how_many(P::decide({dentist}, s, t("2027-01-12 14:35"), false)), K(1, 0));
        s = {{u"z"_s, {t("2027-01-12 14:35"), {}}}};
        QCOMPARE(how_many(P::decide({dentist}, s, t("2027-01-12 14:36"), false)), K(0, 0));
        QVERIFY(P::description(dentist, t("2027-01-11 18:00")).startsWith(u"Tomorrow at "_s));
        QCOMPARE(P::description(eva, t("2027-01-12 8:00")), u"Today"_s);
    }

    void receiving()
    {
        const auto file = [](const char *c, bool program = false) { return QVariant(QVariantMap{{u"path"_s, QString::fromLatin1(c)}, {u"program"_s, program}}); };
        const auto vec = [&](const QVariantList &s) { return Receiving::card({{u"kind"_s, u"files"_s}, {u"files"_s, s}}); };
        const auto photo = vec({file("/x/a.jpg")});
        QCOMPARE(photo.headline, u"a.jpg"_s);
        QVERIFY(photo.action.contains(u"openButton"_s));
        const auto program = vec({file("/x/hra.jpg", true)});
        QVERIFY(!program.action.contains(u"Open"_s) && program.text.contains(u"program"_s));
        QVERIFY(vec({file("/x/a.jpg"), file("/x/b", true)}).text.contains(u"program"_s));
        const auto secret = Receiving::card({{u"kind"_s, u"text"_s}, {u"text"_s, u"tajne<b>"_s}});
        QVERIFY(!(secret.headline + secret.text).contains(u"tajne"_s));
        QCOMPARE(Receiving::card({{u"kind"_s, u"text"_s}, {u"text"_s, u"tajne<b>"_s}}, true).text, u"tajne&lt;b&gt;"_s);
        QVERIFY(Receiving::card({{u"kind"_s, u"link"_s}, {u"text"_s, u"https://www.idos.cz/x"_s}}).headline.contains(u"www.idos.cz"_s));
    }
    void outgoing()
    {
        const auto k = [](const char *status, const char *reason = "") { return Receiving::outgoingCard({{u"status"_s, QString::fromLatin1(status)}, {u"reason"_s, QString::fromLatin1(reason)}, {u"files"_s, QStringList{u"/x/a.jpg"_s}}}); };
        QCOMPARE(k("is_sending").headline, u"a.jpg"_s);
        QVERIFY(k("is_sending").action.contains(u"cancelButton"_s) && k("waiting").action.contains(u"cancelButton"_s));
        QVERIFY(k("sent").action.isEmpty() && k("error", "drive_full").text.contains(u"room"_s));
        QCOMPARE(Receiving::outgoingCard({{u"status"_s, u"sent"_s}, {u"text"_s, u"tajne"_s}}).headline, u"Text"_s);
    }
    void showInFolder()
    {
        const auto v = FileManager::byFolders({u"file:///a/1.txt"_s, u"file:///a/2%20b.txt"_s, u"file:///c/3.txt"_s, u"https://x.cz/4"_s, u"/a/5"_s});
        QCOMPARE(v.size(), 2);
        QCOMPARE(v.value(u"/a"_s).size(), 2);
        QCOMPARE(v.value(u"/a"_s).last().toLocalFile(), u"/a/2 b.txt"_s);
    }
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::Czech)); }
    void searching()
    {
        QCOMPARE(Searching::simplify(u"  Příliš ŽLUŤOUČKÝ "_s), u"prilis zlutoucky"_s);
        QCOMPARE(Searching::matching(u"posta"_s, u"Pošta"_s), 0);
        QCOMPARE(Searching::matching(u"pos"_s, u"Pošta"_s), 1);
        QCOMPARE(Searching::matching(u"soub"_s, u"Správce souborů"_s), 2);
        QCOMPARE(Searching::matching(u"word"_s, u"Writer"_s, {u"Word processor"_s}), 4);
        QCOMPARE(Searching::matching(u"kalkluacka"_s, u"Kalkulačka"_s), 5);
        QCOMPARE(Searching::matching(u"kalkulcka"_s, u"Kalkulačka"_s), 5);
        QCOMPARE(Searching::matching(u"xyz"_s, u"Kalkulačka"_s), -1);
        QCOMPARE(Searching::matching(u"mapa"_s, u"Kalkulačka"_s), -1);
    }
    void fileSearching()
    {
        QTemporaryDir d;
        const QDir k(d.path());
        for (const char *s : {"Dokumenty/Smlouvy", ".skryte", "projekt/node_modules"})
            QVERIFY(k.mkpath(QString::fromUtf8(s)));
        for (const char *s : {"Dokumenty/Smlouvy/Smlouva o nájmu.pdf", "Dokumenty/stará smlouva.odt", ".skryte/smlouva.txt", "projekt/node_modules/smlouva.js", "Nákup.txt"}) {
            QFile f(k.filePath(QString::fromUtf8(s)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QVERIFY(QFile::link(d.path(), k.filePath(u"dokola"_s)));
        const auto s = Results::walk(d.path());
        const auto names = [&](const QString &q) { QStringList v; for (const QString &c : Results::find(s, q, 6)) v << QFileInfo(c).fileName(); return v; };
        // No accents, name start before middle, hidden and foreign libraries excluded
        QCOMPARE(names(u"smlouva"_s), QStringList({u"Smlouva o nájmu.pdf"_s, u"stará smlouva.odt"_s}));
        QCOMPARE(names(u"najmu smlouva"_s), QStringList({u"Smlouva o nájmu.pdf"_s}));
        QCOMPARE(names(u"nakup"_s), QStringList({u"Nákup.txt"_s}));
        QVERIFY(QFile::remove(k.filePath(u"Nákup.txt"_s)));
        QVERIFY(names(u"nakup"_s).isEmpty());
        QCOMPARE(Results::walk(d.path(), 1).folders.size() > 0, true);

        App a;
        Results v;
        v.setApps(&a);
        QCOMPARE(v.rowCount(), a.rowCount());
        v.loadOptions("[{\"page\":\"zvuk\",\"label\":\"Hlasitost\",\"words\":\"\",\"kde\":\"Zvuk\"}]");
        a.setSearch(u"hlasit"_s);
        bool je = false;
        for (int i = 0; i < v.rowCount(); ++i)
            je |= v.data(v.index(i), App::Id) == u"zvuk/Hlasitost"_s;
        QVERIFY(je);
        a.setSearch(u"12*12"_s);
        je = false;
        for (int i = 0; i < v.rowCount(); ++i)
            je |= v.data(v.index(i), App::Id) == u"144"_s;
        QVERIFY(je);
        a.setSearch({});
        QCOMPARE(v.rowCount(), a.rowCount());
    }
    void whenToBackUp()
    {
        const auto ted = QDateTime(QDate(2026, 12, 24), QTime(8, 0));
        const auto pred = [&](int h) { return ted.addSecs(-h * 3600); };
        QVERIFY(Backups::isTime({}, {}, ted, false));
        QVERIFY(!Backups::isTime(pred(5), pred(5), ted, false));
        QVERIFY(Backups::isTime(pred(25), pred(25), ted, false));
        // A failed one is not retried constantly, but at once when the disk is plugged in
        QVERIFY(!Backups::isTime(pred(25), pred(1), ted, false));
        QVERIFY(Backups::isTime(pred(25), pred(1), ted, true));
        QVERIFY(!Backups::isTime(pred(0), pred(0), ted, true));
        QVERIFY(Backups::isTime(pred(-9000), pred(-9000), ted, false));
    }
    void doubles()
    {
        App a;
        const auto v = a.ids();
        for (const auto &id : v)
            QVERIFY2(!App::inBackground(KService::serviceByDesktopName(id)), qPrintable(id));
        for (const auto &s : KService::allServices())
            if (s->isApplication() && !s->noDisplay() && s->showInCurrentDesktop() && App::inBackground(s)) {
                a.setSearch(s->name());
                QVERIFY2(a.ids().contains(s->desktopEntryName()), qPrintable(s->name()));
            }
    }
    void letters()
    {
        QCOMPARE(App::letter(u"Chrom"_s), u"Ch"_s);
        QCOMPARE(App::letter(u"šachy"_s), u"Š"_s);
        QCOMPARE(App::letter(u"Údržba"_s), u"U"_s);
        QCOMPARE(App::letter(u"7zip"_s), u"#"_s);
        QCOMPARE(App::group({u"Qt"_s, u"Graphics"_s, u"Office"_s}), u"office"_s);
        QCOMPARE(App::group({}), u"tools"_s);
    }
    void abeceda()
    {
        App a;
        const auto p = a.letters();
        QCOMPARE(p.first().toMap().value(u"letter"_s).toString(), u"#"_s);
        int foundCount = 0;
        for (const auto &v : p) {
            const int line = v.toMap().value(u"line"_s).toInt();
            if (line < 0) continue;
            ++foundCount;
            QCOMPARE(a.data(a.index(line), App::Partition).toString(), v.toMap().value(u"letter"_s).toString());
            QVERIFY(line == 0 || a.data(a.index(line - 1), App::Partition) != a.data(a.index(line), App::Partition));
        }
        QVERIFY(foundCount > 3);
    }
    void serviceProperty()
    {
        auto s = QDBusConnection::sessionBus();
        PropertyValue v(nullptr, s);
        v.setProperty("service", u"trial.service"_s); v.setProperty("path", u"/z"_s); v.setProperty("iface", u"trial.Radio"_s); v.setProperty("name", u"is_on"_s); v.setProperty("onlyWhen", u"exists"_s);
        v.componentComplete();
        QTest::qWait(100);
        QVERIFY(!v.isAvailable());
        Radio r;
        QVERIFY(s.registerObject(u"/z"_s, &r, QDBusConnection::ExportAllProperties));
        QVERIFY(s.registerService(u"trial.service"_s));
        QTRY_VERIFY(v.isAvailable());
        QCOMPARE(v.value().toBool(), true);
        v.apply(false);
        QTRY_VERIFY(!r.is_on);
        auto message = QDBusMessage::createSignal(u"/z"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        message.setArguments({u"trial.Radio"_s, QVariantMap{{u"is_on"_s, false}}, QStringList()});
        s.send(message);
        QTRY_COMPARE(v.value().toBool(), false);
        s.unregisterService(u"trial.service"_s);
        QTRY_VERIFY(!v.isAvailable());
    }
    void proxies()
    {
        QTemporaryDir d;
        const QString folder = d.filePath(u"Plocha"_s), memory = d.filePath(u"stav/plocha.json"_s);
        QVERIFY(QDir().mkpath(folder));
        for (const auto &j : {u"b.txt"_s, u"a.txt"_s, u"c.txt"_s}) { QFile s(folder + u'/' + j); QVERIFY(s.open(QIODevice::WriteOnly)); }
        const auto spot = [](const Proxies &z, const QString &j) { for (int i = 0; i < z.count(); ++i) if (z.data(z.index(i), Proxies::FileEntry) == j) return QPoint(z.data(z.index(i), Proxies::Column).toInt(), z.data(z.index(i), Proxies::Line).toInt()); return QPoint(-1, -1); };
        {
            Proxies z(folder, memory);
            z.setGrid(10, 5);
            QCOMPARE(spot(z, u"b.txt"_s), QPoint(0, 1));
            z.relocate({u"a.txt"_s}, 8, 3);
            QCOMPARE(spot(z, u"a.txt"_s), QPoint(8, 3));
            z.relocate({u"b.txt"_s}, 8, 2);
            QVERIFY(spot(z, u"b.txt"_s) != spot(z, u"a.txt"_s));
            z.setGrid(4, 3);
            QVERIFY(spot(z, u"a.txt"_s).x() < 4);
            z.setGrid(10, 5);
            QCOMPARE(spot(z, u"a.txt"_s), QPoint(8, 3));
            QVERIFY(!z.rename(u"a.txt"_s, u"c.txt"_s).isEmpty());
            QVERIFY(!z.rename(u"a.txt"_s, u"../x"_s).isEmpty());
            QVERIFY(z.rename(u"a.txt"_s, u"A nový.txt"_s).isEmpty());
        }
        Proxies z(folder, memory);
        z.setGrid(10, 5);
        QCOMPARE(spot(z, u"A nový.txt"_s), QPoint(8, 3));
        QVERIFY(!z.newFolder().isEmpty());
        QTRY_COMPARE(z.count(), 4);
        // A new alphabetically first file must not shift never-moved ones
        const QString otherFailure = d.filePath(u"otherFailure"_s);
        QVERIFY(QDir().mkpath(otherFailure));
        const auto establish = [&](const QString &j) { QFile s(otherFailure + u'/' + j); QVERIFY(s.open(QIODevice::WriteOnly)); };
        establish(u"m.txt"_s); establish(u"n.txt"_s);
        Proxies y(otherFailure, d.filePath(u"jina.json"_s));
        y.setGrid(10, 5);
        establish(u"a.txt"_s);
        QTRY_COMPARE(y.count(), 3);
        QCOMPARE(spot(y, u"m.txt"_s), QPoint(0, 0));
        QCOMPARE(spot(y, u"n.txt"_s), QPoint(0, 1));
        QCOMPARE(spot(y, u"a.txt"_s), QPoint(0, 2));
    }
    void desktopsOnTwoScreens()
    {
        QTemporaryDir d;
        const QString folder = d.filePath(u"desktop"_s), outside = d.filePath(u"outside"_s), memory = d.filePath(u"area.json"_s);
        QVERIFY(QDir().mkpath(folder) && QDir().mkpath(outside));
        { QFile s(folder + u"/a.txt"_s); QVERIFY(s.open(QIODevice::WriteOnly)); }
        for (const auto &j : {u"x.txt"_s, u"y.txt"_s}) { QFile s(outside + u'/' + j); QVERIFY(s.open(QIODevice::WriteOnly)); }
        const auto at = [](const Proxies &z, const QString &j) { for (int i = 0; i < z.count(); ++i) if (z.data(z.index(i), Proxies::FileEntry) == j) return std::pair(z.data(z.index(i), Proxies::Screen).toString(), QPoint(z.data(z.index(i), Proxies::Column).toInt(), z.data(z.index(i), Proxies::Line).toInt())); return std::pair(QString(), QPoint(-1, -1)); };
        Proxies z(folder, memory);
        z.setMainScreen(u"one"_s);
        z.setGrid(10, 5, u"one"_s);
        z.setGrid(8, 4, u"two"_s);
        z.relocate({u"a.txt"_s}, 3, 2, u"two"_s);
        QCOMPARE(at(z, u"a.txt"_s), std::pair(u"two"_s, QPoint(3, 2)));
        z.arrangeIcons();
        QCOMPARE(at(z, u"a.txt"_s), std::pair(u"two"_s, QPoint(0, 0)));
        // Several files dropped at once stay together at the drop on that screen
        z.receive({QUrl::fromLocalFile(outside + u"/x.txt"_s), QUrl::fromLocalFile(outside + u"/y.txt"_s)}, false, 5, 1, u"two"_s);
        QTRY_COMPARE(z.count(), 3);
        QTRY_COMPARE(at(z, u"y.txt"_s).first, u"two"_s);
        for (const auto &j : {u"x.txt"_s, u"y.txt"_s}) {
            const auto [screen, spot] = at(z, j);
            QCOMPARE(screen, u"two"_s);
            QVERIFY((spot - QPoint(5, 1)).manhattanLength() <= 1);
        }
        // A widget changes the screen and is remembered there
        QVERIFY(z.addWidget(u"clock"_s, u"two"_s));
        z.moveWidget(0, 1, 2, u"one"_s);
        QCOMPARE(z.widgets().at(0).toMap()[u"screen"_s].toString(), u"one"_s);
        z.moveWidget(0, 2, 1, u"two"_s);
        Proxies again(folder, memory);
        again.setMainScreen(u"one"_s);
        again.setGrid(10, 5, u"one"_s);
        again.setGrid(8, 4, u"two"_s);
        const auto w = again.widgets().at(0).toMap();
        QCOMPARE(w[u"screen"_s].toString(), u"two"_s);
        QCOMPARE(w[u"line"_s].toInt(), 1);
    }
    void widgetsOnGrid()
    {
        QTemporaryDir d;
        const QString folder = d.filePath(u"Plocha"_s), memory = d.filePath(u"plocha.json"_s);
        QVERIFY(QDir().mkpath(folder));
        { QFile s(folder + u"/a.txt"_s); QVERIFY(s.open(QIODevice::WriteOnly)); }
        const auto cell = [](const Proxies &z, int i) { const auto w = z.widgets().at(i).toMap(); return QRect(w[u"column"_s].toInt(), w[u"line"_s].toInt(), w[u"columns"_s].toInt(), w[u"lines"_s].toInt()); };
        const auto icon = [](const Proxies &z) { return QPoint(z.data(z.index(0), Proxies::Column).toInt(), z.data(z.index(0), Proxies::Line).toInt()); };
        {
            Proxies z(folder, memory);
            z.setGrid(12, 8);
            QVERIFY(z.addWidget(u"clock"_s));
            QCOMPARE(cell(z, 0), QRect(9, 0, 3, 2));
            QVERIFY(z.addWidget(u"calendar"_s));
            QCOMPARE(cell(z, 1), QRect(9, 2, 3, 3));
            // An icon cannot go under a widget, a widget cannot cover an icon
            z.relocate({u"a.txt"_s}, 10, 0);
            QVERIFY(!cell(z, 0).contains(icon(z)));
            const QPoint held = icon(z);
            z.moveWidget(1, held.x(), held.y());
            QVERIFY(!cell(z, 1).contains(held));
            QCOMPARE(icon(z), held);
            z.moveWidget(0, 0, 4);
            QCOMPARE(cell(z, 0), QRect(0, 4, 3, 2));
            // A smaller screen moves it for now, the larger one brings it back
            z.setGrid(5, 4);
            QVERIFY(cell(z, 0).bottom() < 4);
            z.setGrid(12, 8);
            QCOMPARE(cell(z, 0), QRect(0, 4, 3, 2));
            z.removeWidget(1);
            z.setGrid(3, 2);
            QVERIFY(!z.addWidget(u"calendar"_s));
        }
        Proxies z(folder, memory);
        z.setGrid(12, 8);
        QCOMPARE(z.widgets().size(), 1);
        QCOMPARE(cell(z, 0), QRect(0, 4, 3, 2));
        // Older pixel positions become cells
        { QFile s(memory); QVERIFY(s.open(QIODevice::WriteOnly)); s.write(R"({"version":1,"widgets":[{"kind":"note","r":24,"y":208,"text":"x"}]})"); }
        Proxies y(folder, memory);
        y.setGrid(12, 8);
        QCOMPARE(cell(y, 0), QRect(9, 2, 3, 2));
    }
    void stash()
    {
        QTemporaryDir d;
        const QString f = d.filePath(u"data/odkladiste.json"_s), file = d.filePath(u"žluťoučký kůň #1.txt"_s);
        { QFile s(file); QVERIFY(s.open(QIODevice::WriteOnly)); s.write("obsah"); }
        {
            Stash o(f);
            QCOMPARE(o.addFiles({QUrl::fromLocalFile(file), QUrl(u"https://example.org/a"_s)}), 2);
            QVERIFY(o.addText(u"poznámka"_s));
            QVERIFY(!o.addText(u"   "_s));
            QCOMPARE(o.addFiles({QUrl::fromLocalFile(file)}), 0);
            QCOMPARE(o.data(o.index(0), Stash::Label).toString(), u"žluťoučký kůň #1.txt"_s);
            o.pin(0);
        }
        QCOMPARE(QFile::permissions(f) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
        // An item older than a week and a day is removed, pinned stays
        { QFile s(f); QVERIFY(s.open(QIODevice::ReadOnly)); QByteArray t = s.readAll(); s.close(); t.replace(QDate::currentDate().toString(Qt::ISODate).toUtf8(), QDate::currentDate().addDays(-9).toString(Qt::ISODate).toUtf8()); t.replace(QDateTime::currentDateTimeUtc().date().toString(Qt::ISODate).toUtf8(), QDate::currentDate().addDays(-9).toString(Qt::ISODate).toUtf8()); QVERIFY(s.open(QIODevice::WriteOnly)); s.write(t); }
        Stash o(f);
        QCOMPARE(o.count(), 1);
        QVERIFY(o.data(o.index(0), Stash::Exists).toBool());
        QVERIFY(QFile::remove(file));
        QVERIFY(!o.data(o.index(0), Stash::Exists).toBool());
        o.emptyOut();
        QCOMPARE(o.count(), 1);
        o.remove(0); o.remove(5);
        QCOMPARE(o.count(), 0);
    }
    void clipboard()
    {
        QTemporaryDir d;
        const auto text = [](const QString &t) { auto m = std::make_unique<QMimeData>(); m->setText(t); return m; };
        const QMimeData blankMessage;
        ClipboardStore s(d.path());
        // Disabled history keeps nothing but restores the copy after the app closes
        QVERIFY(!s.receive(text(u"address"_s).get()));
        QCOMPARE(s.count(), 0);
        std::unique_ptr<QMimeData> back(s.receive(&blankMessage));
        QVERIFY(back);
        QCOMPARE(back->text(), u"address"_s);
        s.setHistory(true);
        s.receive(text(u"jedna"_s).get()); s.receive(text(u"dvě"_s).get()); s.receive(text(u"jedna"_s).get()); s.receive(text(u"  "_s).get());
        QCOMPARE(s.count(), 2);
        QCOMPARE(s.data(s.index(0), ClipboardStore::Text).toString(), u"jedna"_s);
        // A password is not stored or restored, nor is the previous content
        auto secret = text(u"tajné"_s);
        secret->setData(u"x-kde-passwordManagerHint"_s, "secret");
        QVERIFY(!s.receive(secret.get()));
        QCOMPARE(s.count(), 2);
        QVERIFY(!s.receive(&blankMessage));
        QVERIFY(!s.receive(nullptr));
        QMimeData file;
        file.setUrls({QUrl(u"file:///tmp/a.txt"_s)});
        s.receive(&file);
        QCOMPARE(s.count(), 2);
        back.reset(s.receive(&blankMessage));
        QVERIFY(back && back->hasUrls());
        // Same image only once, its file is deleted with the history
        QImage o(8, 6, QImage::Format_RGB32);
        o.fill(Qt::red);
        QMimeData image;
        image.setImageData(o);
        s.receive(&image); s.receive(&image);
        QCOMPARE(s.count(), 3);
        const QString path = s.data(s.index(0), ClipboardStore::Picture).toUrl().toLocalFile();
        QCOMPARE(QImage(path).size(), QSize(8, 6));
        for (int i = 0; i < 60; ++i) s.receive(text(QString::number(i)).get());
        QCOMPARE(s.count(), ClipboardStore::Most);
        QVERIFY(!QFile::exists(path));
        s.prune(QDateTime::currentDateTimeUtc().addSecs(23 * 3600));
        QCOMPARE(s.count(), ClipboardStore::Most);
        s.prune(QDateTime::currentDateTimeUtc().addSecs(25 * 3600));
        QCOMPARE(s.count(), 0);
        s.receive(&image);
        s.setHistory(false);
        QCOMPARE(s.count(), 0);
        QVERIFY(QDir(d.path()).isEmpty());
    }
    void alarms()
    {
        using namespace Alarms;
        const auto time = [](int den, int h, int m, int s = 0) { return QDateTime(QDate(2026, 12, den), QTime(h, m, s)).toUTC(); };
        // Thursday 24 Dec evening: weekday alarm rings Friday, after Friday on Monday
        const Alarm work{u"p"_s, 420, Alarm::Weekdays, true, time(24, 20, 0)};
        QCOMPARE(following(work, time(24, 20, 0)), time(25, 7, 0));
        QCOMPARE(following(work, time(25, 7, 0)), time(28, 7, 0));

        QTemporaryDir d;
        const QString assignment = d.filePath(u"budiky.json"_s), statuses = d.filePath(u"zvoneni.json"_s);
        Assignment z;
        z.alarms = {{u"j"_s, 1210, Alarm::Once, true, time(24, 20, 0)}, work};
        QVERIFY(saveRequest(assignment, z));
        QCOMPARE(loadRequest(assignment).alarms.size(), 2);
        {
            Ringing v(assignment, statuses, false);
            QSignalSpy lapsedSpy(&v, &Ringing::missedSignal);
            v.proved(time(24, 20, 9, 59));
            QVERIFY(!v.somethingRings());
            QCOMPARE(v.upcoming(time(24, 20, 9)), time(24, 20, 10));
            v.proved(time(24, 20, 10));
            QCOMPARE(v.ringing().size(), 1);
            v.terminate(time(24, 20, 11), true);
            QVERIFY(!v.somethingRings());
            v.proved(time(24, 20, 20));
            QVERIFY(!v.somethingRings());
            v.proved(time(24, 20, 21));
            QVERIFY(v.somethingRings());
            QCOMPARE(lapsedSpy.size(), 0);
        }
        {
            // Shell crash while ringing: keeps ringing, not after turned off even if clock moves back
            Ringing v(assignment, statuses, false);
            QVERIFY(v.somethingRings());
            v.terminate(time(24, 20, 22), false);
            v.proved(time(24, 20, 23));
            v.proved(time(24, 20, 9));
            v.proved(time(24, 20, 10));
            QVERIFY(!v.somethingRings());
            QVERIFY(!Alarms::upcoming(z.alarms[0], loadStatuses(statuses).value(u"j"_s), time(24, 20, 23)).isValid());
        }
        {
            Ringing v(assignment, statuses, false);
            QSignalSpy lapsedSpy(&v, &Ringing::missedSignal);
            // Suspended over the morning: reported once, no ringing
            v.proved(time(25, 9, 0));
            v.proved(time(25, 9, 1));
            QVERIFY(!v.somethingRings());
            QCOMPARE(lapsedSpy.size(), 1);
            // Nobody stops it: silent after ten minutes
            v.proved(time(28, 7, 0, 30));
            QVERIFY(v.somethingRings());
            v.proved(time(28, 7, 11));
            QVERIFY(!v.somethingRings());
            QCOMPARE(lapsedSpy.size(), 2);
            v.proved(time(25, 6, 0));
            v.proved(time(25, 7, 0));
            QVERIFY(v.somethingRings());
            QVERIFY(saveRequest(assignment, {}));
            v.proved(time(25, 7, 1));
            QVERIFY(!v.somethingRings());
            QVERIFY(saveRequest(assignment, {{}, {time(25, 12, 5), 300, 0}}));
            v.proved(time(25, 12, 5));
            QVERIFY(v.somethingRings() && v.ringing() == QStringList{QString()});
            v.terminate(time(25, 12, 5, 3), false);
            v.proved(time(25, 12, 5, 4));
            QVERIFY(!v.somethingRings());
            QVERIFY(!v.upcoming(time(25, 12, 6)).isValid());
        }
    }
    void alarmOnTimeChange()
    {
        const QByteArray drive = qgetenv("TZ");
        qputenv("TZ", "Europe/Prague"); tzset();
        using Alarms::Alarm;
        const auto den = [](int m, int d, int h) { return QDateTime(QDate(2026, m, d), QTime(h, 0)); };
        const Alarm b{u"b"_s, 150, Alarms::Alarm::Daily, true, {}};
        // Autumn: 2:30 happens twice, the alarm only once
        const QDateTime autumn = Alarms::following(b, den(10, 24, 20));
        QCOMPARE(autumn.toLocalTime().date(), QDate(2026, 10, 25));
        QCOMPARE(Alarms::following(b, autumn).toLocalTime().date(), QDate(2026, 10, 26));
        // Spring: 2:30 does not exist, rings at a valid time that day
        const QDateTime jaro = Alarms::following(b, den(3, 28, 20));
        QVERIFY(jaro.isValid());
        QCOMPARE(jaro.toLocalTime().date(), QDate(2026, 3, 29));
        drive.isNull() ? qunsetenv("TZ") : qputenv("TZ", drive); tzset();
    }
    void doNotDisturbSchedule()
    {
        const auto time = [](int den, int h, int m) { return QDateTime(QDate(2026, 12, den), QTime(h, m)); };
        auto p = ByClock::latest(time(24, 23, 0), 1320, 420);
        QVERIFY(p && p->beginning && p->when == time(24, 22, 0));
        p = ByClock::latest(time(25, 3, 0), 1320, 420);
        QVERIFY(p && p->beginning && p->when == time(24, 22, 0));
        p = ByClock::latest(time(25, 7, 0), 1320, 420);
        QVERIFY(p && !p->beginning && p->when == time(25, 7, 0));
        // Within one day, before the first start yesterday's end applies
        p = ByClock::latest(time(25, 8, 0), 540, 1020);
        QVERIFY(p && !p->beginning && p->when == time(24, 17, 0));
        QVERIFY(!ByClock::latest(time(25, 8, 0), 540, 540));

        QTemporaryDir d;
        Settings n(d.filePath(u"n.json"_s));
        ByClock c(n, u"doNotDisturb"_s, u"doNotDisturb"_s, false);
        n.apply(u"doNotDisturb"_s, true);
        c.checkNow(time(24, 23, 0));
        QVERIFY(n.value(u"doNotDisturbLast"_s).toString().isEmpty());
        // Suspended past the end: turns off after wake
        n.apply(u"doNotDisturbLast"_s, time(24, 22, 0).toString(Qt::ISODate));
        n.blockSignals(true);
        n.apply(u"doNotDisturbScheduled"_s, true);
        c.checkNow(time(25, 3, 0));
        QVERIFY(n.doNotDisturb());
        c.checkNow(time(25, 9, 30));
        QVERIFY(!n.doNotDisturb());
        n.apply(u"doNotDisturb"_s, true);
        c.checkNow(time(25, 12, 0));
        QVERIFY(n.doNotDisturb());
        // The clock was a month ahead by mistake and returned
        n.apply(u"doNotDisturbLast"_s, time(24, 22, 0).addMonths(1).toString(Qt::ISODate));
        c.checkNow(time(25, 23, 0));
        QCOMPARE(n.value(u"doNotDisturbLast"_s).toString(), time(25, 22, 0).toString(Qt::ISODate));
        // Look syncs right after enabling, even during the day
        ByClock theme(n, u"theme"_s, u"dark"_s, true);
        n.apply(u"themeScheduled"_s, true);
        QVERIFY(n.dark());
        theme.checkNow(time(25, 12, 0));
        QVERIFY(!n.dark());
        theme.checkNow(time(25, 19, 0));
        QVERIFY(n.dark());
    }
    void settingsSurviveRestart()
    {
        QTemporaryDir d;
        const QString f = d.filePath(u"a/nastaveni.json"_s);
        { Settings n(f); QVERIFY(!n.pinnedMenu().contains(u"trial"_s)); n.toggleMenu(u"trial"_s); n.apply(u"dark"_s, false); QVERIFY(n.spaces()); n.apply(u"spaces"_s, false); n.apply(u"foreign"_s, 1); n.apply(u"doNotDisturb"_s, true); QVERIFY(n.doNotDisturb()); n.apply(u"introDone"_s, true); QVERIFY(n.introDone()); n.apply(u"corners"_s, 999); n.apply(u"transparency"_s, u"nesmysl"_s); }
        Settings n(f);
        QVERIFY(n.pinnedMenu().contains(u"trial"_s));
        QVERIFY(!n.dark());
        QVERIFY(!n.spaces());
        QCOMPARE(n.corners(), BoundCorners.most);
        QCOMPARE(n.transparency(), BoundTransparency.defaults);
        QVERIFY(!n.defaultLook());
        n.restoreDefaultLook();
        QVERIFY(n.defaultLook() && n.dark() && n.corners() == BoundCorners.defaults);
        QVERIFY(n.pinnedMenu().contains(u"trial"_s));
    }
    void programsKeepSettings()
    {
        QTemporaryDir d;
        const QString f = d.filePath(u"nastaveni.json"_s);
        Settings shell(f), app(f);
        app.apply(u"tint"_s, u"blue"_s);
        QTRY_COMPARE(shell.tint(), u"blue"_s);
        app.apply(u"corners"_s, 3);
        shell.togglePanel(u"freshOne"_s);
        QTRY_VERIFY(app.pinnedPanel().contains(u"freshOne"_s));
        QTRY_COMPARE(shell.corners(), 3);
        // Corruption at runtime must not crash or reset the look
        QFile s(f); QVERIFY(s.open(QIODevice::WriteOnly)); s.write("{ rozbite"); s.close();
        QTest::qWait(120);
        QCOMPARE(shell.tint(), u"blue"_s);
        app.apply(u"corners"_s, 5);
        QTRY_COMPARE(shell.corners(), 5);
    }
    void damagedSettingsUseBackup()
    {
        QTemporaryDir d;
        const QString f = d.filePath(u"nastaveni.json"_s);
        { Settings n(f); n.toggleMenu(u"prvni"_s); n.toggleMenu(u"druha"_s); }
        QFile s(f); QVERIFY(s.open(QIODevice::WriteOnly)); s.write("{ rozbite"); s.close();
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"damaged"_s));
        Settings n(f);
        QVERIFY(n.pinnedMenu().contains(u"prvni"_s));
        QCOMPARE(QDir(d.path()).entryList({u"*.poskozeno-*"_s}).size(), 1);
    }
    void pinnedConversion()
    {
        QTemporaryDir d; const QString f = d.filePath(u"n.json"_s);
        { QFile s(f); QVERIFY(s.open(QIODevice::WriteOnly)); s.write(R"({"version":1,"dark":false,"pinnedPanel":["org.kde.dolphin","mine","org.kde.kate"]})"); }
        Settings n(f);
        QCOMPARE(n.pinnedPanel(), (QStringList{QStringLiteral(PROJECT_ID) + u".files"_s, u"mine"_s, QStringLiteral(PROJECT_ID) + u".editor"_s}));
        QVERIFY(!n.dark());
        // Version 4 has our Obchod instead of Bazaar
        { QFile s(f); QVERIFY(s.open(QIODevice::WriteOnly)); s.write(R"({"version":3,"wallpaper":"","barva":"kamen","pinnedPanel":["io.github.kolunmi.Bazaar","mine","org.kde.kate"]})"); }
        Settings m(f);
        QCOMPARE(m.pinnedPanel(), (QStringList{QStringLiteral(PROJECT_ID) + u".store"_s, u"mine"_s, u"org.kde.kate"_s}));
    }
    void progresses()
    {
        Progresses p;
        QSignalSpy z(&p, &Progresses::changed);
        const auto say = [](const QVariantMap &v) {
            auto m = QDBusMessage::createSignal(u"/x"_s, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s);
            m.setArguments({u"application://a.b.desktop"_s, v});
            QDBusConnection::sessionBus().send(m);
        };
        say({{u"progress"_s, 0.25}, {u"progress-visible"_s, true}});
        QVERIFY(z.wait(2000));
        QCOMPARE(p.ratios().value(u"a.b"_s).toDouble(), 0.25);
        say({{u"progress"_s, 0.5}});
        QVERIFY(z.wait(2000));
        QCOMPARE(p.ratios().value(u"a.b"_s).toDouble(), 0.5);
        say({{u"progress-visible"_s, false}});
        QVERIFY(z.wait(2000));
        QVERIFY(p.ratios().isEmpty());
        // A crashed app leaves no progress strip
        {
            auto s = QDBusConnection::connectToBus(QDBusConnection::SessionBus, u"druhy"_s);
            auto m = QDBusMessage::createSignal(u"/x"_s, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s);
            m.setArguments({u"application://c.desktop"_s, QVariantMap{{u"progress"_s, 0.1}, {u"progress-visible"_s, true}}});
            s.send(m);
            QVERIFY(z.wait(2000));
            QCOMPARE(p.ratios().size(), 1);
        }
        QDBusConnection::disconnectFromBus(u"druhy"_s);
        QVERIFY(z.wait(2000));
        QVERIFY(p.ratios().isEmpty());
    }
    void colorsByWallpaper()
    {
        const auto fullPath = [](const QColor &c) { QImage o(40, 30, QImage::Format_RGB32); o.fill(c); return o; };
        QCOMPARE(picturePalette(fullPath(QColor(128, 128, 128))), u"stone"_s);
        QCOMPARE(picturePalette(QImage()), QString());
        const QString blue = picturePalette(fullPath(QColor(20, 90, 200))), brown = picturePalette(fullPath(QColor(140, 90, 40)));
        QVERIFY(blue.startsWith(u't') && brown.startsWith(u't') && blue != brown);
        // A custom image brings its colors, returning to our wallpaper restores defaults
        QTemporaryDir d; const QString shot_card = d.filePath(u"o.png"_s), f = d.filePath(u"n.json"_s);
        QVERIFY(fullPath(QColor(20, 90, 200)).save(shot_card));
        {
            Settings n(f);
            n.apply(u"wallpaper"_s, QUrl::fromLocalFile(shot_card));
            QCOMPARE(n.tint(), u"wallpaper"_s); QCOMPARE(n.palette(), blue);
            n.apply(u"tint"_s, u"raspberry"_s); QCOMPARE(n.palette(), u"raspberry"_s);
            n.apply(u"tint"_s, u"wallpaper"_s); QCOMPARE(n.palette(), blue);
            n.apply(u"wallpaper"_s, u""_s); QCOMPARE(n.palette(), u"mint"_s);
        }
        // Older settings with a custom wallpaper; a deleted image must not break anything
        { QFile s(f); QVERIFY(s.open(QIODevice::WriteOnly)); s.write("{\"version\":2,\"tint\":\"kamen\",\"wallpaper\":\"file:/neni.png\"}"); }
        Settings n(f);
        QCOMPARE(n.tint(), u"wallpaper"_s); QCOMPARE(n.palette(), u"mint"_s);
    }
    void appList()
    {
        App a;
        QVERIFY(a.count() > 3);
        const int everything = a.count();
        a.setCategory(u"media"_s);
        QVERIFY(a.count() > 0 && a.count() < everything);
        a.setSearch(u"dolphin"_s);
        QCOMPARE(a.data(a.index(0), App::Id).toString(), u"org.kde.dolphin"_s);
        a.setSearch({}); a.setCategory({});
        QCOMPARE(a.count(), everything);
        QVERIFY(!a.launch(-1));
        QCOMPARE(App::name(u"foreign"_s, u"Cizí"_s), u"Cizí"_s);
        // Pinned: keep order, skip not installed, empty list shows nothing
        a.setOnly({u"org.kde.elisa"_s, u"neexistuje"_s, u"org.kde.dolphin"_s});
        QCOMPARE(a.ids(), (QStringList{u"org.kde.elisa"_s, u"org.kde.dolphin"_s}));
        App generic; generic.setOnly({});
        QCOMPARE(generic.count(), 0);
    }
};
QTEST_GUILESS_MAIN(Core)
#include "core.moc"
