#include "core.h"
#include "sleep.h"
#include <fcntl.h>
#include <unistd.h>
#include <memory>

static const char *BEGIN = "// >>> Ghost_Prefs: written by the app, do not edit between these two lines";
static const char *END = "// <<< Ghost_Prefs";

// ---------------------------------------------------------------- values

static QString quoted(const QString &s) {
    QString o = "\"";
    for (QChar c : s) {
        if (c == '"' || c == '\\') o += '\\', o += c;
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else o += c;
    }
    return o + '"';
}

QString normal(const QString &raw) {
    const QString r = raw.trimmed();
    if (r.size() < 2 || (r[0] != '"' && r[0] != '\'')) return r;
    QString o;
    for (int i = 1; i < r.size() - 1; ++i) {
        if (r[i] != '\\') { o += r[i]; continue; }
        const QChar c = r[++i];
        if (c == 'n') o += '\n';
        else if (c == 'r') o += '\r';
        else if (c == 'x' || c == 'u') { const int n = c == 'x' ? 2 : 4; o += QChar(r.mid(i + 1, n).toUShort(nullptr, 16)); i += n; }
        else o += c;
    }
    return quoted(o);
}

Prefs parsePrefs(const QByteArray &text) {     // finds user_pref("name", value); outside of comments
    Prefs out;
    const QString t = QString::fromUtf8(text);
    static const QRegularExpression re(R"re(//[^\n]*|/\*.*?\*/|user_pref\s*\(\s*(["'])((?:(?!\1).)+)\1\s*,\s*("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|[^\s)]+)\s*\)\s*;)re",
                                       QRegularExpression::DotMatchesEverythingOption);
    for (auto i = re.globalMatch(t); i.hasNext();) {
        const auto m = i.next();
        if (!m.captured(2).isEmpty()) out[m.captured(2)] = normal(m.captured(3));
    }
    return out;
}

// ---------------------------------------------------------------- files

static QByteArray readAll(const QString &f) {
    QFile x(f);
    return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray();
}

static QString writeAll(const QString &f, const QByteArray &b) {
    const bool fresh = !QFile::exists(f);
    QSaveFile x(f);
    if (!x.open(QIODevice::WriteOnly) || x.write(b) != b.size()) return QString("Cannot write %1: %2").arg(f, x.errorString());
    if (fresh) x.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    return x.commit() ? QString() : QString("Cannot write %1: %2").arg(f, x.errorString());
}

static QMap<QString, QString> ini(const QString &f) {   // first value of each key is enough here
    QMap<QString, QString> m;
    for (const QByteArray &l : readAll(f).split('\n')) {
        const int e = l.indexOf('=');
        if (e > 0 && !m.contains(l.left(e))) m[l.left(e)] = QString::fromUtf8(l.mid(e + 1)).trimmed();
    }
    return m;
}

QString storeDir() {
    const QString d = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/ghost-prefs";
    QDir().mkpath(d);
    return d;
}

QString dataFile(const QString &name) {
    for (const QString &d : {qEnvironmentVariable("GHOST_PREFS_DATA"), QCoreApplication::applicationDirPath() + "/../share/ghost-prefs", QStringLiteral("/usr/share/ghost-prefs")})
        if (!d.isEmpty() && QFile::exists(d + '/' + name)) return d + '/' + name;
    return {};
}

// ---------------------------------------------------------------- profiles

// Firefox holds this lock as long as the profile is open. Taking it ourselves keeps the browser out while we write.
struct ProfileLock {
    int fd = -1;
    bool held = false;
    explicit ProfileLock(const QString &path) {
        fd = ::open(QFile::encodeName(path + "/.parentlock").constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
        struct flock l {};
        l.l_type = F_WRLCK;
        held = fd >= 0 && fcntl(fd, F_SETLK, &l) == 0;
    }
    ~ProfileLock() { if (fd >= 0) ::close(fd); }
};

qint64 Profile::pid() const {
    const int fd = ::open(QFile::encodeName(path + "/.parentlock").constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    struct flock l {};
    l.l_type = F_WRLCK;
    const bool r = fcntl(fd, F_GETLK, &l) == 0 && l.l_type != F_UNLCK;
    ::close(fd);
    return !r ? 0 : l.l_pid > 0 ? l.l_pid : -1;
}

QString Profile::label() const {
    return QString("%1 %2 · %3").arg(browser, version, name);
}

static const char *MARK = "/ghost-prefs/copy-of";              // file in a copy: name of the original

static void addProfile(const QString &base, const QString &path, const QString &name, const QString &standard, QList<Profile> *out) {
    Profile p;
    p.path = QDir::cleanPath(path);
    for (const Profile &q : *out) if (q.path == p.path) return;
    if (!QFileInfo(p.path).isDir()) return;
    p.copy = QFile::exists(p.path + MARK);
    p.name = p.copy ? "Copy of " + QString::fromUtf8(readAll(p.path + MARK)).trimmed() : name.isEmpty() ? QFileInfo(p.path).fileName().section('.', 1) : name;
    p.standard = !standard.isEmpty() && p.path == QDir::cleanPath(QDir(base).absoluteFilePath(standard));
    const auto c = ini(p.path + "/compatibility.ini");
    p.dir = c.value("LastPlatformDir");
    p.never = p.dir.isEmpty();
    p.version = c.value("LastVersion").section('_', 0, 0);
    p.build = c.value("LastVersion").section('_', 1);
    const auto a = ini(p.dir + "/application.ini");
    p.browser = a.value("Name");
    if (p.browser.isEmpty()) {                               // inside a Flatpak or Snap, or never used: only the folder tells
        const QString d = base.section(QDir::homePath() + '/', 1);
        p.browser = d.contains("firefox", Qt::CaseInsensitive) ? "Firefox" : d.section('/', 0, 0).remove('.');
        p.browser += d.startsWith(".var/app") ? " (Flatpak)" : d.startsWith("snap/") ? " (Snap)" : "";
    }
    if (QRegularExpression("thunderbird|tor browser|torbrowser|mullvad|seamonkey", QRegularExpression::CaseInsensitiveOption).match(p.browser + base).hasMatch()) return;
    if (!p.never)
        for (const QString &x : {a.value("RemotingName"), a.value("Name").toLower(), QString("firefox"), QString("firefox-esr")})
            if (p.exe.isEmpty() && !x.isEmpty() && QFileInfo(p.dir + '/' + x).isFile() && QFileInfo(p.dir + '/' + x).isExecutable()) p.exe = p.dir + '/' + x;
    if (const QString x = "/snap/bin/" + p.dir.section('/', 2, 2); p.dir.startsWith("/snap/") && QFile::exists(x)) p.exe = x;      // a Snap only runs in its own surroundings when it is started this way
    p.used = QFileInfo(p.path + "/prefs.js").lastModified();
    *out << p;
}

static void addProfiles(const QString &iniFile, QList<Profile> *out) {
    const QString base = QFileInfo(iniFile).path();
    QString section, name, standard;
    const QStringList lines = QString::fromUtf8(readAll(iniFile)).split('\n');
    for (const QString &raw : lines) {
        const QString l = raw.trimmed();
        if (l.startsWith('[')) section = l;
        if (section.startsWith("[Install") && l.startsWith("Default=")) standard = l.mid(8);
    }
    for (const QString &raw : lines) {
        const QString l = raw.trimmed();
        if (l.startsWith('[')) section = l, name.clear();
        if (l.startsWith("Name=")) name = l.mid(5);
        if (section.startsWith("[Profile") && l.startsWith("Path=")) addProfile(base, QDir(base).absoluteFilePath(l.mid(5)), name, standard, out);
    }
    for (const QFileInfo &i : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) if (QFile::exists(i.filePath() + MARK)) addProfile(base, i.filePath(), {}, {}, out);
}

static QString copyFolder(const QString &from, const QString &to, bool top) {
    static const QStringList skip = {"lock", ".parentlock", "cache2", "startupCache", "crashes", "minidumps", "datareporting", "saved-telemetry-pings", "addonStartup.json.lz4", "signedInUser.json", "weave", "MarionetteActivePort"};
    if (!QDir().mkpath(to)) return "Cannot create " + to;
    for (const QFileInfo &i : QDir(from).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if ((top && skip.contains(i.fileName())) || i.isSymLink()) continue;
        if (i.isDir()) { if (const QString e = copyFolder(i.filePath(), to + '/' + i.fileName(), false); !e.isEmpty()) return e; }
        else if (i.isFile() && !QFile::copy(i.filePath(), to + '/' + i.fileName())) return "Cannot copy " + i.fileName();
    }
    return {};
}

QString copyProfile(const Profile &p, QString *path) {
    ProfileLock lock(p.path);
    if (!lock.held) return "Close the browser first.";
    qint64 size = 0;
    for (QDirIterator i(p.path, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); i.hasNext();) i.next(), size += i.fileInfo().size();
    if (QStorageInfo(p.path).bytesAvailable() < size * 2) return "Not enough space on the disk.";
    *path = QFileInfo(p.path).path() + "/copy-" + QString::number(QRandomGenerator::global()->bounded(0x10000000, 0x7fffffff), 16) + '.' + QFileInfo(p.path).fileName().section('.', 1);
    QString e = copyFolder(p.path, *path, true);
    if (e.isEmpty()) {                                       // the copy is a device of its own: not signed in to Sync, no shared numbers
        QByteArray t;
        static const QRegularExpression out("^user_pref\\(\"(services\\.sync\\.|identity\\.fxaccounts\\.(account|lastSignedIn|telemetry)|toolkit\\.telemetry\\.cached|datareporting\\.dau\\.|nimbus\\.profileId|app\\.normandy\\.user_id|browser\\.contextual-services\\.contextId|browser\\.newtabpage\\.activity-stream\\.impressionId)");
        const QByteArray prefs = readAll(*path + "/prefs.js");
        for (qsizetype a = 0; a < prefs.size();) {
            const qsizetype n = prefs.indexOf('\n', a) < 0 ? prefs.size() : prefs.indexOf('\n', a) + 1;
            if (!out.match(QString::fromUtf8(prefs.mid(a, n - a))).hasMatch()) t += prefs.mid(a, n - a);
            a = n;
        }
        QDir().mkpath(*path + "/ghost-prefs");
        e = writeAll(*path + "/prefs.js", t);
        QJsonObject j = QJsonDocument::fromJson(readAll(*path + "/logins.json")).object();
        if (e.isEmpty() && j.contains("logins")) {              // the key of the Mozilla account is stored among the passwords
            QJsonArray keep;
            for (const QJsonValue &l : j["logins"].toArray()) if (l["hostname"].toString() != "chrome://FirefoxAccounts") keep << l;
            if (keep.size() != j["logins"].toArray().size()) j["logins"] = keep, e = writeAll(*path + "/logins.json", QJsonDocument(j).toJson(QJsonDocument::Compact));
        }
        if (e.isEmpty()) e = writeAll(*path + MARK, p.name.toUtf8() + '\n');
        QFile::setPermissions(*path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    if (!e.isEmpty()) QDir(*path).removeRecursively();
    return e;
}

QString removeCopy(const Profile &p) {
    if (!p.copy || !QFile::exists(p.path + MARK)) return "Only copies made by this app can be deleted here.";
    if (p.running()) return "Close the browser first.";
    return QFile::moveToTrash(p.path) ? QString() : "Cannot move the copy to the trash.";
}

static void search(const QString &dir, int depth, QList<Profile> *out) {
    if (QFile::exists(dir + "/profiles.ini")) addProfiles(dir + "/profiles.ini", out);
    if (depth > 0)
        for (const QFileInfo &i : QDir(dir).entryInfoList(QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks)) search(i.filePath(), depth - 1, out);
}

QList<Profile> findProfiles() {                 // by the format of the files, not by a list of browsers
    QList<Profile> out;
    const QString h = QDir::homePath(), c = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    search(c, 2, &out);
    for (const QFileInfo &i : QDir(h).entryInfoList({".*"}, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks))
        if (i.fileName() != ".cache" && i.fileName() != ".var" && i.filePath() != c) search(i.filePath(), 1, &out);
    for (const QString &r : {h + "/.var/app", h + "/snap"})
        for (const QFileInfo &i : QDir(r).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
            for (const char *s : {"/.mozilla", "/config", "/.config", "/common/.mozilla", "/common/.config", "/current/.mozilla"}) search(i.filePath() + s, 2, &out);
    std::stable_sort(out.begin(), out.end(), [](const Profile &a, const Profile &b) {
        const bool x = a.running(), y = b.running();
        return x != y ? x : a.never != b.never ? b.never : a.copy != b.copy ? b.copy : a.standard != b.standard ? a.standard : a.used > b.used;
    });
    return out;
}

// ---------------------------------------------------------------- list

QList<Line> readLines(const QString &file) {
    QList<Line> out;
    for (const QByteArray &raw : readAll(file).split('\n')) {
        const QStringList f = QString::fromUtf8(raw).split('\t');
        if (raw.startsWith('#') || f.size() < 15) continue;
        if (out.isEmpty() || out.last().id != f[0]) {
            Line l;
            l.id = f[0], l.topic = f[1], l.title = f[2], l.level = f[3], l.tick = f[4] == "1", l.effect = f[5], l.benefit = f[13], l.risk = f[14];
            l.to = f.value(15), l.data = f.value(16), l.source = f.value(17), l.across = f.value(18);
            out << l;
        }
        out.last().settings << Setting{f[6], f[7], normal(f[8]), normal(f[10]), f[9], f[11], f[12]};
    }
    return out;
}

QString protects(const QString &name) {
    struct Rule { QRegularExpression what; QString why; QStringList but; };
    static const auto rules = [] {
        QList<Rule> l;
        for (const QByteArray &x : readAll(dataFile("protected.tsv")).split('\n'))
            if (!x.startsWith('#') && x.contains('\t')) { const QStringList f = QString::fromUtf8(x).split('\t'); l << Rule{QRegularExpression(f[0]), f[1], f.value(2).split(' ')}; }
        return l;
    }();
    if (rules.isEmpty()) return "the list of protected settings is missing";
    for (const Rule &r : rules) if (r.what.match(name).hasMatch() && !r.but.contains(name)) return r.why;
    return {};
}

// ---------------------------------------------------------------- one profile

Store::Store(const Profile &p, const QList<Line> &lines) : profile(p), m_lines(lines) { read(); }

static QString startTime(const Profile &p) {              // the browser renews this file at every start
    const QFileInfo f(p.path + "/.parentlock");
    return f.exists() ? QString::number(f.lastModified().toMSecsSinceEpoch()) : QString();
}

QString Store::stamp() const {
    QString o;
    for (const char *f : {"/.parentlock", "/prefs.js", "/user.js", "/ghost-prefs/state.json"}) { const QFileInfo i(profile.path + f); o += i.exists() ? QString::number(i.lastModified().toMSecsSinceEpoch()) + ' ' : QString("- "); }
    return o;
}

void Store::read() {
    m_stamp = stamp();
    m_userText = readAll(profile.path + "/user.js");
    m_prefsText = readAll(profile.path + "/prefs.js");
    m_prefs = parsePrefs(m_prefsText);
    const int a = m_userText.indexOf(BEGIN), e = m_userText.indexOf(END);
    const bool block = a >= 0 && e > a;
    m_block = block ? parsePrefs(m_userText.mid(a, e - a)) : Prefs();
    m_own = parsePrefs(block ? m_userText.left(a) + m_userText.mid(e) : m_userText);
    const QJsonObject j = QJsonDocument::fromJson(readAll(profile.path + "/ghost-prefs/state.json")).object();
    m_state = j["settings"].toObject();
    m_madeUser = j["madeUserJs"].toBool();
    m_openSince = j["openSince"].toString();
    m_early = QFileInfo(profile.path + "/prefs.js").lastModified() < QFileInfo(profile.path + "/.parentlock").lastModified();
    m_waiting = !m_state.isEmpty() && (m_openSince.isEmpty() ? j["prefsTime"].toString() == QString::number(QFileInfo(profile.path + "/prefs.js").lastModified().toMSecsSinceEpoch()) : m_openSince == startTime(profile));      // not started since: the browser may write prefs.js long after its start
}

QString Store::effective(const QString &name) const { return name == "ghost-prefs.sleep-tabs" ? (Sleep::enabled() ? "true" : "false") : m_effective.value(name); }

QString Store::defaultOf(const Setting &s) const { return m_known.contains(s.name) ? m_known[s.name].def : s.def; }

St Store::state(const Setting &s) const {
    if (s.write == "service") return Sleep::enabled() ? (ours(s.name) ? St::Applied : St::Already) : ours(s.name) ? St::Changed : St::Open;
    const QString cur = m_prefs.value(s.name), def = defaultOf(s), eff = cur.isEmpty() ? def : cur;
    if (m_known.value(s.name).locked) return def == s.value ? St::Already : St::Locked;
    if (undoing(s.name) && (m_waiting || !m_block.contains(s.name))) return St::Back;
    if (ours(s.name)) {
        const QJsonObject o = m_state.value(s.name).toObject();
        if (m_waiting && (o.contains("new") ? o["new"].toBool() : eff != s.value)) return St::Next;      // only what was written since the last start
        if (m_early && m_block.value(s.name) == s.value) return St::Applied;      // read from user.js at the start, prefs.js is still the old one
        if (cur.isEmpty() && (m_block.value(s.name) == s.value || unlisted(s) || past(s))) return St::Applied;      // not in prefs.js: set again at every start and used by the browser by itself meanwhile, or removed by a version that no longer has it
        return eff == s.value || (cur.isEmpty() && m_known.isEmpty()) ? St::Applied : St::Changed;   // the browser does not store what equals its default, and before a check we do not know that default
    }
    if (eff == s.value) return St::Already;
    return cur.isEmpty() || cur == def || s.inuse == "self" ? St::Open : St::Yours;   // "self": the browser writes this value itself
}

bool Store::inUse(const QString &service) const {
    const QString k = QString(service).remove('!');
    auto v = [this](const char *n) { return m_prefs.value(n); };
    auto set = [&](const char *n) { const QString x = v(n); return !x.isEmpty() && x != "\"\"" && x != "false" && x != "0"; };
    auto ai = [&](const char *n) { return m_prefs.value(QString("browser.ai.control.") + n) == "\"enabled\""; };
    if (k == "account") return set("services.sync.username") || QFile::exists(profile.path + "/signedInUser.json");
    if (k == "suggestions") return v("browser.urlbar.suggest.searches") == "true";      // off by default in the address bar: switched on in the settings of the browser
    if (k == "relay") return v("signon.firefoxRelay.feature") == "\"enabled\"";
    if (k == "ai-translation") return ai("translations") || set("browser.translations.mostRecentTargetLanguages") || set("browser.translations.alwaysTranslateLanguages");
    if (k == "ai-pdf") return ai("pdfjsAltText") || v("pdfjs.enableGuessAltText") == "true";
    if (k == "ai-tabs") return ai("smartTabGroups") || v("browser.tabs.groups.smart.optin") == "true";
    if (k == "ai-links") return ai("linkPreviewKeyPoints") || v("browser.ml.linkPreview.optin") == "true";
    if (k == "ai-window") return ai("smartWindow") || set("browser.smartwindow.tos.consentTime");
    if (k == "ai-chat") return set("browser.ml.chat.provider");
    if (k == "video") return v("media.eme.enabled") == "true";
    if (k == "dns") return v("network.trr.mode") == "2" || v("network.trr.mode") == "3";
    if (k == "devtools") return v("devtools.everOpened") == "true";
    return false;
}

static const QList<QPair<QString, QString>> SERVICES = {{"account", "Mozilla account and Sync"}, {"relay", "Firefox Relay"}, {"suggestions", "search suggestions in the address bar"}, {"ai-translation", "translation"}, {"ai-pdf", "picture descriptions in PDF"},
    {"ai-tabs", "tab group suggestions"}, {"ai-links", "key points in link previews"}, {"ai-window", "Smart Window"}, {"ai-chat", "AI chatbot"}, {"video", "copy-protected video"}, {"dns", "own DNS service"}, {"devtools", "developer tools"}};

QStringList Store::services() const {
    QStringList o;
    for (const auto &s : SERVICES) if (inUse(s.first)) o << s.second;
    return o;
}

bool Store::untouchable(const Setting &s) const { return s.inuse.endsWith('!') && !ours(s.name) && inUse(s.inuse); }

int Store::past(const Setting &s) const {
    static const QHash<QString, int> gone = [] {
        QHash<QString, int> h;
        QFile f(dataFile("gone.tsv"));
        if (f.open(QIODevice::ReadOnly)) for (const QByteArray &l : f.readAll().split('\n')) if (!l.startsWith('#') && l.contains('\t')) h[QString::fromUtf8(l).section('\t', 0, 0)] = l.split('\t')[1].toInt();
        return h;
    }();
    const int first = gone.value(s.name);
    return first && profile.version.section('.', 0, 0).toInt() >= first ? first : 0;
}

QString Store::reason(const Line &l, const Setting &s) const {
    const St t = state(s);
    if (!l.hold.isEmpty() && !ours(s.name)) return "not on this device: " + l.hold;
    if (s.write == "show") return "part of the browser, only shown here";
    if (s.name == "browser.ai.control.sidebarChatbot" && !ours(s.name) && ((m_prefs.value("browser.ai.control.default") == "\"blocked\"" && !ours("browser.ai.control.default")) || (m_prefs.value("browser.ml.chat.enabled") == "false" && !ours("browser.ml.chat.enabled"))))
        return "blocked in the settings of the browser";      // this line keeps the chatbot on offer: never against a block by hand
    if (t == St::Locked) return "fixed by the system";
    if (const int v = ours(s.name) ? 0 : past(s)) return QString("Firefox has not used this setting since about version %1").arg(v);
    if (!ours(s.name) && !s.inuse.isEmpty() && inUse(s.inuse))
        for (const auto &x : SERVICES) if (x.first == QString(s.inuse).remove('!')) return "in use: " + x.second;
    if (t == St::Yours) return "set manually: " + m_prefs.value(s.name);
    return {};
}

QByteArray Store::probe() const {
    QByteArray o;
    for (const Line &l : m_lines)
        for (const Setting &s : l.settings) {
            const QString v = m_block.contains(s.name) ? m_block[s.name] : m_own.contains(s.name) ? m_own[s.name] : m_prefs.value(s.name);
            if (!v.isEmpty()) o += QString("user_pref(%1, %2);\n").arg(quoted(s.name), v).toUtf8();
        }
    return o;
}

static void setPref(QByteArray *text, const QString &name, const QString &value) {   // empty value: line goes away. All other lines stay as they are, byte for byte
    const QByteArray start = QString("user_pref(%1,").arg(quoted(name)).toUtf8();
    QByteArray o;
    for (qsizetype a = 0; a < text->size();) {
        const qsizetype e = text->indexOf('\n', a), n = e < 0 ? text->size() : e + 1;
        if (!text->mid(a, n - a).startsWith(start)) o += text->mid(a, n - a);
        a = n;
    }
    if (!value.isEmpty()) {
        if (!o.isEmpty() && !o.endsWith('\n')) o += '\n';
        o += start + ' ' + value.toUtf8() + ");\n";
    }
    *text = o;
}

QString Store::save(const QByteArray &user, const QByteArray &prefs, bool waiting) {
    const QString d = profile.path + "/ghost-prefs", u = profile.path + "/user.js", p = profile.path + "/prefs.js";
    QDir().mkpath(d);
    for (const char *w : {"first", "last"})     // copies of both files: before the very first change, and before the last one
        if (*w == 'l' || !QFile::exists(d + "/prefs.js.first")) {
            if (const QString e = writeAll(d + "/prefs.js." + w, m_prefsText); !e.isEmpty()) return e;
            if (const QString e = writeAll(d + "/user.js." + w, m_userText); !e.isEmpty()) return e;
        }
    auto state = [&](const QString &time) {
        return writeAll(d + "/state.json", QJsonDocument(QJsonObject{{"format", 1}, {"browser", profile.browser + ' ' + profile.version}, {"prefsTime", time}, {"madeUserJs", m_madeUser}, {"openSince", m_openSince}, {"settings", m_state}}).toJson());
    };
    if (const QString e = state({}); !e.isEmpty()) return e;
    if (user != m_userText) {
        if (user.isEmpty() && m_madeUser) QFile::remove(u);
        else if (const QString e = writeAll(u, user); !e.isEmpty()) return e;
    }
    if (prefs != m_prefsText)
        if (const QString e = writeAll(p, prefs); !e.isEmpty()) return e;
    if (m_state.isEmpty()) QFile::remove(d + "/state.json");
    else if (const QString e = waiting ? state(QString::number(QFileInfo(p).lastModified().toMSecsSinceEpoch())) : QString(); !e.isEmpty()) return e;
    read();
    return {};
}

static QByteArray withBlock(const QByteArray &text, const Prefs &block) {
    QByteArray o = text;
    const int a = o.indexOf(BEGIN), e = o.indexOf(END);
    if (a >= 0 && e > a) {
        o.remove(a, e + int(strlen(END)) - a);
        if (a < o.size() && o[a] == '\n') o.remove(a, 1);
        if (a > 1 && a == o.size() && o[a - 1] == '\n' && o[a - 2] == '\n') o.chop(1);
    }
    if (block.isEmpty()) return o;
    if (!o.isEmpty()) o += o.endsWith('\n') ? "\n" : "\n\n";
    o += BEGIN;
    o += '\n';
    for (auto i = block.begin(); i != block.end(); ++i) o += QString("user_pref(%1, %2);\n").arg(quoted(i.key()), i.value()).toUtf8();
    return o + END + '\n';
}

bool Store::needs(const Setting &s, bool again) const {
    if (!ours(s.name)) return true;
    const QJsonObject o = m_state.value(s.name).toObject();
    return o["value"].toString() != s.value || (o["write"].toString() == "fixed" && !m_block.contains(s.name)) || (again && state(s) == St::Changed);
}

void Store::started() {
    if (m_waiting) return;
    for (const QString &k : m_state.keys()) {
        QJsonObject o = m_state.value(k).toObject();
        o["new"] = false, m_state[k] = o;
    }
}

QString Store::override_(const QList<QPair<Line, Setting>> &list, int *done) {
    const qint64 open = profile.pid();
    std::unique_ptr<ProfileLock> lock;
    if (!open) {
        lock = std::make_unique<ProfileLock>(profile.path);
        if (!lock->held) return "The browser was opened in the meantime. Repeat the action.";
    }
    read();
    for (const auto &x : list) if (untouchable(x.second)) return x.second.name + " is not changed while it is in use.";
    for (const auto &x : list) if (const QString w = protects(x.second.name); !w.isEmpty() && x.second.write != "show") return x.second.name + " is never written: " + w;
    if (m_userText.isEmpty() && !QFile::exists(profile.path + "/user.js")) m_madeUser = true;
    started();
    note.clear();
    m_openSince = startTime(profile);
    QByteArray prefs = m_prefsText;
    for (const auto &x : list) {
        const Setting &s = x.second;
        if (s.write == "show") continue;
        if (s.write == "service" && !Sleep::enabled() && !Sleep::enable(true)) { note = "The service for sleeping tabs could not be started: systemctl --user enable --now " + QString(Sleep::SERVICE); continue; }
        QJsonObject o = m_state.value(s.name).toObject();
        if (!m_state.contains(s.name)) o["old"] = m_prefs.value(s.name), o["first"] = m_openSince;      // first: written in this session of the browser, not in effect in it
        o["before"] = m_prefs.value(s.name);     // what the browser has now: the first value, or the one applied earlier
        const bool same = undoing(s.name) && o["value"].toString() == s.value;      // reverted a moment ago, still in effect
        o.remove("undo");
        const QString write = m_own.contains(s.name) && m_own[s.name] != s.value ? QString("fixed") : s.write;      // a line of the user's own in user.js would win at every start: ours goes below it
        o["value"] = s.value, o["write"] = write, o["line"] = x.first.id, o["new"] = !same;
        m_state[s.name] = o;
        if (write == "service") m_state[s.name] = [&] { o["new"] = false; return o; }();
        else if (write == "once" && !open) m_block.remove(s.name), setPref(&prefs, s.name, s.value);
        else m_block[s.name] = s.value;                          // the browser never writes user.js, so this is safe while it is open
        ++*done;
    }
    return save(withBlock(m_userText, m_block), prefs);
}

QStringList Store::leftovers() const {         // applied earlier, no longer on the list: for example the memory budget, replaced by sleeping tabs
    QStringList o;
    for (const QString &k : m_state.keys())
        if (ours(k) && std::none_of(m_lines.begin(), m_lines.end(), [&](const Line &l) { return std::any_of(l.settings.begin(), l.settings.end(), [&](const Setting &s) { return s.name == k; }); })) o << k;
    return o;
}

QString Store::retire() {
    const QString n = "ghost-prefs.sleep-tabs", f = profile.path + "/ghost-prefs/state.json";
    if (!Sleep::old()) return {};
    if (Sleep::enabled()) return Sleep::failed();
    if (!m_state.contains(n)) return {};
    m_state.remove(n);
    QJsonObject j = QJsonDocument::fromJson(readAll(f)).object();
    j["settings"] = m_state;
    if (m_state.isEmpty()) QFile::remove(f);
    else if (const QString e = writeAll(f, QJsonDocument(j).toJson()); !e.isEmpty()) return e;
    read();
    return Sleep::why();
}

void Store::settle() {
    if (profile.running()) return;
    const auto undo = [this] { QStringList l; for (const QString &k : m_state.keys()) if (undoing(k)) l << k; return l; };
    const auto once = [this] { QStringList l; for (auto i = m_block.begin(); i != m_block.end(); ++i) if (ours(i.key()) && m_state.value(i.key()).toObject()["write"].toString() == "once") l << i.key(); return l; };
    if (once().isEmpty() && undo().isEmpty()) return;
    ProfileLock lock(profile.path);
    if (!lock.held) return;
    read();
    const bool waiting = m_waiting;
    QByteArray prefs = m_prefsText;
    for (const QString &n : once()) {
        const QJsonObject o = m_state.value(n).toObject();
        if (const QString cur = m_prefs.value(n); waiting && (cur == o["old"].toString() || cur == o["before"].toString())) setPref(&prefs, n, o["value"].toString());    // started since: in use already, or changed by hand
        m_block.remove(n);
    }
    for (const QString &n : undo()) {                        // not started since: restored here. Started since: user.js has done it
        const QJsonObject o = m_state.value(n).toObject();
        const QString cur = m_prefs.value(n), old = o["old"].toString();
        if ((waiting || !m_block.contains(n)) && (cur == o["value"].toString() || (o.contains("before") && cur == o["before"].toString()) || (cur.isEmpty() && !old.isEmpty()))) setPref(&prefs, n, old);
        m_block.remove(n);
        m_state.remove(n);
    }
    save(withBlock(m_userText, m_block), prefs, waiting);
}

QString Store::keepTabs() {
    ProfileLock lock(profile.path);
    if (!lock.held) return "The browser is open.";
    read();
    if (m_prefs.value("browser.startup.page") == "3") return {};   // does it anyway
    QByteArray prefs = m_prefsText;
    setPref(&prefs, "browser.sessionstore.resume_session_once", "true");       // the browser's own switch for a restart, it clears it itself
    return save(m_userText, prefs);
}

QString Store::revert(const QStringList &names, int *done, QStringList *kept) {
    const bool open = profile.pid() != 0;
    std::unique_ptr<ProfileLock> lock;
    if (!open) {
        lock = std::make_unique<ProfileLock>(profile.path);
        if (!lock->held) return "The browser was opened in the meantime. Repeat the action.";
    }
    read();
    started();
    m_openSince = startTime(profile);
    QByteArray prefs = m_prefsText;
    Prefs defaults;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) defaults[s.name] = defaultOf(s);
    for (const QString &n : names) {
        if (!ours(n)) continue;
        QJsonObject o = m_state.value(n).toObject();
        if (o["write"].toString() == "service") {
            if (Sleep::enabled() && !Sleep::enable(false)) return Sleep::failed();
            m_state.remove(n), ++*done;
            continue;
        }
        const QString value = o["value"].toString(), old = o["old"].toString(), cur = m_prefs.value(n);
        const bool earlier = !cur.isEmpty() && cur == o["before"].toString();     // a new value is waiting, the one applied before it is still there
        const bool changed = !cur.isEmpty() && cur != value && cur != old && !earlier;      // somebody changed it since: not ours any more
        m_block.remove(n);
        ++*done;
        if (changed) *kept << n;
        else if (open && o["first"].toString() != m_openSince) {      // in effect in the open browser, which keeps prefs.js in memory: user.js sets the old value at the next start
            const QString back = !old.isEmpty() ? old : defaults.contains(n) ? defaults[n] : m_known.value(n).def;
            if (!back.isEmpty()) m_block[n] = back;                   // without a known default: settle() does it when the browser is closed
            o["undo"] = true, o["new"] = false;
            m_state[n] = o;
            continue;
        } else if (!open && (cur == value || earlier || (cur.isEmpty() && !old.isEmpty() && defaults.value(n) == value))) setPref(&prefs, n, old);   // the browser does not store what equals its default
        m_state.remove(n);
    }
    return save(withBlock(m_userText, m_block), prefs);
}

// ---------------------------------------------------------------- what is new in this version

bool validValue(const QString &type, const QString &v) {
    static const QRegularExpression num("^-?\\d{1,9}$"), str("^\".*\"$");
    return type == "bool" ? v == "true" || v == "false" : type == "int" ? num.match(v).hasMatch() : str.match(v).hasMatch() && normal(v) == v;
}

QList<Delta> newSettings(const QMap<QString, Known> &found, const QSet<QString> &known, const QList<Line> &lines) {
    const auto ci = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression words("telemetry|report|metric|ping(s|\\.|$)|upload|collect|sponsor|attribution|stud(y|ies)|experiment|rollout|recommend|referral|promo|\\bvpn|ip_?protection|suggest|merino|contile|spocs|ohttp|"
        "interest|personali|impression|prefetch|predict|speculati(ve|on)|capture|page_?extract|region|geo|beacon|coverage|heartbeat|survey|advert|\\bads?\\b|\\.ai\\.|\\.ml\\.|smart|chatbot|weather|stories|fingerprint|track|"
        "discover|captive|connectivity|crash|normandy|shield|trending|captcha|clipboard|autofill|formfill|\\bpush\\b|uitour|refer+er|\\btrr\\b|ocsp|\\bgmp|relay|translat|from_?mozilla|mobile_?app|data_?submission|"
        "remote_?setting|useRemote|download.*remote|0rtt|punycode|address_only|notification|scripting|policy\\.disabled|getAddons|sports|topsites", ci);
    // worth a look, but which side is the private one has to be found out: no value is proposed
    static const QRegularExpression look("battery|sensor|gamepad|camera|microphone|getusermedia|screenshar|webrtc|peerconnection|webgl|webgpu|webserial|\\bmidi|speech|wakelock|clipboardevents|cookie|third_?party|isolat|partition|spoof|randomi|resist|"
        "certificate|sandbox|phish|malware|password|webauth|local_?network|\\.lna\\.", ci);
    static const QRegularExpression noise("lastUpdate|migrat|\\.log|debug|test|timeout|interval|\\.version$|count$|max|min[A-Z.]|delay|threshold", ci);
    static const QRegularExpression guard("protect|resist|block|strip|isolat|partition|redact|opt-?out|disable|safebrowsing", ci);   // "on" is the private side here
    static const QRegularExpression never("^(services\\.|general\\.config\\.|app\\.update|extensions\\.update|security\\.(sandbox|pki|cert)|spellchecker)");   // besides the protected ones
    static const QList<QPair<QRegularExpression, QString>> topics = {{QRegularExpression("\\.ai\\.|\\.ml\\.|smart|chatbot", ci), "AI"},
        {QRegularExpression("telemetry|report|metric|ping|upload|collect|stud(y|ies)|experiment|rollout|coverage|heartbeat", ci), "Telemetry"},
        {QRegularExpression("sponsor|promo|recommend|suggest|merino|contile|spocs|advert|weather|stories|newtab|attribution|interest", ci), "Ads and suggestions"},
        {QRegularExpression("^security\\.|^devtools\\.|0rtt|auth", ci), "Security"}, {QRegularExpression("track|fingerprint|geo|^permissions|^privacy", ci), "Websites"}};
    QMap<QString, const Line *> near[2];                             // family -> line that handles it
    for (const Line &l : lines)
        for (const Setting &s : l.settings) {
            if (l.topic == "Performance") continue;                      // browser.tabs and others say nothing about privacy
            near[0].insert(s.name.section('.', 0, -2), &l);
            if (s.name.count('.') > 2) near[1].insert(s.name.section('.', 0, 2), &l);
        }
    QList<Delta> out;
    for (auto i = found.begin(); i != found.end(); ++i) {
        if (known.contains(i.key()) || i->def.isEmpty() || never.match(i.key()).hasMatch() || !protects(i.key()).isEmpty()) continue;
        Delta d{i.key(), i->type, i->def, {}, {}, "Connections", {}, 0};
        QStringList why;
        const Line *l = near[0].value(i.key().section('.', 0, -2));
        if (l) d.score += 3, why << "same family as: " + l->title;
        else if ((l = near[1].value(i.key().section('.', 0, 2)))) d.score += 2, why << "close to: " + l->title;
        if (l) d.topic = l->topic, d.after = l->id;
        else for (const auto &t : topics) if (t.first.match(i.key()).hasMatch()) { d.topic = t.second; break; }
        const auto m = words.match(i.key()), l2 = look.match(i.key());
        if (m.hasMatch() || l2.hasMatch()) d.score += 3, why << "word \"" + (m.hasMatch() ? m : l2).captured().remove('.') + '"';
        if (i->def.contains("://")) d.score += 2, why << "has an address";
        if (noise.match(i.key()).hasMatch()) d.score -= 2;
        const bool good = guard.match(i.key()).hasMatch() && !QRegularExpression("collect|telemetry|report", ci).match(i.key()).hasMatch();
        if (i->type == "bool" && !good && !m.hasMatch() && l2.hasMatch()) why << "value to be reviewed";
        else if (i->type == "bool") d.value = good ? "true" : "false";
        else if (i->type == "string" && i->def.contains("://") && !good) d.value = "\"\"";
        if (i->type != "bool")                                       // text and numbers: what a sister with the same default gets
            for (const Line &x : lines)
                for (const Setting &s : x.settings)
                    if (s.type == i->type && s.def == i->def && s.name.section('.', 0, -2) == i.key().section('.', 0, -2)) d.value = s.value;
        if (d.value == d.def) d.score -= good ? 9 : 1, why << (good ? "protection, already on" : "already off");
        d.why = why.join(", ");
        out << d;
    }
    std::stable_sort(out.begin(), out.end(), [](const Delta &a, const Delta &b) { return a.score > b.score; });
    return out;
}
