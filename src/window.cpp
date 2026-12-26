#include "window.h"
#include <csignal>

static QString row(const QString &a, const QString &b) { return "<p style='margin:8px 0 0 0'><b>" + a + "</b><br>" + b + "</p>"; }

static QString words(const QString &name) {            // the link opens the browser, only on a tap
    const QString t = Db::explain(name);
    return (t.isEmpty() ? QString() : row("Mozilla's description", t.toHtmlEscaped())) + QString("<p style='margin:8px 0 0 0'><a href='%1'>View in the source code</a></p>").arg(Db::source(name));
}

static QString plain(const QString &v) { return v.isEmpty() ? "not set" : v == "\"\"" ? "empty" : v.size() > 60 ? v.left(57) + "..." : v; }

static const char *const HOME = "https://github.com/CaptainMorgan12/Ghost_Prefs";

static bool launch(const QString &exe, const QStringList &args) {      // on its own, does not write into our output
    QProcess p;
    p.setProgram(exe);
    p.setArguments(args);
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    return p.startDetached();
}

static QIcon dot(const char *color) {
    QPixmap p(20, 20);
    p.fill(Qt::transparent);
    QPainter g(&p);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    g.setBrush(QColor(color));
    g.drawEllipse(4, 4, 12, 12);
    return QIcon(p);
}

static QString tip(const QString &name) {
    const QString t = Db::explain(name);
    return "<p>" + name + (t.isEmpty() ? "" : "<br>" + t.toHtmlEscaped()) + "</p>";
}

Window::Window() {
    auto *v = new QVBoxLayout(this);
    m_head = new QToolButton;
    m_head->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_head->setArrowType(Qt::RightArrow);
    m_head->setCheckable(true);
    m_head->setAutoRaise(true);
    m_head->setMinimumHeight(40);
    m_head->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_list = new QTreeWidget;
    m_list->setHeaderLabels({"Profile", "State"});
    m_list->setRootIsDecorated(false);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->setFixedHeight(170);
    m_start = new QPushButton("Start");
    m_copy = new QPushButton("Copy");
    m_delete = new QPushButton("Delete copy");
    m_folder = new QPushButton("Folder");
    m_start->setToolTip("Starts the browser with this profile");
    m_copy->setToolTip("Creates a copy for testing. The original is not changed.");
    m_panel = new QWidget;
    auto *pv = new QVBoxLayout(m_panel);
    pv->setContentsMargins(0, 0, 0, 0);
    pv->addWidget(m_list);
    auto *ph = new QHBoxLayout;
    for (QPushButton *b : {m_start, m_copy, m_delete, m_folder}) b->setMinimumHeight(42), ph->addWidget(b);
    pv->addLayout(ph);
    m_panel->hide();
    m_left = new QLabel;
    m_left->setWordWrap(true);

    m_search = new QLineEdit;
    m_search->setObjectName("search");
    m_search->setPlaceholderText("Search by name or description, for example: crash report");
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumHeight(42);
    m_topics = new QListWidget;
    m_topics->setFrameShape(QFrame::NoFrame);
    m_topics->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_topics->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_topics->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_topics->setStyleSheet("QListView::item { padding: 9px 10px; }");
    m_topics->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    TouchScroll::on(m_topics);
    TouchScroll::on(m_list);

    m_tree = new QTreeWidget;
    m_tree->setObjectName("settings");
    m_tree->setHeaderLabels({"Setting", "Exposes data to", "State"});
    m_tree->setIndentation(18);
    m_tree->setStyleSheet("QTreeView::item { min-height: 36px; }");
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    TouchScroll::on(m_tree);

    m_pick = new QWidget;
    auto *pick = new QHBoxLayout(m_pick);
    pick->setContentsMargins(0, 0, 0, 0);
    const char *names[] = {"Clear", "Select recommended", "Select all"};
    for (int k : {1, 2, 0}) {
        auto *b = new QPushButton(names[k]);
        b->setFlat(true);
        b->setMinimumHeight(40);
        connect(b, &QPushButton::clicked, this, [this, k] { select(k); });
        pick->addWidget(b);
    }
    pick->addStretch();
    auto *left = new QWidget;
    auto *lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->addWidget(m_pick);
    m_new = new QTableWidget(0, 5);
    m_new->setHorizontalHeaderLabels({"Decision", "New setting", "Default", "New value", "Topic"});
    m_new->verticalHeader()->hide();
    m_new->setTextElideMode(Qt::ElideMiddle);
    m_new->setWordWrap(false);
    m_new->verticalHeader()->setDefaultSectionSize(42);
    m_new->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_new->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_new->setSelectionMode(QAbstractItemView::SingleSelection);
    m_new->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    TouchScroll::on(m_new);
    m_newText = new QLabel;
    m_newText->setWordWrap(true);
    auto *fresh = new QWidget;
    auto *fv = new QVBoxLayout(fresh);
    fv->setContentsMargins(0, 6, 0, 0);
    fv->addWidget(m_newText);
    fv->addWidget(m_new, 1);
    m_others = new QCheckBox;
    fv->addWidget(m_others);
    connect(m_others, &QCheckBox::toggled, this, [this] { showNew(); });
    m_pages = new QStackedWidget;
    m_pages->addWidget(m_tree);
    m_pages->addWidget(fresh);
    lv->addWidget(m_pages, 1);
    connect(m_new, &QTableWidget::currentCellChanged, this, [this](int r) { describeNew(r); });

    m_text = new QTextBrowser;
    m_middle = new QBoxLayout(QBoxLayout::LeftToRight);
    m_middle->addWidget(m_topics);
    m_middle->addWidget(new Split(left, m_text), 1);
    m_info = new QLabel;
    m_info->setObjectName("info");
    m_info->setWordWrap(true);
    m_check = new QPushButton("Check");
    m_revert = new QPushButton("Revert");
    m_apply = new QPushButton("Override");
    m_check->setToolTip("Reads the settings in effect from the browser and detects new ones");
    auto *h = new QHBoxLayout;
    for (QPushButton *b : {m_check, m_revert, m_apply}) b->setMinimumHeight(42), h->addWidget(b);
    v->addWidget(m_head);
    v->addWidget(m_panel);
    v->addWidget(m_left);
    v->addWidget(m_search);
    auto *bar = new QMenuBar;                            // sizes for fingers
    bar->setStyleSheet("QMenuBar::item { padding: 9px 14px; } QMenu::item { padding: 11px 26px; }");
    QMenu *help = bar->addMenu("&Help");
    help->addAction("Report a bug", this, [] { QDesktopServices::openUrl(QUrl(QString(HOME) + "/issues/new")); });
    help->addAction("Project page", this, [] { QDesktopServices::openUrl(QUrl(HOME)); });
    help->addSeparator();
    help->addAction("About", this, &Window::about);
    v->setMenuBar(bar);
    v->addLayout(m_middle, 1);
    v->addWidget(m_info);
    v->addLayout(h);
    setMinimumWidth(340);
    resize(1180, 720);

    connect(m_head, &QToolButton::toggled, this, [this](bool on) { m_panel->setVisible(on); m_head->setArrowType(on ? Qt::DownArrow : Qt::RightArrow); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *i) { if (i) m_at = m_list->indexOfTopLevelItem(i), load(); });
    connect(m_start, &QPushButton::clicked, this, [this] {
        const Profile &p = m_profiles[m_at];
        say(launch(p.exe, {"--no-remote", "--profile", p.path}) ? p.browser + " is starting with: " + p.name.toHtmlEscaped() + "." : "The browser could not be started.");
    });
    connect(m_copy, &QPushButton::clicked, this, &Window::copy);
    connect(m_delete, &QPushButton::clicked, this, &Window::remove);
    connect(m_folder, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_profiles[m_at].path)); });
    connect(m_topics, &QListWidget::currentRowChanged, this, [this](int row) {      // a topic chosen: the search is over
        m_before = row;
        if (searching() && rest()) searched(m_search->text());          // the same words among the other settings
        else if (searching()) m_search->clear();
        else show_();
    });
    connect(m_topics, &QListWidget::itemClicked, this, [this](QListWidgetItem *i) { if (searching() && !rest()) m_before = m_topics->row(i), m_search->clear(); });
    connect(m_search, &QLineEdit::textChanged, this, &Window::searched);
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] { m_search->setFocus(), m_search->selectAll(); });
    connect(new QShortcut(Qt::Key_Escape, m_search, nullptr, nullptr, Qt::WidgetShortcut), &QShortcut::activated, m_search, &QLineEdit::clear);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &Window::details);
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *i, int c) { if (c == 0) ticked(i); });
    connect(m_apply, &QPushButton::clicked, this, [this] { press(1); });
    connect(m_revert, &QPushButton::clicked, this, [this] { press(2); });
    connect(m_check, &QPushButton::clicked, this, &Window::check);
    connect(&m_timer, &QTimer::timeout, this, &Window::buttons);      // is the browser open? only while this window is
    m_timer.start(2000);

    find({});
}

void Window::find(const QString &path) {
    m_profiles = findProfiles();
    m_at = -1;
    {
        const QSignalBlocker b(m_list);
        m_list->clear();
        for (int k = 0; k < m_profiles.size(); ++k) {
            const Profile &p = m_profiles[k];
            auto *i = new QTreeWidgetItem(m_list, {(p.never ? p.browser + " · " + p.name : p.label()) + "\n" + QString(p.path).replace(QDir::homePath(), "~")});
            i->setToolTip(0, p.path);
            if (p.never) i->setFlags(Qt::NoItemFlags);
            else if (m_at < 0 || p.path == path) m_at = k;
        }
        if (m_at >= 0) m_list->setCurrentItem(m_list->topLevelItem(m_at));
    }
    load();
}

void Window::profiles() {                        // state of each profile, and what can be done with the chosen one
    const QSignalBlocker b(m_list);
    for (int k = 0; k < m_profiles.size(); ++k) {
        const Profile &p = m_profiles[k];
        m_list->topLevelItem(k)->setText(1, p.never ? "Never used" : p.running() ? "Open now" : p.standard ? "Standard" : p.copy ? "Copy" : "Closed");
    }
    const bool ok = m_at >= 0 && m_busy.isEmpty() && !m_scan, open = ok && m_profiles[m_at].running();
    m_start->setEnabled(ok && !open && !m_profiles[m_at].exe.isEmpty());
    m_copy->setEnabled(ok && !open && !m_profiles[m_at].copy);
    m_delete->setEnabled(ok && !open && m_profiles[m_at].copy);
    m_folder->setEnabled(m_at >= 0);
    m_list->setEnabled(m_busy.isEmpty() && !m_scan && !m_waiting);
    m_head->setText(m_at < 0 ? "No browser profile found" : m_profiles[m_at].label() + (m_profiles[m_at].running() ? " · open now" : ""));
}

void Window::copy() {
    const Profile p = m_profiles[m_at];
    m_busy = "Copying " + p.name.toHtmlEscaped() + " ...";
    buttons();
    auto result = std::make_shared<QPair<QString, QString>>();
    QThread *t = QThread::create([p, result] { result->first = copyProfile(p, &result->second); });
    connect(t, &QThread::finished, this, [this, t, result] {
        t->deleteLater();
        m_busy.clear();
        if (!result->first.isEmpty()) return say(result->first.toHtmlEscaped());
        find(result->second);
        say("Copy created, not signed in to Sync. Apply the settings with Override and open the copy with Start. After a successful test, apply them to the original and delete the copy.");
    });
    t->start();
}

void Window::remove() {
    const Profile p = m_profiles[m_at];
    if (QMessageBox::question(this, "Delete copy", p.name + "\n" + p.path + "\n\nMove this copy to the trash? The original is not changed.", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    const QString e = removeCopy(p);
    find({});
    say(e.isEmpty() ? "Copy moved to the trash." : e.toHtmlEscaped());
}

void Window::resizeEvent(QResizeEvent *e) {      // topics: a column on the left, or a row on top when narrow
    const bool wide = width() >= 680;
    m_middle->setDirection(wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_topics->setFlow(wide ? QListView::TopToBottom : QListView::LeftToRight);
    m_topics->setMinimumSize(0, 0);
    m_topics->setMaximumSize(wide ? 225 : QWIDGETSIZE_MAX, wide ? QWIDGETSIZE_MAX : 44);
    if (wide) m_topics->setMinimumWidth(225);
    m_tree->setColumnHidden(1, !wide);                                // the description says it too
    QWidget::resizeEvent(e);
}

void Window::load() {
    m_lines = Db::lines();
    m_said.clear();
    m_ticks.clear();
    m_forced.clear();
    if (m_at < 0 || m_lines.isEmpty()) {
        m_store.reset();
        m_text->setText(m_lines.isEmpty() ? "The list of settings was not found." : "No browser profile found. Start the browser once, then reopen this app.");
        return buttons();
    }
    const Profile p = m_profiles[m_at];
    m_store = std::make_unique<Store>(p, m_lines);
    m_store->setKnown(Db::loadScan(p), {});
    m_store->settle();
    const QStringList s = m_store->services();
    m_left->setText("In use, not changed: " + s.join(", ") + ".");
    m_left->setVisible(!s.isEmpty());
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name) || (l.tick && can(l, s))) m_ticks << s.name;
    fill();
}

const Line *Window::line(QTreeWidgetItem *i) const {
    if (i && i->parent()) i = i->parent();
    if (i) for (const Line &l : m_lines) if (l.id == i->data(0, Qt::UserRole).toString()) return &l;
    return nullptr;
}

bool Window::can(const Line &l, const Setting &s) const {
    const St x = m_store->state(s);
    return !l.shown() && (m_store->reason(l, s).isEmpty() || (m_forced.contains(s.name) && x != St::Missing && x != St::Locked && !m_store->untouchable(s)));
}

QList<QPair<Line, Setting>> Window::chosen() const {
    QList<QPair<Line, Setting>> o;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_ticks.contains(s.name) && can(l, s)) o << qMakePair(l, s);
    return o;
}

void Window::searched(const QString &text) {      // in all topics; when the field is empty again: back to the topic from before
    const bool on = searching();
    m_found.clear(), m_words.clear(), m_fits.clear(), m_foundOthers.clear();
    if (on && rest()) {
        others();
        const Search::Result r = m_otherIndex.find(text);
        for (const auto &h : r.hits) m_foundOthers << m_others2[h.line].id;
        m_words = r.words;
    } else if (on) {
        const Search::Result r = m_index.find(text);
        for (const auto &h : r.hits) m_found << m_lines[h.line].id, m_fits += h.settings;
        m_words = r.words;
    }
    if (on && m_topics->currentRow() != 1 && !rest()) {
        m_before = m_topics->currentRow();
        const QSignalBlocker b(m_topics);
        m_topics->setCurrentRow(1);
    } else if (!on && m_before >= 0) {
        const QSignalBlocker b(m_topics);
        m_topics->setCurrentRow(m_before);
        m_before = -1;
    }
    show_();
}

void Window::mark() {
    QList<QTextEdit::ExtraSelection> all;
    if (searching())
        for (const QString &w : m_words) {
            const auto how = w.size() < 4 ? QTextDocument::FindWholeWords : QTextDocument::FindFlags();
            for (QTextCursor c = m_text->document()->find(w, 0, how); !c.isNull() && all.size() < 300; c = m_text->document()->find(w, c, how)) {
                QTextEdit::ExtraSelection x;
                x.cursor = c;
                x.format.setBackground(QColor("#ffe08a"));
                x.format.setForeground(Qt::black);
                all << x;
            }
        }
    m_text->setExtraSelections(all);
}

void Window::fill() {                            // topics with the number of selected lines
    m_index.build(m_lines);
    m_others2.clear();
    const int at = m_topics->currentRow() < 0 ? 1 : m_topics->currentRow();
    {
        const QSignalBlocker b(m_topics);
        m_topics->clear();
        auto *fresh = new QListWidgetItem("New settings", m_topics);
        fresh->setData(Qt::UserRole, "*new");
        QStringList names{QString()};
        for (const Line &l : m_lines) if (!names.contains(l.topic)) names << l.topic;
        for (const QString &n : names) {
            auto *i = new QListWidgetItem(n.isEmpty() ? "All topics" : n, m_topics);
            i->setData(Qt::UserRole, n);
        }
        (new QListWidgetItem("Other settings", m_topics))->setData(Qt::UserRole, "*rest");
        m_topics->setCurrentRow(at < m_topics->count() ? at : 1);
    }
    if (searching()) return searched(m_search->text());
    show_();
}

void Window::show_() {
    const bool fresh = topic() == "*new";
    m_pick->setVisible(!fresh && !rest());
    m_pages->setCurrentIndex(fresh);
    m_open = m_store->known().isEmpty() ? -1 : int(Db::fresh(m_store->known(), m_lines).size());
    if (fresh) { showNew(); return buttons(); }
    static const QIcon good = dot("#2e9e5b"), ask = dot("#e0a100");       // good to go; read first
    const QString now = m_tree->currentItem() ? m_tree->currentItem()->data(0, Qt::UserRole).toString() : QString();
    {
        const QSignalBlocker b(m_tree);
        QSet<QString> unfolded;
        for (int k = 0; k < m_tree->topLevelItemCount(); ++k) if (m_tree->topLevelItem(k)->isExpanded()) unfolded << m_tree->topLevelItem(k)->data(0, Qt::UserRole).toString();
        m_tree->clear();
        const char *heads[] = {"Recommended, already on", "Recommended", "Optional", "Manually added"};
        const auto part = [](const Line &l) { return l.shown() ? 0 : l.level == "own" ? 3 : l.tick ? 1 : 2; };
        const auto head = [this](const QString &text) {
            auto *h = new QTreeWidgetItem(m_tree, {text});
            h->setFlags(Qt::ItemIsEnabled);
            h->setFirstColumnSpanned(true);
            QFont f = h->font(0);
            f.setBold(true);
            h->setFont(0, f);
        };
        const auto add = [&](const Line &l) {
            const int n = int(l.settings.size());
            auto *i = new QTreeWidgetItem(m_tree, {n > 1 ? QString("%1 (%2)").arg(l.title).arg(n) : l.title});
            i->setData(0, Qt::UserRole, l.id);
            i->setIcon(0, part(l) < 2 ? good : ask);
            i->setToolTip(0, n == 1 ? tip(l.settings[0].name) : l.title);
            if (!l.shown()) i->setFlags(i->flags() | Qt::ItemIsUserCheckable);
            if (n > 1)
                for (const Setting &s : l.settings) {
                    auto *c = new QTreeWidgetItem(i, {s.what.section(": ", 0, 0)});
                    c->setData(0, Qt::UserRole, s.name);
                    c->setToolTip(0, tip(s.name));
                    if (QFont f = c->font(0); searching() && m_fits.contains(s.name)) f.setBold(true), c->setFont(0, f);
                    if (!l.shown()) c->setFlags(c->flags() | Qt::ItemIsUserCheckable);
                }
            i->setText(1, l.to.isEmpty() ? QStringLiteral("\u2013") : l.to);
            i->setExpanded(unfolded.contains(l.id));
            if (l.id == now) m_tree->setCurrentItem(i);
        };
        const auto other = [&](const QString &id) {
            const QString name = id.mid(1);
            auto *i = new QTreeWidgetItem(m_tree, {name, Db::reason(name).isEmpty() ? "Not reviewed" : "", m_store->known().isEmpty() ? QString() : plain(m_store->now({name, {}, {}, m_store->known().value(name).def, {}, {}, {}})).left(14)});
            i->setData(0, Qt::UserRole, id);
            i->setToolTip(0, tip(name));
            if (m_free.contains(name)) i->setFlags(i->flags() | Qt::ItemIsUserCheckable), i->setCheckState(0, Qt::Unchecked);
            if (id == now) m_tree->setCurrentItem(i);
        };
        if (searching()) {                                               // best first
            const qsizetype n = m_found.size() + m_foundOthers.size();
            head(!n ? "No results" : QString("%1 %2").arg(n).arg(n == 1 ? "result" : "results"));
            for (const QString &id : m_found) for (const Line &l : m_lines) if (l.id == id) add(l);
            for (const QString &id : m_foundOthers) other(id);
            m_tree->setCurrentItem(m_tree->topLevelItem(n ? 1 : 0));
        } else {
            for (int k = 0; k < 4; ++k) {
                bool any = false;
                for (const Line &l : m_lines) {
                    if (!here(l) || part(l) != k) continue;
                    if (!any) any = true, head(heads[k]);
                    add(l);
                }
            }
            if (rest()) {
                others();
                head("Not related to privacy, or not reviewed");
                for (const Line &l : m_others2) other(l.id);
            }
        }
    }
    marks();
    details();
    buttons();
}


void Window::marks() {
    const QSignalBlocker b(m_tree);
    for (int k = 0; k < m_tree->topLevelItemCount(); ++k) {
        QTreeWidgetItem *i = m_tree->topLevelItem(k);
        const Line *l = line(i);
        if (!l || l->shown()) continue;
        int on = 0, all = 0;
        for (const Setting &s : l->settings) on += m_ticks.contains(s.name), all += m_ticks.contains(s.name) || can(*l, s);
        i->setCheckState(0, !on ? Qt::Unchecked : on == all ? Qt::Checked : Qt::PartiallyChecked);
        for (int c = 0; c < i->childCount(); ++c) i->child(c)->setCheckState(0, m_ticks.contains(i->child(c)->data(0, Qt::UserRole).toString()) ? Qt::Checked : Qt::Unchecked);
    }
}

static QString keep(const Line &l) { return l.effect == "off" ? "Reason to keep it enabled" : l.effect == "on" ? "Reason to keep it disabled" : "Note"; }

void Window::details() {
    QTreeWidgetItem *i = m_tree->currentItem();
    const Line *l = line(i);
    if (const QString id = i ? i->data(0, Qt::UserRole).toString() : QString(); id.startsWith('*')) return describeOther(id.mid(1));
    if (!l) return m_text->setText(searching() && m_found.isEmpty() && m_foundOthers.isEmpty() ? "No setting contains all of these words." : "Select a setting to display its description.");
    const bool child = i->parent(), one = child || l->settings.size() == 1;
    QString h = "<h3 style='margin:0'>" + (child ? i->text(0) : l->title).toHtmlEscaped() + "</h3>";
    if (child) h += "<p style='margin:4px 0 0 0'>Part of: " + l->title.toHtmlEscaped() + "</p>";
    else {
        h += row("Description", l->benefit.toHtmlEscaped());
        const bool page = l->to == "Websites" || l->to == "Trackers" || l->to == "Call partners" || l->to == "People in the call";      // what an open page gets, not what Firefox sends by itself
        const QString source = l->source.isEmpty() ? QString() : "<br><small>Source: " + l->source.toHtmlEscaped() + "</small>";
        if (page) h += row("Exposed to " + l->to.toLower(), l->data.toHtmlEscaped() + source);
        else if (!l->to.isEmpty() || l->across.isEmpty()) h += row("Sends data", l->source.isEmpty() ? QString("Unknown.") : l->to.isEmpty() ? "No." + source : "Yes, to: " + l->to.toHtmlEscaped() + ".<br>" + l->data.toHtmlEscaped() + source);
        if (!l->across.isEmpty()) h += row("Across websites", l->across.toHtmlEscaped() + (!page && l->to.isEmpty() ? source : QString()));
        if (l->shown()) h += row("In this profile", stateText(*l, l->settings) == "On" ? "On. No action required." : "<b>Changed.</b> To restore it: Settings, Privacy &amp; Security, Enhanced Tracking Protection, Standard. For single settings: about:config, reset.");
        else if (!l->effect.isEmpty()) h += row("Override", l->effect == "off" ? "Disables this feature." : "Enables this feature.");
        if (!l->risk.isEmpty()) h += row(keep(*l), l->risk.toHtmlEscaped());
    }
    for (const Setting &s : l->settings) {
        if (child && s.name != i->data(0, Qt::UserRole).toString()) continue;
        const QString left = can(*l, s) ? QString() : m_store->reason(*l, s);
        QString t = one ? QString() : "<b>" + s.what.section(": ", 0, 0).toHtmlEscaped() + "</b><br>";
        if (child && s.what.contains(": ")) h += row("Effect of Override", s.what.section(": ", 1).toHtmlEscaped());
        t += s.name + "<br>Firefox default: " + plain(m_store->defaultOf(s)).toHtmlEscaped() + "<br>Now: " + plain(m_store->now(s)).toHtmlEscaped() + (l->shown() ? "" : "<br>Override: ");
        if (!l->shown()) t += left.isEmpty() ? plain(s.value).toHtmlEscaped() + (s.write == "once" ? ", set once" : ", set at every start") : "not changed, " + left.toHtmlEscaped();
        h += one ? row("In about:config", t) : (&s == &l->settings.first() ? row(QString("In about:config, %1 settings").arg(l->settings.size()), {}) : QString()) + "<p style='margin:6px 0 0 0'>" + t + "</p>";
        if (one) h += words(s.name);
    }
    m_text->setText(h);
    mark();
}

void Window::untickRival(const QString &id) {     // two lines that contradict each other: the one chosen last counts
    const QString other = id == "strict" ? "private-protection" : id == "private-protection" ? "strict" : QString();
    if (!other.isEmpty()) for (const Line &l : m_lines) if (l.id == other) for (const Setting &s : l.settings) if (!m_store->ours(s.name)) m_ticks.remove(s.name), m_forced.remove(s.name);
}

void Window::ticked(QTreeWidgetItem *i) {
    if (const QString id = i->data(0, Qt::UserRole).toString(); id.startsWith('*')) {
        if (i->checkState(0) == Qt::Checked) QTimer::singleShot(0, this, [this, id] { takeOther(id.mid(1)); });
        return;
    }
    const Line *l = line(i);
    if (!l) return;
    const bool child = i->parent(), on = i->checkState(0) == Qt::Checked;
    bool mine = false;
    for (const Setting &s : l->settings) mine = mine || m_store->ours(s.name) || m_ticks.contains(s.name);
    const bool sure = !on || l->level != "red" || mine
        || QMessageBox::question(this, l->title, keep(*l) + ":\n\n" + l->risk + "\n\nSelect anyway?", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    if (sure)
        for (const Setting &s : l->settings) {
            if (child && s.name != i->data(0, Qt::UserRole).toString()) continue;
            if (!on) m_ticks.remove(s.name), m_forced.remove(s.name);
            else {
                if (child || l->settings.size() == 1 || m_store->state(s) == St::Changed) m_forced << s.name;     // chosen by hand, one by one: also where something speaks against it
                if (can(*l, s)) m_ticks << s.name;
            }
        }
    if (on && sure) untickRival(l->id);
    m_said.clear();
    marks();
    details();
    buttons();
}

void Window::select(int what) {                  // in the list shown (topic, search, or everything); what is applied stays selected
    QStringList careful;
    if (what == 2) for (const Line &l : m_lines) if (here(l) && l.level == "red") careful << "\u2022 " + l.title + ": " + l.risk;
    bool red = false;
    if (!careful.isEmpty()) {
        const auto a = QMessageBox::question(this, "Select all", "Reasons to keep the current state:\n\n" + careful.join("\n\n") + "\n\nInclude these settings?", QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
        if (a == QMessageBox::Cancel) return;
        red = a == QMessageBox::Yes;
    }
    for (const Line &l : m_lines) {
        if (!here(l)) continue;
        for (const Setting &s : l.settings) {
            m_forced.remove(s.name);
            if (what && (m_store->ours(s.name) || (can(l, s) && (l.tick || (what == 2 && (red || l.level != "red")))))) m_ticks << s.name;
            else m_ticks.remove(s.name);
        }
    }
    if (red) untickRival("strict");
    m_said.clear();
    marks();
    details();
    buttons();
}

QString Window::stateText(const Line &l, const QList<Setting> &list) const {
    if (l.shown()) return std::all_of(list.begin(), list.end(), [this](const Setting &s) { return m_store->state(s) == St::Already; }) ? "On" : "Changed";
    const QString now = l.effect == "off" ? "On" : l.effect == "on" ? "Off" : "Default", then = l.effect == "off" ? "Off" : l.effect == "on" ? "On" : "Applied";
    int good = 0, changed = 0, will = 0, open = 0;
    QString why;
    for (const Setting &s : list) {
        const St x = m_store->state(s);
        if (x == St::Applied || x == St::Next || x == St::Already) ++good;
        else if (x == St::Changed) ++changed;
        else if (can(l, s)) ++open, will += m_ticks.contains(s.name);
        else if (why.isEmpty()) why = x == St::Yours ? "Set manually" : x == St::Missing ? "Not available" : x == St::Locked ? "Fixed" : "In use";
    }
    if (will) return (good ? "Partly " + now.toLower() : now) + " \u2192 " + then.toLower();
    if (changed) return "Changed later";
    if (open) return good ? "Partly " + now.toLower() : now;
    return why.isEmpty() ? then : why;
}

void Window::buttons() {
    profiles();
    const bool ready = m_store && !m_scan && m_busy.isEmpty(), open = ready && m_store->profile.running();
    int ours = 0;
    if (ready) for (const Line &l : m_lines) for (const Setting &s : l.settings) ours += m_ticks.contains(s.name) && m_store->ours(s.name);
    int n = 0;
    if (ready) for (const auto &x : chosen()) n += m_store->needs(x.second, m_forced.contains(x.second.name));
    if (ready && !open && !m_waiting) m_store->settle();
    if (m_waiting && ready && !open && (m_pid <= 0 || ::kill(pid_t(m_pid), 0) != 0)) {      // closed, and the process has ended
        m_timer.start(2000);
        return finish(m_waiting);
    }
    m_apply->setText(m_waiting == 1 ? "Cancel" : "Override");
    m_revert->setText(m_waiting == 2 ? "Cancel" : "Revert");
    m_apply->setEnabled(ready && (m_waiting ? m_waiting == 1 : n > 0));
    m_revert->setEnabled(ready && (m_waiting ? m_waiting == 2 : ours > 0));
    m_check->setEnabled(ready && !m_waiting);
    m_tree->setEnabled(!m_scan && m_busy.isEmpty() && !m_waiting);
    if (!m_store) return m_info->clear();

    const QSignalBlocker b(m_tree);
    const bool dark = palette().color(QPalette::Base).lightness() < 128;
    for (int k = 0; k < m_tree->topLevelItemCount(); ++k) {
        QTreeWidgetItem *i = m_tree->topLevelItem(k);
        const Line *l = line(i);
        if (!l) continue;
        const auto paint = [&](QTreeWidgetItem *x, const QList<Setting> &list) {
            const QString t = stateText(*l, list);
            x->setText(2, t);
            x->setForeground(2, l->shown() ? QColor(t != "On" ? "#e0533d" : dark ? "#5fd38d" : "#1d7a45") : t.contains(QChar(0x2192)) ? palette().color(QPalette::Link) : m_store->ours(list.first().name) ? QColor(dark ? "#5fd38d" : "#1d7a45") : palette().color(QPalette::PlaceholderText));
        };
        paint(i, l->settings);
        for (int c = 0; c < i->childCount(); ++c) paint(i->child(c), {l->settings[c]});
    }
    for (int k = 0; k < m_topics->count(); ++k) {
        const QString t = m_topics->item(k)->data(Qt::UserRole).toString();
        if (t == "*new") {
            m_topics->item(k)->setText(m_open < 0 ? "New settings  ?" : m_open ? QString("New settings  %1").arg(m_open) : "New settings");
            QFont f = m_topics->font();
            f.setBold(m_open > 0);
            m_topics->item(k)->setFont(f);
            continue;
        }
        if (t == "*rest") {
            QSet<QString> ours;
            for (const Line &l : m_lines) for (const Setting &s : l.settings) ours << s.name;
            m_topics->item(k)->setText(QString("Other settings  %1").arg((m_store->known().isEmpty() ? Db::knownNames().size() : m_store->known().size()) - ours.size()));
            continue;
        }
        int all = 0, on = 0;
        for (const Line &l : m_lines) if ((t.isEmpty() || l.topic == t) && !l.shown()) for (const Setting &s : l.settings) ++all, on += m_ticks.contains(s.name);
        m_topics->item(k)->setText(QString("%1  %2/%3").arg(t.isEmpty() ? "All topics" : t).arg(on).arg(all));
    }
    if (!m_busy.isEmpty()) return m_info->setText(m_busy);
    if (m_waiting && m_restart) return m_info->setText("<b>Close " + m_store->profile.browser + " with Ctrl+Q.</b> " + (m_waiting == 1 ? "The settings are then applied" : "The old settings are then restored") + ", and " + m_store->profile.browser + " reopens with its tabs.");      // only the browser itself can close without losing anything
    if (m_waiting) return m_info->setText("<b>Close " + m_store->profile.browser + ".</b> " + (m_waiting == 1 ? QString("%1 settings are then applied.").arg(n) : QString("%1 old settings are then restored.").arg(ours)));
    if (m_scan) return m_info->setText("Checking " + m_store->profile.browser + " ...");
    int waiting = 0;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) waiting += m_store->state(s) == St::Next;
    m_info->setText((!m_said.isEmpty() ? m_said : n ? QString(n == 1 ? "Override will change %1 setting." : "Override will change %1 settings.").arg(n) : waiting ? QString(open ? (waiting == 1 ? "%1 setting is waiting for the next start. <b>Restart %2 for it to take effect.</b>" : "%1 settings are waiting for the next start. <b>Restart %2 for them to take effect.</b>") : waiting == 1 ? "%1 setting is applied to this profile. It takes effect when %2 is started with it." : "%1 settings are applied to this profile. They take effect when %2 is started with it.").arg(waiting).arg(m_store->profile.browser) : "No changes pending.") );
}

void Window::press(int what) {                   // the browser keeps its settings in memory while it is open and writes them back when it closes
    if (m_waiting) { m_waiting = 0, m_restart = false, m_said.clear(), m_timer.start(2000); return buttons(); }       // pressed again: cancelled
    const Profile &p = m_store->profile;
    const qint64 pid = p.pid();
    if (!pid) return what == 1 ? apply() : revert();
    QMessageBox q(QMessageBox::Question, what == 1 ? "Override" : "Revert", p.browser + " is open.", QMessageBox::NoButton, this);
    q.setInformativeText("Changes take effect when it is restarted.");
    const bool own = pid > 0 && !p.exe.isEmpty() && QFileInfo(QString("/proc/%1/exe").arg(pid)).symLinkTarget().startsWith(QFileInfo(p.dir).canonicalFilePath());
    QPushButton *now = own ? q.addButton("Restart now", QMessageBox::AcceptRole) : nullptr;
    QPushButton *later = q.addButton(what == 1 ? "At the next restart" : "When it is closed", QMessageBox::ActionRole);
    q.addButton(QMessageBox::Cancel);
    q.exec();
    m_said.clear();
    if (now && q.clickedButton() == now) {
        m_waiting = what, m_restart = true;
    } else if (q.clickedButton() == later) {
        if (what == 1) return apply();
        m_waiting = what;
    }
    m_pid = pid;
    m_timer.start(m_waiting ? 300 : 2000);
    buttons();
}

void Window::finish(int what) {
    const bool again = m_restart;
    m_waiting = 0, m_restart = false;
    what == 1 ? apply() : revert();
    if (!again) return;
    const Profile p = m_store->profile;
    m_store->keepTabs();
    const QString said = m_said.section(QRegularExpression(" (They take|It takes) effect"), 0, 0);
    say(said + (launch(p.exe, p.standard ? QStringList() : QStringList{"--no-remote", "--profile", p.path}) ? " " + p.browser + " is restarting." : " Start " + p.browser + "."));
}

void Window::apply() {
    int n = 0;
    QList<QPair<Line, Setting>> list;
    for (const auto &x : chosen()) if (m_store->needs(x.second, m_forced.contains(x.second.name))) list << x;
    const QString e = m_store->override_(list, &n);
    m_forced.clear();
    show_();
    say(e.isEmpty() ? QString(n == 1 ? "%1 setting applied. It takes effect when %2 is %3." : "%1 settings applied. They take effect when %2 is %3.").arg(n).arg(m_store->profile.browser, m_store->profile.running() ? "restarted" : "started") : e.toHtmlEscaped());
}

void Window::revert() {
    QStringList names, kept;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_ticks.contains(s.name) && m_store->ours(s.name)) names << s.name;
    int n = 0;
    const QString e = m_store->revert(names, &n, &kept);
    show_();
    say(!e.isEmpty() ? e.toHtmlEscaped() : QString(n == 1 ? "%1 old setting restored." : "%1 old settings restored.").arg(n) + (kept.isEmpty() ? "" : " Not restored, because changed later: " + kept.join(", ").toHtmlEscaped()));
}

void Window::check() {
    m_store->read();
    m_scan = std::make_unique<Scan>(m_store->profile, m_store->probe());
    connect(m_scan.get(), &Scan::finished, this, &Window::checked, Qt::QueuedConnection);
    buttons();
    m_scan->start();
}

void Window::checked(const QString &error) {
    const std::unique_ptr<Scan> scan = std::move(m_scan);
    if (!error.isEmpty()) return say(error.toHtmlEscaped());
    Db::saveScan(m_store->profile, scan->known);
    m_store->setKnown(scan->known, scan->effective);
    int ours = 0;
    QStringList bad;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name)) { ++ours; if (m_store->effective(s.name) != s.value) bad << s.name; }
    const QList<Delta> fresh = Db::fresh(scan->known, m_lines);
    show_();
    QString t = QString("%1 %2: ").arg(m_store->profile.browser, scan->version);
    t += !ours ? "no settings applied yet" : bad.isEmpty() ? QString("all %1 applied settings are in effect").arg(ours) : QString("%1 of %2 applied settings are in effect. Not in effect: %3").arg(ours - bad.size()).arg(ours).arg(bad.join(", ").toHtmlEscaped());
    if (!fresh.isEmpty()) m_topics->setCurrentRow(0);
    say(t + (fresh.isEmpty() ? QString(". No new settings among %1.").arg(scan->known.size()) : QString(". <b>%1 new settings: decision required.</b>").arg(fresh.size())));
}

void Window::refresh() {
    const auto known = m_store->known();
    const Prefs effective = m_store->inEffect();
    m_lines = Db::lines();
    m_store = std::make_unique<Store>(m_profiles[m_at], m_lines);
    m_store->setKnown(known, effective);
    fill();
}

void Window::others() {
    if (!m_others2.isEmpty()) return;
    QSet<QString> seen;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) seen << s.name;
    QMap<QString, Known> all = m_store->known();
    if (all.isEmpty()) for (const QString &n : Db::knownNames()) all[n] = {};       // not checked yet: names only
    m_free.clear();
    for (const Delta &d : newSettings(all, seen, m_lines)) m_free[d.name] = d;
    for (auto i = all.begin(); i != all.end(); ++i) {
        if (seen.contains(i.key())) continue;
        Line l;
        l.id = '*' + i.key();
        l.settings << Setting{i.key(), i->type, {}, i->def, {}, {}, {}};
        m_others2 << l;
    }
    m_otherIndex.build(m_others2);
}

void Window::describeOther(const QString &name) {
    const Known k = m_store->known().value(name);
    static const QRegularExpression hump("(?<=\\p{Ll})(?=\\p{Lu})|[._-]+");
    QString h = "<h3 style='margin:0'>" + name.toHtmlEscaped() + "</h3>";
    h += row("Mozilla's description", !Db::explain(name).isEmpty() ? Db::explain(name).toHtmlEscaped() : "None. In words: " + QString(name).replace(hump, " ").toLower().toHtmlEscaped() + ".");
    h += row("Reason for not being listed", Db::reason(name).isEmpty() ? "Not reviewed." : Db::reason(name).toHtmlEscaped());
    if (k.def.isEmpty()) h += row("Firefox default", m_store->known().isEmpty() ? "Available after <b>Check</b>." : "None.");
    else h += row("Firefox default", plain(k.def).toHtmlEscaped()) + row("Now", plain(m_store->now({name, k.type, {}, k.def, {}, {}, {}})).toHtmlEscaped());
    const QString why = protects(name);
    h += row("Override", m_free.contains(name) ? "Select to set another value. The setting then appears under \"Manually added\". The effect is untested." : m_store->known().isEmpty() ? "Available after <b>Check</b>." : "Not changed by this app" + (why.isEmpty() ? QString(".") : ", because of: " + why.toHtmlEscaped() + "."));
    m_text->setText(h + "<p style='margin:8px 0 0 0'><a href='" + Db::source(name) + "'>View in the source code</a></p>");
    mark();
}

void Window::takeOther(const QString &name) {
    if (!m_free.contains(name)) return show_();
    const Delta d = m_free.value(name);
    QString value = d.type == "bool" ? (d.def == "true" ? "false" : "true") : QString();
    while (d.type != "bool") {
        bool ok = false;
        value = QInputDialog::getText(this, name, d.type == "int" ? "New value, a number:" : "New value, in quotation marks:", QLineEdit::Normal, value.isEmpty() ? d.def : value, &ok).trimmed();
        if (!ok) return show_();
        if (validValue(d.type, value)) break;
    }
    auto all = Db::decisions();
    all[name] = {"override", d.type, d.def, {}, value, d.topic, d.after};
    Db::decide(all);
    m_ticks << name;
    refresh();
    say(name + ": added to \"" + d.topic + "\" and selected.");
}

void Window::about() {
    int all = 0, ticked = 0;
    for (const Line &l : m_lines) all += int(l.settings.size()), ticked += l.tick ? int(l.settings.size()) : 0;
    QMessageBox q(QMessageBox::NoIcon, "About", "<h3 style='margin:0'>Ghost_Prefs " VERSION "</h3>Privacy settings for Firefox and its forks", QMessageBox::Close, this);
    q.setInformativeText(QString("<p>Based on Firefox ESR 153 with %1 settings. The list covers %2 of them in %3 entries; %4 are recommended.</p>"
                                 "<p><a href='%5'>Project page and help</a><br><a href='%5/issues/new'>Report a bug or a missing setting</a></p>"
                                 "<p><small>Links open in the browser. The app sends no data.<br>MIT licence, no warranty. Not affiliated with Mozilla.</small></p>")
                             .arg(Db::knownNames().size()).arg(all).arg(m_lines.size()).arg(ticked).arg(HOME));
    q.setTextInteractionFlags(Qt::TextBrowserInteraction);
    q.exec();
}

void Window::showNew() {
    const auto all = Db::decisions();
    m_rows = m_open < 0 ? QList<Delta>() : Db::fresh(m_store->known(), m_lines, true);
    const int others = int(m_rows.size()) - qMax(0, m_open), open = qMax(0, m_open);
    if (!m_others->isChecked()) m_rows = m_rows.mid(0, open);
    m_others->setVisible(others > 0);
    m_others->setText(QString("Show %1 other new settings, probably unrelated to privacy").arg(others));
    for (auto i = all.begin(); i != all.end(); ++i) m_rows << Delta{i.key(), i->type, i->def, {}, i->value, i->topic, i->after, 0};
    const Profile &p = m_store->profile;
    const QString version = p.browser + ' ' + p.version;
    m_newText->setText(m_open < 0 ? "<b>Check</b> searches " + version + " for new settings."
                       : open ? QString("<b>%1 settings in %2 are not listed yet and may affect privacy.</b> Nothing is changed without a decision:<br>Override: added to its topic with the new value. Ignore: not changed, not listed as new again.").arg(open).arg(version)
                              : "No new settings in " + version + (all.isEmpty() ? "." : ". Below: earlier decisions."));
    QStringList topics;
    for (const Line &l : m_lines) if (!topics.contains(l.topic)) topics << l.topic;
    const QSignalBlocker b(m_new);
    m_new->setRowCount(0);
    m_new->setRowCount(int(m_rows.size()));
    for (int i = 0; i < m_rows.size(); ++i) {
        const Delta &x = m_rows[i];
        auto *c = new QComboBox, *t = new QComboBox;
        c->addItems({"Decide ...", "Ignore", "Override"});
        c->setCurrentIndex(!all.contains(x.name) ? 0 : all[x.name].action == "ignore" ? 1 : 2);
        t->addItems(topics);
        t->setCurrentText(x.topic);
        m_new->setCellWidget(i, 0, c);
        m_new->setCellWidget(i, 4, t);
        const QStringList text = {{}, x.name, x.def.left(80), x.value};
        for (int k : {1, 2, 3}) {
            auto *m = new QTableWidgetItem(text[k]);
            if (k < 3) m->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable), m->setToolTip(k == 1 ? tip(x.name) : x.def);
            m_new->setItem(i, k, m);
        }
        connect(c, &QComboBox::activated, this, [this, i] { QTimer::singleShot(0, this, [this, i] { decide(i); }); });
        connect(t, &QComboBox::activated, this, [this, i, c] { if (c->currentIndex() == 2) QTimer::singleShot(0, this, [this, i] { decide(i); }); });
    }
    m_new->resizeColumnsToContents();
    m_new->setColumnWidth(2, qMin(85, m_new->columnWidth(2)));
    m_new->setColumnWidth(3, qBound(80, m_new->columnWidth(3), 100));
    if (width() >= 680) m_new->setColumnWidth(1, qMax(135, m_new->viewport()->width() - m_new->columnWidth(0) - m_new->columnWidth(2) - m_new->columnWidth(3) - m_new->columnWidth(4)));
    m_text->setText(m_rows.isEmpty() ? QString() : "Select a setting to display its description.");
}

void Window::describeNew(int r) {
    if (r < 0 || r >= m_rows.size()) return;
    const Delta &x = m_rows[r];
    m_text->setText("<h3 style='margin:0'>" + x.name + "</h3>" + (x.why.isEmpty() ? QString() : row("Reason for listing", x.why.toHtmlEscaped())) + row("Sends data", "Unknown." + (QUrl(x.def.mid(1, x.def.size() - 2)).host().isEmpty() ? QString() : " It contains the address " + QUrl(x.def.mid(1, x.def.size() - 2)).host().toHtmlEscaped() + "."))
                    + row("Firefox default", plain(x.def).toHtmlEscaped())
                    + row("Proposed value", x.value.isEmpty() ? "None. A value can be entered in the table." : x.value.toHtmlEscaped()) + words(x.name));
}

void Window::decide(int r) {
    if (r >= m_new->rowCount()) return;
    const Delta x = m_rows[r];
    auto *c = static_cast<QComboBox *>(m_new->cellWidget(r, 0));
    const int what = c->currentIndex();
    const QString value = m_new->item(r, 3)->text().trimmed(), to = static_cast<QComboBox *>(m_new->cellWidget(r, 4))->currentText();
    auto all = Db::decisions();
    const int before = !all.contains(x.name) ? 0 : all[x.name].action == "ignore" ? 1 : 2;
    if (what != 2 && m_store->ours(x.name)) { c->setCurrentIndex(before); return say("Revert " + x.name + " first."); }
    if (what == 2 && !validValue(x.type, value)) {
        c->setCurrentIndex(before);
        m_new->setCurrentCell(r, 3);
        m_new->editItem(m_new->item(r, 3));
        return say(x.name + " requires a new value: " + (x.type == "bool" ? "true or false." : x.type == "int" ? "a number." : "text in quotation marks, \"\" for empty."));
    }
    if (!what) all.remove(x.name);
    else all[x.name] = {what == 1 ? "ignore" : "override", x.type, x.def, before ? all[x.name].version : m_store->profile.version, value, to, to == x.topic ? x.after : QString()};
    Db::decide(all);
    if (what == 2) m_ticks << x.name;
    else m_ticks.remove(x.name);
    refresh();
    say(what == 2 ? x.name + ": added to \"" + to + "\" and selected." : what == 1 ? x.name + ": ignored." : x.name + ": not decided.");
}
