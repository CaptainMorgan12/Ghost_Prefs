#pragma once
#include "core.h"
#include "device.h"

// Database of the app: what the browser said about itself, and what the user decided about new settings. Small text files in storeDir().
struct Db {
    static QString scanFile(const Profile &p) { return storeDir() + "/scan-" + QString(p.browser + '-' + p.version + '-' + p.build).replace(QRegularExpression("[^A-Za-z0-9.-]"), "_") + ".tsv"; }
    static void saveScan(const Profile &p, const QMap<QString, Known> &k) {
        QSaveFile f(scanFile(p));
        if (!f.open(QIODevice::WriteOnly)) return;
        for (auto i = k.begin(); i != k.end(); ++i) f.write(QStringList{i.key(), i->type, i->def, i->locked ? "locked" : ""}.join('\t').toUtf8() + '\n');
        f.commit();
    }
    static QMap<QString, Known> loadScan(const Profile &p) {
        QMap<QString, Known> k;
        QFile f(scanFile(p));
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &l : f.readAll().split('\n')) if (const QStringList x = QString::fromUtf8(l).split('\t'); x.size() == 4) k[x[0]] = Known{x[1], x[2], x[3] == "locked"};
        if (k.value("remote.prefs.recommended.applied").def == "true") k.clear();      // read by 0.3.14 or older with Firefox 162: wrong defaults, Check reads them again
        return k;
    }
    static QString decisionFile() { return storeDir() + "/decisions.tsv"; }
    struct Decision { QString action, type, def, version, value, topic, after; };
    static QMap<QString, Decision> decisions() {                 // name -> what the user decided: ignore or override
        QMap<QString, Decision> d;
        QFile f(decisionFile());
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &l : f.readAll().split('\n')) if (const QStringList x = QString::fromUtf8(l).split('\t'); x.size() == 8) d[x[0]] = {x[1], x[2], x[3], x[4], x[5], x[6], x[7]};
        return d;
    }
    static void decide(const QMap<QString, Decision> &d) {
        QSaveFile f(decisionFile());
        if (!f.open(QIODevice::WriteOnly)) return;
        for (auto i = d.begin(); i != d.end(); ++i) f.write(QStringList{i.key(), i->action, i->type, i->def, i->version, i->value, i->topic, i->after}.join('\t').toUtf8() + '\n');
        f.commit();
    }
    static QSet<QString> knownNames() {
        static const QSet<QString> s = names("known.tsv");
        return s;
    }
    static QSet<QString> names(const QString &file) {
        QSet<QString> s;
        QFile f(dataFile(file));
        if (f.open(QIODevice::ReadOnly)) for (const QByteArray &l : f.readAll().split('\n')) if (!l.startsWith('#')) s << QString::fromUtf8(l).section('\t', 0, 0);
        return s;
    }
    static QString explain(const QString &name) {                 // what the developers of Firefox wrote about it in the source code
        static const auto all = [] {
            QHash<QString, QString> h;
            QFile f(dataFile("explain.tsv"));
            if (f.open(QIODevice::ReadOnly)) for (const QByteArray &l : f.readAll().split('\n')) if (!l.startsWith('#')) if (const QStringList x = QString::fromUtf8(l).split('\t'); x.size() == 3) h[x[0]] = x[1];
            return h;
        }();
        return all.value(name);
    }
    static QString reason(const QString &name) {                  // why it is not on the list
        static const auto all = [] {
            QHash<QString, QString> h;
            QFile f(dataFile("reasons.tsv"));
            if (f.open(QIODevice::ReadOnly)) for (const QByteArray &l : f.readAll().split('\n')) if (!l.startsWith('#') && l.contains('\t')) h[QString::fromUtf8(l).section('\t', 0, 0)] = QString::fromUtf8(l).section('\t', 1, 1);
            return h;
        }();
        return all.value(name);
    }
    static bool reviewed(const QString &name) {                   // of another version of Firefox, reviewed, with the result in reasons.tsv
        static const QSet<QString> all = names("known-other.tsv");
        return all.contains(name) && !reason(name).isEmpty();
    }
    static QString source(const QString &name) { return "https://searchfox.org/firefox-release/search?q=" + QString::fromLatin1(QUrl::toPercentEncoding(name)); }
    static QList<Delta> fresh(const QMap<QString, Known> &scan, const QList<Line> &lines, bool all = false) {      // to review: unknown to the list, not decided yet, may concern privacy
        QSet<QString> seen = knownNames() + names("known-other.tsv");
        for (const Line &l : lines) for (const Setting &s : l.settings) seen << s.name;
        for (const QString &n : decisions().keys()) seen << n;
        QList<Delta> d = scan.isEmpty() ? QList<Delta>() : newSettings(scan, seen, lines);
        if (!all) d.erase(std::remove_if(d.begin(), d.end(), [](const Delta &x) { return x.score < 3; }), d.end());
        return d;
    }
    static QSet<QString> named(const QList<Line> &lines) {
        QSet<QString> s;
        for (const Line &l : lines) if (l.level != "own") for (const Setting &x : l.settings) s << x.name;
        return s;
    }
    static QList<Line> lines() {                                  // our list, and in the matching topic behind the line it belongs to what the user added
        QList<Line> l = readLines(dataFile("settings.tsv"));
        for (Line &x : l) if (x.id == "memory-budget") Device::load().apply(&x);
        const auto d = decisions();
        const QSet<QString> listed = named(l);                    // added by hand once, part of the list since: only there
        for (auto i = d.begin(); i != d.end(); ++i) {
            if (i->action != "override" || listed.contains(i.key())) continue;
            Line x;
            x.id = "own:" + i.key(), x.topic = i->topic, x.title = i.key(), x.level = "own", x.tick = true;
            x.benefit = "Manually added." + (i->version.isEmpty() ? QString() : " New in version " + i->version + ".") + (reason(i.key()).isEmpty() ? QString() : " Reviewed: " + reason(i.key()));
            if (reviewed(i.key())) x.source = "source code of Firefox"; else x.risk = "The effect is untested.";
            x.settings << Setting{i.key(), i->type, i->value, i->def, "fixed", {}, i.key()};
            qsizetype at = -1;
            for (qsizetype k = 0; k < l.size(); ++k) if (l[k].id == i->after || (l[k].topic == i->topic && (at < 0 || l[at].id != i->after))) at = k;
            l.insert(at + 1, x);
        }
        return l;
    }
};
