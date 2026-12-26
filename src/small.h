#pragma once
#include <QtWidgets/QtWidgets>

// Small screens: rows with the full name and the state below it, and icons drawn in the colour of the text.
class Rows : public QStyledItemDelegate {
public:
    explicit Rows(QTreeWidget *t) : QStyledItemDelegate(t), m_tree(t) { t->viewport()->installEventFilter(this); }
    bool eventFilter(QObject *o, QEvent *e) override {              // another width: names need another number of lines
        if (o == m_tree->viewport() && e->type() == QEvent::Resize && m_tree->itemDelegate() == this && static_cast<QResizeEvent *>(e)->size().width() != static_cast<QResizeEvent *>(e)->oldSize().width())
            QTimer::singleShot(0, m_tree, [t = m_tree] { t->doItemsLayout(); });
        return o == m_tree->viewport() ? false : QStyledItemDelegate::eventFilter(o, e);
    }
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        if (head(i)) return {100, i.row() ? 46 : 36};
        QStyleOptionViewItem x = o;
        initStyleOption(&x, i);
        const QFontMetrics f(x.font);
        return {100, qMax(52, lines(f, text(i, QRect(0, 0, m_tree->viewport()->width(), 0)).width(), x.text) + (state(i).isEmpty() ? 0 : f.lineSpacing()) + 16)};
    }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override {
        QStyleOptionViewItem x = o;
        initStyleOption(&x, i);
        const QRect all(0, o.rect.top(), m_tree->viewport()->width(), o.rect.height());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (head(i)) {
            const QRect band(0, all.bottom() - 33, all.width(), 32);        // a gap above, then a band over the whole width
            p->fillRect(band, QColor(127, 127, 127, 40));
            p->setFont(x.font), p->setPen(x.palette.color(QPalette::Text));
            p->drawText(band.adjusted(12, 0, -8, 0), Qt::AlignLeft | Qt::AlignVCenter, x.text);
            return p->restore();
        }
        const bool on = o.state & QStyle::State_Selected;
        const QColor accent = x.palette.color(QPalette::Highlight), ink = x.palette.color(QPalette::Text);
        if (on) { QColor c = accent; c.setAlpha(60), p->fillRect(all, c); }
        if (const QRectF b = box(i, all); !b.isNull()) {
            const auto s = Qt::CheckState(i.data(Qt::CheckStateRole).toInt());
            p->setPen(QPen(s == Qt::Unchecked ? faint(ink, 150) : accent, 1.6)), p->setBrush(s == Qt::Unchecked ? QBrush(Qt::NoBrush) : QBrush(accent));
            p->drawRoundedRect(b, 5, 5);
            p->setPen(QPen(x.palette.color(QPalette::HighlightedText), 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)), p->setBrush(Qt::NoBrush);
            if (s == Qt::Checked) p->drawPolyline(QPolygonF{b.topLeft() + QPointF(5, 11.5), b.topLeft() + QPointF(9.5, 16), b.topLeft() + QPointF(17, 6.5)});
            if (s == Qt::PartiallyChecked) p->drawLine(b.center() - QPointF(5, 0), b.center() + QPointF(5, 0));
        }
        const QRect r = text(i, all);
        if (!x.icon.isNull()) x.icon.paint(p, QRect(r.left() - 24, all.center().y() - 9, 20, 20));
        const QFontMetrics f(x.font);
        const QString now = state(i);
        p->setFont(x.font), p->setPen(ink);
        const int h = lines(f, r.width(), x.text);
        p->drawText(QRect(r.left(), r.top(), r.width(), now.isEmpty() ? r.height() : h), wrap | (now.isEmpty() ? Qt::AlignVCenter : Qt::AlignTop), parts(x.text));
        if (!now.isEmpty()) {
            const QVariant c = i.siblingAtColumn(2).data(Qt::ForegroundRole);
            if (c.isValid()) p->setPen(c.value<QBrush>().color());
            p->drawText(QRect(r.left(), r.top() + h, r.width(), f.lineSpacing()), Qt::AlignLeft | Qt::AlignVCenter, f.elidedText(now, Qt::ElideRight, r.width()));
        }
        if (i.model()->hasChildren(i)) {
            const QPointF c(all.right() - 24, all.center().y());
            const qreal d = m_tree->isExpanded(i) ? -1 : 1;
            p->setPen(QPen(faint(ink, 170), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->drawPolyline(QPolygonF{c + QPointF(-6, -3 * d), c + QPointF(0, 3 * d), c + QPointF(6, -3 * d)});
        }
        p->setPen(faint(ink, 28));
        p->drawLine(r.left(), all.bottom(), all.right(), all.bottom());
        p->restore();
    }
    bool editorEvent(QEvent *e, QAbstractItemModel *m, const QStyleOptionViewItem &o, const QModelIndex &i) override {      // large areas for the finger: left the check box, right the arrow
        if (head(i) || (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseButtonRelease && e->type() != QEvent::MouseButtonDblClick)) return false;
        const QRect all(0, o.rect.top(), m_tree->viewport()->width(), o.rect.height());
        const qreal x = static_cast<QMouseEvent *>(e)->position().x();
        const bool tick = !box(i, all).isNull() && x < text(i, all).left() - 14, fold = m->hasChildren(i) && x > all.right() - 48;
        if (!tick && !fold) return false;
        if (e->type() != QEvent::MouseButtonRelease) return true;
        handled = true;
        if (fold) m_tree->setExpanded(i, !m_tree->isExpanded(i));
        else m->setData(i, i.data(Qt::CheckStateRole).toInt() == Qt::Checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
        return true;
    }
    bool handled = false;                         // the last tap was for the check box or the arrow
private:
    static constexpr int wrap = Qt::TextWordWrap | Qt::AlignLeft;
    static QString parts(QString t) {                               // names of settings may break after a dot, the number stays with the last word
        static const QRegularExpression gap("([._-])(?=\\S)"), number(" (?=\\(\\d+\\)$)");
        return t.contains(' ') ? t.replace(number, QString(QChar(0xa0))) : t.replace(gap, QStringLiteral("\\1\u200b"));
    }
    static bool head(const QModelIndex &i) { return !(i.flags() & Qt::ItemIsSelectable); }
    static QString state(const QModelIndex &i) { return i.siblingAtColumn(2).data().toString(); }
    static QColor faint(QColor c, int a) { c.setAlpha(a); return c; }
    static int lines(const QFontMetrics &f, int w, const QString &t) { return qMin(f.boundingRect(QRect(0, 0, qMax(80, w), 1000), wrap, parts(t)).height(), 2 * f.lineSpacing()); }
    static int start(const QModelIndex &i) { return i.parent().isValid() ? 34 : 12; }
    static QRectF box(const QModelIndex &i, const QRect &all) { return i.data(Qt::CheckStateRole).isValid() ? QRectF(start(i), all.center().y() - 10.5, 22, 22) : QRectF(); }
    static QRect text(const QModelIndex &i, const QRect &all) {
        const int l = start(i) + (i.data(Qt::CheckStateRole).isValid() ? 32 : 0) + (i.data(Qt::DecorationRole).isNull() ? 0 : 26);
        return QRect(l, all.top() + 8, all.width() - l - (i.model()->hasChildren(i) ? 50 : 14), all.height() - 16);
    }
    QTreeWidget *m_tree;
};

// Shows that there is more: the lower edge fades out with an arrow, the upper one has a shadow. Lets every tap through.
class More : public QWidget {
public:
    static void on(QAbstractScrollArea *a) { new More(a, true), new More(a, false); }
protected:
    bool eventFilter(QObject *, QEvent *e) override {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show || e->type() == QEvent::Move) place();
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        QColor c = m_area->viewport()->palette().color(m_below ? QPalette::Base : QPalette::Text), none = c;
        none.setAlpha(0), c.setAlpha(m_below ? 245 : 45);
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0, m_below ? none : c), g.setColorAt(1, m_below ? c : none);
        p.fillRect(rect(), g);
        if (!m_below) return;
        p.setRenderHint(QPainter::Antialiasing);
        QColor t = m_area->viewport()->palette().color(QPalette::Text);
        t.setAlpha(150), p.setPen(QPen(t, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const qreal x = width() / 2., y = height() - 11;
        p.drawPolyline(QPolygonF{QPointF(x - 7, y), QPointF(x, y + 6), QPointF(x + 7, y)});
    }
private:
    More(QAbstractScrollArea *a, bool below) : QWidget(a), m_area(a), m_below(below) {
        setObjectName(below ? "more" : "above");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        a->viewport()->installEventFilter(this);
        QScrollBar *b = a->verticalScrollBar();
        connect(b, &QScrollBar::valueChanged, this, [this] { place(); });
        connect(b, &QScrollBar::rangeChanged, this, [this] { place(); });
        place();
    }
    void place() {
        const QScrollBar *b = m_area->verticalScrollBar();
        const QRect v = m_area->viewport()->geometry();
        const int h = m_below ? 34 : 7;
        setGeometry(v.left(), m_below ? v.bottom() + 1 - h : v.top(), v.width(), h);
        setVisible(v.height() > 90 && (m_below ? b->value() < b->maximum() - 4 : b->value() > b->minimum()));
        raise();
    }
    QAbstractScrollArea *m_area;
    bool m_below;
};

class Title : public QToolButton {               // the topic, and below it in small letters the profile
public:
    using QToolButton::QToolButton;
    QString below;
    QSize sizeHint() const override { return {qMax(QFontMetrics(bold()).horizontalAdvance(text()) + (icon().isNull() ? 0 : 26), QFontMetrics(tiny()).horizontalAdvance(below)) + 18, 46}; }
    QSize minimumSizeHint() const override { return {90, 46}; }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (isDown()) p.setPen(Qt::NoPen), p.setBrush(QColor(127, 127, 127, 60)), p.drawRoundedRect(rect(), 10, 10);
        QColor c = palette().color(QPalette::WindowText);
        const int first = below.isEmpty() ? height() : 26, w = width() - 16 - (icon().isNull() ? 0 : 26);
        const QString t = QFontMetrics(bold()).elidedText(text(), Qt::ElideRight, w);
        p.setPen(c), p.setFont(bold());
        p.drawText(QRect(8, below.isEmpty() ? 0 : 2, w, first), Qt::AlignLeft | Qt::AlignVCenter, t);
        if (!icon().isNull()) icon().paint(&p, QRect(8 + QFontMetrics(bold()).horizontalAdvance(t) + 6, (first - 18) / 2 + (below.isEmpty() ? 0 : 2), 18, 18));
        c.setAlpha(165), p.setPen(c), p.setFont(tiny());
        p.drawText(QRect(8, 25, width() - 14, 18), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(tiny()).elidedText(below, Qt::ElideMiddle, width() - 14));
    }
private:
    QFont bold() const { QFont f = font(); f.setBold(true); return f; }
    QFont tiny() const { QFont f = font(); f.setPointSizeF(f.pointSizeF() * 0.82); return f; }
};

inline QIcon glyph(char what, const QColor &c) {        // s search, m more, b back, d down
    QPixmap p(48, 48);
    p.fill(Qt::transparent);
    QPainter g(&p);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(QPen(c, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (what == 's') g.drawEllipse(QPointF(21, 21), 12, 12), g.drawLine(30, 30, 40, 40);
    if (what == 'b') g.drawPolyline(QPolygonF{QPointF(26, 10), QPointF(12, 24), QPointF(26, 38)}), g.drawLine(12, 24, 38, 24);
    if (what == 'd') g.drawPolyline(QPolygonF{QPointF(14, 20), QPointF(24, 30), QPointF(34, 20)});
    if (what == 'm') { g.setPen(Qt::NoPen), g.setBrush(c); for (int y : {11, 24, 37}) g.drawEllipse(QPointF(24, y), 3.6, 3.6); }
    return QIcon(p);
}
