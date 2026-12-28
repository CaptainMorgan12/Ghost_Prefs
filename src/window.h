#pragma once
#include "db.h"
#include "scan.h"
#include "search.h"
#include "small.h"
#include "touch.h"
#include <QtWidgets/QtWidgets>
#include <functional>
#include <memory>

class Grip : public QSplitterHandle {           // a thin line with a grip, wide enough for a finger
public:
    using QSplitterHandle::QSplitterHandle;
    std::function<void()> tapped;               // set: the part behind it can be folded away
protected:
    void mousePressEvent(QMouseEvent *e) override { m_from = e->globalPosition(), QSplitterHandle::mousePressEvent(e); }
    void mouseReleaseEvent(QMouseEvent *e) override {
        QSplitterHandle::mouseReleaseEvent(e);
        if (tapped && (e->globalPosition() - m_from).manhattanLength() < 5) tapped();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor c = palette().color(QPalette::WindowText);
        const bool up = orientation() == Qt::Horizontal;                 // next to each other: the line stands
        const QRectF r = rect();
        c.setAlpha(45), p.fillRect(up ? QRectF(r.center().x() - 0.5, 0, 1, r.height()) : QRectF(0, r.center().y() - 0.5, r.width(), 1), c);
        c.setAlpha(150), p.setPen(Qt::NoPen), p.setBrush(c);
        if (!tapped) return void(p.drawRoundedRect(up ? QRectF(r.center().x() - 2, r.center().y() - 20, 4, 40) : QRectF(r.center().x() - 20, r.center().y() - 2, 40, 4), 2, 2));
        p.drawRoundedRect(up ? QRectF(r.center().x() - 5.5, r.center().y() - 26, 11, 52) : QRectF(r.center().x() - 26, r.center().y() - 5.5, 52, 11), 5.5, 5.5);
        const qreal d = splitter()->sizes().value(1) ? 2 : -2;           // the arrow shows where it goes
        const QPointF m = r.center();
        p.setPen(QPen(palette().color(QPalette::Window), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)), p.setBrush(Qt::NoBrush);
        p.drawPolyline(up ? QPolygonF{m + QPointF(-d, -5), m + QPointF(d, 0), m + QPointF(-d, 5)} : QPolygonF{m + QPointF(-5, -d), m + QPointF(0, d), m + QPointF(5, -d)});
    }
private:
    QPointF m_from;
};

class Split : public QSplitter {                // two parts with a divider that can be moved; its place is kept
public:
    Split(const char *name, QWidget *a, QWidget *b, int first) : m_name(name), m_first(first) {
        addWidget(a);
        addWidget(b);
        setChildrenCollapsible(false);
        setHandleWidth(14);
        connect(this, &QSplitter::splitterMoved, this, [this] { m_moved.start(400); });
        m_moved.setSingleShot(true);
        connect(&m_moved, &QTimer::timeout, this, [this] { QSettings("ghost-prefs", "window").setValue(key(), QVariantList{sizes().value(0), sizes().value(1)}); });
    }
    void foldable() {                           // the second part
        setCollapsible(1, true);
        static_cast<Grip *>(handle(1))->tapped = [this] {
            const QList<int> s = sizes();
            const int all = s.value(0) + s.value(1);
            if (s.value(1)) m_open = s[1], setSizes({all, 0});
            else setSizes({all - (m_open ? m_open : all * (100 - m_first) / 100), m_open ? m_open : all * (100 - m_first) / 100});
            handle(1)->update(), m_moved.start(400);
        };
        handle(1)->setToolTip("Drag to resize, click to hide or show the description");
    }
    void across(bool on, int total = 0) {       // next to each other, or below each other; total: the first part starts with a width in points, else in percent
        if (m_set && on == (orientation() == Qt::Horizontal)) return;
        m_set = true;
        setOrientation(on ? Qt::Horizontal : Qt::Vertical);
        QList<int> s;
        for (const QVariant &v : QSettings("ghost-prefs", "window").value(key()).toList()) s << v.toInt();
        setSizes(s.size() == 2 && s[0] > 0 && (s[1] > 0 || isCollapsible(1)) ? s : total ? QList<int>{m_first, total - m_first} : QList<int>{m_first * 100, (100 - m_first) * 100});
    }
protected:
    QSplitterHandle *createHandle() override { return new Grip(orientation(), this); }
private:
    QString key() const { return QString(m_name) + (orientation() == Qt::Horizontal ? "/across" : "/below"); }
    QString m_name;
    int m_first, m_open = 0;
    bool m_set = false;
    QTimer m_moved;
};

class Columns : public QObject {                // of the settings: together as wide as the table, borders can be moved, their place is kept
public:
    explicit Columns(QTreeWidget *t) : QObject(t), m_tree(t) {
        QHeaderView *h = t->header();
        h->setStretchLastSection(false);
        h->setMinimumSectionSize(48);
        const QVariantList w = QSettings("ghost-prefs", "window").value("columns").toList();
        const auto wide = [t](const char *x) { return t->fontMetrics().horizontalAdvance(QString::fromUtf8(x)) + 14; };      // as narrow as their usual texts allow, the names and the description get the rest
        m_to = w.size() == 2 ? qMax(48, w[0].toInt()) : wide("\u2002Exposes data") + 4, m_state = w.size() == 2 ? qMax(48, w[1].toInt()) : qMax(wide("Partly on \u2192 off"), wide("Off after restart"));
        t->viewport()->installEventFilter(this), h->viewport()->installEventFilter(this);
        connect(h, &QHeaderView::sectionResized, this, [this](int c, int, int now) {
            if (m_busy || !m_drag || m_tree->isColumnHidden(1)) return;      // only what is moved by hand
            const int all = m_tree->viewport()->width();
            if (c == 0) m_to = qMax(48, all - now - m_state);                // the neighbour on the right gives or takes
            if (c == 1) m_state = qMax(48, all - m_tree->columnWidth(0) - now), m_to = now;
            place(), m_kept.start(400);
        });
        m_kept.setSingleShot(true);
        connect(&m_kept, &QTimer::timeout, this, [this] { QSettings("ghost-prefs", "window").setValue("columns", QVariantList{m_to, m_state}); });
    }
    void place() {
        m_busy = true;
        const int all = m_tree->viewport()->width();
        if (m_tree->isColumnHidden(1)) m_tree->setColumnWidth(0, all);
        else m_tree->setColumnWidth(1, m_to), m_tree->setColumnWidth(2, m_state), m_tree->setColumnWidth(0, qMax(120, all - m_to - m_state));
        m_busy = false;
    }
protected:
    bool eventFilter(QObject *o, QEvent *e) override {
        if (o == m_tree->viewport() && e->type() == QEvent::Resize) place();
        if (o != m_tree->viewport() && e->type() == QEvent::MouseButtonPress) m_drag = true;
        if (o != m_tree->viewport() && e->type() == QEvent::MouseButtonRelease) m_drag = false;
        return false;
    }
private:
    QTreeWidget *m_tree;
    int m_to, m_state;
    bool m_busy = false, m_drag = false;
    QTimer m_kept;
};

class Window : public QWidget {
    Q_OBJECT
public:
    Window();
protected:
    void resizeEvent(QResizeEvent *e) override;
    void changeEvent(QEvent *e) override;
private:
    void find(const QString &path);              // looks for profiles, selects this one
    void profiles();
    void copy();
    void remove();
    void load();
    void fill();
    void searched(const QString &text);
    void mark();                                // words searched for, in the description
    bool within(const Line &l) const { return topic() == "*wait" ? pending(l, 0) || pending(l, 1) : topic().isEmpty() || l.topic == topic(); }
    bool here(const Line &l) const { return searching() ? m_found.contains(l.id) : within(l); }      // is it in the list shown?
    QString topicName() const { return m_topics->currentItem() ? m_topics->currentItem()->text().section("  ", 0, 0) : QString(); }      // without the numbers
    bool searching() const { return !m_search->text().trimmed().isEmpty(); }
    void show_();
    void details();
    void buttons();
    void ticked(QTreeWidgetItem *item);
    void untickRival(const QString &id);
    void select(int what);                      // 0 nothing, 1 recommended, 2 everything in this topic
    void marks();                               // check boxes as in m_ticks
    QSet<QString> preset() const;               // selected at the start: what is applied, and what is recommended
    void recall();                              // what was selected or not when the app was closed, without Override: kept per profile, outside of it
    void remember();
    bool can(const Line &l, const Setting &s) const;
    QString stateText(const Line &l, const QList<Setting> &list) const;
    void apply();
    void revert();
    void restore(const QStringList &names, int applied);
    QStringList leaving() const;
    QString done(int applied, int restored) const;
    bool canRestart() const;
    void follow();
    qint64 m_seen = 0;                          // the browser seen last
    void restart(bool on);
    void check();
    void checked(const QString &error);
    void about();
    void others();                              // the settings of the browser that are not on the list, once per profile
    void describeOther(const QString &name);
    void takeOther(const QString &name);        // ticked: goes to "Manually added"
    void showNew();                              // table: what is new in this version, and what was decided before
    void decide(int what);                      // 0 undecided, 1 ignore, 2 override: for the rows selected
    QString askValue(const Delta &d, const QString &start);      // empty: cancelled
    void refresh();                              // list again after a decision, ticks stay
    void say(const QString &text) { m_said = text; buttons(); }
    const Line *line(QTreeWidgetItem *item) const;
    QString topic() const { return m_topics->currentItem() ? m_topics->currentItem()->data(Qt::UserRole).toString() : QString(); }
    void describeNew(int row);
    QList<QPair<Line, Setting>> chosen() const;

    QList<Profile> m_profiles;
    QList<Line> m_lines;
    std::unique_ptr<Store> m_store;
    std::unique_ptr<Scan> m_scan;
    QJsonObject m_kept;
    QSet<QString> m_ticks, m_forced;           // names of settings; forced: ticked by hand although it is in use or set by the user
    QString m_said;
    bool m_restart = false;                    // opened again as soon as it is closed
    qint64 m_pid = 0;                          // the browser we wait for
    void finish();
    QString m_busy;
    int m_at = -1;
    QToolButton *m_head;
    QWidget *m_panel;
    QTreeWidget *m_list;
    QPushButton *m_start, *m_copy, *m_delete, *m_folder;
    QListWidget *m_topics;
    QLineEdit *m_search;
    Search m_index, m_otherIndex{false};
    int pending(const Line &l, int what) const;      // settings of this line that change with Override (0), or wait for the next start of the browser (1)
    bool rest() const { return topic() == "*rest"; }      // topic with the settings that are not on our list
    QList<Line> m_others2;                       // one line each, id = * and the name
    QHash<QString, Delta> m_free;                // those that may be changed
    QStringList m_foundOthers;
    QStringList m_found;                         // lines found, best first
    QSet<QString> m_words, m_fits;               // words found in the texts; settings that fit by themselves
    int m_outside = 0;                           // found in topics that are not shown
    QBoxLayout *m_middle;
    enum Page { List, Text, Topics, Browser };   // small screens show one of them at a time
    void open(Page p) { m_page = p, arrange(); if (p == Text) QTimer::singleShot(0, this, [this] { m_text->verticalScrollBar()->setValue(0); }); }
    void arrange();
    Page m_page = List;
    bool m_small = false, m_flat = false, m_tight = false;      // flat: little height, list and description side by side
    QWidget *m_bar, *m_foot;
    QToolButton *m_back, *m_find, *m_more, *m_help;
    Title *m_title;
    QPushButton *m_choose;
    QBoxLayout *m_barRow, *m_footRow;
    Split *m_split, *m_outer;                    // list and description; topics and both of them
    Rows *m_rowsNarrow;
    Columns *m_columns;
    QAbstractItemDelegate *m_rowsWide;
    QLabel *m_left, *m_info;
    QTextBrowser *m_text;
    QTreeWidget *m_tree;
    QStackedWidget *m_pages;
    QWidget *m_pick;
    QLabel *m_newText;
    QTableWidget *m_new;
    QWidget *m_decide;                           // Ignore, Override, Undecided
    QCheckBox *m_others, *m_earlier;             // more rows: unrelated to privacy, decided before
    QPushButton *m_undo;
    QList<Delta> m_rows;
    int m_open = -1;                             // new settings not decided yet, -1: never checked
    QPushButton *m_check, *m_revert, *m_apply;
    void watch();
    QFileSystemWatcher m_changes;                // folder of the profile, only while this window is in front
    qint64 m_was = 0;                            // process that had the profile open when the buttons were set
    bool m_ready = false;
    QTimer m_timer, m_soon;
};
