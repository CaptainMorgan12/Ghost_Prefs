#pragma once
#include "core.h"
#include "sleep.h"

// What Check finds out about the device, for settings that depend on it. Read on the device, kept in storeDir(), never sent.
struct Device {
    int total = 0, others = 0, percent = 0;      // memory in MB: all of it, used by other programs; percent: free memory below which tabs sleep
    bool zfs = false;
    static QString file() { return storeDir() + "/device.tsv"; }
    static int budget(int total) { return qMax(1000, total / 5); }            // a fifth of the memory for the browser, measured on a phone with 7.5 GB
    static int threshold(int total, int others) { return total <= 0 ? 0 : qBound(30, int((total - others - budget(total)) * 100. / total + 0.5), 60); }
    static Device measure(const Profile &p) {
        Device d;
        QFile f(qEnvironmentVariable("GHOST_PREFS_MEMINFO", "/proc/meminfo"));
        int available = 0;
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &l : f.readAll().split('\n')) {
                const int mb = int(l.simplified().split(' ').value(1).toLongLong() / 1024);
                if (l.startsWith("MemTotal:")) d.total = mb;
                if (l.startsWith("MemAvailable:")) available = mb;
            }
        if (!available) d.total = 0;               // the browser could not see that memory is short either
        d.others = qMax(0, d.total - available - browser(p));
        d.zfs = QFile::exists("/proc/spl/kstat/zfs/arcstats");                // its cache counts as used memory there: tabs would sleep without need (Mozilla bug 1780058)
        d.percent = threshold(d.total, d.others);
        if (const Device old = load(); old.total == d.total && old.percent && qAbs(old.percent - d.percent) <= 10) d.percent = old.percent, d.others = old.others;      // small differences from day to day do not change what is applied
        return d;
    }
    static int browser(const Profile &p) {         // memory of all its processes, what they share counted once
        const QString dir = QFileInfo(p.dir).canonicalFilePath();
        qint64 kb = 0;
        if (!dir.isEmpty())
            for (const QString &pid : QDir("/proc").entryList({"[0-9]*"}, QDir::Dirs)) {
                if (!QFileInfo("/proc/" + pid + "/exe").symLinkTarget().startsWith(dir + '/')) continue;
                QFile f("/proc/" + pid + "/smaps_rollup");
                if (f.open(QIODevice::ReadOnly)) for (const QByteArray &l : f.readAll().split('\n')) if (l.startsWith("Pss:")) kb += l.simplified().split(' ').value(1).toLongLong();
            }
        return int(kb / 1024);
    }
    void save() const {
        QSaveFile f(file());
        if (f.open(QIODevice::WriteOnly)) f.write(QString("total\t%1\nothers\t%2\npercent\t%3\nzfs\t%4\n").arg(total).arg(others).arg(percent).arg(zfs ? 1 : 0).toUtf8()), f.commit();
    }
    static Device load() {
        Device d;
        QFile f(file());
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &l : f.readAll().split('\n')) {
                const QByteArray k = l.split('\t').value(0);
                const int v = l.split('\t').value(1).toInt();
                if (k == "total") d.total = v;
                if (k == "others") d.others = v;
                if (k == "percent") d.percent = v;
                if (k == "zfs") d.zfs = v;
            }
        return d;
    }
    void asleep(Line *l) const {                   // the better way, where the system can do it: tabs sleep, unloading only when memory is nearly used up
        l->title = "Put unused tabs to sleep", l->group = true, l->tick = true;
        l->benefit = "With many tabs, Firefox takes most of the memory of a small device, and other programs such as navigation lack it. With Override, a tab not used for 1.5 minutes is moved out of memory. It stays open and signed in and comes back without loading when selected. The visible tab and tabs with sound or calls are left alone.";
        l->risk = "A sleeping tab needs a moment to appear. Putting it to sleep takes processor time once, about 3 seconds for a large tab on a phone. A small service of the user runs in the background.";
        QList<Setting> s{{"ghost-prefs.sleep-tabs", "bool", "true", "false", "service", {}, "Service that puts tabs to sleep"}};
        for (const Setting &x : l->settings) if (x.name != "browser.tabs.min_inactive_duration_before_unload") s << x;
        for (Setting &x : s) if (x.name.endsWith("threshold_percent")) x.value = "20", x.what = "Unload tabs only when less than this is free, in percent";
        l->settings = s;
        l->device = "The system of this device can move single tabs out of memory. Measured on a phone with 7.5 GB: 2.6 GB with all tabs loaded, 1.2 GB with the unused ones asleep.";
    }
    void apply(Line *l) const {                    // the line about memory: value, and whether it fits this device
        if (Sleep::possible()) return asleep(l);
        const auto gb = [](int mb) { return QString::number(mb / 1024., 'f', 1) + " GB"; };
        l->group = true;
        const bool checked = QFile::exists(file());
        for (Setting &s : l->settings) if (s.value == "@budget") s.value = percent ? QString::number(percent) : QString();
        if (!checked) l->hold = "Available after Check.";
        else if (!total) l->hold = "Not available: this system does not report its free memory.";
        else if (zfs) l->hold = "Not available: with ZFS, the free memory is reported too low, and tabs would be unloaded without need.";
        if (checked && total) l->device = QString("%1 of memory, other programs use about %2. The budget for the browser is about %3: unused tabs are unloaded while less than %4 % of the memory are free.").arg(gb(total), gb(others), gb(budget(total))).arg(percent);
        l->tick = false;                           // unloading is the last resort: optional
    }
};
