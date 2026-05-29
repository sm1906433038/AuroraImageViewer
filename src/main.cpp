#include "MainWindow.h"
#include <QApplication>
#include <QFileInfo>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("ImageViewer");

    MainWindow w;
    w.show();

    if (argc > 1) {
        QString path = QString::fromLocal8Bit(argv[1]);
        if (QFileInfo::exists(path))
            w.openFromArg(path);
    }

    return app.exec();
}