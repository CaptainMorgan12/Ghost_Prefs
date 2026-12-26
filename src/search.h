#pragma once
#include "db.h"

// Search over everything the list says: titles, descriptions, who gets data, names of settings, words of Firefox' developers.
// Every word has to fit: exactly, as a beginning or a part of a word, with another ending, as a related word; with typing errors only if nothing else fits.
class Search {
public:
    struct Hit { int line; double score; QSet<QString> settings; };      // settings: those whose own name or text fits
    struct Result { QList<Hit> hits; QSet<QString> words; };     // words: found in the texts, for marking

    explicit Search(bool relatives = true) : m_relatives(relatives) {}      // false: only what really stands there, no related words

    void build(const QList<Line> &lines) {
        m_at.clear(), m_names.clear();
        for (int i = 0; i < lines.size(); ++i) {
            const Line &l = lines[i];
            add(i, l.title, 10), add(i, l.topic, 5), add(i, l.to.isEmpty() ? QString() : "sends data to " + l.to, 4), add(i, l.benefit, 4), add(i, l.data, 3), add(i, l.across, 3), add(i, l.risk, 2.5), add(i, l.source, 1);
            for (const Setting &s : l.settings) {
                add(i, s.name, 6, s.name), add(i, s.what, 7, s.name), add(i, Db::explain(s.name), 2, s.name);
                m_names << Name{i, s.name, s.name.toLower()};
            }
        }
    }

    Result find(const QString &text) const {
        Result r;
        const QStringList ask = asked(text);
        if (ask.isEmpty()) return r;
        QHash<int, QHash<int, Found>> lines;                   // line -> number of the word -> best place
        for (int k = 0; k < ask.size(); ++k) {
            const QHash<QString, double> fits = matching(ask[k]);
            for (auto f = fits.begin(); f != fits.end(); ++f) {
                r.words << f.key();
                for (const Place &p : m_at.value(f.key())) {
                    Found &x = lines[p.line][k];
                    x.score = qMax(x.score, f.value() * p.weight);
                    if (!p.setting.isEmpty()) x.settings << p.setting;
                }
            }
        }
        for (auto l = lines.begin(); l != lines.end(); ++l) {
            if (l->size() < ask.size()) continue;                // every word has to be there
            Hit h{l.key(), 0, {}};
            bool first = true;
            for (const Found &x : *l) {
                h.score += x.score;
                h.settings = first ? x.settings : h.settings & x.settings;
                first = false;
            }
            r.hits << h;
        }
        const QString whole = text.trimmed().toLower();
        if (whole.contains('.')) for (const Name &n : m_names) if (n.lower.contains(whole)) {      // (part of) the name of a setting, as copied from about:config
            auto h = std::find_if(r.hits.begin(), r.hits.end(), [&](const Hit &x) { return x.line == n.line; });
            if (h == r.hits.end()) r.hits << Hit{n.line, 0, {}}, h = r.hits.end() - 1;
            if (h->score < 1000) h->score += 1000, h->settings.clear();
            h->settings << n.name;
        }
        if (!r.hits.isEmpty() && whole.contains('.') && std::any_of(r.hits.begin(), r.hits.end(), [](const Hit &h) { return h.score >= 1000; })) {
            r.hits.erase(std::remove_if(r.hits.begin(), r.hits.end(), [](const Hit &h) { return h.score < 1000; }), r.hits.end());
        }
        std::sort(r.hits.begin(), r.hits.end(), [](const Hit &a, const Hit &b) { return a.score != b.score ? a.score > b.score : a.line < b.line; });
        return r;
    }

private:
    struct Place { int line; double weight; QString setting; };
    struct Name { int line; QString name, lower; };
    struct Found { double score = 0; QSet<QString> settings; };
    QHash<QString, QList<Place>> m_at;                         // the index: word -> where it stands
    QList<Name> m_names;
    bool m_relatives;

    static QString plainText(const QString &t) {               // without accents
        QString o;
        for (const QChar c : t.normalized(QString::NormalizationForm_KD)) if (c.category() != QChar::Mark_NonSpacing) o += c;
        return o;
    }
    static QStringList split(const QString &text) {            // "Wi-Fi" gives wi, fi, wifi; "autoSubmit" gives autosubmit, auto, submit
        static const QRegularExpression gap("[^\\p{L}\\p{N}-]+"), hump("(?<=\\p{Ll})(?=\\p{Lu})|(?<=\\p{Lu})(?=\\p{Lu}\\p{Ll})|(?<=\\p{L})(?=\\p{N})");
        QStringList o;
        for (const QString &w : plainText(text).split(gap, Qt::SkipEmptyParts)) {
            const QStringList parts = w.split('-', Qt::SkipEmptyParts);
            if (parts.size() > 1) o << parts.join(QString()).toLower();
            for (const QString &p : parts) {
                o << p.toLower();
                if (const QStringList h = p.split(hump, Qt::SkipEmptyParts); h.size() > 1) for (const QString &x : h) o << x.toLower();
            }
        }
        o.removeDuplicates();
        return o;
    }
    static QStringList asked(const QString &text) {
        static const QSet<QString> small{"a", "an", "the", "of", "to", "in", "on", "off", "and", "or", "for", "from", "is", "are", "how", "do", "does", "i", "my", "me", "with", "at", "by", "it", "turn", "disable", "enable", "stop", "setting", "settings", "firefox"};
        static const QRegularExpression gap("[^\\p{L}\\p{N}-]+");
        QStringList all, o;
        for (QString w : plainText(text).toLower().split(gap, Qt::SkipEmptyParts)) if (!w.remove('-').isEmpty()) all << w;
        for (const QString &w : all) if (!small.contains(w)) o << w;
        if (o.isEmpty()) o = all;
        o.removeDuplicates();
        return o;
    }
    void add(int line, const QString &text, double weight, const QString &setting = {}) {
        for (const QString &w : split(text)) m_at[w] << Place{line, weight, setting};
    }
    static QString stem(const QString &w) {                    // tracker, trackers, tracking: track
        static const QStringList ends{"ations", "ation", "ions", "ings", "ers", "ion", "ing", "ies", "ed", "er", "es", "or", "s", "y", "e"};
        for (const QString &e : ends) if (w.size() - e.size() >= 4 && w.endsWith(e)) return w.chopped(e.size());
        return w;
    }
    static const QList<QStringList> &related() {
        static const QList<QStringList> r{
            {"ad", "ads", "advertising", "advertisement", "sponsored", "commercial"}, {"telemetry", "usage", "metrics", "statistics", "analytics"}, {"ai", "chatbot", "ml", "llm", "chatgpt", "gemini"},
            {"voice", "speech", "microphone", "dictation"}, {"location", "geolocation", "geo", "gps", "position"}, {"password", "passwords", "login", "logins", "credentials", "signon"},
            {"drm", "eme", "widevine", "netflix"}, {"autofill", "autocomplete", "formfill"}, {"wifi", "hotspot", "captive"}, {"webrtc", "peerconnection", "calls"}, {"incognito", "private"},
            {"news", "pocket", "articles", "stories"}, {"dns", "doh", "trr"}, {"malware", "phishing", "safebrowsing", "dangerous"}, {"studies", "experiments", "nimbus", "normandy", "shield"},
            {"prefetch", "preload", "preconnect", "speculative"}, {"homepage", "newtab", "startpage"}, {"addon", "addons", "extension", "extensions"}, {"submit", "send", "sends", "upload"}, {"third", "embedded", "foreign"}, {"party", "company", "companies"}, {"javascript", "scripting", "scripts"}, {"camera", "webcam", "video"}, {"certificate", "certificates", "ocsp", "revocation"}};
        return r;
    }
    static int typos(const QString &a, const QString &b, bool *whole) {      // letters wrong, missing, too many or swapped, between a and b or the beginning of b
        const int n = int(a.size()), m = int(b.size());
        QList<QList<int>> d(n + 1, QList<int>(m + 1));
        for (int i = 0; i <= n; ++i) d[i][0] = i;
        for (int j = 0; j <= m; ++j) d[0][j] = j;
        for (int i = 1; i <= n; ++i)
            for (int j = 1; j <= m; ++j) {
                d[i][j] = qMin(qMin(d[i - 1][j], d[i][j - 1]) + 1, d[i - 1][j - 1] + (a[i - 1] != b[j - 1]));
                if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) d[i][j] = qMin(d[i][j], d[i - 2][j - 2] + 1);
            }
        const int part = *std::min_element(d[n].begin(), d[n].end());
        *whole = d[n][m] <= part;
        return part;
    }
    QHash<QString, double> matching(const QString &w) const {  // words of the index that fit, 1 = exactly
        QHash<QString, double> o;
        const auto put = [&o](const QString &x, double q) { if (q > o.value(x)) o[x] = q; };
        const QString root = stem(w);
        QSet<QString> also;
        const auto family = [this, &also](const QString &x) { if (m_relatives) for (const QStringList &g : related()) if (g.contains(x)) for (const QString &y : g) if (y != x) also << y; };
        family(w);
        for (auto i = m_at.begin(); i != m_at.end(); ++i) {
            const QString &x = i.key();
            if (x == w) put(x, 1);
            else if (root.size() >= 4 && stem(x) == root) put(x, 0.9);
            else if (x.startsWith(w)) put(x, 0.55 + 0.3 * double(w.size()) / double(x.size()));
            else if (w.size() >= 4 && x.contains(w)) put(x, 0.5);
            else if (also.contains(x)) put(x, 0.45);
        }
        if (!o.isEmpty() || w.size() < 4) return o;
        const int limit = w.size() < 8 ? 1 : 2;
        int best = limit;
        QHash<QString, QPair<int, bool>> near;
        for (auto i = m_at.begin(); i != m_at.end(); ++i) {
            if (i.key().size() + limit < w.size() || (w.size() < 6 && i.key()[0] != w[0])) continue;
            bool whole = false;
            const int d = typos(w, i.key(), &whole);
            if (d <= limit) near[i.key()] = {d, whole}, best = qMin(best, d);
        }
        for (auto i = near.begin(); i != near.end(); ++i) if (i->first == best) put(i.key(), (i->second ? 0.6 : 0.4) / best), family(i.key());
        if (m_relatives) for (const QStringList &g : related()) for (const QString &x : g) {      // mistyped, and only its relatives are in the list
            bool whole = false;
            if (qAbs(x.size() - w.size()) <= limit && x[0] == w[0] && typos(w, x, &whole) <= limit && whole) family(x);
        }
        for (const QString &x : also) if (m_at.contains(x)) put(x, 0.3);
        return o;
    }
};
