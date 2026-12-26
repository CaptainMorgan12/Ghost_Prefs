#pragma once
#include "db.h"
#include "scan.h"
#include "search.h"
#include "touch.h"
#include <QtWidgets/QtWidgets>
#include <memory>

class Split : public QSplitter {                // list and description: side by side, or below each other when narrow
public:
    Split(QWidget *list, QTextBrowser *text) {
        text->setOpenExternalLinks(true);
        text->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);      // long names of settings
        text->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        text->document()->setDocumentMargin(12);
        TouchScroll::on(text);
        addWidget(list);
        addWidget(text);
        setChildrenCollapsible(false);
        setHandleWidth(8);
    }
protected:
    void resizeEvent(QResizeEvent *e) override {
        const bool wide = width() >= 680;
        if (wide != m_wide || !m_set) {
            m_wide = wide, m_set = true;
            setOrientation(wide ? Qt::Horizontal : Qt::Vertical);
            setSizes(wide ? QList<int>{width() * 62 / 100, width() * 38 / 100} : QList<int>{height() * 66 / 100, height() * 34 / 100});
        }
        QSplitter::resizeEvent(e);
    }
private:
    bool m_wide = false, m_set = false;
};

class Window : public QWidget {
    Q_OBJECT
public:
    Window();
protected:
    void resizeEvent(QResizeEvent *e) override;
private:
    void find(const QString &path);              // looks for profiles, selects this one
    void profiles();
    void copy();
    void remove();
    void load();
    void fill();
    void searched(const QString &text);
    void mark();                                // words searched for, in the description
    bool here(const Line &l) const { return searching() ? m_found.contains(l.id) : topic().isEmpty() || l.topic == topic(); }      // is it in the list shown?
    bool searching() const { return !m_search->text().trimmed().isEmpty(); }
    void show_();
    void details();
    void buttons();
    void ticked(QTreeWidgetItem *item);
    void untickRival(const QString &id);
    void select(int what);                      // 0 nothing, 1 recommended, 2 everything in this topic
    void marks();                               // check boxes as in m_ticks
    bool can(const Line &l, const Setting &s) const;
    QString stateText(const Line &l, const QList<Setting> &list) const;
    void apply();
    void revert();
    void press(int what);
    void check();
    void checked(const QString &error);
    void about();
    void others();                              // the settings of the browser that are not on the list, once per profile
    void describeOther(const QString &name);
    void takeOther(const QString &name);        // ticked: goes to "Manually added"
    void showNew();                              // table: what is new in this version, and what was decided before
    void decide(int row);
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
    QSet<QString> m_ticks, m_forced;           // names of settings; forced: ticked by hand although it is in use or set by the user
    QString m_said;
    int m_waiting = 0;                         // 1 override, 2 revert: done as soon as the browser is closed
    bool m_restart = false;                    // and then it is opened again
    qint64 m_pid = 0;                          // the browser we wait for
    void finish(int what);
    QString m_busy;
    int m_at = -1;
    QToolButton *m_head;
    QWidget *m_panel;
    QTreeWidget *m_list;
    QPushButton *m_start, *m_copy, *m_delete, *m_folder;
    QListWidget *m_topics;
    QLineEdit *m_search;
    Search m_index, m_otherIndex{false};
    bool rest() const { return topic() == "*rest"; }      // topic with the settings that are not on our list
    QList<Line> m_others2;                       // one line each, id = * and the name
    QHash<QString, Delta> m_free;                // those that may be changed
    QStringList m_foundOthers;
    QStringList m_found;                         // lines found, best first
    QSet<QString> m_words, m_fits;               // words found in the texts; settings that fit by themselves
    int m_before = -1;                           // topic shown before the search
    QBoxLayout *m_middle;
    QLabel *m_left, *m_info;
    QTextBrowser *m_text;
    QTreeWidget *m_tree;
    QStackedWidget *m_pages;
    QWidget *m_pick;
    QLabel *m_newText;
    QTableWidget *m_new;
    QCheckBox *m_others;
    QList<Delta> m_rows;
    int m_open = -1;                             // new settings not decided yet, -1: never checked
    QPushButton *m_check, *m_revert, *m_apply;
    QTimer m_timer;
};
