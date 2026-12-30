#include "window.h"
#include <csignal>

static QString row(const QString &a, const QString &b) { return "<p style='margin:12px 0 0 0'><b>" + a + "</b><br>" + b + "</p>"; }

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
    v->setSpacing(10);
    v->setContentsMargins(12, 10, 12, 12);
    m_head = new QToolButton;
    m_head->setObjectName("profile");
    m_head->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_head->setArrowType(Qt::RightArrow);
    m_head->setCheckable(true);
    m_head->setAutoRaise(true);
    m_head->setMinimumHeight(46);
    m_head->setMaximumWidth(420);
    m_list = new QTreeWidget;
    m_list->setHeaderLabels({"\u2002Profile", "\u2002State"});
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
    m_left->setContentsMargins(8, 2, 8, 2);

    m_search = new QLineEdit;
    m_search->setObjectName("search");
    m_search->setPlaceholderText("Search by name or description, for example: crash report");
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumHeight(46);
    m_search->setTextMargins(8, 0, 6, 0);
    m_topics = new QListWidget;
    m_topics->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_topics->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_topics->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_topics->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    TouchScroll::on(m_topics);
    TouchScroll::on(m_list);

    m_tree = new QTreeWidget;
    m_tree->setObjectName("settings");
    m_tree->setHeaderLabels({"\u2002Setting", "\u2002Exposes data", "\u2002State"});
    m_tree->setIndentation(18);
    m_tree->setStyleSheet("QTreeView { border: 1px solid rgba(127, 127, 127, 90); border-radius: 6px; } QTreeView::item { min-height: 36px; }");
    m_tree->header()->setSectionResizeMode(QHeaderView::Interactive);
    m_columns = new Columns(m_tree);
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
    m_new->setHorizontalHeaderLabels({"\u2002New setting", "\u2002Decision", "\u2002Default", "\u2002New value", "\u2002Topic"});
    m_new->verticalHeader()->hide();
    m_new->setTextElideMode(Qt::ElideMiddle);
    m_new->setWordWrap(true);
    m_new->verticalHeader()->setMinimumSectionSize(52);
    m_new->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_new->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_new->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);      // the name takes what is left and wraps
    connect(m_new->horizontalHeader(), &QHeaderView::sectionResized, m_new->verticalHeader(), [this](int k) { if (!k) m_new->verticalHeader()->resizeSections(QHeaderView::ResizeToContents); });
    m_new->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_new->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_new->setSelectionMode(QAbstractItemView::MultiSelection);          // several at once, also with a finger
    m_new->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_new->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    TouchScroll::on(m_new);
    More::on(m_new), More::on(m_tree), More::on(m_topics);
    m_newText = new QLabel;
    m_newText->setWordWrap(true);
    m_newText->setContentsMargins(8, 2, 8, 6);
    auto *fresh = new QWidget;
    auto *fv = new QVBoxLayout(fresh);
    fv->setContentsMargins(0, 6, 0, 0);
    fv->addWidget(m_newText);
    fv->addWidget(m_new, 1);
    m_decide = new QWidget;
    auto *dh = new QHBoxLayout(m_decide);
    dh->setContentsMargins(0, 4, 0, 0);
    const QPair<const char *, int> ways[] = {{"Ignore", 1}, {"Add", 2}, {"Undecided", 0}};
    for (const auto &w : ways) {
        auto *b = new QPushButton(w.first);
        b->setObjectName("decide");
        b->setMinimumHeight(42);
        connect(b, &QPushButton::clicked, this, [this, what = w.second] { decide(what); });
        dh->addWidget(b);
        m_undo = b;
    }
    fv->addWidget(m_decide);
    m_earlier = new QCheckBox;
    fv->addWidget(m_earlier);
    connect(m_earlier, &QCheckBox::toggled, this, [this] { showNew(), arrange(); });
    m_others = new QCheckBox;
    fv->addWidget(m_others);
    connect(m_others, &QCheckBox::toggled, this, [this] { showNew(), arrange(); });
    fv->addStretch();
    connect(m_newText, &QLabel::linkActivated, this, [this] {      // earlier additions without a benefit
        m_earlier->setChecked(true);
        m_new->clearSelection();
        for (int k = 0; k < m_rows.size(); ++k) if (const auto all = Db::decisions(); all.value(m_rows[k].name).action == "override" && Db::reviewed(m_rows[k].name)) m_new->selectRow(k);
    });
    m_pages = new QStackedWidget;
    m_pages->addWidget(m_tree);
    m_pages->addWidget(fresh);
    lv->addWidget(m_pages, 1);
    connect(m_new, &QTableWidget::currentCellChanged, this, [this](int r) { describeNew(r); });
    connect(m_new, &QTableWidget::itemSelectionChanged, this, [this] { m_decide->setEnabled(!m_new->selectionModel()->selectedRows().isEmpty()); });

    m_text = new QTextBrowser;
    m_text->setOpenExternalLinks(true);
    m_text->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);      // long names of settings
    m_text->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_text->document()->setDocumentMargin(12);
    TouchScroll::on(m_text);
    More::on(m_text);
    m_middle = new QBoxLayout(QBoxLayout::LeftToRight);
    m_split = new Split("description", left, m_text, 61);
    m_split->foldable();
    m_outer = new Split("topics", m_topics, m_split, 225);
    m_outer->setStretchFactor(0, 0), m_outer->setStretchFactor(1, 1);
    m_middle->addWidget(m_outer, 1);
    m_info = new QLabel;
    m_info->setObjectName("info");
    connect(m_info, &QLabel::linkActivated, this, [this](const QString &x) {
        if (x == "restart" || x == "cancel") return restart(x == "restart");
        const int last = m_topics->count() - 1;
        if (m_topics->currentRow() == last) show_();
        else m_topics->setCurrentRow(last);
        if (m_small) open(List);
        if (x == "restarting") for (int k = 0; k < m_tree->topLevelItemCount(); ++k) if (m_tree->topLevelItem(k)->text(0).startsWith("Awaiting restart")) m_tree->scrollToItem(m_tree->topLevelItem(k), QAbstractItemView::PositionAtTop);
    });
    m_info->setWordWrap(true);
    m_info->setContentsMargins(8, 4, 8, 4);
    m_check = new QPushButton("Check");
    m_revert = new QPushButton("Revert");
    m_apply = new QPushButton("Override");
    m_check->setToolTip("Reads the settings in effect from the browser and detects new ones");
    m_choose = new QPushButton;
    m_apply->setObjectName("main"), m_choose->setObjectName("main");
    auto *h = new QHBoxLayout;
    for (QPushButton *b : {m_check, m_revert, m_apply, m_choose}) b->setMinimumHeight(42), h->addWidget(b);
    m_foot = new QWidget;
    m_footRow = new QBoxLayout(QBoxLayout::TopToBottom, m_foot);
    m_footRow->setContentsMargins(0, 0, 0, 0);
    m_footRow->addWidget(m_info, 1);
    m_footRow->addLayout(h);
    m_bar = new QWidget;
    m_barRow = new QBoxLayout(QBoxLayout::LeftToRight, m_bar);
    m_barRow->setContentsMargins(0, 0, 0, 0);
    m_barRow->setSpacing(2);
    m_back = new QToolButton, m_title = new Title, m_find = new QToolButton, m_more = new QToolButton;
    m_find->setCheckable(true);
    for (QToolButton *b : {m_back, static_cast<QToolButton *>(m_title), m_find, m_more}) b->setAutoRaise(true), b->setMinimumSize(46, 46), b->setIconSize({22, 22}), m_barRow->addWidget(b);
    m_barRow->insertStretch(2);
    m_help = new QToolButton;
    m_help->setText("&Help"), m_help->setAutoRaise(true), m_help->setMinimumSize(76, 46);
    if (qApp->style()->name() != "breeze") m_help->setStyleSheet("QToolButton::menu-indicator { image: none; }");      // other styles put a tiny arrow into the corner
    m_barRow->insertWidget(0, m_head), m_barRow->insertWidget(3, m_search, 100), m_barRow->addWidget(m_help);
    for (QToolButton *b : {m_more, m_help}) b->setPopupMode(QToolButton::InstantPopup);
    for (QToolButton *b : {m_back, static_cast<QToolButton *>(m_title), m_find, m_more, m_help}) b->setFocusPolicy(Qt::NoFocus);
    v->addWidget(m_bar);
    v->addWidget(m_panel);
    v->addWidget(m_left);
    QMenu *help = new QMenu(this);
    help->setStyleSheet("QMenu::item { padding: 11px 26px; } QMenu::item:selected { background: palette(highlight); color: palette(highlighted-text); }");           // sizes for fingers
    help->addAction("Report a bug", this, [] { QDesktopServices::openUrl(QUrl(QString(HOME) + "/issues/new")); });
    help->addAction("Project page", this, [] { QDesktopServices::openUrl(QUrl(HOME)); });
    help->addSeparator();
    help->addAction("About", this, &Window::about);
    v->addLayout(m_middle, 1);
    v->addWidget(m_foot);
    auto *more = new QMenu(m_more);
    more->setStyleSheet("QMenu::item { padding: 9px 26px; } QMenu::item:selected { background: palette(highlight); color: palette(highlighted-text); }");
    more->addAction("Firefox profile", this, [this] { open(Browser); });
    more->addAction("Check", this, &Window::check);
    more->addSeparator();
    more->addAction("Select recommended", this, [this] { select(1); });
    more->addAction("Select all", this, [this] { select(2); });
    more->addAction("Clear selection", this, [this] { select(0); });
    more->addSeparator();
    more->addActions(help->actions());
    m_help->setMenu(help);
    m_more->setMenu(more);
    connect(m_back, &QToolButton::clicked, this, [this] { open(List); });
    connect(m_title, &QToolButton::clicked, this, [this] { if (m_page == List) open(Topics); });
    connect(m_find, &QToolButton::toggled, this, [this](bool on) { if (!on) m_search->clear(); open(List); if (on) m_search->setFocus(); });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *i) { if (i->data(0, Qt::UserRole).toString() == "+all") return m_topics->setCurrentRow(1); if (m_small && !m_flat && !m_rowsNarrow->handled && i->flags() & Qt::ItemIsSelectable) open(Text); m_rowsNarrow->handled = false; });
    connect(m_choose, &QPushButton::clicked, this, [this] { if (auto *i = m_tree->currentItem()) i->setCheckState(0, i->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked), arrange(); });
    connect(m_topics, &QListWidget::itemClicked, this, [this] { if (m_small) open(List); });
    connect(new QShortcut(Qt::Key_Back, this), &QShortcut::activated, this, [this] { open(List); });
    m_rowsNarrow = new Rows(m_tree), m_rowsWide = m_tree->itemDelegate();
    setMinimumSize(320, 160);
    for (QWidget *x : std::initializer_list<QWidget *>{m_tree, m_text, m_new, m_topics}) x->setMinimumHeight(40);
    for (auto *x : findChildren<QAbstractItemView *>()) x->setAttribute(Qt::WA_InputMethodEnabled, false);      // nothing to type in a list: Qt asks for the keyboard of a phone at the first touch
    resize(1180, 720);

    connect(m_head, &QToolButton::toggled, this, [this](bool on) { arrange(); m_head->setArrowType(on ? Qt::DownArrow : Qt::RightArrow); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *i) { if (i) m_at = m_list->indexOfTopLevelItem(i), load(); });
    connect(m_start, &QPushButton::clicked, this, [this] {
        const Profile &p = m_profiles[m_at];
        say(launch(p.exe, {"--no-remote", "--profile", p.path}) ? p.browser + " is starting with: " + p.name.toHtmlEscaped() + "." : "The browser could not be started.");
    });
    connect(m_copy, &QPushButton::clicked, this, &Window::copy);
    connect(m_delete, &QPushButton::clicked, this, &Window::remove);
    connect(m_folder, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_profiles[m_at].path)); });
    connect(m_topics, &QListWidget::currentRowChanged, this, [this] { searching() ? searched(m_search->text()) : show_(); });      // the same words in another topic
    connect(m_search, &QLineEdit::textChanged, this, &Window::searched);
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] { m_search->setFocus(), m_search->selectAll(); });
    connect(new QShortcut(Qt::Key_Escape, m_search, nullptr, nullptr, Qt::WidgetShortcut), &QShortcut::activated, m_search, &QLineEdit::clear);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &Window::details);
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *i, int c) { if (c == 0) ticked(i); });
    connect(m_apply, &QPushButton::clicked, this, [this] { apply(); });
    connect(m_revert, &QPushButton::clicked, this, [this] { revert(); });
    connect(m_check, &QPushButton::clicked, this, &Window::check);
    connect(&m_timer, &QTimer::timeout, this, &Window::buttons);      // only while the browser is being restarted
    connect(&m_changes, &QFileSystemWatcher::directoryChanged, &m_soon, qOverload<>(&QTimer::start));
    connect(&m_soon, &QTimer::timeout, this, [this] { if (m_store && (m_store->profile.pid() != m_was || m_store->moved())) buttons(); });
    m_soon.setSingleShot(true), m_soon.setInterval(500);
    m_ready = true;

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
    m_list->setEnabled(m_busy.isEmpty() && !m_scan && !m_restart);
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

void Window::resizeEvent(QResizeEvent *e) {
    const bool low = height() < 520, small = low || width() < 680, flat = low && width() >= 680;
    const bool keyboard = m_search->hasFocus() && e->oldSize().width() == width();      // it opens or closes: the layout stays, or the field typed in would be gone
    if (!keyboard) m_small = small, m_flat = flat, m_page = flat && m_page == Text ? List : m_page;
    m_tight = !m_small && low;
    arrange();
    QWidget::resizeEvent(e);
}

void Window::arrange() {                         // wide: everything at once; small: one page with one bar above and one below
    const bool s = m_small, list = m_page == List, text = m_page == Text, fresh = topic() == "*new", choose = s && text && m_tree->currentItem() && m_tree->currentItem()->data(0, Qt::CheckStateRole).isValid();
    const QColor c = palette().color(QPalette::WindowText);
    m_back->setIcon(glyph('b', c)), m_find->setIcon(glyph('s', c)), m_more->setIcon(glyph('m', c)), m_title->setIcon(list ? glyph('d', c) : QIcon());
    m_head->setVisible(!s), m_help->setVisible(!s), m_title->setVisible(s);
    m_back->setVisible(s && !list), m_find->setVisible(s && list), m_more->setVisible(s && list);
    m_title->below = list || m_page == Topics ? m_head->text() : QString(), m_title->updateGeometry(), m_title->update();
    m_title->setText(list ? searching() ? topic().isEmpty() ? QString("Search results") : topicName() + ": results" : m_topics->currentItem() ? m_topics->currentItem()->text() : QString() : text ? "Setting" : m_page == Topics ? "Topics" : "Firefox profile");
    m_search->setVisible(!s || (list && (m_find->isChecked() || searching())));
    m_panel->setVisible(s ? m_page == Browser : m_head->isChecked());
    m_left->setVisible(m_store && !m_store->services().isEmpty() && (!s || m_page == Browser));
    m_topics->setVisible(!s || m_page == Topics);
    m_split->setVisible(!s || list || text), m_outer->setVisible(!s || m_page != Browser);
    m_split->widget(0)->setVisible(!s || !text);
    m_text->setVisible(!s || m_flat || text || (fresh && !m_rows.isEmpty()));
    m_pick->setVisible(!s && !m_tight && !fresh && !rest());
    m_list->setMinimumHeight(s ? 90 : 170), m_list->setMaximumHeight(s ? QWIDGETSIZE_MAX : 170);
    m_check->setVisible(!s), m_choose->setVisible(choose);
    const bool added = fresh && m_apply->isEnabled();                 // on the page of the new settings: only when something waits for Override
    m_apply->setVisible(!s || (list && (!fresh || added))), m_revert->setVisible(!s || (list && !fresh && m_revert->isEnabled())), m_info->setVisible(!s || m_page == Browser || (list && !(m_flat && !m_search->isHidden())));
    m_foot->setVisible(!m_tight && (!s || choose || m_page == Browser || list));
    if (choose) m_choose->setText(m_tree->currentItem()->checkState(0) == Qt::Checked ? "Remove from selection" : "Select"), m_choose->setObjectName(m_tree->currentItem()->checkState(0) == Qt::Checked ? "" : "main"), m_choose->style()->unpolish(m_choose), m_choose->style()->polish(m_choose);
    if (const bool above = s && m_flat; above != (m_foot->parentWidget() == m_bar)) {
        layout()->removeWidget(m_foot), m_barRow->removeWidget(m_foot);
        above ? m_barRow->insertWidget(m_barRow->indexOf(m_find), m_foot, 100) : static_cast<QVBoxLayout *>(layout())->addWidget(m_foot);
    }
    const bool seek = s && m_flat && !m_search->isHidden();           // little height: the field takes the place of the message and the buttons
    if (const bool inside = !s || m_flat; inside != (m_search->parentWidget() == m_bar)) {      // in the bar, or in a row of its own
        const bool typing = m_search->hasFocus(), hidden = m_search->isHidden();
        if (inside) layout()->removeWidget(m_search), m_barRow->insertWidget(m_barRow->indexOf(m_find), m_search, 100);
        else m_barRow->removeWidget(m_search), static_cast<QVBoxLayout *>(layout())->insertWidget(1, m_search);
        m_search->setVisible(!hidden);
        if (typing) m_search->setFocus();
    }
    if (seek) m_foot->hide();
    static_cast<QVBoxLayout *>(layout())->setStretchFactor(m_panel, s && m_page == Browser), static_cast<QVBoxLayout *>(layout())->setStretchFactor(m_middle, !s || m_page != Browser);
    m_footRow->setDirection(s && list ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (!s) m_outer->across(true, width() - 24);
    m_split->across(s ? m_flat : width() >= 915);
    m_topics->setMinimumWidth(s ? 0 : 130);
    m_tree->setHeaderHidden(s), m_tree->setColumnHidden(1, s), m_tree->setColumnHidden(2, s), m_tree->setIndentation(s ? 0 : 18), m_tree->setRootIsDecorated(!s), m_columns->place();
    if (QAbstractItemDelegate *d = s ? static_cast<QAbstractItemDelegate *>(m_rowsNarrow) : m_rowsWide; m_tree->itemDelegate() != d) m_tree->setItemDelegate(d);
    for (int k : {2, 3, 4}) m_new->setColumnHidden(k, s || (k == 4 && width() < 1000));
    m_new->setColumnHidden(1, !m_earlier->isChecked() || m_earlier->isHidden());
    static_cast<QVBoxLayout *>(layout())->setContentsMargins(s ? 8 : 12, s ? 2 : 10, s ? 8 : 12, s ? 8 : 12), layout()->setSpacing(s ? 6 : 10);
    m_search->setPlaceholderText(!topic().isEmpty() ? "Search in " + topicName() : s ? "Search, for example: crash report" : "Search by name or description, for example: crash report");
    static const char *const look = "QPushButton { border: none; border-radius: 10px; padding: 0 18px; background: rgba(127, 127, 127, 45); } QPushButton:pressed { background: rgba(127, 127, 127, 90); } QPushButton#main { background: palette(highlight); color: palette(highlighted-text); font-weight: bold; } QPushButton:disabled, QPushButton#main:disabled { background: rgba(127, 127, 127, 25); color: rgba(127, 127, 127, 150); }"
        "QToolButton { border: none; border-radius: 10px; padding: 0 8px; } QToolButton:checked, QToolButton:pressed { background: rgba(127, 127, 127, 60); } QToolButton::menu-indicator { image: none; }"
        "QLineEdit { border: 1px solid rgba(127, 127, 127, 110); border-radius: 10px; background: palette(base); } QScrollBar:vertical { width: 6px; background: transparent; } QScrollBar::handle:vertical { background: palette(mid); border-radius: 3px; min-height: 40px; } QScrollBar::add-line, QScrollBar::sub-line { height: 0; }"
        "QTreeView, QTextBrowser, QTableWidget, QListWidget { border: 1px solid rgba(127, 127, 127, 90); border-radius: 10px; padding: 2px; background: palette(base); }";
    if (const QString x = s ? look : ""; styleSheet() != x) setStyleSheet(x);
    m_topics->setStyleSheet(s ? QStringLiteral("QListView::item { padding: 13px 14px; } QListView::item:selected { background: palette(highlight); color: palette(highlighted-text); border-radius: 8px; }") : QString("QListView { border: 1px solid rgba(127, 127, 127, 90); border-radius: 6px; } QListView::item { padding: 8px 12px; }")
        + (qApp->style()->name() == "breeze" ? "" : " QListView::item { border: 0px solid transparent; } QListView::item:hover { background: rgba(127, 127, 127, 40); } QListView::item:selected { background: palette(highlight); color: palette(highlighted-text); }"));      // without a border, Qt 6.4 leaves out the space at the left
}

void Window::load() {
    m_lines = Db::lines();
    m_said.clear();
    m_ticks.clear();
    m_forced.clear();
    m_restart = false;
    if (m_at < 0 || m_lines.isEmpty()) {
        m_store.reset();
        m_text->setText(m_lines.isEmpty() ? "The list of settings was not found." : "No browser profile found. Start the browser once, then reopen this app.");
        return buttons();
    }
    const Profile p = m_profiles[m_at];
    m_store = std::make_unique<Store>(p, m_lines);
    m_store->setKnown(Db::loadScan(p), {});
    m_store->settle();
    m_said = m_store->retire();
    const QStringList s = m_store->services();
    m_left->setText("In use, not changed: " + s.join(", ") + ".");
    m_ticks = preset();
    recall();
    fill();
}

QSet<QString> Window::preset() const {
    QSet<QString> o;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name) || (l.tick && can(l, s))) o << s.name;
    return o;
}

static QString keptFile() { return storeDir() + "/selection.json"; }

static QJsonObject keptAll() {
    QFile f(keptFile());
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

void Window::recall() {
    m_kept = keptAll().value(m_store->profile.path).toObject();
    const QJsonArray on = m_kept["selected"].toArray(), by = m_kept["anyway"].toArray(), off = m_kept["not"].toArray(), back = m_kept["restore"].toArray();
    for (const auto &x : by) m_forced << x.toString();
    for (const Line &l : m_lines) for (const Setting &s : l.settings) {
        const bool ours = m_store->ours(s.name);
        if (on.contains(s.name) && can(l, s)) m_ticks << s.name;
        if ((ours ? back : off).contains(s.name)) m_ticks.remove(s.name);      // applied meanwhile by the command line, or restored: then it no longer counts
    }
}

void Window::remember() {
    const QSet<QString> base = preset();
    QJsonArray on, by, off, back;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) {        // only what differs: a new version can still recommend something new
        const bool is = m_ticks.contains(s.name), ours = m_store->ours(s.name);
        if (is && !ours && (!l.tick || m_forced.contains(s.name))) on << s.name;
        if (is && !ours && m_forced.contains(s.name)) by << s.name;
        if (!is && base.contains(s.name)) (ours ? back : off) << s.name;
    }
    QJsonObject o;
    if (!on.isEmpty()) o["selected"] = on;
    if (!by.isEmpty()) o["anyway"] = by;
    if (!off.isEmpty()) o["not"] = off;
    if (!back.isEmpty()) o["restore"] = back;
    if (o == m_kept) return;
    QJsonObject all = keptAll();
    for (const QString &k : all.keys()) if (!QFileInfo::exists(k)) all.remove(k);      // profiles that are gone
    if (o.isEmpty()) all.remove(m_store->profile.path);
    else all[m_store->profile.path] = o;
    QDir().mkpath(storeDir());
    QSaveFile f(keptFile());
    if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(all).toJson()), f.commit();
    m_kept = o;
}

const Line *Window::line(QTreeWidgetItem *i) const {
    if (i && i->parent()) i = i->parent();
    if (i) for (const Line &l : m_lines) if (l.id == i->data(0, Qt::UserRole).toString()) return &l;
    return nullptr;
}

bool Window::can(const Line &l, const Setting &s) const {
    const St x = m_store->state(s);
    if (!l.hold.isEmpty()) return false;
    return !l.shown() && (m_store->reason(l, s).isEmpty() || (m_forced.contains(s.name) && x != St::Locked && !m_store->untouchable(s)));
}

QList<QPair<Line, Setting>> Window::chosen() const {
    QList<QPair<Line, Setting>> o;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_ticks.contains(s.name) && can(l, s)) o << qMakePair(l, s);
    return o;
}

void Window::searched(const QString &text) {      // in the topic shown; what the other topics have is offered as a link
    m_found.clear(), m_words.clear(), m_fits.clear(), m_foundOthers.clear(), m_outside = 0;
    if (searching() && rest()) {
        others();
        const Search::Result r = m_otherIndex.find(text);
        for (const auto &h : r.hits) m_foundOthers << m_others2[h.line].id;
        m_words = r.words;
    } else if (searching() && topic() != "*new") {
        const Search::Result r = m_index.find(text);
        for (const auto &h : r.hits) within(m_lines[h.line]) ? (void)(m_found << m_lines[h.line].id, m_fits += h.settings) : (void)++m_outside;
        m_words = r.words;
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
        auto *wait = new QListWidgetItem("Pending", m_topics);
        wait->setData(Qt::UserRole, "*wait"), wait->setHidden(true);
        m_topics->setCurrentRow(at < m_topics->count() - 1 ? at : 1);
    }
    if (searching()) return searched(m_search->text());
    show_();
}

void Window::show_() {
    const bool fresh = topic() == "*new";
    m_pages->setCurrentIndex(fresh);
    m_open = m_store->known().isEmpty() ? -1 : int(Db::fresh(m_store->known(), m_lines).size());
    if (fresh) { showNew(); buttons(); return arrange(); }
    static const QIcon good = dot("#2e9e5b"), ask = dot("#e0a100");       // good to go; read first
    const QString now = m_tree->currentItem() ? m_tree->currentItem()->data(0, Qt::UserRole).toString() : QString();
    {
        const QSignalBlocker b(m_tree);
        QSet<QString> unfolded;
        for (int k = 0; k < m_tree->topLevelItemCount(); ++k) if (m_tree->topLevelItem(k)->isExpanded()) unfolded << m_tree->topLevelItem(k)->data(0, Qt::UserRole).toString();
        m_tree->clear();
        const char *heads[] = {"Built into Firefox", "Recommended", "Optional", "Manually added"};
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
        QSet<QString> ignored;
        if (const auto all = Db::decisions(); rest()) for (auto i = all.begin(); i != all.end(); ++i) if (i->action == "ignore") ignored << i.key();
        const auto other = [&](const QString &id) {
            const QString name = id.mid(1);
            auto *i = new QTreeWidgetItem(m_tree, {name, ignored.contains(name) ? "Ignored" : Db::reason(name).isEmpty() ? "Not reviewed" : "", m_store->known().isEmpty() ? QString() : plain(m_store->now({name, {}, {}, m_store->known().value(name).def, {}, {}, {}})).left(14)});
            i->setData(0, Qt::UserRole, id);
            i->setToolTip(0, tip(name));
            if (m_free.contains(name)) i->setFlags(i->flags() | Qt::ItemIsUserCheckable), i->setCheckState(0, Qt::Unchecked);
            if (id == now) m_tree->setCurrentItem(i);
        };
        if (searching()) {                                               // best first
            const qsizetype n = m_found.size() + m_foundOthers.size();
            head((!n ? QString("No results") : QString("%1 %2").arg(n).arg(n == 1 ? "result" : "results")) + (topic().isEmpty() ? QString() : " in " + topicName()));
            if (m_outside) {
                auto *more = new QTreeWidgetItem(m_tree, {QString("%1 %2 in other topics").arg(m_outside).arg(n ? "more" : m_outside == 1 ? "result" : "results")});
                more->setData(0, Qt::UserRole, "+all");
                more->setFlags(Qt::ItemIsEnabled);
                more->setFirstColumnSpanned(true);
                more->setForeground(0, palette().color(QPalette::Link));
            }
            for (const QString &id : m_found) for (const Line &l : m_lines) if (l.id == id) add(l);
            for (const QString &id : m_foundOthers) other(id);
            m_tree->setCurrentItem(m_tree->topLevelItem(n ? m_outside ? 2 : 1 : 0));
        } else if (topic() == "*wait") {
            const char *const names[] = {"Awaiting Override", "Awaiting restart of Firefox"};
            for (int k = 0; k < 2; ++k) {
                bool any = false;
                for (const Line &l : m_lines) if (pending(l, k)) { if (!any) any = true, head(names[k]); add(l); }
            }
            if (!m_tree->topLevelItemCount()) head("Nothing is pending");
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
    arrange();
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
        if (l->shown()) {
            const QString t = stateText(*l, l->settings);
            h += row("In this profile", t == "On" ? "On. No action required." : t == "Off" ? "Off. This is the default of " + m_store->profile.browser + " " + m_store->profile.version + "." + (l->id == "iso-containers" ? " To enable it: Settings, General, Tabs, Enable Container Tabs." : "") : "<b>Changed.</b> To restore it: Settings, Privacy &amp; Security, Enhanced Tracking Protection, Standard. For single settings: about:config, reset.");
        }
        else if (!l->effect.isEmpty()) h += row("Override", l->effect == "off" ? "Disables this feature." : "Enables this feature.");
        if (!l->risk.isEmpty()) h += row(keep(*l), l->risk.toHtmlEscaped());
        if (!l->device.isEmpty()) h += row("This device", l->device.toHtmlEscaped());
        if (!l->hold.isEmpty()) h += row("Selection", l->hold.toHtmlEscaped());
    }
    h += "<hr>";                                 // from here on: the technical part
    for (const Setting &s : l->settings) {
        if (child && s.name != i->data(0, Qt::UserRole).toString()) continue;
        const QString left = can(*l, s) ? QString() : m_store->reason(*l, s);
        QString t = one ? QString() : "<b>" + s.what.section(": ", 0, 0).toHtmlEscaped() + "</b><br>";
        if (s.write == "service") { h += "<p style='margin:6px 0 0 0'>" + t + QString(Sleep::SERVICE) + "<br>Current value: " + (Sleep::enabled() ? "on" : "off") + "<br>Override: on, starts with the session</p>"; continue; }
        if (child && s.what.contains(": ")) h += row("Effect of Override", s.what.section(": ", 1).toHtmlEscaped());
        t += s.name + (m_store->unlisted(s) ? QString("<br>Not listed in this version of Firefox. Override creates the setting.") : "<br>Firefox default: " + plain(m_store->defaultOf(s)).toHtmlEscaped()) + "<br>Current value: " + plain(m_store->now(s)).toHtmlEscaped() + (l->shown() ? "" : "<br>Override: ");
        if (!l->shown()) t += left.isEmpty() ? plain(s.value).toHtmlEscaped() + (s.write == "once" ? ", set once" : ", set at every start") : "not changed, " + left.toHtmlEscaped();
        h += one ? row("In about:config", t) : (&s == &l->settings.first() ? row(QString("In about:config, %1 settings").arg(l->settings.size()), {}) : QString()) + "<p style='margin:6px 0 0 0'>" + t + "</p>";
        if (one) h += words(s.name);
    }
    m_text->setText(h);
    mark();
}

void Window::untickRival(const QString &id) {     // two lines that contradict each other: the one chosen last counts
    const QString other = id == "strict" ? "private-protection" : id == "private-protection" ? "strict" : QString();
    if (!other.isEmpty()) for (const Line &l : m_lines) if (l.id == other) for (const Setting &s : l.settings) m_ticks.remove(s.name), m_forced.remove(s.name);
}

void Window::ticked(QTreeWidgetItem *i) {
    if (const QString id = i->data(0, Qt::UserRole).toString(); id.startsWith('*')) {
        if (i->checkState(0) == Qt::Checked) QTimer::singleShot(0, this, [this, id] { takeOther(id.mid(1)); });
        return;
    }
    const Line *l = line(i);
    if (!l) return;
    const bool child = i->parent() && !l->group, on = i->checkState(0) == Qt::Checked;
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
        QDialog d(this);                         // the list is longer than a screen: it scrolls, the buttons stay in view
        d.setWindowTitle("Select all");
        auto *v = new QVBoxLayout(&d);
        auto *text = new QTextBrowser;
        text->setPlainText(careful.join("\n\n"));
        TouchScroll::on(text);
        auto *ask = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::No | QDialogButtonBox::Cancel);
        for (QAbstractButton *b : ask->buttons()) b->setMinimumHeight(42);
        connect(ask, &QDialogButtonBox::clicked, &d, [&](QAbstractButton *b) { d.done(ask->standardButton(b)); });
        v->addWidget(new QLabel("Reasons to keep the current state:")), v->addWidget(text), v->addWidget(new QLabel("Include these settings?")), v->addWidget(ask);
        d.resize(qMin(width() - 24, 620), qMin(height() - 60, 640));
        ask->button(QDialogButtonBox::No)->setDefault(true), ask->button(QDialogButtonBox::No)->setFocus();
        const int a = d.exec();
        if (a != QDialogButtonBox::Yes && a != QDialogButtonBox::No) return;
        red = a == QDialogButtonBox::Yes;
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

int Window::pending(const Line &l, int what) const {
    int n = 0;
    if (!l.shown()) for (const Setting &s : l.settings) {
        const St x = m_store->state(s);
        const bool on = m_ticks.contains(s.name), change = on ? can(l, s) && m_store->needs(s, m_forced.contains(s.name)) : m_store->ours(s.name);
        n += what ? !change && (x == St::Next || x == St::Back) : change;
    }
    return n;
}

QString Window::stateText(const Line &l, const QList<Setting> &list) const {
    if (l.shown()) return std::all_of(list.begin(), list.end(), [this](const Setting &s) { return m_store->state(s) == St::Already; }) ? "On" : std::any_of(list.begin(), list.end(), [this](const Setting &s) { const St x = m_store->state(s); return x != St::Already && x != St::Open; }) ? "Changed" : "Off";      // off by default in this version, or changed by somebody
    const QString now = l.effect == "off" ? "On" : l.effect == "on" ? "Off" : "Default", then = l.effect == "off" ? "Off" : l.effect == "on" ? "On" : "Applied";
    int good = 0, changed = 0, will = 0, open = 0, off = 0, back = 0, next = 0;
    QString why;
    for (const Setting &s : list) {
        const St x = m_store->state(s);
        if (m_store->ours(s.name) && !m_ticks.contains(s.name)) ++off;             // applied, no longer selected
        else if (x == St::Applied || x == St::Next || x == St::Already) ++good, next += x == St::Next;
        else if (x == St::Changed) ++changed;
        else if (!l.hold.isEmpty()) why = l.hold.startsWith("Available") ? "After Check" : "Not available";
        else if (can(l, s)) ++open, will += m_ticks.contains(s.name), back += x == St::Back;
        else if (why.isEmpty()) why = x == St::Yours ? "Set manually" : x == St::Locked ? "Fixed" : "In use";
    }
    if (off) return (good ? "Partly " + now.toLower() : then) + " \u2192 " + now.toLower();
    if (will) return (good ? "Partly " + now.toLower() : now) + " \u2192 " + then.toLower();
    if (changed) return "Changed later";
    if (back) return now + " after restart";
    if (open) return good ? "Partly " + now.toLower() : now;
    return why.isEmpty() ? then + (next ? " after restart" : "") : why;
}

void Window::changeEvent(QEvent *e) {           // nothing runs while this window is not in use: looked at once when it comes to the front, then the system reports changes in the folder of the profile
    QWidget::changeEvent(e);
    if (e->type() != QEvent::ActivationChange || !m_ready) return;
    if (isActiveWindow()) buttons();
    else watch();
}

void Window::watch() {
    const QString want = isActiveWindow() && m_store ? m_store->profile.path : QString();
    if (const QStringList l = m_changes.directories(); l != (want.isEmpty() ? QStringList() : QStringList{want})) {
        if (!l.isEmpty()) m_changes.removePaths(l);
        if (!want.isEmpty()) m_changes.addPath(want);
    }
    if (want.isEmpty()) m_soon.stop();
}

void Window::buttons() {
    watch();
    follow();
    profiles();
    m_was = m_store ? m_store->profile.pid() : 0;                     // asked only once: it can be closed at any moment
    const bool ready = m_store && !m_scan && m_busy.isEmpty(), open = ready && m_was != 0;
    if (ready) remember();
    int ours = 0;
    if (ready) for (const Line &l : m_lines) for (const Setting &s : l.settings) ours += m_ticks.contains(s.name) && m_store->ours(s.name);
    int n = 0;
    if (ready) for (const auto &x : chosen()) n += m_store->needs(x.second, m_forced.contains(x.second.name));
    if (ready && !open && !m_restart) m_store->settle();
    if (m_restart && open && m_was != m_pid) m_restart = false;                       // started again by hand
    if (m_restart && ready && !open && (m_pid <= 0 || ::kill(pid_t(m_pid), 0) != 0)) return finish();      // closed, and the process has ended
    const int back = ready ? int(leaving().size()) : 0;
    m_apply->setEnabled(ready && n + back > 0);
    m_revert->setEnabled(ready && ours > 0);
    m_check->setEnabled(ready && !m_restart);
    if (m_small) m_revert->setVisible(m_page == List && topic() != "*new" && m_revert->isEnabled());
    m_tree->setEnabled(!m_scan && m_busy.isEmpty());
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
            x->setForeground(2, l->shown() ? (t == "Off" ? palette().color(QPalette::PlaceholderText) : QColor(t != "On" ? "#e0533d" : dark ? "#5fd38d" : "#1d7a45")) : t.contains(QChar(0x2192)) ? (qApp->style()->name() == "breeze" ? palette().color(QPalette::Link) : QColor(dark ? "#1d99f3" : "#2980b9")) : m_store->ours(list.first().name) ? QColor(dark ? "#5fd38d" : "#1d7a45") : palette().color(QPalette::PlaceholderText));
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
        if (t == "*wait") {
            int all = 0;
            for (const Line &l : m_lines) all += pending(l, 0) + pending(l, 1);
            m_topics->item(k)->setText(all ? QString("Pending  %1").arg(all) : "Pending"), m_topics->item(k)->setHidden(topic() != t);      // a filter, opened by the link below the list
            continue;
        }
        int all = 0, on = 0;
        for (const Line &l : m_lines) if ((t.isEmpty() || l.topic == t) && !l.shown()) for (const Setting &s : l.settings) ++all, on += m_ticks.contains(s.name);
        m_topics->item(k)->setText(QString("%1  %2/%3").arg(t.isEmpty() ? "All topics" : t).arg(on).arg(all));
    }
    if (!m_busy.isEmpty()) return m_info->setText(m_busy);
    if (m_restart) return m_info->setText("<b>Close " + m_store->profile.browser + " with Ctrl+Q.</b> It reopens with its tabs, and all changes made until then take effect. <a href='cancel'>Cancel</a>");      // only the browser itself can close without losing anything
    if (m_scan) return m_info->setText("Checking " + m_store->profile.browser + " ...");
    int waiting = 0;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) { const St x = m_store->state(s); waiting += x == St::Next || x == St::Back; }
    const auto count = [](int k, const char *one, const char *many) { return QString(k == 1 ? one : many).arg(k); };
    const QString name = m_store->profile.browser;
    QString t = !m_said.isEmpty() ? m_said
        : n + back ? count(n + back, "<a href='pending'>%1 setting awaiting Override</a>", "<a href='pending'>%1 settings awaiting Override</a>")
        : waiting ? count(waiting, "<a href='restarting'>%1 setting awaiting %2</a>", "<a href='restarting'>%1 settings awaiting %2</a>").replace("%2", open ? "restart" : "the start of " + name)
        : QString();
    const QString then = m_small ? "<br>" : " \u00b7 ";                 // short: next to the buttons of a phone there is room for about 20 letters
    if (n + back && waiting && open && m_said.isEmpty()) t = QString("<a href='pending'>%1 awaiting Override</a>%2<a href='restarting'>%3 awaiting restart</a>").arg(n + back).arg(then).arg(waiting);
    if (t.isEmpty()) t = ours ? "All selected settings are applied." : "Select settings to override.";
    if (waiting && open) t += canRestart() ? (m_said.isEmpty() ? then : " ") + "<a href='restart'>Restart now</a>" : QString();
    m_info->setText(t);
}

void Window::follow() {                          // while this window is open: the browser was started or closed, or something else has changed the settings
    if (!m_store || m_scan || !m_busy.isEmpty() || !m_store->moved()) return;
    QSet<QString> before;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name)) before << s.name;
    m_store->read();
    bool other = false;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) {
        const bool now = m_store->ours(s.name);
        if (now == before.contains(s.name)) continue;
        other = true;
        if (now) m_ticks << s.name;
        else m_ticks.remove(s.name);
    }
    if (other) marks();
    if (const qint64 pid = m_store->profile.pid(); pid != m_seen) m_seen = pid, m_said.clear();      // "takes effect when restarted" is over
}

bool Window::canRestart() const {                // is it the program this profile belongs to, so that it can be started again?
    const Profile &p = m_store->profile;
    const qint64 pid = p.pid();
    return pid > 0 && !p.exe.isEmpty() && QFileInfo(QString("/proc/%1/exe").arg(pid)).symLinkTarget().startsWith(QFileInfo(p.dir).canonicalFilePath());
}

void Window::restart(bool on) {                  // the browser keeps its settings in memory while it is open: it is closed by hand, then opened again here
    m_restart = on && canRestart();
    m_pid = m_restart ? m_store->profile.pid() : 0;
    m_said.clear();
    m_restart ? m_timer.start(300) : m_timer.stop();
    buttons();
}

void Window::finish() {
    m_restart = false;
    m_timer.stop();
    m_store->settle();
    m_store->keepTabs();
    const Profile p = m_store->profile;
    show_();
    say(launch(p.exe, p.standard ? QStringList() : QStringList{"--no-remote", "--profile", p.path}) ? p.browser + " is restarting with all changes." : "Start " + p.browser + ".");
}

QStringList Window::leaving() const {            // applied, but no longer selected
    QStringList o;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name) && !m_ticks.contains(s.name)) o << s.name;
    return o + m_store->leftovers();
}

void Window::apply() {                           // afterwards the profile is as selected: new ones written, those no longer selected restored
    int n = 0;
    QList<QPair<Line, Setting>> list;
    for (const auto &x : chosen()) if (m_store->needs(x.second, m_forced.contains(x.second.name))) list << x;
    const QStringList back = leaving();
    const QString e = list.isEmpty() ? QString() : m_store->override_(list, &n);
    m_forced.clear();
    if (!e.isEmpty()) { show_(); return say(e.toHtmlEscaped()); }
    const QString note = m_store->note.isEmpty() ? QString() : ' ' + m_store->note.toHtmlEscaped() + '.';
    if (!back.isEmpty()) return restore(back, n);
    show_();
    say(done(n, 0) + note);
}

void Window::revert() {                          // those selected
    QStringList names;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_ticks.contains(s.name) && m_store->ours(s.name)) names << s.name;
    restore(names, 0);
}

void Window::restore(const QStringList &names, int applied) {
    QStringList kept;
    int n = 0;
    const QString e = m_store->revert(names, &n, &kept);
    if (e.isEmpty()) for (const QString &x : names) m_ticks.remove(x);         // or the next Override would apply them again
    show_();
    say(!e.isEmpty() ? e.toHtmlEscaped() : done(applied, n - int(kept.size())) + (kept.isEmpty() ? "" : " Not restored, because changed later: " + kept.join(", ").toHtmlEscaped() + "."));
}

QString Window::done(int applied, int restored) const {
    const auto part = [](int k, const char *what) { return QString(k == 1 ? "%1 setting %2" : "%1 settings %2").arg(k).arg(what); };
    const bool one = applied + restored == 1;
    return (applied && restored ? part(applied, "applied") + ", " + QString::number(restored) + " restored" : restored || !applied ? part(restored, "restored") : part(applied, "applied")) + "."
         + (applied + restored ? QString(one ? " It takes effect when %1 is %2." : " They take effect when %1 is %2.").arg(m_store->profile.browser, m_store->profile.running() ? "restarted" : "started") : QString());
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
    QStringList held;                            // lines that wait for facts about the device
    for (const Line &l : m_lines) if (!l.hold.isEmpty()) held << l.id;
    Device::measure(m_store->profile).save();
    refresh();
    for (const Line &l : m_lines) if (held.contains(l.id) && l.tick) for (const Setting &s : l.settings) if (can(l, s)) m_ticks << s.name;
    int ours = 0;
    QStringList bad;
    for (const Line &l : m_lines) for (const Setting &s : l.settings) if (m_store->ours(s.name) && !(m_store->unlisted(s) && m_store->effective(s.name).isEmpty())) { ++ours; if (m_store->effective(s.name) != s.value) bad << s.name; }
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
    if (all.isEmpty()) for (const QString &n : Db::knownNames()) if (!n.isEmpty()) all[n] = {};       // not checked yet: names only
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
    h += row("Reason for not being listed", Db::reason(name).isEmpty() ? Db::decisions().value(name).action == "ignore" ? "Ignored in the list of new settings." : "Not reviewed." : Db::reason(name).toHtmlEscaped());
    if (k.def.isEmpty()) h += row("Firefox default", m_store->known().isEmpty() ? "Available after <b>Check</b>." : "None.");
    else h += row("Firefox default", plain(k.def).toHtmlEscaped()) + row("Current value", plain(m_store->now({name, k.type, {}, k.def, {}, {}, {}})).toHtmlEscaped());
    const QString why = protects(name);
    h += row("Override", m_free.contains(name) ? "Select to set another value. The setting then appears under \"Manually added\". The effect is untested." : m_store->known().isEmpty() ? "Available after <b>Check</b>." : "Not changed by this app" + (why.isEmpty() ? QString(".") : ", because of: " + why.toHtmlEscaped() + "."));
    m_text->setText(h + "<p style='margin:8px 0 0 0'><a href='" + Db::source(name) + "'>View in the source code</a></p>");
    mark();
}

void Window::takeOther(const QString &name) {
    if (!m_free.contains(name)) return show_();
    const Delta d = m_free.value(name);
    const QString value = d.type == "bool" ? (d.def == "true" ? "false" : "true") : askValue(d, {});
    if (value.isEmpty()) return show_();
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
    auto all = Db::decisions();
    for (const QString &n : Db::named(m_lines)) all.remove(n);
    const auto major = [](const QString &v) { return v.section('.', 0, 0); };
    all.removeIf([&](decltype(all)::iterator i) { return major(i->version) != major(m_store->profile.version) && !(i->action == "override" && Db::reviewed(i.key())); });      // of an older version of the browser: no longer new, in its topic or among the other settings
    m_rows = m_open < 0 ? QList<Delta>() : Db::fresh(m_store->known(), m_lines, true);
    const int others = int(m_rows.size()) - qMax(0, m_open), open = qMax(0, m_open);
    if (!m_others->isChecked()) m_rows = m_rows.mid(0, open);
    m_others->setVisible(others > 0);
    m_others->setText(QString("Show %1 other new settings: already off, or probably unrelated to privacy").arg(others));
    int old = 0;                                 // added earlier, reviewed since: no benefit
    for (auto i = all.begin(); i != all.end(); ++i) old += i->action == "override" && Db::reviewed(i.key());
    m_earlier->setVisible(!all.isEmpty());
    m_earlier->setText(all.size() == 1 ? QString("Show 1 earlier decision") : QString("Show %1 earlier decisions").arg(all.size()));
    const bool earlier = m_earlier->isChecked() && !all.isEmpty();
    if (earlier) for (auto i = all.begin(); i != all.end(); ++i) m_rows << Delta{i.key(), i->type, i->def, {}, i->value, i->topic, i->after, 0};
    const Profile &p = m_store->profile;
    const QString version = p.browser + ' ' + p.version;
    m_newText->setText(m_open < 0 ? "<b>Check</b> searches " + version + " for new settings."
                       : open ? (QString(open == 1 ? "<b>%1 setting in %2 is not listed yet and may affect privacy.</b> Select it:<br>" : "<b>%1 settings in %2 are not listed yet and may affect privacy.</b> Select one or more:<br>") + QString("Ignore: not listed as new again. Add: placed in its topic with the new value.")).arg(open).arg(version)
                              : "No new settings in " + version + ".");
    if (old) m_newText->setText(m_newText->text() + QString(old == 1 ? "<br><b>1 setting added earlier has no privacy benefit.</b> <a href='old'>Select it</a>, then Ignore: the previous value is restored."
                                                                    : "<br><b>%1 settings added earlier have no privacy benefit.</b> <a href='old'>Select them</a>, then Ignore: the previous values are restored.").arg(old));
    m_undo->setVisible(earlier);
    m_new->setVisible(!m_rows.isEmpty());
    m_decide->setVisible(!m_rows.isEmpty());
    m_decide->setEnabled(false);
    const QSignalBlocker b(m_new);
    m_new->setRowCount(0);
    m_new->setRowCount(int(m_rows.size()));
    static const QRegularExpression gap("([._-]|(?<=\\p{Ll})(?=\\p{Lu}))");
    for (int i = 0; i < m_rows.size(); ++i) {
        const Delta &x = m_rows[i];
        const bool done = all.contains(x.name);
        const QStringList text = {QString(x.name).replace(gap, "\\1\u200b"), !done ? "Undecided" : all[x.name].action == "ignore" ? "Ignored" : "Added", x.def.left(80), x.value, x.topic};      // names may break after a dot
        for (int k = 0; k < text.size(); ++k) {
            auto *m = new QTableWidgetItem(text[k]);
            m->setToolTip(k == 0 ? tip(x.name) : k == 2 ? x.def : QString());
            m->setFlags(m->flags() & ~Qt::ItemIsEditable);             // or a phone opens its keyboard
            if (k == 1 && done) { QFont f = m->font(); f.setBold(true), m->setFont(f); }
            m_new->setItem(i, k, m);
        }
    }
    if (searching()) {
        const QStringList words = m_search->text().toLower().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        int n = 0;
        for (int i = 0; i < m_rows.size(); ++i) {
            const QString name = m_rows[i].name.toLower();
            const bool fits = std::all_of(words.begin(), words.end(), [&](const QString &w) { return name.contains(w); });
            m_new->setRowHidden(i, !fits), n += fits;
        }
        m_newText->setText(QString("<b>%1 of %2 names contain the words of the search.</b>").arg(n).arg(m_rows.size()));
    }
    m_text->setText(m_rows.isEmpty() ? QString() : "Select a setting to display its description.");
}

void Window::describeNew(int r) {
    if (r < 0 || r >= m_rows.size()) return;
    const Delta &x = m_rows[r];
    const QString action = Db::decisions().value(x.name).action;
    m_text->setText("<h3 style='margin:0'>" + x.name + "</h3>" + (x.why.isEmpty() ? QString() : row("Reason for listing", x.why.toHtmlEscaped())) + row("Sends data", (Db::reviewed(x.name) ? "Not by itself. " + Db::reason(x.name).toHtmlEscaped() : QString("Not known yet, the setting is newer than the list of this app.")) + (QUrl(x.def.mid(1, x.def.size() - 2)).host().isEmpty() ? QString() : " It contains the address " + QUrl(x.def.mid(1, x.def.size() - 2)).host().toHtmlEscaped() + "."))
                    + row("Firefox default", plain(x.def).toHtmlEscaped())
                    + (action == "ignore" ? QString() : action == "override" ? row("Added value", x.value.toHtmlEscaped()) : row("Proposed value", x.value.isEmpty() ? "None. Add asks for a value." : x.value.toHtmlEscaped())) + words(x.name));
}

QString Window::askValue(const Delta &d, const QString &start) {
    bool ok = false;
    if (d.type == "bool") {
        const QString v = QInputDialog::getItem(this, d.name, "New value. Firefox default: " + d.def, {"true", "false"}, (start.isEmpty() ? d.def : start) == "true" ? 0 : 1, false, &ok);
        return ok ? v : QString();
    }
    for (QString v = start.isEmpty() ? d.def : start;;) {
        v = QInputDialog::getText(this, d.name, d.type == "int" ? "New value, a number:" : "New value, in quotation marks:", QLineEdit::Normal, v, &ok).trimmed();
        if (!ok || validValue(d.type, v)) return ok ? v : QString();
    }
}

void Window::decide(int what) {
    auto all = Db::decisions();
    QStringList done, first;
    const QModelIndexList rows = m_new->selectionModel()->selectedRows();
    int restored = 0;
    if (what != 2) for (const QModelIndex &i : rows) if (m_store->ours(m_rows[i.row()].name)) first << m_rows[i.row()].name;
    if (!first.isEmpty()) {                      // applied: the previous value comes back
        QStringList kept;
        if (const QString e = m_store->revert(first, &restored, &kept); !e.isEmpty()) return say(e.toHtmlEscaped());
        restored -= int(kept.size());
    }
    for (const QModelIndex &i : rows) {
        const Delta x = m_rows[i.row()];
        const bool before = all.contains(x.name), again = rows.size() == 1 && before && all[x.name].action == "override";      // several at once: values already set stay
        QString value = x.value;
        if (what == 2 && (again || !validValue(x.type, value))) value = askValue(x, value);      // no proposal, or to be changed
        if (what == 2 && value.isEmpty()) continue;
        if (!what) all.remove(x.name);
        else all[x.name] = {what == 1 ? "ignore" : "override", x.type, x.def, before ? all[x.name].version : m_store->profile.version, value, x.topic, x.after};
        if (what == 2) m_ticks << x.name;
        else m_ticks.remove(x.name);
        done << x.name;
    }
    if (!done.isEmpty()) Db::decide(all), refresh();
    const QString which = done.size() == 1 ? (m_small ? QString("1 setting") : done.first()) : QString("%1 settings").arg(done.size());
    say((done.isEmpty() ? QString() : which + (what == 2 ? ": added and selected. Apply with Override." : what == 1 ? ": ignored." : ": undecided.")) + (restored ? " " + this->done(0, restored) : QString()));
}
