#include "mainwindow.h"

#include <tqapplication.h>

int main(int argc, char* argv[])
{
    TQApplication app(argc, argv);
    MainWindow window;
    window.show();
    return app.exec();
}
