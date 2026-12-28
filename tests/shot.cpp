// shot <folder>: opens the window on the profile of $HOME, presses the buttons and saves pictures. Run with QT_QPA_PLATFORM=offscreen.
#include "window.h"
#include <QtTest/QtTest>

int main(int argc, char **argv) {
    if (!qEnvironmentVariableIsSet("GHOST_PREFS_RECLAIM")) qputenv("GHOST_PREFS_RECLAIM", "0");      // the same result on every computer
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    const QString d = argc > 1 ? argv[1] : ".";
    Window w;
    w.show();
    auto shot = [&](const QString &n) { app.processEvents(); w.grab().save(d + '/' + n + ".png"); };
    auto button = [&](const QString &t) { for (auto *b : w.findChildren<QPushButton *>()) if (b->text() == t) return b; return static_cast<QPushButton *>(nullptr); };
    auto *tree = w.findChild<QTreeWidget *>("settings");
    auto say = [&](const char *when) { QTextStream(stdout) << when << ": Check " << button("Check")->isEnabled() << ", Revert " << button("Revert")->isEnabled() << ", Override " << button("Override")->isEnabled() << " | " << w.findChild<QLabel *>("info")->text() << '\n'; };
    auto *topics = w.findChild<QListWidget *>();
    tree->setCurrentItem(tree->topLevelItem(1));
    say("start"), shot("1-start");
    if (argc > 2 && QString(argv[2]) == "idle") {       // nothing may run while the app is not used, whether it is in front or not
        const auto used = [&] {                       // processor time of 8 seconds, ms
            QTest::qWait(1500);
            const clock_t c = clock();
            QEventLoop l;
            QTimer::singleShot(8000, &l, &QEventLoop::quit);
            l.exec();
            return double(clock() - c) * 1000 / CLOCKS_PER_SEC;
        };
        const auto wait = [&](bool open) { return QTest::qWaitFor([&] { bool is = false; for (auto *b : w.findChildren<QToolButton *>()) is = is || b->text().endsWith("open now"); return is == open; }, 4000); };
        bool away = QTest::qWaitForWindowActive(&w);
        const double front = used();
        const QString dir = findProfiles().first().path;
        QProcess hold;                                // the browser is started and closed while the window is in front
        hold.start("python3", {"-c", "import fcntl,os,sys,time; d=sys.argv[1]; f=open(d+'/.parentlock','w'); fcntl.lockf(f,fcntl.LOCK_EX); os.path.lexists(d+'/lock') and os.unlink(d+'/lock'); os.symlink('x',d+'/lock'); time.sleep(5); os.unlink(d+'/lock')", dir});
        const bool seen = wait(true), gone = QTest::qWaitFor([&] { return hold.state() == QProcess::NotRunning; }, 9000) && wait(false);
        QWidget other;
        other.show(), other.activateWindow();
        away = QTest::qWaitForWindowActive(&other) && away && !w.isActiveWindow();
        const double back = used();
        QTextStream(stdout) << "idle: " << (front < 5 && back < 5 && away && seen && gone ? "PASS" : "BAD") << " | in front " << front << " ms, in the background " << back << " ms of 8 s; start seen " << seen << ", end seen " << gone << ", other window " << away << '\n';
        return 0;
    }
    if (argc > 2 && QString(argv[2]) == "restart") {    // a real browser is open with this profile: "Restart now"
        const qint64 old = findProfiles().first().pid();
        auto *info = w.findChild<QLabel *>("info");
        button("Override")->click();
        const bool written = QFile::exists(findProfiles().first().path + "/user.js"), offered = info->text().contains("href='restart'");
        emit info->linkActivated("restart");
        QTextStream(stdout) << "asked to close it: " << (written && offered && info->text().contains("Ctrl+Q") ? "PASS" : "BAD") << " | " << info->text() << '\n';
        shot("1-close");
        QProcess::execute("python3", {"tests/quit.py", "2828"});      // what Ctrl+Q does
        for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 40000 && (findProfiles().first().pid() == old || !findProfiles().first().pid());) app.processEvents(QEventLoop::AllEvents, 200);
        say("after the restart");
        const qint64 now = findProfiles().first().pid();
        QTextStream(stdout) << "restart: " << (old > 0 && now > 0 && now != old ? "PASS" : "BAD") << '\n';
        return 0;
    }
    int bad = 0;                                      // every line and every setting needs a visible check box that works
    const auto box = [](QTreeWidgetItem *i) { return i->data(0, Qt::CheckStateRole).isValid(); };
    for (int k = 0; k < tree->topLevelItemCount(); ++k) {
        auto *i = tree->topLevelItem(k);
        if (!i->data(0, Qt::UserRole).isValid()) continue;
        if (i->text(2) == "On" && !box(i)) continue;          // built in: shown without a box
        bad += !box(i);
        for (int c = 0; c < i->childCount(); ++c) bad += !box(i->child(c));
    }
    QTreeWidgetItem *first = nullptr;                 // a line with several settings
    for (int k = 0; k < tree->topLevelItemCount() && !first; ++k) if (box(tree->topLevelItem(k)) && tree->topLevelItem(k)->childCount() > 3) first = tree->topLevelItem(k);
    const QString before = w.findChild<QLabel *>("info")->text();
    first->setCheckState(0, Qt::Unchecked), app.processEvents();
    bad += first->child(0)->checkState(0) != Qt::Unchecked || w.findChild<QLabel *>("info")->text() == before;
    first->child(3)->setCheckState(0, Qt::Checked), app.processEvents();
    bad += first->checkState(0) != Qt::PartiallyChecked || first->child(0)->checkState(0) != Qt::Unchecked;
    first->setCheckState(0, Qt::Checked), app.processEvents();
    bad += first->checkState(0) != Qt::Checked || w.findChild<QLabel *>("info")->text() != before;
    button("Clear")->click(), bad += button("Override")->isEnabled() || first->checkState(0) != Qt::Unchecked;
    button("Select recommended")->click(), bad += w.findChild<QLabel *>("info")->text() != before;
    {                                                 // search: best line first, words marked, buttons only for what is shown, then back to the topic
        auto *search = w.findChild<QLineEdit *>("search");
        const auto top = [&] { return tree->topLevelItem(1) ? tree->topLevelItem(1)->data(0, Qt::UserRole).toString() : QString(); };
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD search: " << what << '\n'; };
        topics->setCurrentRow(1);
        const QString topic = topics->currentItem()->text(), info = w.findChild<QLabel *>("info")->text();
        const int rows = tree->topLevelItemCount();
        search->setText("crash submit"), shot("10-search");
        wrong(top() != "crash-reports" || tree->topLevelItemCount() != 2 || tree->currentItem() != tree->topLevelItem(1), "crash submit");
        wrong(w.findChild<QTextBrowser *>()->extraSelections().isEmpty(), "words are not marked");
        button("Clear")->click(), wrong(!button("Override")->isEnabled() || tree->topLevelItem(1)->checkState(0) != Qt::Unchecked, "Clear has to work on the lines shown only");
        button("Select recommended")->click(), wrong(w.findChild<QLabel *>("info")->text() != info, "Select recommended");
        search->setText("xyzzyq"), shot("10-nothing"), wrong(tree->topLevelItemCount() != 1, "nothing found");
        search->setText("ads"), w.resize(400, 760), shot("10-search-narrow"), w.resize(1180, 720), app.processEvents();
        search->clear(), wrong(topics->currentItem()->text() != topic || tree->topLevelItemCount() != rows, "back to the topic");
        const auto ids = [&] { QStringList o; for (int k = 0; k < tree->topLevelItemCount(); ++k) o << tree->topLevelItem(k)->data(0, Qt::UserRole).toString(); o.removeAll(""); return o; };
        search->setText("mozilla");                   // only the topic shown, the others behind a link; the words stay when another topic is chosen
        const qsizetype everywhere = ids().size();
        int sum = 0, other = -1;
        for (int k = 2; k < topics->count(); ++k) {
            if (topics->item(k)->data(Qt::UserRole).toString().startsWith('*')) continue;
            topics->setCurrentRow(k);
            const QStringList o = ids();
            const int hits = int(o.size()) - o.contains("+all");
            sum += hits, wrong(search->text() != "mozilla" || topics->currentRow() != k, "another topic keeps the words");
            wrong(o.contains("+all") != (hits < everywhere), "link to the other topics");
            for (const Line &l : Db::lines()) if (o.contains(l.id)) wrong(l.topic != topics->item(k)->data(Qt::UserRole).toString(), "a result from another topic");
            if (hits && hits < everywhere) other = k;
        }
        wrong(sum != everywhere || everywhere < 5, "all topics together have as many results as All topics");
        topics->setCurrentRow(other), shot("10-search-topic"), w.resize(413, 860), app.processEvents(), shot("10-search-topic-narrow"), w.resize(1180, 720), app.processEvents();
        for (int k = 0; k < tree->topLevelItemCount(); ++k) if (tree->topLevelItem(k)->data(0, Qt::UserRole).toString() == "+all") { emit tree->itemClicked(tree->topLevelItem(k), 0); break; }
        wrong(topics->currentRow() != 1 || search->text() != "mozilla" || ids().size() != everywhere, "the link leads to all topics with the same words");
        search->clear(), wrong(tree->topLevelItemCount() != rows, "an empty field shows the topic again");
    }
    {                                                 // topic with all other settings of the browser: apart from our list, own search, one can be added
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD other settings: " << what << '\n'; };
        auto *search = w.findChild<QLineEdit *>("search");
        const int rest = topics->count() - 2;
        topics->setCurrentRow(1);
        const int ours = tree->topLevelItemCount();
        const auto others = [&] { int n = 0; for (int k = 0; k < tree->topLevelItemCount(); ++k) n += tree->topLevelItem(k)->data(0, Qt::UserRole).toString().startsWith('*'); return n; };
        wrong(others() > 0, "in All topics");
        search->setText("tooltip"), wrong(others() > 0, "found from All topics"), shot("12-other-elsewhere");
        QElapsedTimer t;
        t.start(), topics->setCurrentRow(rest), emit topics->itemClicked(topics->item(rest)), app.processEvents();
        wrong(search->text() != "tooltip" || others() < 3 || others() != tree->topLevelItemCount() - 1, "the words are kept when the topic is chosen"), shot("12-other-search");
        search->setText("refresh cookie"), app.processEvents(), wrong(others() > 0, "every word has to be there"), shot("12-other-nothing");
        search->setText("contentblocking cookie url"), app.processEvents(), wrong(others() < 1, "three words of one name");
        for (int k = 1; k < tree->topLevelItemCount(); ++k) { const QString n = tree->topLevelItem(k)->data(0, Qt::UserRole).toString(), all = (n + ' ' + Db::explain(n.mid(1))).toLower(); wrong(!all.contains("cookie") || !all.contains("url") || !all.contains("content"), qPrintable(n)); }
        search->clear(), app.processEvents();
        QTextStream(stdout) << "other settings: " << others() << ", " << t.elapsed() << " ms for a search and the list\n";
        wrong(others() < 5000 || others() != tree->topLevelItemCount() - 1 || topics->currentRow() != rest, "the list"), shot("12-other");
        if (argc > 2 && QString(argv[2]) == "known") {   // the browser was asked before: values known, a change is possible
            QTreeWidgetItem *one = nullptr;
            for (int k = 0; k < tree->topLevelItemCount() && !one; ++k) if (tree->topLevelItem(k)->data(0, Qt::UserRole).toString() == "*browser.tabs.closeWindowWithLastTab") one = tree->topLevelItem(k);
            wrong(!one || !box(one), "no check box");
            if (one) one->setCheckState(0, Qt::Checked);
            for (int k = 0; k < 20; ++k) app.processEvents(QEventLoop::AllEvents, 20);
            topics->setCurrentRow(1);
            bool there = false;
            for (int k = 0; k < tree->topLevelItemCount(); ++k) there = there || (tree->topLevelItem(k)->data(0, Qt::UserRole).toString() == "own:browser.tabs.closeWindowWithLastTab" && tree->topLevelItem(k)->checkState(0) == Qt::Checked);
            wrong(!there, "not added"), tree->scrollToBottom(), shot("12-other-added");
            auto dec = Db::decisions();
            dec.remove("browser.tabs.closeWindowWithLastTab"), Db::decide(dec);
        }
        topics->setCurrentRow(1), search->setText("crash"), wrong(others() > 0, "search after it"), search->clear();
        topics->setCurrentRow(1), wrong(others() > 0 || tree->topLevelItemCount() > ours + 2, "back to our list");      // with the added one and its heading
        button("Select recommended")->click();
    }
    {                                                 // touch screen: a swipe scrolls and changes nothing else, a tap selects, a tap on the box ticks
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD touch: " << what << '\n'; };
        topics->setCurrentRow(1), tree->scrollToTop(), app.processEvents();
        auto *finger = QTest::createTouchDevice();
        QWidget *v = tree->viewport();
        const auto ticks = [&] { QString s; for (int k = 0; k < tree->topLevelItemCount(); ++k) s += QString::number(tree->topLevelItem(k)->checkState(0)); return s; };
        const auto swipe = [&](QWidget *on, QPoint from, QPoint step, int n) {
            QTest::touchEvent(on, finger).press(0, from, on);
            for (int k = 1; k <= n; ++k) QTest::qWait(12), QTest::touchEvent(on, finger).move(0, from + step * k, on);
            QTest::touchEvent(on, finger).release(0, from + step * n, on);
        };
        const auto tapAt = [&](QWidget *on, QPoint p) {
            QTest::touchEvent(on, finger).press(0, p, on);
            QTest::qWait(20);
            QTest::touchEvent(on, finger).release(0, p + QPoint(2, 3), on);
            app.processEvents();
        };
        auto *was = tree->currentItem();
        const QString before = ticks();
        const int at = tree->verticalScrollBar()->value(), x = tree->visualItemRect(tree->topLevelItem(6)).left() + 10;      // the finger starts on a check box
        swipe(v, {x, 330}, {0, -20}, 12);
        const int right = tree->verticalScrollBar()->value();
        wrong(right - at < 150, "does not scroll"), wrong(tree->currentItem() != was, "a swipe selects"), wrong(ticks() != before, "a swipe ticks");
        QTest::qWait(500), wrong(tree->verticalScrollBar()->value() <= right, "no glide");
        wrong(tree->currentItem() != was || ticks() != before, "the glide changes something");
        tree->scrollToTop(), app.processEvents();
        auto *i = tree->topLevelItem(6);
        const QRect r = tree->visualItemRect(i);
        tapAt(v, {r.left() + 120, r.center().y()});
        wrong(tree->currentItem() != i || ticks() != before, "a tap has to select, and only that");
        const auto old = i->checkState(0);
        tapAt(v, {r.left() + 10, r.center().y()});
        wrong(i->checkState(0) == old, "a tap on the box has to tick");
        tapAt(v, {r.left() + 10, r.center().y()});
        wrong(i->checkState(0) != old, "and again");
        QTest::mouseClick(v, Qt::LeftButton, {}, tree->visualItemRect(tree->topLevelItem(8)).center()), wrong(tree->currentItem() != tree->topLevelItem(8), "the mouse as before");
        const int row = topics->currentRow();          // a list that has nothing to scroll: the finger moves over its lines
        swipe(topics->viewport(), {60, 60}, {0, 20}, 12), app.processEvents();
        wrong(topics->currentRow() != row, "moving over a list that does not scroll selects"), wrong(topics->verticalScrollBar()->maximum() > 0, "test is void, the list scrolls");
        tapAt(topics->viewport(), topics->visualItemRect(topics->item(4)).center()), wrong(topics->currentRow() != 4, "a tap on a topic");
        topics->setCurrentRow(1), app.processEvents();
        auto *text = w.findChild<QTextBrowser *>();
        swipe(text->viewport(), {100, 300}, {0, -20}, 8), wrong(text->verticalScrollBar()->maximum() > 0 && text->verticalScrollBar()->value() == 0, "description does not scroll");
        button("Select recommended")->click();
    }
    {                                                 // a question closed with the X: no crash (KDE's own message windows do crash)
        QTimer::singleShot(300, &app, [&] { if (auto *q = QApplication::activeModalWidget()) q->close(); });
        QMessageBox::question(&w, "Close me", "with the X");
    }
    {                                                 // About: version, numbers and the way to report a bug
        QString text;
        QTimer::singleShot(300, &app, [&] { if (auto *q = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) text = q->text() + q->informativeText(), q->grab().save(d + "/11-about.png"), q->reject(); });
        QStringList names;
        for (auto *a : w.findChildren<QAction *>()) if (names << a->text(); a->text() == "About") a->trigger();
        if (!names.contains("Report a bug")) ++bad, QTextStream(stdout) << "BAD menu\n";
        if (!text.contains("Ghost_Prefs/issues/new") || !text.contains(QRegularExpression("with 5\\d{3} settings"))) ++bad, QTextStream(stdout) << "BAD about: " << text << '\n';
    }
    {                                                 // closed without Override: the selection is there again at the next start
        const auto item = [](Window &x, const QString &id) -> QTreeWidgetItem * { auto *t = x.findChild<QTreeWidget *>("settings"); for (int k = 0; k < t->topLevelItemCount(); ++k) if (t->topLevelItem(k)->data(0, Qt::UserRole).toString() == id) return t->topLevelItem(k); return nullptr; };
        const QString file = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/ghost-prefs/selection.json", yes = "browser.ml.chat.enabled", no = "studies";
        const auto kept = [&] { QFile f(file); return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString(); };
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD selection kept: " << what << " | " << kept().simplified() << '\n'; };
        const Qt::CheckState y = item(w, yes)->checkState(0), n = item(w, no)->checkState(0);
        const QString first = kept(), before = w.findChild<QLabel *>("info")->text();
        const auto number = [](Window &x) { return QRegularExpression("(\\d+) setting").match(x.findChild<QLabel *>("info")->text()).captured(1).toInt(); };
        const int start = [&] { Window plain; return number(plain); }();
        item(w, yes)->setCheckState(0, Qt::Checked), item(w, no)->setCheckState(0, Qt::Unchecked), app.processEvents();
        wrong(!kept().contains(yes) || !kept().contains("app.normandy.enabled"), "written");
        {
            Window again;
            wrong(item(again, yes)->checkState(0) != Qt::Checked || item(again, no)->checkState(0) != Qt::Unchecked, "at the next start");
            const int now = number(again);
            wrong(now != start + 1 - item(again, no)->childCount(), "the number that is pending");
        }
        item(w, yes)->setCheckState(0, y), item(w, no)->setCheckState(0, n), app.processEvents();
        wrong(w.findChild<QLabel *>("info")->text() != before || kept() != first, "as before");
    }
    {                                                 // browser open (its lock is held by another process): Override works at once, for the next start
        const QString dir = findProfiles().first().path;
        QProcess hold;
        hold.start("python3", {"-c", "import fcntl,os,sys,time; f=open(sys.argv[1],'w'); fcntl.lockf(f,fcntl.LOCK_EX); l=os.path.dirname(sys.argv[1])+'/lock'; os.path.lexists(l) and os.unlink(l); os.symlink('x',l); print('held',flush=True); time.sleep(60)", dir + "/.parentlock"});
        hold.waitForReadyRead(5000);
        auto *info = w.findChild<QLabel *>("info");
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD browser open: " << what << " | " << info->text() << '\n'; };
        const auto user = [&] { QFile f(dir + "/user.js"); return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString(); };
        const auto item = [&](const QString &id) -> QTreeWidgetItem * { for (int k = 0; k < tree->topLevelItemCount(); ++k) if (tree->topLevelItem(k)->data(0, Qt::UserRole).toString() == id) return tree->topLevelItem(k); return nullptr; };
        const auto press = [&](const char *b) { button(b)->click(), app.processEvents(); };
        press("Override"), say("override while open"), shot("1-open");
        wrong(user().isEmpty() || !info->text().contains("restart", Qt::CaseInsensitive) || QApplication::activeModalWidget(), "override is written at once");
        wrong(!tree->isEnabled() || !item("studies"), "the list stays usable");
        const QString all = user();
        auto *topics = w.findChild<QListWidget *>();
        const auto names = [&] { QStringList o; for (int k = 0; k < tree->topLevelItemCount(); ++k) o << tree->topLevelItem(k)->text(0); return o; };
        const int last = topics->count() - 1, whole = tree->topLevelItemCount();
        wrong(!topics->item(last)->isHidden() || !item("studies")->text(2).endsWith("after restart"), "applied while the browser is open: the state says so");
        item("studies")->setCheckState(0, Qt::Unchecked), app.processEvents();
        emit info->linkActivated("pending"), app.processEvents(), shot("1-pending");
        wrong(topics->item(last)->isHidden() || topics->currentRow() != last || !names().contains("Awaiting Override") || !names().contains("Awaiting restart of Firefox") || !item("studies") || tree->topLevelItemCount() >= whole, "the link shows only what is pending");
        topics->setCurrentRow(1), app.processEvents(), wrong(!topics->item(last)->isHidden() || tree->topLevelItemCount() != whole, "another topic ends it");
        wrong(!button("Override")->isEnabled() || !info->text().contains("awaiting Override"), "no longer selected: Override restores it"), shot("1-leaving");
        press("Override"), say("one no longer selected"), wrong(user() == all || user().isEmpty() || item("studies")->checkState(0) != Qt::Unchecked, "restored while the browser is open");
        item("studies")->setCheckState(0, Qt::Checked), app.processEvents(), press("Override"), wrong(user() != all, "and applied again, still without a restart");
        for (int k = 0; k < 2; ++k) {                                // the browser is started again while this window stays open
            hold.kill(), hold.waitForFinished();
            if (k) QThread::msleep(20), app.processEvents();
            hold.start("python3", {"-c", "import fcntl,os,sys,time; f=open(sys.argv[1],'w'); fcntl.lockf(f,fcntl.LOCK_EX); l=os.path.dirname(sys.argv[1])+'/lock'; os.path.lexists(l) and os.unlink(l); os.symlink('x',l); print('held',flush=True); time.sleep(60)", dir + "/.parentlock"}), hold.waitForReadyRead(5000);
            for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 2600;) app.processEvents(QEventLoop::AllEvents, 100);
            w.activateWindow(), (void)QTest::qWaitFor([&] { return w.isActiveWindow() && !info->text().contains("They take"); }, 3000);      // nothing runs before it comes to the front
            wrong(info->text().contains("awaiting restart") || info->text().contains("They take"), "started again: nothing waits any more, without opening this window anew");
            if (!k) item("studies")->setCheckState(0, Qt::Unchecked), app.processEvents(), press("Override"), wrong(!info->text().contains("restored"), "restored"), item("studies")->setCheckState(0, Qt::Checked), app.processEvents(), press("Override");
        }
        say("started again"), press("Revert"), say("revert while open"), wrong(user() == all || !tree->isEnabled(), "all of this session taken back");
        hold.kill(), hold.waitForFinished();
        press("Select recommended"), press("Override"), wrong(!QFile::exists(dir + "/user.js"), "closed: override");
        press("Revert"), say("closed, revert"), wrong(QFile::exists(dir + "/user.js"), "closed: revert");
        button("Select recommended")->click();
    }
    {                                                 // memory budget: threshold from the memory of the device, one check box for all three
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD memory: " << what << '\n'; };
        wrong(Device::threshold(7669, 2284) != 50 || Device::threshold(7669, 991) != 60 || Device::threshold(13477, 4254) != 48 || Device::threshold(1900, 900) != 30 || Device::threshold(0, 0) != 0, "threshold");
        wrong(Sleep::after(3900) != 90 || Sleep::after(7669) != 90 || Sleep::after(13477) != 900 || Sleep::after(32000) != 3600 || Sleep::time(90) != "1.5 minutes" || Sleep::time(900) != "15 minutes", "time before sleep");
        const QByteArray parts = "/usr/lib/firefox/firefox -contentproc -isForBrowser -appDir /usr/lib/firefox/browser 27 tab";
        wrong(!Sleep::isTab(parts + '\0') || !Sleep::isTab(QByteArray(parts).replace(' ', '\0') + '\0') || Sleep::isTab(QByteArray(parts).replace(" tab", " rdd")) || Sleep::isTab("/usr/lib/firefox/firefox\0") || Sleep::isTab("/usr/bin/nano tab"), "a tab is recognised in both forms");
        const auto find = [&] { for (int k = 0; k < tree->topLevelItemCount(); ++k) if (tree->topLevelItem(k)->data(0, Qt::UserRole).toString() == "memory-budget") return tree->topLevelItem(k); return static_cast<QTreeWidgetItem *>(nullptr); };
        if (auto *i = find(); !i) wrong(true, "not in the list");
        else if (QFile::exists(Device::file())) {
            tree->setCurrentItem(i), shot("14-memory");
            const auto was = i->checkState(0);
            i->child(1)->setCheckState(0, was == Qt::Checked ? Qt::Unchecked : Qt::Checked), app.processEvents();
            i = find();
            wrong(i->checkState(0) == Qt::PartiallyChecked || i->checkState(0) == was || i->child(0)->checkState(0) != i->child(2)->checkState(0), "one of the three alone");
            i->setCheckState(0, was), app.processEvents();
        } else if (!Sleep::possible()) {
            i->setCheckState(0, Qt::Checked), app.processEvents(), i = find();
            wrong(i->checkState(0) != Qt::Unchecked || i->text(2) != "After Check", "before Check it cannot be selected"), tree->setCurrentItem(i), shot("14-memory");
        }
    }
    {                                                 // small screens: the list gets most of the room, a tap opens the description, check box and arrow do only their own thing
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD small: " << what << '\n'; };
        const auto wait = [&] { for (int k = 0; k < 5; ++k) app.processEvents(QEventLoop::AllEvents, 30), QThread::msleep(10); };
        const auto tap = [&](QTreeWidgetItem *i, int x) {
            tree->scrollToItem(i, QAbstractItemView::PositionAtCenter), wait();
            const QPointF p(x < 0 ? tree->viewport()->width() + x : x, tree->visualItemRect(i).center().y());
            for (auto e : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) { QMouseEvent m(e, p, tree->viewport()->mapToGlobal(p), Qt::LeftButton, e == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier); QApplication::sendEvent(tree->viewport(), &m); }
            wait();
        };
        auto *text = w.findChild<QTextBrowser *>();
        w.resize(413, 850), wait(), shot("13-portrait");
        wrong(w.height() != 850 || tree->height() < 680, "portrait: room for the list");
        QTreeWidgetItem *i = nullptr;
        for (int k = 0; k < tree->topLevelItemCount() && !i; ++k) if (auto *x = tree->topLevelItem(k); x->childCount() > 1 && x->checkState(0) == Qt::Checked && x->data(0, Qt::CheckStateRole).isValid()) i = x;
        if (!i) wrong(true, "no entry to try");
        else {
            const auto was = i->checkState(0);
            tap(i, 20), wrong(i->checkState(0) == was || text->isVisible(), "tap on the check box");
            tap(i, 20), wrong(i->checkState(0) != was, "second tap on the check box");
            tap(i, -20), wrong(!i->isExpanded() || text->isVisible(), "tap on the arrow");
            tap(i, -20), wrong(i->isExpanded(), "second tap on the arrow");
            tap(i, 150), wrong(!text->isVisible() || tree->isVisible() || i->checkState(0) != was, "tap on the name"), shot("13-description");
            w.resize(918, 370), wait(), shot("13-landscape"), wrong(w.height() != 370 || tree->height() < 280 || !text->isVisible() || !tree->isVisible(), "landscape: list and description");
            w.resize(413, 850), wait(), wrong(!tree->isVisible(), "back in portrait");
        }
        auto *field = w.findChild<QLineEdit *>("search");
        w.resize(1180, 720), w.activateWindow(), wait(), field->setFocus(), wait();
        if (!field->hasFocus()) QTextStream(stdout) << "no focus in this test, active: " << w.isActiveWindow() << '\n';
        w.resize(1180, 380), wait();
        wrong(!field->isVisible() || !field->hasFocus() || !w.findChild<QListWidget *>()->isVisible(), "keyboard on the screen: the layout stays while the field is in use");
        w.resize(1180, 720), tree->setFocus(), wait();
        const auto sum = [&] { return tree->columnWidth(0) + tree->columnWidth(1) + tree->columnWidth(2); };
        const int name = tree->columnWidth(0), wide = text->width(), by = tree->columnWidth(1) > 120 ? 70 : -40;      // the place is kept from one start to the next
        wrong(tree->columnWidth(2) < tree->fontMetrics().horizontalAdvance(QString::fromUtf8("Partly on \u2192 off")) + 10, "room for the state");
        auto *head = tree->header()->viewport();
        QTest::mousePress(head, Qt::LeftButton, {}, {name - 1, 10}), QTest::mouseMove(head, {name - 1 + by / 2, 10}), QTest::mouseMove(head, {name - 1 + by, 10}), QTest::mouseRelease(head, Qt::LeftButton, {}, {name - 1 + by, 10}), wait();
        wrong(tree->columnWidth(0) != name + by || sum() != tree->viewport()->width(), "columns can be moved and fill the table");
        auto *grip = qobject_cast<QSplitter *>(text->parentWidget())->handle(1);
        for (int k = 0; k < 2; ++k) {
            QTest::mouseClick(grip, Qt::LeftButton), wait();
            wrong(k ? qAbs(text->width() - wide) > 3 : qobject_cast<QSplitter *>(text->parentWidget())->sizes().value(1) != 0, k ? "description shown again" : "description folded away");
            if (!k) shot("13-folded");
        }
    }
    QTextStream(stdout) << "check boxes: " << (bad ? QString("%1 BAD").arg(bad) : "PASS") << '\n';
    topics->setCurrentRow(2), tree->topLevelItem(1)->setExpanded(true), tree->setCurrentItem(tree->topLevelItem(1)->child(2)), shot("2-unfolded"), tree->topLevelItem(1)->setExpanded(false);
    topics->setCurrentRow(6), tree->setCurrentItem(tree->topLevelItem(3)), shot("2-topic");
    for (int k = 0; k < topics->count(); ++k) if (topics->item(k)->data(Qt::UserRole).toString() == "Isolation") topics->setCurrentRow(k), tree->setCurrentItem(tree->topLevelItem(1)), shot("2-isolation");
    w.resize(360, 720), shot("3-narrow"), w.resize(1180, 720);
    w.findChild<QToolButton *>("profile")->setChecked(true), shot("3-profiles");
    auto *list = w.findChildren<QTreeWidget *>().first();
    button("Copy")->click(), say("copying");
    for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 20000 && list->topLevelItemCount() < 2;) app.processEvents(QEventLoop::AllEvents, 100);
    say("after Copy"), shot("3-copy"), w.findChild<QToolButton *>("profile")->setChecked(false);
    topics->setCurrentRow(0), button("Override")->click(), say("after Override"), shot("4-override");
    button("Revert")->click(), say("after Revert"), shot("5-revert");
    topics->setCurrentRow(0), say("new settings, before a check"), shot("6-new-unchecked");
    if (argc > 2) {                                   // with a real browser: Check, then decide in the table
        button("Check")->click(), say("asking");
        for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 100000 && !button("Check")->isEnabled();) app.processEvents(QEventLoop::AllEvents, 100);
        say("after Check");
        auto *table = w.findChild<QTableWidget *>();
        table->setCurrentCell(0, 1), shot("7-new"), w.resize(360, 720), shot("7-new-narrow"), w.resize(1180, 720);
        const auto name = [&](int i) { return table->item(i, 0)->text().remove(QChar(0x200b)); };
        const int n = table->rowCount();
        for (int i = 0; i < n; ++i) QTextStream(stdout) << "new: " << name(i) << " | " << table->item(i, 2)->text() << " | " << table->item(i, 3)->text() << " | " << table->item(i, 4)->text() << '\n';
        const auto wrong = [&](bool x, const char *what) { if (x) QTextStream(stdout) << "BAD new settings: " << what << '\n'; };
        const auto choose = [&](const QStringList &which, const QString &way) {
            table->clearSelection();
            for (int i = 0; i < table->rowCount(); ++i) if (which.contains(name(i))) table->selectRow(i);
            QTimer::singleShot(300, &app, [&] { if (auto *q = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) q->setTextValue("0"), q->accept(); });
            for (auto *b : w.findChildren<QPushButton *>("decide")) if (b->text() == way) wrong(!b->isEnabled(), "button is off"), b->click();
            for (QElapsedTimer x = [] { QElapsedTimer y; y.start(); return y; }(); x.elapsed() < 400;) app.processEvents(QEventLoop::AllEvents, 50);
            say(qPrintable(which.join(", ") + " -> " + way));
        };
        const auto row = [&](const QString &x) { for (int i = 0; i < table->rowCount(); ++i) if (name(i) == x) return i; return -1; };
        if (n) {
            choose({"devtools.policy.disabled", "browser.region.network.url"}, "Add"), wrong(row("devtools.policy.disabled") >= 0 || Db::decisions().value("devtools.policy.disabled").action != "override", "a decided row leaves the list");
            choose({"network.http.speculative-parallel-limit"}, "Add"), wrong(Db::decisions().value("network.http.speculative-parallel-limit").value != "0", "value asked for");
            choose({"browser.newtabpage.activity-stream.showSponsored"}, "Ignore"), wrong(Db::decisions().value("browser.newtabpage.activity-stream.showSponsored").action != "ignore", "ignore");
        }
        QCheckBox *earlier = nullptr;                 // everything decided: an empty page, the decisions come back on request
        for (auto *b : w.findChildren<QCheckBox *>()) if (b->text().contains("earlier decision")) earlier = b;
        const QList<Line> lines = Db::lines();
        int decided = 0;                              // those that are part of the list since appear only there
        for (const QString &x : Db::decisions().keys()) decided += !Db::named(lines).contains(x);
        for (const Line &l : lines) wrong(l.level == "own" && Db::named(lines).contains(l.settings.first().name), "a setting appears twice");
        wrong(!earlier || earlier->isHidden() != !decided || (n && !decided), "no earlier decisions offered");
        if (!n) wrong(!table->isHidden() || table->rowCount(), "everything decided, but the list is shown");
        const int left = table->rowCount();
        if (earlier) earlier->setChecked(true), app.processEvents(), wrong((left + decided && table->isHidden()) || table->rowCount() != left + decided, "earlier decisions are missing"), earlier->setChecked(false), app.processEvents(), wrong(table->rowCount() != left, "earlier decisions stay");
        if (earlier) {                                // decided with an older version of the browser: no longer new, marked among the other settings
            const QString label = earlier->text(), old = "browser.tabs.closeWindowWithLastTab";
            auto dec = Db::decisions();
            dec[old] = {"ignore", "bool", "true", "1.0", "false", "Connections", {}}, Db::decide(dec);
            topics->setCurrentRow(1), topics->setCurrentRow(0), app.processEvents();
            wrong(earlier->text() != label, "a decision for an older version is still shown");
            for (int k = 0; k < topics->count(); ++k) if (topics->item(k)->data(Qt::UserRole).toString() == "*rest") topics->setCurrentRow(k);
            w.findChild<QLineEdit *>("search")->setText("closeWindowWithLastTab"), app.processEvents();
            wrong(tree->topLevelItemCount() < 2 || tree->topLevelItem(1)->text(1) != "Ignored", "an ignored setting is marked among the other settings");
            w.findChild<QLineEdit *>("search")->clear(), topics->setCurrentRow(0), dec.remove(old), Db::decide(dec);
            if (n) {                                  // the search in the list of new settings
                earlier->setChecked(true), w.findChild<QLineEdit *>("search")->setText("devtools policy"), app.processEvents();
                int shown = 0;
                for (int k = 0; k < table->rowCount(); ++k) if (!table->isRowHidden(k)) ++shown, wrong(!name(k).contains("devtools") || !name(k).contains("policy"), "the search in New settings");
                wrong(shown != 1 || topics->currentRow() != 0, "the search in New settings finds one"), w.findChild<QLineEdit *>("search")->clear(), earlier->setChecked(false), app.processEvents();
            }
        }
        QTextStream(stdout) << "new settings: " << n << " to decide, " << left << " left, " << decided << " decided\n";
        for (auto *x : w.findChildren<QAbstractItemView *>()) wrong(x->testAttribute(Qt::WA_InputMethodEnabled), "a list opens the keyboard of a phone");
        shot("8-decided"), topics->setCurrentRow(1), shot("9-list");
    }
    return 0;
}
