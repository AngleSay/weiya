#include <QApplication>
#include "mainwindow.h"
#include "apptheme.h"
#include "theme.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    const dc::ThemeConfig cfg = dc::ThemeConfig::load();
    dc::applyTheme(app, cfg);

    dc::MainWindow window;
    window.show();
    return app.exec();
}
