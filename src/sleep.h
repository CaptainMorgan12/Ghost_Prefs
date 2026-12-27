#pragma once
#include <QtCore/QtCore>
#include <unistd.h>

// Tabs in the background go to sleep instead of being unloaded: their memory is moved out (compressed, or to the swap space of the system) and comes back by itself when the tab is selected.
// Runs as a service of the user (ghost-prefs --sleep-tabs). Closes nothing, changes no file. Needs a kernel with /proc/<pid>/reclaim, as on many phones.
struct Sleep {
    static constexpr const char *SERVICE = "ghost-prefs-tabs.service";
    static bool possible() { return qEnvironmentVariableIsSet("GHOST_PREFS_RECLAIM") ? qEnvironmentVariableIntValue("GHOST_PREFS_RECLAIM") : QFile::exists("/proc/self/reclaim") && QFile::exists("/run/systemd/system") && read("/proc/swaps").count('\n') > 1; }
    static bool enabled() { const QFileInfo i(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/systemd/user/default.target.wants/" + SERVICE); return i.isSymLink() || i.exists(); }
    static bool enable(bool on) {
        QProcess p;
        p.start(qEnvironmentVariable("GHOST_PREFS_SYSTEMCTL", "systemctl"), {"--user", on ? "enable" : "disable", "--now", SERVICE});
        return p.waitForFinished(20000) && enabled() == on;
    }

    static bool isTab(QByteArray line) {           // the parts are separated by zeros (Firefox 153) or by spaces (151)
        const QList<QByteArray> c = line.replace('\0', ' ').simplified().split(' ');
        return c.size() > 2 && c.first().contains("firefox") && c.contains("-contentproc") && c.last() == "tab";
    }

    static int run() {
        QHash<int, bool> known;                    // process -> a tab?
        QHash<int, qint64> since;                  // in the background since
        QSet<int> done, seen;                      // done: asleep, not touched again until the tab was selected
        QElapsedTimer clock;
        clock.start();
        qint64 last = 0, look = -300000;
        busy();
        for (;;) {
            const qint64 now = clock.elapsed();
            const bool all = now - look >= 300000;          // everything every five minutes, otherwise only new processes
            if (all) look = now;
            QSet<int> here;
            for (const QString &d : QDir("/proc").entryList({"[0-9]*"}, QDir::Dirs)) here << d.toInt();
            for (int p : known.keys()) if (!here.contains(p)) known.remove(p), since.remove(p), done.remove(p);
            for (int p : std::as_const(here)) if (!known.contains(p) && (all || !seen.contains(p))) known[p] = tab(p);
            seen = here;
            QList<QPair<int, int>> due;                     // MB, process
            bool any = false;
            for (auto i = known.begin(); i != known.end(); ++i) {
                if (!i.value()) continue;
                if (read(QString("/proc/%1/oom_score_adj").arg(i.key())).trimmed().toInt() < 200) { since.remove(i.key()), done.remove(i.key()); continue; }      // Firefox itself marks tabs in the background; visible ones, sound and calls have less
                any = true;
                if (!since.contains(i.key())) since[i.key()] = now;
                if (done.contains(i.key()) || now - since[i.key()] < 90000) continue;
                if (const int mb = memory(i.key()); mb >= 20) due << qMakePair(mb, i.key());
            }
            std::sort(due.rbegin(), due.rend());            // the largest first, one at a time
            const bool calm = busy() < 0.4;
            const bool saving = sysconf(_SC_NPROCESSORS_ONLN) * 2 < sysconf(_SC_NPROCESSORS_CONF);      // most cores switched off: the screen is off, nobody waits for memory
            if (!due.isEmpty() && (memoryShort() || (!saving && (calm || now - last >= 120000)))) {      // waits while the device is busy, then works at normal priority: a tab must not be stuck half asleep when it is selected
                done << due.first().second;
                QFile f(QString("/proc/%1/reclaim").arg(due.first().second));
                if (f.open(QIODevice::WriteOnly)) f.write("anon"), f.close();
                last = clock.elapsed();
                busy();
            }
            QThread::sleep(due.size() > 1 ? 8 : any ? 30 : 60);
        }
    }

private:
    static QByteArray read(const QString &path) { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    static bool tab(int p) { return isTab(read(QString("/proc/%1/cmdline").arg(p))); }
    static int memory(int p) { for (const QByteArray &l : read(QString("/proc/%1/status").arg(p)).split('\n')) if (l.startsWith("RssAnon:")) return int(l.simplified().split(' ').value(1).toLongLong() / 1024); return 0; }
    static bool memoryShort() {
        qint64 all = 0, free = 0;
        for (const QByteArray &l : read("/proc/meminfo").split('\n')) { const qint64 v = l.simplified().split(' ').value(1).toLongLong(); if (l.startsWith("MemTotal:")) all = v; if (l.startsWith("MemAvailable:")) free = v; }
        return free < all * 15 / 100;
    }
    static double busy() {                         // share of time the processor worked since the last call
        static qint64 idle = 0, total = 0;
        const QList<QByteArray> v = read("/proc/stat").split('\n').value(0).simplified().split(' ');
        qint64 i = v.value(4).toLongLong() + v.value(5).toLongLong(), t = 0;
        for (int k = 1; k < 9; ++k) t += v.value(k).toLongLong();
        const double b = t > total ? 1 - double(i - idle) / double(t - total) : 1;
        idle = i, total = t;
        return b;
    }
};
