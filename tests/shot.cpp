// shot <folder>: opens the window on the profile of $HOME, presses the buttons and saves pictures. Run with QT_QPA_PLATFORM=offscreen.
#include "window.h"
#include <QtTest/QtTest>

int main(int argc, char **argv) {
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
    if (argc > 2 && QString(argv[2]) == "restart") {    // a real browser is open with this profile: "Restart now"
        const qint64 old = findProfiles().first().pid();
        QTimer::singleShot(300, &app, [&] { if (auto *q = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) for (auto *b : q->buttons()) if (b->text().remove('&') == "Restart now") { b->click(); return; } });
        button("Override")->click();
        QTextStream(stdout) << "asked to close it: " << (button("Cancel") && !QFile::exists(findProfiles().first().path + "/user.js") ? "PASS" : "BAD") << " | " << w.findChild<QLabel *>("info")->text() << '\n';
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
        topics->setCurrentRow(3);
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
        search->setText("crash"), topics->setCurrentRow(2), wrong(!search->text().isEmpty() || topics->currentRow() != 2, "a topic ends the search");
        search->setText("crash"), emit topics->itemClicked(topics->item(1)), wrong(!search->text().isEmpty() || topics->currentRow() != 1, "All topics ends the search");
    }
    {                                                 // topic with all other settings of the browser: apart from our list, own search, one can be added
        const auto wrong = [&](bool x, const char *what) { if (x) ++bad, QTextStream(stdout) << "BAD other settings: " << what << '\n'; };
        auto *search = w.findChild<QLineEdit *>("search");
        const int rest = topics->count() - 1;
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
        if (!text.contains("Ghost_Prefs/issues/new") || !text.contains(QRegularExpression("Of its 5\\d{3} settings"))) ++bad, QTextStream(stdout) << "BAD about: " << text << '\n';
    }
    const auto answer = [&](const QString &choice) {  // the question that appears when the browser is open
        QTimer::singleShot(300, &app, [&, choice] {
            auto *q = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!q) { ++bad; return; }
            q->grab().save(d + "/1-question.png");
            for (auto *b : q->buttons()) if (b->text().remove('&') == choice) { b->click(); return; }
            ++bad, q->reject();
        });
    };
    {                                                 // browser open (its lock is held by another process): Override works at once, for the next start
        const QString dir = findProfiles().first().path;
        QProcess hold;
        hold.start("python3", {"-c", "import fcntl,sys,time; f=open(sys.argv[1],'w'); fcntl.lockf(f,fcntl.LOCK_EX); print('held',flush=True); time.sleep(60)", dir + "/.parentlock"});
        hold.waitForReadyRead(5000);
        answer("At the next restart"), button("Override")->click(), app.processEvents();
        bad += !QFile::exists(dir + "/user.js") || !w.findChild<QLabel *>("info")->text().contains("restart");
        say("override while open"), shot("1-open");
        hold.kill(), hold.waitForFinished();
        button("Revert")->click(), say("closed, revert"), bad += QFile::exists(dir + "/user.js");
        button("Select recommended")->click();
    }
    QTextStream(stdout) << "check boxes: " << (bad ? QString("%1 BAD").arg(bad) : "PASS") << '\n';
    topics->setCurrentRow(2), tree->topLevelItem(1)->setExpanded(true), tree->setCurrentItem(tree->topLevelItem(1)->child(2)), shot("2-unfolded"), tree->topLevelItem(1)->setExpanded(false);
    topics->setCurrentRow(6), tree->setCurrentItem(tree->topLevelItem(3)), shot("2-topic");
    for (int k = 0; k < topics->count(); ++k) if (topics->item(k)->data(Qt::UserRole).toString() == "Isolation") topics->setCurrentRow(k), tree->setCurrentItem(tree->topLevelItem(1)), shot("2-isolation");
    w.resize(360, 720), shot("3-narrow"), w.resize(1180, 720);
    w.findChild<QToolButton *>()->setChecked(true), shot("3-profiles");
    auto *list = w.findChildren<QTreeWidget *>().first();
    button("Copy")->click(), say("copying");
    for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 20000 && list->topLevelItemCount() < 2;) app.processEvents(QEventLoop::AllEvents, 100);
    say("after Copy"), shot("3-copy"), w.findChild<QToolButton *>()->setChecked(false);
    topics->setCurrentRow(0), button("Override")->click(), say("after Override"), shot("4-override");
    button("Revert")->click(), say("after Revert"), shot("5-revert");
    topics->setCurrentRow(0), say("new settings, before a check"), shot("6-new-unchecked");
    if (argc > 2) {                                   // with a real browser: Check, then decide in the table
        button("Check")->click(), say("asking");
        for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 100000 && !button("Check")->isEnabled();) app.processEvents(QEventLoop::AllEvents, 100);
        say("after Check");
        auto *table = w.findChild<QTableWidget *>();
        table->setCurrentCell(0, 1), shot("7-new"), w.resize(360, 720), shot("7-new-narrow"), w.resize(1180, 720);
        const int n = table->rowCount();
        for (int i = 0; i < n; ++i) QTextStream(stdout) << "new: " << table->item(i, 1)->text() << " | " << table->item(i, 2)->text() << " | " << table->item(i, 3)->text() << " | " << static_cast<QComboBox *>(table->cellWidget(i, 4))->currentText() << '\n';
        auto choose = [&](const QString &name, int what) {
            for (int i = 0; i < table->rowCount(); ++i)
                if (table->item(i, 1)->text() == name) { auto *c = static_cast<QComboBox *>(table->cellWidget(i, 0)); c->setCurrentIndex(what); emit c->activated(what); break; }
            app.processEvents(), app.processEvents(), say(qPrintable(name));
        };
        choose("devtools.policy.disabled", 2), choose("browser.region.network.url", 2), choose("network.http.speculative-parallel-limit", 2), choose("browser.newtabpage.activity-stream.showSponsored", 1);
        shot("8-decided"), topics->setCurrentRow(1), shot("9-list");
    }
    return 0;
}
