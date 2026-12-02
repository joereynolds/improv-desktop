#include <QApplication>

#include "designs/designs.h"
#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("Improv Toolkit");
    QApplication::setOrganizationName("improv-toolkit");

    // The lead sheet is the app; --classic opens the original settings-panel window.
    QMainWindow* w = app.arguments().contains("--classic") ? static_cast<QMainWindow*>(new MainWindow)
                                                           : designs::createLeadSheetWindow();
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->show();
    return app.exec();
}
