#pragma once
#include <QtCore>

struct Setting { QString name, type, value, def, write, inuse, what; };   // def: default the list was made with, empty = hidden setting
struct Line {
    QString id, topic, title, level, effect, benefit, risk;
    QString to, data, source, across;                  // who gets data because of this feature (empty: nobody), what, how we know
    QString hold, device;                              // hold: why it cannot be selected on this device; device: what Check found out about it
    bool tick = false, group = false;                  // group: all settings only together
    QList<Setting> settings;
    bool shown() const { return !settings.isEmpty() && settings.first().write == "show"; }      // part of the browser: only its state is shown, never written
};
struct Known { QString type, def; bool locked = false; };                 // what the browser itself says about a setting
struct Profile {
    QString path, name, browser, version, build, dir, exe;
    QDateTime used;
    bool standard = false, never = false, copy = false;   // standard: the browser opens it by itself; never: not used yet; copy: made by this app
    bool running() const { return pid() != 0; }
    qint64 pid() const;                        // process that has the profile open, 0: closed, -1: open, but not visible from here (Flatpak, Snap)
    QString label() const;
};

enum class St { Open, Applied, Next, Back, Already, Yours, Changed, Locked };      // Back: reverted while the browser is open, for its next start

using Prefs = QMap<QString, QString>;          // name -> value as written in a file, in one normal form
QString normal(const QString &raw);
Prefs parsePrefs(const QByteArray &text);

QList<Profile> findProfiles();
QString copyProfile(const Profile &p, QString *path);       // for trying things out; errors as text
QString removeCopy(const Profile &p);                      // to the trash, only copies made by this app
QList<Line> readLines(const QString &file);
QString dataFile(const QString &name);
QString storeDir();

class Store {                                  // one profile: reads it, overrides, reverts
public:
    Store(const Profile &p, const QList<Line> &lines);
    void read();
    bool moved() const { return m_stamp != stamp(); }      // the browser or somebody else has written since the last read(), or it was started
    St state(const Setting &s) const;
    bool needs(const Setting &s, bool again) const;      // is there something to write? again: chosen anew although it was changed later
    bool untouchable(const Setting &s) const;  // a service in use that is never changed, also not by hand
    QString reason(const Line &l, const Setting &s) const;   // why it is left out, empty = nothing against it
    bool ours(const QString &name) const { return m_state.contains(name) && !undoing(name); }
    bool undoing(const QString &name) const { return m_state.value(name).toObject()["undo"].toBool(); }
    QString override_(const QList<QPair<Line, Setting>> &list, int *done);      // browser open: everything into user.js, used at its next start
    QString note;                              // from the last override: what was left out although it was asked for
    void settle();                             // later, when it is closed: "once" settings move from user.js to prefs.js
    QString keepTabs();                        // the browser opens the present tabs again, once
    QStringList leftovers() const;
    QString retire();                          // sleeping tabs applied by an earlier version, no longer available on this system: removed. What there is to say about it, or empty
    int past(const Setting &s) const;                         // the version of Firefox that no longer has it, 0 = it has
    bool unlisted(const Setting &s) const { return !m_known.isEmpty() && !m_known.contains(s.name) && !s.def.isEmpty() && s.write != "service"; }      // no longer in the list of this version. Some of these are still read, so they are created all the same
    QString revert(const QStringList &names, int *done, QStringList *kept);      // browser open: the old values go into user.js for its next start
    QByteArray probe() const;                  // lines for the hidden check: only our settings, nothing personal
    void setKnown(const QMap<QString, Known> &k, const Prefs &effective) { m_known = k; m_effective = effective; }
    const QMap<QString, Known> &known() const { return m_known; }
    const Prefs &inEffect() const { return m_effective; }
    bool checked() const { return !m_effective.isEmpty(); }
    QString defaultOf(const Setting &s) const;
    QString now(const Setting &s) const { return checked() || s.write == "service" ? effective(s.name) : m_prefs.contains(s.name) ? m_prefs[s.name] : defaultOf(s); }
    QString effective(const QString &name) const;
    QStringList services() const;              // services in use, in words
    const Profile profile;

private:
    bool inUse(const QString &key) const;
    QString save(const QByteArray &user, const QByteArray &prefs, bool waiting = true);
    QList<Line> m_lines;
    QByteArray m_userText, m_prefsText;
    Prefs m_prefs, m_own, m_block, m_effective;
    QJsonObject m_state;                       // name -> {value, write, old}
    QMap<QString, Known> m_known;
    bool m_waiting = false, m_madeUser = false, m_early = false;      // early: started, but prefs.js not written since
    void started();                            // the browser was started since the last change: nothing is new any more
    QString stamp() const;
    QString m_stamp;
    QString m_openSince;                       // time of the last start of the browser when we wrote
};

struct Delta { QString name, type, def, why, value, topic, after; int score; };   // value: proposed override, empty = none known; after: line it belongs to
QString protects(const QString &name);           // what depends on a setting that is never written, empty = free
bool validValue(const QString &type, const QString &value);
QList<Delta> newSettings(const QMap<QString, Known> &found, const QSet<QString> &known, const QList<Line> &lines);
