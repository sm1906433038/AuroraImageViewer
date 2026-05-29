#include "MainWindow.h"
#include <QToolBar>
#include <QStatusBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QKeyEvent>
#include <QFileInfo>
#include <QApplication>
#include <QStyle>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

// Trapezoid arrow widget matching the Python version's side arrows
class ArrowWidget : public QWidget {
public:
    ArrowWidget(bool left, QWidget* parent = nullptr)
        : QWidget(parent), m_left(left) {
        setAttribute(Qt::WA_TransparentForMouseEvents, false);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(44, 180);
    }

    void setClickCallback(std::function<void()> cb) { m_onClick = std::move(cb); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        int w = width(), h = height();
        int narrowH = h / 2; // inner edge height (90px)
        int offsetY = (h - narrowH) / 2; // 45px

        QPolygonF trap;
        if (m_left) {
            trap << QPointF(0, 0) << QPointF(w, offsetY)
                 << QPointF(w, h - offsetY) << QPointF(0, h);
        } else {
            trap << QPointF(w, 0) << QPointF(0, offsetY)
                 << QPointF(0, h - offsetY) << QPointF(w, h);
        }

        QColor bg = m_hovered ? QColor(51, 51, 80, 100) : QColor(34, 34, 53, 60);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawPolygon(trap);

        QColor fg = m_hovered ? QColor(0xaa, 0xaa, 0xce) : QColor(0x55, 0x55, 0x70);
        p.setPen(fg);
        p.setFont(QFont("Consolas", 20, QFont::Bold));
        QString arrow = m_left ? QString::fromUtf8("❮") : QString::fromUtf8("❯");
        p.drawText(QRect(0, 0, w, h), Qt::AlignCenter, arrow);
    }

    void enterEvent(QEnterEvent*) override { m_hovered = true; update(); }
    void leaveEvent(QEvent*) override { m_hovered = false; update(); }
    void mousePressEvent(QMouseEvent*) override {}
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (rect().contains(e->pos()) && m_onClick) m_onClick();
    }

private:
    bool m_left;
    bool m_hovered = false;
    std::function<void()> m_onClick;
};

static const QString kStyleSheet = R"(
QMainWindow { background: #1e1e2e; }
QToolBar { background: #2e2e3e; border: none; spacing: 4px; padding: 4px; }
QToolBar QToolButton {
    background: #3e3e5e; color: #e0e0e0; border: none;
    padding: 6px 12px; font: 10pt "Microsoft YaHei UI";
    border-radius: 3px;
}
QToolBar QToolButton:hover { background: #5e5e8e; }
QToolBar QToolButton:pressed { background: #4e4e7e; }
QStatusBar { background: #2e2e3e; color: #a0a0c0; font: 9pt "Microsoft YaHei UI"; }
QStatusBar QLabel { color: #a0a0c0; padding: 4px 8px; }
)";

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle(QString::fromUtf8("图片查看器"));
    resize(1200, 800);
    setMinimumSize(800, 600);
    setStyleSheet(kStyleSheet);
    setAcceptDrops(true);

    // Window icon (title bar + taskbar)
    setWindowIcon(QIcon(":/icons/app.png"));

    // Canvas
    m_canvas = new ImageCanvas(this);
    setCentralWidget(m_canvas);
    connect(m_canvas, &ImageCanvas::viewChanged, this, &MainWindow::onViewChanged);
    connect(m_canvas, &ImageCanvas::fileDropped, this, [this](const QString& path) {
        if (m_canvas->isCropMode()) return;
        m_nav.scanFolder(path);
        m_favs.load(m_nav.currentFolder());
        watchFolder(m_nav.currentFolder());
        loadImage(path);
    });

    // File system watcher
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &MainWindow::onFolderChanged);

    // Toolbar
    auto* tb = addToolBar(QString::fromUtf8("工具"));
    tb->setMovable(false);
    tb->addAction(QString::fromUtf8("打开图片"), this, &MainWindow::openFile);
    tb->addAction(QString::fromUtf8("适应窗口"), this, [this]{ m_canvas->fitToWindow(); });
    tb->addAction(QString::fromUtf8("原始大小"), this, [this]{ m_canvas->resetView(); });
    tb->addAction(QString::fromUtf8("重置旋转"), this, [this]{ m_canvas->resetRotation(); });

    // Status bar
    m_statusLabel = new QLabel(QString::fromUtf8("请打开一张图片开始使用"));
    statusBar()->addWidget(m_statusLabel, 1);
    m_hintLabel = new QLabel(QString::fromUtf8(
        "左键: 平移 | 右键: 旋转 | 滚轮: 缩放 | DEL: 删除 | F: 收藏"));
    statusBar()->addPermanentWidget(m_hintLabel);

    // --- Bottom nav overlay ---
    m_navBar = new QWidget(m_canvas);
    m_navBar->setStyleSheet("background: #2a2a3a; border-radius: 6px;");
    auto* navLayout = new QHBoxLayout(m_navBar);
    navLayout->setContentsMargins(10, 4, 10, 4);
    navLayout->setSpacing(6);

    m_cropBtn = new QPushButton(QString::fromUtf8("✂"));
    m_cropBtn->setStyleSheet("QPushButton{background:#3e3e5e;color:#c0c0e0;border:none;padding:4px 8px;font:13pt 'Segoe UI Emoji';}QPushButton:hover{background:#5e5e8e;}");
    m_cropBtn->setCursor(Qt::PointingHandCursor);
    connect(m_cropBtn, &QPushButton::clicked, this, &MainWindow::toggleCropMode);
    navLayout->addWidget(m_cropBtn);

    auto* sep1 = new QWidget;
    sep1->setFixedSize(1, 22);
    sep1->setStyleSheet("background:#444466;");
    navLayout->addWidget(sep1);

    auto* prevBtn = new QPushButton(QString::fromUtf8("◀"));
    prevBtn->setStyleSheet("QPushButton{background:#3e3e5e;color:#e0e0e0;border:none;padding:4px 10px;font:13pt 'Consolas';}QPushButton:hover{background:#5e5e8e;}");
    prevBtn->setCursor(Qt::PointingHandCursor);
    connect(prevBtn, &QPushButton::clicked, this, &MainWindow::prevImage);
    navLayout->addWidget(prevBtn);

    m_indexLabel = new QLabel;
    m_indexLabel->setStyleSheet("color:#c0c0dd;font:11pt 'Microsoft YaHei UI';");
    m_indexLabel->setAlignment(Qt::AlignCenter);
    m_indexLabel->setMinimumWidth(70);
    navLayout->addWidget(m_indexLabel);

    auto* nextBtn = new QPushButton(QString::fromUtf8("▶"));
    nextBtn->setStyleSheet("QPushButton{background:#3e3e5e;color:#e0e0e0;border:none;padding:4px 10px;font:13pt 'Consolas';}QPushButton:hover{background:#5e5e8e;}");
    nextBtn->setCursor(Qt::PointingHandCursor);
    connect(nextBtn, &QPushButton::clicked, this, &MainWindow::nextImage);
    navLayout->addWidget(nextBtn);

    auto* sep2 = new QWidget;
    sep2->setFixedSize(1, 22);
    sep2->setStyleSheet("background:#444466;");
    navLayout->addWidget(sep2);

    m_favBtn = new QPushButton(QString::fromUtf8("☆"));
    m_favBtn->setStyleSheet("QPushButton{background:#3e3e5e;color:#e0c050;border:none;padding:2px 8px;font:14pt 'Segoe UI Emoji';}QPushButton:hover{background:#5e5e3e;}");
    m_favBtn->setCursor(Qt::PointingHandCursor);
    connect(m_favBtn, &QPushButton::clicked, this, &MainWindow::toggleFavorite);
    navLayout->addWidget(m_favBtn);

    auto* sep3 = new QWidget;
    sep3->setFixedSize(1, 22);
    sep3->setStyleSheet("background:#444466;");
    navLayout->addWidget(sep3);

    auto* trashBtn = new QPushButton(QString::fromUtf8("🗑"));
    trashBtn->setStyleSheet("QPushButton{background:#3e3e5e;color:#e07070;border:none;padding:4px 8px;font:13pt 'Segoe UI Emoji';}QPushButton:hover{background:#5e3030;}");
    trashBtn->setCursor(Qt::PointingHandCursor);
    connect(trashBtn, &QPushButton::clicked, this, &MainWindow::trashCurrent);
    navLayout->addWidget(trashBtn);

    m_navBar->adjustSize();

    // --- Crop confirm/cancel panel ---
    m_cropPanel = new QWidget(m_canvas);
    m_cropPanel->setStyleSheet("background: #2a2a3a; border-radius: 6px;");
    auto* cropLayout = new QHBoxLayout(m_cropPanel);
    cropLayout->setContentsMargins(10, 5, 10, 5);

    auto* confirmBtn = new QPushButton(QString::fromUtf8("✓ 确认裁剪"));
    confirmBtn->setStyleSheet("QPushButton{background:#2e6e3e;color:#e0ffe0;border:none;padding:4px 14px;font:10pt 'Microsoft YaHei UI' bold;}QPushButton:hover{background:#3e9e5e;}");
    confirmBtn->setCursor(Qt::PointingHandCursor);
    connect(confirmBtn, &QPushButton::clicked, this, &MainWindow::confirmCrop);
    cropLayout->addWidget(confirmBtn);

    auto* cancelBtn = new QPushButton(QString::fromUtf8("✗ 取消"));
    cancelBtn->setStyleSheet("QPushButton{background:#5e3030;color:#ffe0e0;border:none;padding:4px 14px;font:10pt 'Microsoft YaHei UI' bold;}QPushButton:hover{background:#8e4040;}");
    cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(cancelBtn, &QPushButton::clicked, this, &MainWindow::cancelCrop);
    cropLayout->addWidget(cancelBtn);

    m_cropPanel->adjustSize();
    m_cropPanel->hide();

    // --- Side arrow buttons (trapezoid shape) ---
    auto* leftArrow = new ArrowWidget(true, m_canvas);
    leftArrow->setClickCallback([this]{ prevImage(); });
    m_leftArrow = leftArrow;

    auto* rightArrow = new ArrowWidget(false, m_canvas);
    rightArrow->setClickCallback([this]{ nextImage(); });
    m_rightArrow = rightArrow;

    repositionOverlays();
}

void MainWindow::openFromArg(const QString& path) {
    m_nav.scanFolder(path);
    m_favs.load(m_nav.currentFolder());
    watchFolder(m_nav.currentFolder());
    loadImage(path);
}

void MainWindow::openFile() {
    if (m_canvas->isCropMode()) return;
    QString path = QFileDialog::getOpenFileName(this,
        QString::fromUtf8("选择图片"), {},
        QString::fromUtf8("图片文件 (*.png *.jpg *.jpeg *.bmp *.gif *.tiff *.tif *.webp *.ico);;所有文件 (*.*)"));
    if (path.isEmpty()) return;
    m_nav.scanFolder(path);
    m_favs.load(m_nav.currentFolder());
    watchFolder(m_nav.currentFolder());
    loadImage(path);
}

void MainWindow::loadImage(const QString& path) {
    m_canvas->loadImage(path);
    if (m_canvas->hasImage()) {
        setWindowTitle(QString::fromUtf8("图片查看器 - %1").arg(QFileInfo(path).fileName()));
        updateStatus();
        updateFavButton();
    }
}

void MainWindow::onViewChanged() {
    updateStatus();
}

void MainWindow::prevImage() {
    if (m_canvas->isCropMode() || m_nav.isEmpty()) return;
    loadImage(m_nav.prev());
}

void MainWindow::nextImage() {
    if (m_canvas->isCropMode() || m_nav.isEmpty()) return;
    loadImage(m_nav.next());
}

void MainWindow::toggleFavorite() {
    if (m_canvas->isCropMode()) return;
    QString cur = m_nav.currentPath();
    if (cur.isEmpty()) return;
    m_favs.toggle(QFileInfo(cur).fileName());
    updateFavButton();
}

void MainWindow::toggleCropMode() {
    if (m_canvas->isCropMode()) {
        cancelCrop();
    } else {
        m_canvas->enterCropMode();
        showCropPanel(true);
    }
}

void MainWindow::confirmCrop() {
    if (!m_canvas->isCropMode()) return;
    QString path = m_nav.currentPath();
    if (path.isEmpty()) return;

    QRect cr = m_canvas->cropRectOriginal();
    if (cr.width() < 1 || cr.height() < 1) {
        QMessageBox::warning(this, QString::fromUtf8("裁剪失败"),
            QString::fromUtf8("裁剪区域太小，请重新选择。"));
        return;
    }

    QImage raw(path);
    if (raw.isNull()) return;
    QImage cropped = raw.copy(cr);

    QString name = QFileInfo(path).completeBaseName();
    QString ext = QFileInfo(path).suffix();
    QString dir = QFileInfo(path).absolutePath();
    QString tmpPath = dir + "/" + name + "_cropped." + ext;

    int quality = -1;
    if (ext.toLower() == "jpg" || ext.toLower() == "jpeg") quality = 100;

    if (!cropped.save(tmpPath, nullptr, quality)) {
        QMessageBox::critical(this, QString::fromUtf8("裁剪失败"),
            QString::fromUtf8("保存失败"));
        return;
    }

    if (!trashFile(path)) {
        QFile::remove(tmpPath);
        return;
    }
    QFile::rename(tmpPath, path);

    m_canvas->exitCropMode();
    showCropPanel(false);
    loadImage(path);
}

void MainWindow::cancelCrop() {
    m_canvas->exitCropMode();
    showCropPanel(false);
}

void MainWindow::trashCurrent() {
    if (m_canvas->isCropMode() || m_nav.isEmpty()) return;
    QString path = m_nav.currentPath();

    QString basename = QFileInfo(path).fileName();
    m_favs.remove(basename);

    if (!trashFile(path)) {
        QMessageBox::critical(this, QString::fromUtf8("删除失败"),
            QString::fromUtf8("无法移动到回收站"));
        return;
    }

    m_nav.removeCurrentAndAdvance();
    if (m_nav.isEmpty()) {
        m_canvas->loadImage({});
        setWindowTitle(QString::fromUtf8("图片查看器"));
        m_statusLabel->setText(QString::fromUtf8("文件夹内已无图片"));
        m_indexLabel->clear();
        updateFavButton();
        return;
    }
    loadImage(m_nav.currentPath());
}

bool MainWindow::trashFile(const QString& path) {
#ifdef Q_OS_WIN
    std::wstring wpath = path.toStdWString();
    wpath.push_back(L'\0'); // double null terminated
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = wpath.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    return SHFileOperationW(&op) == 0;
#else
    return QFile::remove(path);
#endif
}

void MainWindow::updateStatus() {
    if (!m_canvas->hasImage()) return;
    QSize sz = m_canvas->originalSize();
    m_statusLabel->setText(QString::fromUtf8("尺寸: %1×%2  |  缩放: %3%")
        .arg(sz.width()).arg(sz.height())
        .arg(m_canvas->zoomPercent(), 0, 'f', 1));

    if (m_nav.totalCount() > 0)
        m_indexLabel->setText(QString("%1 / %2")
            .arg(m_nav.currentIndex() + 1).arg(m_nav.totalCount()));
    else
        m_indexLabel->clear();
}

void MainWindow::updateFavButton() {
    QString cur = m_nav.currentPath();
    if (cur.isEmpty()) {
        m_favBtn->setText(QString::fromUtf8("☆"));
        return;
    }
    bool fav = m_favs.isFavorite(QFileInfo(cur).fileName());
    m_favBtn->setText(fav ? QString::fromUtf8("★") : QString::fromUtf8("☆"));
}

void MainWindow::showCropPanel(bool show) {
    m_cropPanel->setVisible(show);
    repositionOverlays();
}

void MainWindow::repositionOverlays() {
    if (!m_canvas) return;
    int cw = m_canvas->width();
    int ch = m_canvas->height();

    m_navBar->adjustSize();
    int nx = (cw - m_navBar->width()) / 2;
    int ny = ch - m_navBar->height() - 12;
    m_navBar->move(nx, ny);
    m_navBar->raise();

    // Side arrows - vertically centered
    if (m_leftArrow) {
        m_leftArrow->move(0, (ch - m_leftArrow->height()) / 2);
        m_leftArrow->raise();
    }
    if (m_rightArrow) {
        m_rightArrow->move(cw - m_rightArrow->width(), (ch - m_rightArrow->height()) / 2);
        m_rightArrow->raise();
    }

    if (m_cropPanel->isVisible()) {
        m_cropPanel->adjustSize();
        int cx = (cw - m_cropPanel->width()) / 2;
        int cy = ch - m_navBar->height() - m_cropPanel->height() - 24;
        m_cropPanel->move(cx, cy);
        m_cropPanel->raise();
    }
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    repositionOverlays();
}

void MainWindow::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Left) { prevImage(); return; }
    if (e->key() == Qt::Key_Right) { nextImage(); return; }
    if (e->key() == Qt::Key_Delete) { trashCurrent(); return; }
    if (e->key() == Qt::Key_F) { toggleFavorite(); return; }
    if (e->key() == Qt::Key_Return && m_canvas->isCropMode()) { confirmCrop(); return; }
    if (e->key() == Qt::Key_Escape && m_canvas->isCropMode()) { cancelCrop(); return; }
    QMainWindow::keyPressEvent(e);
}

void MainWindow::watchFolder(const QString& folder) {
    if (!m_watcher->directories().isEmpty())
        m_watcher->removePaths(m_watcher->directories());
    if (!folder.isEmpty())
        m_watcher->addPath(folder);
}

void MainWindow::onFolderChanged() {
    if (m_canvas->isCropMode()) return;

    QString prevPath = m_nav.currentPath();
    int prevCount = m_nav.totalCount();
    m_nav.rescan();

    if (m_nav.isEmpty()) {
        m_canvas->loadImage({});
        setWindowTitle(QString::fromUtf8("图片查看器"));
        m_statusLabel->setText(QString::fromUtf8("文件夹内已无图片"));
        m_indexLabel->clear();
        updateFavButton();
        return;
    }

    QString newPath = m_nav.currentPath();
    if (newPath != prevPath || m_nav.totalCount() != prevCount) {
        loadImage(newPath);
    } else {
        updateStatus();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) {
        for (const QUrl& url : e->mimeData()->urls()) {
            if (url.isLocalFile()) {
                QString suffix = "." + QFileInfo(url.toLocalFile()).suffix().toLower();
                if (FolderNavigator::imageExtensions().contains(suffix)) {
                    e->acceptProposedAction();
                    return;
                }
            }
        }
    }
}

void MainWindow::dropEvent(QDropEvent* e) {
    if (m_canvas->isCropMode()) return;
    for (const QUrl& url : e->mimeData()->urls()) {
        if (!url.isLocalFile()) continue;
        QString path = url.toLocalFile();
        QString suffix = "." + QFileInfo(path).suffix().toLower();
        if (FolderNavigator::imageExtensions().contains(suffix)) {
            m_nav.scanFolder(path);
            m_favs.load(m_nav.currentFolder());
            watchFolder(m_nav.currentFolder());
            loadImage(path);
            return;
        }
    }
}