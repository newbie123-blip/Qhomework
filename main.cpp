#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("Image Studio");

    MainWindow window;
    window.setWindowTitle(QObject::tr("Image Studio"));
    window.resize(960, 680);
    window.show();

    return app.exec();
}
