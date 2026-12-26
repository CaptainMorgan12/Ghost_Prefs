#pragma once
#include <QtWidgets/QtWidgets>

// Touch screen: swipe scrolls and nothing else, a tap is a click. Mouse and touchpad are not touched. (QScroller also selects what is under the finger.)
class TouchScroll : public QObject {
public:
    static void on(QAbstractScrollArea *area) { new TouchScroll(area); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() != QEvent::TouchBegin && e->type() != QEvent::TouchUpdate && e->type() != QEvent::TouchEnd && e->type() != QEvent::TouchCancel) return QObject::eventFilter(o, e);
        const auto *t = static_cast<QTouchEvent *>(e);
        const QPointF at = t->points().isEmpty() ? m_last : t->points().first().position();
        const qint64 now = qint64(t->timestamp());
        if (e->type() == QEvent::TouchBegin) m_glide.stop(), m_start = m_last = at, m_time = now, m_speed = {}, m_swipe = false;
        else if (e->type() == QEvent::TouchUpdate) {
            if (!m_swipe && (at - m_start).manhattanLength() > 14) m_swipe = true;          // less than that is a tap with a restless finger
            if (m_swipe) {
                move(m_last - at);
                if (now > m_time) m_speed = (m_last - at) * 1000. / double(now - m_time);
            }
            if (m_swipe) m_last = at;
            m_time = now;
        } else if (e->type() == QEvent::TouchEnd && !m_swipe) tap(m_start);
        else if (e->type() == QEvent::TouchEnd && now - m_time < 80) m_speed = {qBound(-900., m_speed.x(), 900.), qBound(-900., m_speed.y(), 900.)}, m_glide.start();
        e->accept();
        return true;
    }
private:
    explicit TouchScroll(QAbstractScrollArea *a) : QObject(a), m_area(a) {
        a->viewport()->setAttribute(Qt::WA_AcceptTouchEvents);
        a->viewport()->installEventFilter(this);
        m_glide.setInterval(16);
        connect(&m_glide, &QTimer::timeout, this, [this] {               // runs on for a moment after the finger is lifted
            move(m_speed * 0.016), m_speed *= 0.9;
            if (qAbs(m_speed.x()) + qAbs(m_speed.y()) < 30) m_glide.stop();
        });
    }
    void move(QPointF d) {
        d += m_rest;
        const QPoint p = d.toPoint();
        m_rest = d - p;
        m_area->verticalScrollBar()->setValue(m_area->verticalScrollBar()->value() + p.y());
        m_area->horizontalScrollBar()->setValue(m_area->horizontalScrollBar()->value() + p.x());
    }
    void tap(const QPointF &at) {
        QWidget *v = m_area->viewport(), *w = v->childAt(at.toPoint());
        if (!w) w = v;
        const QPointF here = w->mapFrom(v, at), global = v->mapToGlobal(at);
        QPointer<QWidget> alive = w;
        QMouseEvent down(QEvent::MouseButtonPress, here, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier), up(QEvent::MouseButtonRelease, here, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &down);
        if (alive) QCoreApplication::sendEvent(w, &up);
    }
    QAbstractScrollArea *m_area;
    QTimer m_glide;
    QPointF m_start, m_last, m_speed, m_rest;
    qint64 m_time = 0;
    bool m_swipe = false;
};
