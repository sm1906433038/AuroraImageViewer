#pragma once
#include <QGraphicsItem>
#include <QRectF>
#include <QPainter>

class CropOverlay : public QGraphicsItem {
public:
    enum HandleType {
        None, Move, New,
        NW, N, NE, W, E, SW, S, SE
    };

    explicit CropOverlay(QGraphicsItem* parent = nullptr);

    void setImageRect(const QRectF& r);
    void setCropRect(const QRectF& r);
    QRectF cropRect() const { return m_crop; }
    QRectF imageCropRect() const;
    void resetToFull();

    HandleType hitTest(const QPointF& scenePos) const;
    void beginDrag(HandleType type, const QPointF& scenePos);
    void updateDrag(const QPointF& scenePos);
    void endDrag();

    QRectF boundingRect() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;

    static Qt::CursorShape cursorForHandle(HandleType h);

private:
    QRectF m_imageRect;
    QRectF m_crop;
    HandleType m_dragType = None;
    QPointF m_dragStart;
    QRectF m_cropSnapshot;
    static constexpr qreal kHandleSize = 7.0;
    static constexpr qreal kMinCrop = 4.0;

    QMap<HandleType, QPointF> handlePositions() const;
    void clampCrop();
};