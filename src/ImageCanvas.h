#pragma once
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QImage>
#include <QTimer>
#include "CropOverlay.h"

class ImageCanvas : public QGraphicsView {
    Q_OBJECT
public:
    explicit ImageCanvas(QWidget* parent = nullptr);

    void loadImage(const QString& path);
    bool hasImage() const { return !m_original.isNull(); }
    QSize originalSize() const { return m_rawSize; }
    double zoomPercent() const;

    void fitToWindow();
    void resetView();
    void resetRotation();

    // Crop
    void enterCropMode();
    void exitCropMode();
    bool isCropMode() const { return m_cropMode; }
    QRect cropRectOriginal() const;

signals:
    void viewChanged();
    void fileDropped(const QString& path);

protected:
    void wheelEvent(QWheelEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dragMoveEvent(QDragMoveEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void renderFull();
    void renderFast();
    void scheduleFullRender();
    void updatePixmap(bool fast);
    void applyTransform();

    QGraphicsScene* m_scene = nullptr;
    QGraphicsPixmapItem* m_pixmapItem = nullptr;
    CropOverlay* m_cropOverlay = nullptr;

    QImage m_original;
    QImage m_proxy;
    QSize m_rawSize;
    double m_downscaleRatio = 1.0;

    double m_zoom = 1.0;
    double m_rotation = 0.0;
    QPointF m_offset{0, 0};

    bool m_dragging = false;
    QPoint m_dragStart;
    bool m_rotating = false;
    double m_rotateStartAngle = 0.0;
    double m_rotatePrevAngle = 0.0;

    bool m_cropMode = false;

    QTimer* m_settleTimer = nullptr;
    static constexpr int kProxyMax = 1800;
    static constexpr qint64 kMaxPixelsLoad = 4096LL * 4096LL;
    static constexpr double kZoomMin = 0.05;
    static constexpr double kZoomMax = 50.0;
    static constexpr double kZoomStep = 1.15;
};