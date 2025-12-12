#include "fileCopierExe.h"
#include <QtWidgets/QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    fileCopierExe w;
    w.show();
    return a.exec();
}
