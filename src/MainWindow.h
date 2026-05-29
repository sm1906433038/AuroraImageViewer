#pragma once
#include <QMainWindow>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QWidget>
#include <QFileSystemWatcher>
#include "ImageCanvas.h"
#include "FolderNavigator.h"
#include "FavoritesStore.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    void openFromArg(const QString& path);

private slots:
    void openFile();
    void onViewChanged();
    void prevImage();
    void nextImage();
    void trashCurrent();
    void toggleFavorite();
    void toggleCropMode();
    void confirmCrop();
    void cancelCrop();
    void onFolderChanged();

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void loadImage(const QString& path);
    void updateStatus();
    void updateFavButton();
    void repositionOverlays();
    void showCropPanel(bool show);
    bool trashFile(const QString& path);
    void watchFolder(const QString& folder);

    ImageCanvas* m_canvas = nullptr;
    FolderNavigator m_nav;
    FavoritesStore m_favs;
    QFileSystemWatcher* m_watcher = nullptr;

    // Toolbar
    QWidget* m_toolbar = nullptr;

    // Bottom nav overlay
    QWidget* m_navBar = nullptr;
    QLabel* m_indexLabel = nullptr;
    QPushButton* m_favBtn = nullptr;
    QPushButton* m_cropBtn = nullptr;

    // Crop panel
    QWidget* m_cropPanel = nullptr;

    // Side arrows
    QWidget* m_leftArrow = nullptr;
    QWidget* m_rightArrow = nullptr;

    // Status bar
    QLabel* m_statusLabel = nullptr;
    QLabel* m_hintLabel = nullptr;
};