#include "frontend/main_window.hpp"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("ARK Emulator Launcher");
    QApplication::setOrganizationName("ARK");
    MainWindow window;
    window.show();
    return app.exec();
}
