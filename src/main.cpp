#include "db.h"
#include "scan.h"
#include "search.h"
#include "window.h"
#include <QtWidgets/QApplication>

static QTextStream out(stdout);

static const char *word(St s) {
    switch (s) {
    case St::Open: return "default";
    case St::Applied: return "applied";
    case St::Next: return "next start";
    case St::Back: return "reverted, next start";
    case St::Already: return "already set";
    case St::Yours: return "set manually";
    case St::Changed: return "changed since";
    case St::Locked: return "fixed by the system";
    }
    return "";
}

static int fail(const QString &e) { QTextStream(stderr) << "ghost-prefs: " << e << '\n'; return 1; }

static int commandLine(QCoreApplication &app) {
    QCommandLineParser p;
    p.setApplicationDescription("Privacy settings for Firefox and its forks. Without options: the window.");
    p.addHelpOption();
    p.addVersionOption();
    p.addOptions({{"profiles", "Show the browser profiles found."}, {"copy", "Copy the profile for testing."}, {"delete-copy", "Move a copy made by this app to the trash (with --profile)."}, {"search", "Show the lines that fit these words, best first."}, {"status", "Show every line with its state."}, {"override", "Apply the lines given, or all recommended ones."},
                  {"revert", "Restore the old settings of the lines given, or of all."}, {"force", "With --override: also services in use and settings set manually, except the Mozilla account."}, {"check", "Read the settings in effect from the browser and list new ones of this version."},
                  {"new", "Show the new settings found by the last check, to review."}, {"all", "With --new: also those that probably do not concern privacy."}, {"take", "Decide for a new setting: override it, with the proposed value or name=value.", "name"}, {"ignore", "Decide for a new setting: do not change it.", "name"}, {"profile", "Use this profile folder.", "folder"}});
    p.addPositionalArgument("lines", "Names from the first column of --status, or words with --search.", "[line ...]");
    p.process(app);
    const QList<Profile> all = findProfiles();
    if (p.isSet("profiles")) {
        for (const Profile &x : all) out << (x.never ? x.browser + " · " + x.name : x.label()) << (x.never ? "  never used  " : x.running() ? "  open  " : "  closed  ") << (x.standard ? "standard  " : "") << x.path << '\n';
        return all.isEmpty();
    }
    if (p.isSet("search")) {
        const QList<Line> lines = Db::lines();
        Search index;
        index.build(lines);
        const Search::Result r = index.find(p.positionalArguments().join(' '));
        for (const Search::Hit &h : r.hits) out << lines[h.line].id << '\t' << lines[h.line].topic << '\t' << lines[h.line].title << '\n';
        return r.hits.isEmpty();
    }
    Profile prof;
    if (!all.isEmpty() && !all.first().never) prof = all.first();
    if (p.isSet("profile")) {
        const QString d = QDir(p.value("profile")).canonicalPath();
        prof = {};
        for (const Profile &x : all) if (QDir(x.path).canonicalPath() == d) prof = x;
    }
    if (prof.path.isEmpty()) return fail("no used browser profile found");
    if (p.isSet("copy")) {
        QString path;
        if (const QString e = copyProfile(prof, &path); !e.isEmpty()) return fail(e);
        out << path << '\n';
        return 0;
    }
    if (p.isSet("delete-copy")) {
        if (const QString e = removeCopy(prof); !e.isEmpty()) return fail(e);
        return 0;
    }
    const QList<Line> lines = Db::lines();
    if (lines.isEmpty()) return fail("list of settings not found");
    Store store(prof, lines);
    store.setKnown(Db::loadScan(prof), {});
    store.settle();
    if (const QString x = store.retire(); !x.isEmpty()) QTextStream(stderr) << x << '\n';
    const QStringList ask = p.positionalArguments();
    for (const QString &a : ask) if (std::none_of(lines.begin(), lines.end(), [&](const Line &l) { return l.id == a; })) return fail("unknown line: " + a);

    if (p.isSet("override") && ask.contains("strict") && ask.contains("private-protection")) return fail("strict and private-protection contradict each other, choose one");
    if (p.isSet("override")) {
        QList<QPair<Line, Setting>> list;
        for (const Line &l : lines)
            for (const Setting &s : l.settings) {
                if (ask.isEmpty() ? !l.tick : !ask.contains(l.id)) continue;
                const QString why = store.reason(l, s);
                const St x = store.state(s);
                if (why.isEmpty() || (p.isSet("force") && l.hold.isEmpty() && s.write != "show" && x != St::Locked && !store.untouchable(s))) { if (store.needs(s, !ask.isEmpty())) list << qMakePair(l, s); }
                else out << "left out: " << s.name << " (" << why << ")\n";
            }
        int n = 0;
        if (const QString e = store.override_(list, &n); !e.isEmpty()) return fail(e);
        if (!store.note.isEmpty()) out << store.note << '\n';
        if (const QStringList old = store.leftovers(); !old.isEmpty()) {
            QStringList kept;
            int k = 0;
            if (const QString e = store.revert(old, &k, &kept); !e.isEmpty()) return fail(e);
            out << k - kept.size() << " settings of earlier versions restored\n";
            for (const QString &x : kept) out << "not restored, changed since: " << x << '\n';
        }
        out << n << " settings written, in effect after the next start of the browser" << (prof.running() ? " (it is open now)" : "") << '\n';
        return 0;
    }
    if (p.isSet("revert")) {
        QStringList names, kept;
        for (const Line &l : lines) for (const Setting &s : l.settings) if (ask.isEmpty() || ask.contains(l.id)) names << s.name;
        if (ask.isEmpty()) names << store.leftovers();
        int n = 0;
        if (const QString e = store.revert(names, &n, &kept); !e.isEmpty()) return fail(e);
        out << n << " settings restored" << (prof.running() ? ", in effect after the next start of the browser (it is open now)" : "") << '\n';
        for (const QString &k : kept) out << "not restored, changed since: " << k << '\n';
        return 0;
    }
    const auto review = [&] {
        const auto fresh = Db::fresh(store.known(), lines, p.isSet("all"));
        for (const Delta &d : fresh) out << "new: " << d.name << '\t' << d.def << " -> " << (d.value.isEmpty() ? "?" : d.value) << '\t' << d.topic << '\t' << d.why << '\n';
        out << fresh.size() << " new settings to review\n";
    };
    if (p.isSet("new")) { review(); return 0; }
    if (p.isSet("take") || p.isSet("ignore")) {
        auto d = Db::decisions();
        const auto fresh = Db::fresh(store.known(), lines, true);
        for (const char *w : {"take", "ignore"})
            for (const QString &a : p.values(w)) {
                const QString n = a.section('=', 0, 0);
                const auto x = std::find_if(fresh.begin(), fresh.end(), [&](const Delta &y) { return y.name == n; });
                if (x == fresh.end()) return fail("not among the new settings: " + n);
                const QString v = a.contains('=') ? a.section('=', 1) : x->value;
                if (*w == 't' && !validValue(x->type, v)) return fail(n + " needs a value of the kind " + x->type + ": " + n + "=value");
                d[n] = {*w == 't' ? "override" : "ignore", x->type, x->def, prof.version, v, x->topic, x->after};
            }
        Db::decide(d);
        return 0;
    }
    if (p.isSet("check")) {
        Scan scan(prof, store.probe());
        QString error;
        QEventLoop loop;
        QObject::connect(&scan, &Scan::finished, &loop, [&](const QString &e) { error = e; loop.quit(); }, Qt::QueuedConnection);
        scan.start();
        loop.exec();
        if (!error.isEmpty()) return fail(error);
        Db::saveScan(prof, scan.known);
        Device::measure(prof).save();
        store.setKnown(scan.known, scan.effective);
        int good = 0, bad = 0;
        for (const Line &l : lines)
            for (const Setting &s : l.settings)
                if (store.ours(s.name) && !(store.unlisted(s) && store.effective(s.name).isEmpty())) {
                    const bool ok = store.effective(s.name) == s.value;
                    ++(ok ? good : bad);
                    if (!ok) out << "NOT in use: " << s.name << " is " << store.effective(s.name) << '\n';
                }
        out << prof.browser << ' ' << scan.version << ": " << scan.known.size() << " settings read; applied: " << good << " in effect, " << bad << " not\n";
        review();
        return 0;
    }
    for (const Line &l : lines)
        for (const Setting &s : l.settings) out << l.id << '\t' << l.level << '\t' << (l.tick ? "selected" : "-") << '\t' << word(store.state(s)) << '\t' << s.name << '\t' << store.reason(l, s) << '\t' << (l.to.isEmpty() ? "-" : l.to) << '\n';
    return 0;
}

int main(int argc, char **argv) {
    QCoreApplication::setApplicationName("ghost-prefs");
    QCoreApplication::setApplicationVersion(VERSION);
    if (argc == 2 && !qstrcmp(argv[1], "--sleep-tabs")) return Sleep::run();      // the service
    if (argc > 1) {
        QCoreApplication app(argc, argv);
        Sleep::retire();
        return commandLine(app);
    }
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);          // KDE's own message windows crash when they are closed with the X
    QApplication app(argc, argv);
    QApplication::setApplicationDisplayName("Ghost_Prefs");
    QApplication::setDesktopFileName("ghost-prefs");
    QApplication::setWindowIcon(QIcon::fromTheme("ghost-prefs"));
    Sleep::retire();
    Window w;
    w.show();
    return app.exec();
}
