#include <QApplication>

#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("Improv Toolkit");
    QApplication::setOrganizationName("improv-toolkit");

    MainWindow w;
    w.show();
    return app.exec();
}
