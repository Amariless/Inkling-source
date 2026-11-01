#include "tabbar.h"
#include "document.h"
#include "icons.h"
#include "settings.h"
#include "theme.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <climits>

namespace {
constexpr int kTabHeight = 38;
constexpr int kClose = 18;
constexpr int kMinTab = 110; // still shows a few letters of the name
} // namespace

TabBar::TabBar(QWidget *parent)
    : QTabBar(parent)
{
    setDrawBase(false);
    setExpanding(false);
    setMovable(false);
    setDocumentMode(true);
    setElideMode(Qt::ElideRight);
    setUsesScrollButtons(true);
    setMouseTracking(true);
    setFocusPolicy(Qt::NoFocus);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

Document *TabBar::docAt(int index) const
{
    return tabData(index).value<Document *>();
}

int TabBar::indexOf(const Document *d) const
{
    for (int i = 0; i < count(); ++i)
        if (docAt(i) == d)
            return i;
    return -1;
}

int TabBar::naturalWidth(int index) const
{
    const QFontMetrics fm(font());
    const int text = fm.horizontalAdvance(tabText(index));
    const Document *d = docAt(index);
    if (d && d->pinned)
        return qBound(44, text + 42, 120);
    return qBound(110, text + 24 + kClose + 18, 240);
}

// Width every regular tab is capped at so they all fit: short names keep
// their size and the room left is shared evenly among the longer ones.
int TabBar::capWidth() const
{
    if (m_frozenCap > 0)
        return m_frozenCap;
    if (m_available <= 0)
        return INT_MAX;
    int room = m_available;
    QList<int> widths;
    for (int i = 0; i < count(); ++i) {
        const Document *d = docAt(i);
        if (d && d->pinned)
            room -= naturalWidth(i);
        else
            widths << naturalWidth(i);
    }
    std::sort(widths.begin(), widths.end());
    qsizetype left = widths.size();
    for (int w : std::as_const(widths)) {
        if (w * left > room)
            return qMax(kMinTab, int(room / left));
        room -= w;
        --left;
    }
    return INT_MAX;
}

QSize TabBar::tabSizeHint(int index) const
{
    const Document *d = docAt(index);
    const int natural = naturalWidth(index);
    if (d && d->pinned)
        return {natural, kTabHeight};
    return {qMin(natural, capWidth()), kTabHeight};
}

QSize TabBar::minimumTabSizeHint(int index) const
{
    // Past the minimum the strip scrolls instead of squeezing names away.
    return tabSizeHint(index);
}

void TabBar::setAvailableWidth(int width)
{
    if (width == m_available)
        return;
    m_available = width;
    relayout();
}

void TabBar::relayout()
{
    setElideMode(elideMode()); // makes QTabBar ask for the sizes again
    updateGeometry();
}

void TabBar::freezeWidths()
{
    // While closing tabs one after another, the next close button slides
    // under the pointer instead of every tab growing.
    const int cap = capWidth();
    if (cap != INT_MAX)
        m_frozenCap = cap;
}

QRect TabBar::closeRect(int index) const
{
    const QRect r = tabRect(index);
    return {r.right() - kClose - 9, r.top() + (r.height() - kClose) / 2 + 2, kClose, kClose};
}

bool TabBar::closeVisible(int index) const
{
    const Document *d = docAt(index);
    if (d && d->pinned)
        return false;
    return index == m_hover || index == currentIndex() || cfg().tabCloseAlways;
}

void TabBar::paintTab(QPainter &p, int index, const QRect &r) const
{
    const Theme &t = theme::current();
    const Document *d = docAt(index);
    const bool sel = index == currentIndex();
    const bool hov = index == m_hover && !m_dragging;
    const QRectF body = QRectF(r).adjusted(3, 6, -3, 0);

    if (sel) {
        QPainterPath path;
        const qreal rad = 8;
        path.moveTo(body.left() - 6, body.bottom() + 1);
        path.quadTo(body.left(), body.bottom() + 1, body.left(), body.bottom() - 5);
        path.lineTo(body.left(), body.top() + rad);
        path.quadTo(body.left(), body.top(), body.left() + rad, body.top());
        path.lineTo(body.right() - rad, body.top());
        path.quadTo(body.right(), body.top(), body.right(), body.top() + rad);
        path.lineTo(body.right(), body.bottom() - 5);
        path.quadTo(body.right(), body.bottom() + 1, body.right() + 6, body.bottom() + 1);
        path.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(t.editor);
        p.drawPath(path);
    } else if (hov) {
        p.setPen(Qt::NoPen);
        p.setBrush(t.hover());
        p.drawRoundedRect(body.adjusted(2, 1, -2, -5), 7, 7);
    } else if (index + 1 < count() && index + 1 != currentIndex() && index + 1 != m_hover) {
        QColor sep = t.border;
        p.setPen(QPen(sep, 1));
        p.drawLine(QPointF(r.right() + 0.5, r.top() + 15), QPointF(r.right() + 0.5, r.bottom() - 11));
    }

    const bool pinned = d && d->pinned;
    const bool dirty = d && !d->isUntitled() && d->isModified();
    const bool neverSaved = d && d->isUntitled() && !d->isEmpty();
    QRectF textRect = body.adjusted(13, 0, pinned ? -10 : -(kClose + 12), -3);
    if (pinned) {
        icons::paint(&p, Icon::Pin, QRectF(textRect.left() - 2, body.center().y() - 7, 14, 14), sel ? t.text : t.muted);
        textRect.adjust(16, 0, 0, 0);
    }
    QFont f = font();
    if (d && d->isUntitled() && d->customTitle.isEmpty())
        f.setItalic(d->autoTitle.isEmpty());
    p.setFont(f);
    p.setPen(sel ? t.text : (hov ? t.text : t.muted));
    const QString text = QFontMetrics(f).elidedText(tabText(index), Qt::ElideRight, int(textRect.width()));
    p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);

    if (pinned)
        return;
    const QRect cr = closeRect(index).translated(r.topLeft() - tabRect(index).topLeft());
    const bool showClose = closeVisible(index) && (!(dirty || neverSaved) || hov);
    if (showClose) {
        if (hov && m_hoverClose) {
            p.setPen(Qt::NoPen);
            p.setBrush(t.hover());
            p.drawRoundedRect(cr, 5, 5);
        }
        icons::paint(&p, Icon::Close, QRectF(cr).adjusted(2, 2, -2, -2), sel || hov ? t.text : t.muted);
    } else if (dirty) {
        // Filled dot: the file on disk is behind what you see.
        icons::paint(&p, Icon::Dot, QRectF(cr).adjusted(4, 4, -4, -4), sel ? t.accent : t.muted);
    } else if (neverSaved) {
        // Ring: kept safe by the session, but not saved as a file yet.
        icons::paint(&p, Icon::Ring, QRectF(cr).adjusted(3, 3, -3, -3), sel ? t.accent : t.muted);
    }
}

void TabBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < count(); ++i) {
        if (m_dragging && i == m_dragIndex)
            continue;
        const QRect r = tabRect(i);
        if (r.right() < 0 || r.left() > width())
            continue;
        paintTab(p, i, r);
    }
    if (m_dragging && m_dragIndex >= 0 && m_dragIndex < count())
        paintTab(p, m_dragIndex, tabRect(m_dragIndex).translated(m_dragOffset, 0));
    if (m_dropIndex >= 0 && count() > 0) {
        const int x = m_dropIndex < count() ? tabRect(m_dropIndex).left() + 1 : tabRect(count() - 1).right() - 1;
        p.setPen(Qt::NoPen);
        p.setBrush(theme::current().accent);
        p.drawRoundedRect(QRectF(x - 1.5, 9, 3, height() - 16), 1.5, 1.5);
    }
}

void TabBar::setDropIndex(int index)
{
    if (index != m_dropIndex) {
        m_dropIndex = index;
        update();
    }
}

int TabBar::dropIndexAt(const QPoint &pos) const
{
    for (int i = 0; i < count(); ++i) {
        const QRect r = tabRect(i);
        if (pos.x() < r.center().x())
            return i;
    }
    return count();
}

void TabBar::resetDrag()
{
    m_dragIndex = -1;
    m_dragging = false;
    m_dragOffset = 0;
}

void TabBar::mousePressEvent(QMouseEvent *e)
{
    const QPoint pos = e->position().toPoint();
    const int idx = tabAt(pos);
    if (e->button() == Qt::LeftButton) {
        if (idx >= 0 && closeVisible(idx) && closeRect(idx).contains(pos)) {
            m_pressClose = idx;
            return;
        }
        m_dragIndex = idx;
        m_pressPos = pos;
        m_dragging = false;
        m_dragOffset = 0;
        if (idx >= 0)
            setCurrentIndex(idx);
        return;
    }
    if (e->button() == Qt::MiddleButton) {
        m_middle = idx;
        return;
    }
    QTabBar::mousePressEvent(e);
}

void TabBar::mouseMoveEvent(QMouseEvent *e)
{
    const QPoint pos = e->position().toPoint();
    const int hover = tabAt(pos);
    const bool hoverClose = hover >= 0 && closeRect(hover).contains(pos);
    if (hover != m_hover || hoverClose != m_hoverClose) {
        m_hover = hover;
        m_hoverClose = hoverClose;
        update();
    }
    if (m_dragIndex < 0 || !(e->buttons() & Qt::LeftButton))
        return;
    if (!m_dragging && (pos - m_pressPos).manhattanLength() > QApplication::startDragDistance())
        m_dragging = true;
    if (!m_dragging)
        return;

    if (pos.y() < -28 || pos.y() > height() + 28) {
        Document *d = docAt(m_dragIndex);
        resetDrag();
        update();
        Q_EMIT tearOff(d);
        return;
    }
    m_dragOffset = pos.x() - m_pressPos.x();
    const QRect r = tabRect(m_dragIndex).translated(m_dragOffset, 0);
    const Document *dragged = docAt(m_dragIndex);
    auto samePinGroup = [&](int other) { return docAt(other) && dragged && docAt(other)->pinned == dragged->pinned; };
    if (m_dragOffset > 0 && m_dragIndex + 1 < count() && r.right() > tabRect(m_dragIndex + 1).center().x()
        && samePinGroup(m_dragIndex + 1)) {
        const int oldX = tabRect(m_dragIndex).x();
        moveTab(m_dragIndex, m_dragIndex + 1);
        ++m_dragIndex;
        m_pressPos.rx() += tabRect(m_dragIndex).x() - oldX;
    } else if (m_dragOffset < 0 && m_dragIndex > 0 && r.left() < tabRect(m_dragIndex - 1).center().x()
               && samePinGroup(m_dragIndex - 1)) {
        const int oldX = tabRect(m_dragIndex).x();
        moveTab(m_dragIndex, m_dragIndex - 1);
        --m_dragIndex;
        m_pressPos.rx() += tabRect(m_dragIndex).x() - oldX;
    }
    m_dragOffset = pos.x() - m_pressPos.x();
    // Keep the dragged tab inside the strip.
    const QRect base = tabRect(m_dragIndex);
    m_dragOffset = qBound(-base.left(), m_dragOffset, qMax(0, width() - base.right()));
    update();
}

void TabBar::mouseReleaseEvent(QMouseEvent *e)
{
    const QPoint pos = e->position().toPoint();
    if (e->button() == Qt::LeftButton && m_pressClose >= 0) {
        const int idx = m_pressClose;
        m_pressClose = -1;
        if (idx < count() && closeRect(idx).contains(pos)) {
            freezeWidths();
            Q_EMIT tabCloseRequested(idx);
        }
        return;
    }
    if (e->button() == Qt::MiddleButton) {
        const int idx = tabAt(pos);
        if (idx >= 0 && idx == m_middle) {
            freezeWidths();
            Q_EMIT tabCloseRequested(idx);
        }
        m_middle = -1;
        return;
    }
    if (e->button() == Qt::LeftButton) {
        resetDrag();
        update();
        return;
    }
    QTabBar::mouseReleaseEvent(e);
}

void TabBar::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QPoint pos = e->position().toPoint();
    const int idx = tabAt(pos);
    if (e->button() == Qt::LeftButton && idx >= 0 && !closeRect(idx).contains(pos)) {
        Q_EMIT renameRequested(idx);
        return;
    }
    QTabBar::mouseDoubleClickEvent(e);
}

void TabBar::leaveEvent(QEvent *e)
{
    m_hover = -1;
    m_hoverClose = false;
    if (m_frozenCap > 0) {
        m_frozenCap = 0;
        relayout();
    }
    update();
    QTabBar::leaveEvent(e);
}

void TabBar::contextMenuEvent(QContextMenuEvent *e)
{
    Q_EMIT contextMenuRequested(tabAt(e->pos()), e->globalPos());
}

void TabBar::wheelEvent(QWheelEvent *e)
{
    // Wheel scrolls through tabs only when they overflow the strip.
    if (count() > 0 && tabRect(count() - 1).right() > width())
        QTabBar::wheelEvent(e);
    else
        e->ignore();
}
