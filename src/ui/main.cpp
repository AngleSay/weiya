#include <QApplication>
#include "mainwindow.h"
#include "apptheme.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    dc::applyTencentStyle(app);

    dc::MainWindow window;
    window.show();
    return app.exec();
}
