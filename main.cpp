
#include "ABC3D.h"
#include <QtWidgets/QApplication>
#include <QIcon>
#include <QDir>
#include <QToolTip>
#include <QColor>
#include <QPalette>
#include "tools/check-cgal.h"
#include <cstring>

int main(int argc, char *argv[])
{
    if (argc == 2 && std::strcmp(argv[1], "--check-cgal") == 0) {
        return CheckCgalOperations();
    }
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/ABC3D/app.ico"));

    // Asset paths are relative ("assets/..."). An installed copy is launched from
    // shortcuts with an arbitrary working directory, so resolve them against the exe
    // when assets/ ships next to it. Dev runs keep the project dir from Visual Studio.
    QString appDir = QCoreApplication::applicationDirPath();
    if (QDir(appDir).exists("assets")) {
        QDir::setCurrent(appDir);
    }

    ABC3D window;
    window.showMaximized();
    return app.exec();
}
