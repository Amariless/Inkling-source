// Custom painted tab strip with live reordering and tear-off detection.
#pragma once

#include <QTabBar>

class Document;

class TabBar : public QTabBar
{
    Q_OBJECT
public:
    explicit TabBar(QWidget *parent = nullptr);

    Document *docAt(int index) const;
    int indexOf(const Document *d) const;
    void setDropIndex(int index);
    int dropIndexAt(const QPoint &pos) const;
    // Room the strip may take before it starts to scroll.
    void setAvailableWidth(int width);

Q_SIGNALS:
    void tearOff(Document *doc);
    void renameRequested(int index);
    void contextMenuRequested(int index, const QPoint &globalPos);

protected:
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override;
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    int naturalWidth(int index) const;
    int capWidth() const;
    void relayout();
    void freezeWidths();
    QRect closeRect(int index) const;
    bool closeVisible(int index) const;
    void paintTab(class QPainter &p, int index, const QRect &r) const;
    void resetDrag();

    int m_hover = -1;
    bool m_hoverClose = false;
    int m_pressClose = -1;
    int m_middle = -1;
    int m_dragIndex = -1;
    QPoint m_pressPos;
    bool m_dragging = false;
    int m_dragOffset = 0;
    int m_dropIndex = -1;
    int m_available = 0;
    int m_frozenCap = 0;
};
