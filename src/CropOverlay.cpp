#include "CropOverlay.h"
#include <QGraphicsScene>
#include <QCursor>

CropOverlay::CropOverlay(QGraphicsItem* parent)
    : QGraphicsItem(parent) {
    setZValue(100);
}

void CropOverlay::setImageRect(const QRectF& r) {
    prepareGeometryChange();
    m_imageRect = r;
}

void CropOverlay::setCropRect(const QRectF& r) {
    prepareGeometryChange();
    m_crop = r;
}

QRectF CropOverlay::imageCropRect() const {
    return m_crop;
}

void CropOverlay::resetToFull() {
    prepareGeometryChange();
    m_crop = m_imageRect;
}

QRectF CropOverlay::boundingRect() const {
    return m_imageRect.adjusted(-2000, -2000, 2000, 2000);
}

void CropOverlay::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    QRectF br = boundingRect();
    QRectF cr = m_crop;

    // Dim regions outside crop
    QColor dim(0, 0, 0, 140);
    p->setPen(Qt::NoPen);
    p->setBrush(dim);
    // Top
    p->drawRect(QRectF(br.left(), br.top(), br.width(), cr.top() - br.top()));
    // Bottom
    p->drawRect(QRectF(br.left(), cr.bottom(), br.width(), br.bottom() - cr.bottom()));
    // Left
    p->drawRect(QRectF(br.left(), cr.top(), cr.left() - br.left(), cr.height()));
    // Right
    p->drawRect(QRectF(cr.right(), cr.top(), br.right() - cr.right(), cr.height()));

    // Crop border (dashed)
    QPen borderPen(Qt::white, 2, Qt::DashLine);
    p->setPen(borderPen);
    p->setBrush(Qt::NoBrush);
    p->drawRect(cr);

    // Rule-of-thirds grid
    QPen gridPen(QColor(170, 170, 170), 1, Qt::DashLine);
    p->setPen(gridPen);
    qreal tw = cr.width() / 3.0;
    qreal th = cr.height() / 3.0;
    for (int i = 1; i < 3; ++i) {
        p->drawLine(QPointF(cr.left() + tw * i, cr.top()),
                    QPointF(cr.left() + tw * i, cr.bottom()));
        p->drawLine(QPointF(cr.left(), cr.top() + th * i),
                    QPointF(cr.right(), cr.top() + th * i));
    }

    // Handles
    p->setPen(QPen(QColor(136, 136, 136), 1));
    p->setBrush(Qt::white);
    auto handles = handlePositions();
    for (auto it = handles.cbegin(); it != handles.cend(); ++it) {
        QRectF hr(it.value().x() - kHandleSize, it.value().y() - kHandleSize,
                  kHandleSize * 2, kHandleSize * 2);
        p->drawRect(hr);
    }

    // Size label
    int pw = qMax(0, qRound(m_crop.width()));
    int ph = qMax(0, qRound(m_crop.height()));
    QString sizeText = QString("%1 × %2").arg(pw).arg(ph);
    p->setPen(QColor(200, 200, 238));
    p->setFont(QFont("Consolas", 10));
    p->drawText(QPointF(cr.center().x() - 30, cr.bottom() + 18), sizeText);
}

QMap<CropOverlay::HandleType, QPointF> CropOverlay::handlePositions() const {
    qreal mx = (m_crop.left() + m_crop.right()) / 2;
    qreal my = (m_crop.top() + m_crop.bottom()) / 2;
    return {
        {NW, m_crop.topLeft()},     {N, {mx, m_crop.top()}},    {NE, m_crop.topRight()},
        {W, {m_crop.left(), my}},                                {E, {m_crop.right(), my}},
        {SW, m_crop.bottomLeft()},  {S, {mx, m_crop.bottom()}}, {SE, m_crop.bottomRight()},
    };
}

CropOverlay::HandleType CropOverlay::hitTest(const QPointF& scenePos) const {
    auto handles = handlePositions();
    for (auto it = handles.cbegin(); it != handles.cend(); ++it) {
        if ((scenePos - it.value()).manhattanLength() <= kHandleSize + 4)
            return it.key();
    }
    if (m_crop.contains(scenePos))
        return Move;
    if (m_imageRect.contains(scenePos))
        return New;
    return None;
}

void CropOverlay::beginDrag(HandleType type, const QPointF& scenePos) {
    m_dragType = type;
    m_dragStart = scenePos;
    m_cropSnapshot = m_crop;

    if (type == New) {
        m_crop = QRectF(scenePos, scenePos);
        m_cropSnapshot = m_crop;
        m_dragType = SE;
    }
}

void CropOverlay::updateDrag(const QPointF& scenePos) {
    if (m_dragType == None) return;
    prepareGeometryChange();

    qreal dx = scenePos.x() - m_dragStart.x();
    qreal dy = scenePos.y() - m_dragStart.y();

    if (m_dragType == Move) {
        m_crop = m_cropSnapshot.translated(dx, dy);
    } else {
        QRectF s = m_cropSnapshot;
        qreal l = s.left(), t = s.top(), r = s.right(), b = s.bottom();

        if (m_dragType == NW || m_dragType == W || m_dragType == SW) l += dx;
        if (m_dragType == NE || m_dragType == E || m_dragType == SE) r += dx;
        if (m_dragType == NW || m_dragType == N || m_dragType == NE) t += dy;
        if (m_dragType == SW || m_dragType == S || m_dragType == SE) b += dy;

        if (r - l < kMinCrop) { (m_dragType == W || m_dragType == NW || m_dragType == SW) ? l = r - kMinCrop : r = l + kMinCrop; }
        if (b - t < kMinCrop) { (m_dragType == N || m_dragType == NW || m_dragType == NE) ? t = b - kMinCrop : b = t + kMinCrop; }

        m_crop = QRectF(QPointF(l, t), QPointF(r, b));
    }
    clampCrop();
    update();
}

void CropOverlay::endDrag() {
    m_crop = m_crop.normalized();
    clampCrop();
    m_dragType = None;
    update();
}

void CropOverlay::clampCrop() {
    qreal l = qMax(m_crop.left(), m_imageRect.left());
    qreal t = qMax(m_crop.top(), m_imageRect.top());
    qreal r = qMin(m_crop.right(), m_imageRect.right());
    qreal b = qMin(m_crop.bottom(), m_imageRect.bottom());
    m_crop = QRectF(QPointF(l, t), QPointF(r, b));
}

Qt::CursorShape CropOverlay::cursorForHandle(HandleType h) {
    switch (h) {
    case NW: case SE: return Qt::SizeFDiagCursor;
    case NE: case SW: return Qt::SizeBDiagCursor;
    case N: case S:   return Qt::SizeVerCursor;
    case W: case E:   return Qt::SizeHorCursor;
    case Move:        return Qt::SizeAllCursor;
    default:          return Qt::CrossCursor;
    }
}