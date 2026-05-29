#include "ImageCanvas.h"
#include <QWheelEvent>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QMimeData>
#include <QFileInfo>
#include <QScrollBar>
#include <QtMath>
#include <QImageReader>

ImageCanvas::ImageCanvas(QWidget* parent)
    : QGraphicsView(parent) {
    m_scene = new QGraphicsScene(this);
    setScene(m_scene);

    setRenderHint(QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setResizeAnchor(QGraphicsView::NoAnchor);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundBrush(QColor(0x18, 0x18, 0x25));
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);

    m_pixmapItem = m_scene->addPixmap(QPixmap());
    m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);

    m_cropOverlay = new CropOverlay();
    m_scene->addItem(m_cropOverlay);
    m_cropOverlay->setVisible(false);

    m_settleTimer = new QTimer(this);
    m_settleTimer->setSingleShot(true);
    connect(m_settleTimer, &QTimer::timeout, this, &ImageCanvas::renderFull);

    // Must be set after viewport is fully initialized
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
}

void ImageCanvas::loadImage(const QString& path) {
    if (path.isEmpty()) {
        m_original = QImage();
        m_proxy = QImage();
        m_rawSize = QSize();
        m_pixmapItem->setPixmap(QPixmap());
        m_cropOverlay->setVisible(false);
        m_cropMode = false;
        emit viewChanged();
        return;
    }

    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) return;

    m_rawSize = img.size();
    qint64 totalPx = (qint64)img.width() * img.height();

    if (totalPx > kMaxPixelsLoad) {
        double ratio = qSqrt((double)kMaxPixelsLoad / totalPx);
        int nw = qMax(1, (int)(img.width() * ratio));
        int nh = qMax(1, (int)(img.height() * ratio));
        img = img.scaled(nw, nh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_downscaleRatio = ratio;
    } else {
        m_downscaleRatio = 1.0;
    }

    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);

    m_original = img;

    // Build proxy
    int maxDim = qMax(img.width(), img.height());
    if (maxDim > kProxyMax) {
        double ps = (double)kProxyMax / maxDim;
        m_proxy = img.scaled(qMax(1, (int)(img.width() * ps)),
                             qMax(1, (int)(img.height() * ps)),
                             Qt::IgnoreAspectRatio, Qt::FastTransformation);
    } else {
        m_proxy = img;
    }

    m_rotation = 0.0;
    m_offset = {0, 0};
    fitToWindow();
}

double ImageCanvas::zoomPercent() const {
    return m_zoom * 100.0 / m_downscaleRatio;
}

void ImageCanvas::fitToWindow() {
    if (m_original.isNull()) return;
    int cw = viewport()->width();
    int ch = viewport()->height();
    double zx = (double)cw / m_original.width();
    double zy = (double)ch / m_original.height();
    m_zoom = qMin(qMin(zx, zy), 0.825);
    m_rotation = 0.0;
    m_offset = {0, 0};
    renderFull();
}

void ImageCanvas::resetView() {
    if (m_original.isNull()) return;
    m_zoom = 1.0;
    m_rotation = 0.0;
    m_offset = {0, 0};
    renderFull();
}

void ImageCanvas::resetRotation() {
    if (m_original.isNull()) return;
    m_rotation = 0.0;
    renderFull();
}

void ImageCanvas::enterCropMode() {
    if (m_original.isNull()) return;
    m_cropMode = true;
    if (m_rotation != 0.0) {
        m_rotation = 0.0;
        renderFull();
    }
    QRectF imgRect(0, 0, m_original.width(), m_original.height());
    m_cropOverlay->setImageRect(imgRect);
    m_cropOverlay->resetToFull();
    m_cropOverlay->setVisible(true);
    m_cropOverlay->update();
}

void ImageCanvas::exitCropMode() {
    m_cropMode = false;
    m_cropOverlay->setVisible(false);
    setCursor(Qt::CrossCursor);
}

QRect ImageCanvas::cropRectOriginal() const {
    QRectF cr = m_cropOverlay->imageCropRect().normalized();
    double r = m_downscaleRatio;
    int l = qMax(0, qRound(cr.left() / r));
    int t = qMax(0, qRound(cr.top() / r));
    int ri = qMin(m_rawSize.width(), qRound(cr.right() / r));
    int b = qMin(m_rawSize.height(), qRound(cr.bottom() / r));
    return QRect(QPoint(l, t), QPoint(ri - 1, b - 1));
}

void ImageCanvas::renderFull() {
    updatePixmap(false);
}

void ImageCanvas::renderFast() {
    updatePixmap(true);
}

void ImageCanvas::scheduleFullRender() {
    m_settleTimer->start(150);
    renderFast();
}

void ImageCanvas::updatePixmap(bool fast) {
    if (m_original.isNull()) return;

    const QImage& src = fast ? m_proxy : m_original;
    double effectiveZoom = fast ? (m_zoom * m_original.width() / m_proxy.width()) : m_zoom;

    int nw = qMax(1, (int)(src.width() * effectiveZoom));
    int nh = qMax(1, (int)(src.height() * effectiveZoom));

    // Clamp to reasonable size
    int maxOut = 4000;
    if (nw > maxOut || nh > maxOut) {
        double clamp = qMin((double)maxOut / nw, (double)maxOut / nh);
        nw = qMax(1, (int)(nw * clamp));
        nh = qMax(1, (int)(nh * clamp));
    }

    auto mode = fast ? Qt::FastTransformation : Qt::SmoothTransformation;
    QImage scaled = src.scaled(nw, nh, Qt::IgnoreAspectRatio, mode);

    if (qAbs(fmod(m_rotation, 360.0)) > 0.01) {
        QTransform rot;
        rot.rotate(m_rotation);
        scaled = scaled.transformed(rot, Qt::SmoothTransformation);
    }

    m_pixmapItem->setPixmap(QPixmap::fromImage(scaled));
    applyTransform();
    emit viewChanged();
}

void ImageCanvas::applyTransform() {
    if (m_original.isNull()) return;
    QPixmap pm = m_pixmapItem->pixmap();
    int cw = viewport()->width();
    int ch = viewport()->height();
    double x = (cw - pm.width()) / 2.0 + m_offset.x();
    double y = (ch - pm.height()) / 2.0 + m_offset.y();
    m_pixmapItem->setPos(x, y);

    m_scene->setSceneRect(0, 0, cw, ch);

    if (m_cropMode) {
        // Position crop overlay to match image coordinates on scene
        double imgX = x;
        double imgY = y;
        m_cropOverlay->setPos(0, 0);
        m_cropOverlay->setTransform(QTransform()
            .translate(imgX, imgY)
            .scale(m_zoom, m_zoom));
        m_cropOverlay->update();
    }
}

// --- Events ---

void ImageCanvas::wheelEvent(QWheelEvent* e) {
    if (m_original.isNull()) return;

    double oldZoom = m_zoom;
    if (e->angleDelta().y() > 0)
        m_zoom = qMin(m_zoom * kZoomStep, kZoomMax);
    else
        m_zoom = qMax(m_zoom / kZoomStep, kZoomMin);

    QPointF center(viewport()->width() / 2.0, viewport()->height() / 2.0);
    QPointF mouseRel = e->position() - center - m_offset;
    double ratio = m_zoom / oldZoom;
    m_offset -= mouseRel * (ratio - 1);

    scheduleFullRender();
    e->accept();
}

void ImageCanvas::mousePressEvent(QMouseEvent* e) {
    if (m_cropMode && e->button() == Qt::LeftButton) {
        QPointF sp = mapToScene(e->pos());
        // Transform scene pos to image coords
        QTransform t = m_cropOverlay->transform().inverted();
        QPointF imgPos = t.map(sp);
        auto hit = m_cropOverlay->hitTest(imgPos);
        if (hit != CropOverlay::None) {
            m_cropOverlay->beginDrag(hit, imgPos);
            setCursor(CropOverlay::cursorForHandle(hit));
            return;
        }
    }

    if (m_cropMode && e->button() == Qt::RightButton) {
        m_dragging = true;
        m_dragStart = e->pos();
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (e->button() == Qt::LeftButton && !m_cropMode) {
        m_dragging = true;
        m_dragStart = e->pos();
        setCursor(Qt::ClosedHandCursor);
    } else if (e->button() == Qt::RightButton && !m_cropMode) {
        m_rotating = true;
        QPointF center(viewport()->width() / 2.0 + m_offset.x(),
                       viewport()->height() / 2.0 + m_offset.y());
        m_rotateStartAngle = qRadiansToDegrees(
            qAtan2(e->pos().y() - center.y(), e->pos().x() - center.x()));
        m_rotatePrevAngle = m_rotation;
    }
}

void ImageCanvas::mouseMoveEvent(QMouseEvent* e) {
    if (m_cropMode && m_cropOverlay->isVisible()) {
        // Right-button drag for panning in crop mode
        if (m_dragging && (e->buttons() & Qt::RightButton)) {
            QPoint delta = e->pos() - m_dragStart;
            m_offset += QPointF(delta);
            m_dragStart = e->pos();
            applyTransform();
            return;
        }

        QPointF sp = mapToScene(e->pos());
        QTransform t = m_cropOverlay->transform().inverted();
        QPointF imgPos = t.map(sp);

        if (e->buttons() & Qt::LeftButton) {
            m_cropOverlay->updateDrag(imgPos);
            m_cropOverlay->update();
            return;
        }
        auto hit = m_cropOverlay->hitTest(imgPos);
        setCursor(CropOverlay::cursorForHandle(hit));
        return;
    }

    if (m_dragging) {
        QPoint delta = e->pos() - m_dragStart;
        m_offset += QPointF(delta);
        m_dragStart = e->pos();
        applyTransform();
    } else if (m_rotating && !m_original.isNull()) {
        QPointF center(viewport()->width() / 2.0 + m_offset.x(),
                       viewport()->height() / 2.0 + m_offset.y());
        double current = qRadiansToDegrees(
            qAtan2(e->pos().y() - center.y(), e->pos().x() - center.x()));
        m_rotation = fmod(m_rotatePrevAngle + (current - m_rotateStartAngle), 360.0);
        renderFast();
    }
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent* e) {
    if (m_cropMode && e->button() == Qt::LeftButton) {
        m_cropOverlay->endDrag();
        m_cropOverlay->update();
        setCursor(Qt::CrossCursor);
        return;
    }

    if (m_cropMode && e->button() == Qt::RightButton && m_dragging) {
        m_dragging = false;
        setCursor(Qt::CrossCursor);
        return;
    }

    if (e->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        setCursor(Qt::CrossCursor);
    } else if (e->button() == Qt::RightButton && m_rotating) {
        m_rotating = false;
        setCursor(Qt::CrossCursor);
        renderFull();
    }
}

void ImageCanvas::resizeEvent(QResizeEvent* e) {
    QGraphicsView::resizeEvent(e);
    if (!m_original.isNull())
        scheduleFullRender();
}

void ImageCanvas::keyPressEvent(QKeyEvent* e) {
    // Don't let QGraphicsView consume arrow keys and other navigation keys;
    // pass them to the parent window for image switching / shortcuts
    e->ignore();
}

void ImageCanvas::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) {
        for (const QUrl& url : e->mimeData()->urls()) {
            if (url.isLocalFile()) {
                QString suffix = QFileInfo(url.toLocalFile()).suffix().toLower();
                QList<QByteArray> supported = QImageReader::supportedImageFormats();
                if (supported.contains(suffix.toUtf8())) {
                    e->acceptProposedAction();
                    return;
                }
            }
        }
    }
    QGraphicsView::dragEnterEvent(e);
}

void ImageCanvas::dragMoveEvent(QDragMoveEvent* e) {
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
    else
        QGraphicsView::dragMoveEvent(e);
}

void ImageCanvas::dropEvent(QDropEvent* e) {
    for (const QUrl& url : e->mimeData()->urls()) {
        if (!url.isLocalFile()) continue;
        QString path = url.toLocalFile();
        QString suffix = QFileInfo(path).suffix().toLower();
        QList<QByteArray> supported = QImageReader::supportedImageFormats();
        if (supported.contains(suffix.toUtf8())) {
            emit fileDropped(path);
            e->acceptProposedAction();
            return;
        }
    }
    QGraphicsView::dropEvent(e);
}