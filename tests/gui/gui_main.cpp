// Точка входа GUI-тестов: нужен QApplication, поэтому свой main вместо Catch2WithMain.
// Платформа offscreen — тесты идут без дисплея (CI, SSH); можно переопределить QT_QPA_PLATFORM.
#include <catch2/catch_session.hpp>

#include <QApplication>

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    return Catch::Session().run(argc, argv);
}
