#include "scan.h"
#include <QtNetwork/QTcpServer>

static const char *SCRIPT = R"js(
const b = Services.prefs, d = b.getDefaultBranch(""), out = [];
const get = (x, n) => { try { switch (b.getPrefType(n)) { case b.PREF_BOOL: return String(x.getBoolPref(n)); case b.PREF_INT: return String(x.getIntPref(n)); case b.PREF_STRING: return JSON.stringify(x.getStringPref(n)); } } catch (e) {} return ""; };
for (const n of b.getChildList("")) out.push([n, {32: "string", 64: "int", 128: "bool"}[b.getPrefType(n)] || "", get(d, n), get(b, n), b.prefIsLocked(n)]);
return [Services.appinfo.version, out];
)js";

static bool snap(const Profile &p) { return p.exe.startsWith("/snap/bin/"); }

Scan::Scan(const Profile &p, const QByteArray &probe, QObject *parent) : QObject(parent), m_profile(p), m_probe(probe),
    m_dir((snap(p) ? QDir::homePath() + "/snap/" + p.exe.section('/', -1) + "/common" : QDir::tempPath()) + "/ghost-prefs-XXXXXX") {      // a Snap cannot read /tmp of the system
    m_try.setInterval(400);
    m_limit.setSingleShot(true);
    connect(&m_try, &QTimer::timeout, this, [this] { if (m_sock.state() == QAbstractSocket::UnconnectedState) m_sock.connectToHost("127.0.0.1", quint16(m_port)); });
    connect(&m_limit, &QTimer::timeout, this, [this] { end("The browser did not answer within 90 seconds."); });
    connect(&m_sock, &QTcpSocket::connected, &m_try, &QTimer::stop);
    connect(&m_sock, &QTcpSocket::readyRead, this, &Scan::answer);
    connect(&m_proc, &QProcess::errorOccurred, this, [this] { if (!m_over) end("The browser could not be started: " + m_proc.errorString()); });
}

Scan::~Scan() {
    m_over = true;
    if (m_proc.state() != QProcess::NotRunning) { m_proc.terminate(); if (!m_proc.waitForFinished(8000)) m_proc.kill(), m_proc.waitForFinished(2000); }
}

void Scan::start() {
    if (m_profile.exe.isEmpty()) return end("This kind of installation (Flatpak or Snap) cannot be asked yet.");
    QTcpServer s;                              // a free port
    s.listen(QHostAddress::LocalHost);
    m_port = s.serverPort();
    s.close();
    QFile f(m_dir.filePath("user.js"));
    if (!m_dir.isValid() || !f.open(QIODevice::WriteOnly)) return end("No temporary folder.");
    f.write(m_probe);
    // the last line: Firefox changes the defaults of about 120 settings while it is controlled (since 162 the default itself), and these would be read here
    f.write(QString("user_pref(\"marionette.port\", %1);\nuser_pref(\"app.update.enabled\", false);\nuser_pref(\"network.proxy.type\", 1);\nuser_pref(\"network.proxy.socks\", \"127.0.0.1\");\n"
                    "user_pref(\"network.proxy.socks_port\", 9);\nuser_pref(\"network.proxy.socks_remote_dns\", true);\n"
                    "user_pref(\"remote.prefs.recommended\", false);\n").arg(m_port).toUtf8());
    f.close();
    QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
    for (const char *n : {"DISPLAY", "WAYLAND_DISPLAY"}) e.remove(n);
    e.insert("MOZ_REMOTE_ALLOW_SYSTEM_ACCESS", "1");      // newer versions of Firefox ask for this in place of --remote-allow-system-access
    if (!snap(m_profile)) {                     // a Snap needs both to start, and keeps to its own folders anyway
        e.remove("DBUS_SESSION_BUS_ADDRESS");
        for (const char *n : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"}) e.insert(n, m_dir.path());
    }
    m_proc.setProcessEnvironment(e);
    m_proc.setStandardOutputFile(QProcess::nullDevice());
    m_proc.setStandardErrorFile(QProcess::nullDevice());
    m_proc.start(m_profile.exe, {"--headless", "--no-remote", "--marionette", "--remote-allow-system-access", "--profile", m_dir.path()});
    m_try.start();
    m_limit.start(90000);
}

void Scan::send(const QString &command, const QJsonObject &args) {
    const QByteArray m = QJsonDocument(QJsonArray{0, ++m_id, command, args}).toJson(QJsonDocument::Compact);
    m_sock.write(QByteArray::number(m.size()) + ':' + m);
}

void Scan::ask() { send("WebDriver:ExecuteScript", {{"script", SCRIPT}, {"args", QJsonArray()}}); }

void Scan::answer() {
    m_buf += m_sock.readAll();
    for (;;) {
        const qsizetype c = m_buf.indexOf(':');
        const qsizetype n = c > 0 ? m_buf.left(c).toLongLong() : -1;
        if (n < 0 || m_buf.size() < c + 1 + n) return;
        const QJsonDocument j = QJsonDocument::fromJson(m_buf.mid(c + 1, n));
        m_buf.remove(0, c + 1 + n);
        if (j.isArray() && !j[2].isNull()) return end("The browser refused: " + j[2]["message"].toString());
        if (m_step == 0) send("WebDriver:NewSession", {});
        else if (m_step == 1) send("Marionette:SetContext", {{"value", "chrome"}});
        else if (m_step == 2) ask();
        else {
            const QJsonArray a = j[3]["value"].toArray(), all = a.at(1).toArray();
            if (all.size() != m_last) {          // parts of the browser add their settings a moment later: ask until the number stays
                m_last = int(all.size());
                QTimer::singleShot(2000, this, &Scan::ask);
                return;
            }
            version = a.at(0).toString();
            for (const QJsonValue &v : all) {
                const QString n = v[0].toString();
                known[n] = Known{v[1].toString(), normal(v[2].toString()), v[4].toBool()};
                effective[n] = normal(v[3].toString());
            }
            return end({});
        }
        ++m_step;
    }
}

void Scan::end(const QString &error) {
    if (m_over) return;
    m_over = true;
    m_try.stop();
    m_limit.stop();
    m_sock.abort();
    if (m_proc.state() != QProcess::NotRunning) { m_proc.terminate(); if (!m_proc.waitForFinished(8000)) m_proc.kill(), m_proc.waitForFinished(2000); }
    emit finished(error);
}
