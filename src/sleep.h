#pragma once
#include <QtCore/QtCore>
#include <dirent.h>
#include <poll.h>
#include <sys/inotify.h>
#include <unistd.h>
#include "core.h"

// Tabs in the background go to sleep instead of being unloaded: their memory is moved out (compressed, or to the swap space of the system) and comes back by itself when the tab is selected.
// Runs as a service of the user (ghost-prefs --sleep-tabs). Closes nothing, changes no file. The work is done by ghost-prefs-pageout (process_madvise, Linux 5.10 and newer).
// NEVER through /proc/<pid>/reclaim, which 0.3.10 to 0.3.17 used where the kernel has it (FuriOS, 4.19): the device can restart.
struct Sleep {
    static constexpr const char *SERVICE = "ghost-prefs-tabs.service";
    static bool possible() { static const bool yes = find(); return yes; }
    static bool find() { return qEnvironmentVariableIsSet("GHOST_PREFS_RECLAIM") ? qEnvironmentVariableIntValue("GHOST_PREFS_RECLAIM") : !old() && QFile::exists("/run/systemd/system") && read("/proc/swaps").count('\n') > 1 && QFile::exists(helper()) && QProcess::execute(helper(), {"--test"}) == 0; }
    static bool old() {                            // Linux before 5.10, FuriOS among them. GHOST_PREFS_RECLAIM is for tests: 0 not possible, 1 possible, old
        static const bool yes = qEnvironmentVariableIsSet("GHOST_PREFS_RECLAIM") ? qgetenv("GHOST_PREFS_RECLAIM") == "old" : QVersionNumber::fromString(QSysInfo::kernelVersion()) < QVersionNumber(5, 10);
        return yes;
    }
    static QString why() {
        const bool fault = qgetenv("GHOST_PREFS_RECLAIM") == "old" || QFile::exists("/proc/self/reclaim");
        return fault ? "Sleeping tabs are not available on this device, because a fault in its version of Linux (" + QSysInfo::kernelVersion().section('.', 0, 1) + ") can make it restart when tabs are moved out of memory." : QString("Sleeping tabs are not available on this device, because they need Linux 5.10 or newer.");
    }
    static QString failed() { return "The service for sleeping tabs could not be stopped: systemctl --user disable --now " + QString(SERVICE); }
    static void retire() { if (old() && enabled()) enable(false); }      // applied with 0.3.17 or older
    static QString helper() { return qEnvironmentVariable("GHOST_PREFS_PAGEOUT", "/usr/libexec/ghost-prefs-pageout"); }
    static bool enabled() { const QFileInfo i(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/systemd/user/default.target.wants/" + SERVICE); return i.isSymLink() || i.exists(); }
    static QString systemctl() { return qEnvironmentVariable("GHOST_PREFS_SYSTEMCTL", "systemctl"); }
    static bool enable(bool on) {
        QProcess p;
        p.start(systemctl(), {"--user", on ? "enable" : "disable", "--now", SERVICE});
        return p.waitForFinished(20000) && enabled() == on;
    }

    static int after(int total) { return total <= 8700 ? 90 : total <= 17400 ? 900 : 3600; }      // seconds in the background before a tab goes to sleep: the more memory (MB), the later
    static QString time(int seconds) { return seconds < 120 ? "1.5 minutes" : seconds < 3600 ? QString("%1 minutes").arg(seconds / 60) : "one hour"; }
    static QPair<int, int> memory() {              // MB: all, available
        int all = 0, free = 0;
        for (const QByteArray &l : read("/proc/meminfo").split('\n')) { const int mb = int(l.simplified().split(' ').value(1).toLongLong() / 1024); if (l.startsWith("MemTotal:")) all = mb; if (l.startsWith("MemAvailable:")) free = mb; }
        return {all, free};
    }
    static bool isTab(QByteArray line) {           // the parts are separated by zeros (Firefox 153) or by spaces (151)
        const QList<QByteArray> c = line.replace('\0', ' ').simplified().split(' ');
        return c.size() > 2 && c.first().contains("firefox") && c.contains("-contentproc") && c.last() == "tab";
    }

    // Returns when a browser is open. Until then nothing runs: the system reports the first file that a browser makes in the folder of its profile.
    static QList<Profile> await() {
        for (;;) {
            const int fd = inotify_init1(IN_CLOEXEC);
            const QList<Profile> all = findProfiles();
            QSet<QString> dirs;
            for (const Profile &p : all) dirs << p.path << QFileInfo(p.path).path();      // the folder above: new profiles
            if (dirs.isEmpty()) dirs << QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
            for (const QString &d : std::as_const(dirs)) inotify_add_watch(fd, QFile::encodeName(d).constData(), IN_CREATE | IN_MOVED_TO | IN_ONLYDIR);
            const bool is = open(all);              // after the watch was set: no start is missed
            pollfd f{fd, POLLIN, 0};
            if (!is) while (::poll(&f, 1, -1) < 0 && errno == EINTR) {}
            ::close(fd);
            if (is) return all;
            QThread::sleep(2);                      // the browser takes hold of its profile
        }
    }
    static bool open(const QList<Profile> &all) { for (const Profile &p : all) if (p.running()) return true; return false; }

    static int run() {
        if (old()) {                               // still switched on by 0.3.17 or older: ends at once and does not start again with the next session
            if (enabled()) QProcess::execute(systemctl(), {"--user", "disable", SERVICE});
            return 0;
        }
        QHash<int, bool> known;                    // process -> a tab?
        QHash<int, qint64> since;                  // in the background since
        QSet<int> done, seen;                      // done: asleep, not touched again until the tab was selected
        QHash<int, int> owner;                     // process -> main process of its browser
        QSet<int> marks;                           // browsers that mark their tabs: one below 200 was seen. Without it the visible tab could not be told apart
        const QByteArray only = qgetenv("GHOST_PREFS_GROUP");      // for tests: one browser only
        QElapsedTimer clock;
        clock.start();
        qint64 last = 0, look = -300000;
        QList<Profile> profiles = await();
        busy();
        for (;;) {
            if (!open(profiles)) profiles = await(), look = -300000;      // closed
            const qint64 now = clock.elapsed();
            const bool all = now - look >= 300000;          // everything every five minutes, otherwise only new processes
            if (all) look = now;
            QSet<int> here;
            if (DIR *d = opendir("/proc")) {
                while (const dirent *e = readdir(d)) if (const int p = atoi(e->d_name)) here << p;
                closedir(d);
            }
            for (int p : known.keys()) if (!here.contains(p)) known.remove(p), since.remove(p), done.remove(p), owner.remove(p);
            for (int p : std::as_const(here)) if (!known.contains(p) && (all || !seen.contains(p))) if ((known[p] = tab(p))) owner[p] = browser(p);
            for (int p : QSet<int>(marks)) if (!here.contains(p)) marks.remove(p);
            seen = here;
            QList<QPair<int, int>> due;                     // MB, process
            bool any = false;
            const auto [all_, free] = memory();
            const qint64 wait = qEnvironmentVariableIsSet("GHOST_PREFS_AFTER") ? qEnvironmentVariableIntValue("GHOST_PREFS_AFTER") * 1000 : free < all_ / 4 ? 90000 : after(all_) * 1000;      // sooner while memory is getting short
            for (auto i = known.begin(); i != known.end(); ++i) {
                if (!i.value() || (!only.isEmpty() && !read(QString("/proc/%1/cgroup").arg(i.key())).contains(only))) continue;
                if (read(QString("/proc/%1/oom_score_adj").arg(i.key())).trimmed().toInt() < 200) { since.remove(i.key()), done.remove(i.key()), marks << owner.value(i.key()); continue; }      // Firefox itself marks tabs in the background; visible ones, sound and calls have less
                any = true;
                if (!since.contains(i.key())) since[i.key()] = now;
                if (done.contains(i.key()) || now - since[i.key()] < wait || !marks.contains(owner.value(i.key()))) continue;
                if (const int mb = used(i.key()); mb >= 20) due << qMakePair(mb, i.key());
            }
            std::sort(due.rbegin(), due.rend());            // the largest first, one at a time
            const bool calm = busy() < 0.4;
            const bool saving = sysconf(_SC_NPROCESSORS_ONLN) * 2 < sysconf(_SC_NPROCESSORS_CONF);      // most cores switched off: the screen is off, nobody waits for memory
            if (!due.isEmpty() && (free < all_ * 15 / 100 || (!saving && (calm || now - last >= 120000)))) {      // waits while the device is busy, then works at normal priority: a tab must not be stuck half asleep when it is selected
                done << due.first().second;
                out(due.first().second);
                last = clock.elapsed();
                busy();
            }
            QThread::sleep(saving && free >= all_ * 15 / 100 ? 120 : due.size() > 1 ? 8 : any ? 30 : 60);
        }
    }

private:
    static void out(int p) { QProcess::execute(helper(), {QString::number(p)}); }
    static QByteArray read(const QString &path) { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    static bool tab(int p) { return isTab(read(QString("/proc/%1/cmdline").arg(p))); }
    static int browser(int p) {                    // up the family tree to the first process that is not a helper of the browser
        for (int k = 0; k < 8 && read(QString("/proc/%1/cmdline").arg(p)).contains("-contentproc"); ++k) p = read(QString("/proc/%1/stat").arg(p)).split(')').last().simplified().split(' ').value(1).toInt();
        return p;
    }
    static int used(int p) { for (const QByteArray &l : read(QString("/proc/%1/status").arg(p)).split('\n')) if (l.startsWith("RssAnon:")) return int(l.simplified().split(' ').value(1).toLongLong() / 1024); return 0; }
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
