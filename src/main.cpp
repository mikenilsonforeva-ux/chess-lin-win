/**
 * @file main.cpp
 * @brief Точка входа. Собирает объекты верхнего уровня (без глобального
 *        изменяемого состояния) и запускает цикл событий.
 */
#include "config/AppPaths.h"
#include "config/AppSettings.h"
#include "config/Logging.h"
#include "gui/MainWindow.h"
#include "gui/ThemeManager.h"
#include "i18n/LanguageManager.h"

#include <QApplication>
#include <QDir>

#include <exception>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ChessQt"));
    QCoreApplication::setApplicationName(QStringLiteral("ChessQt"));
    QCoreApplication::setApplicationVersion(QStringLiteral(CHESS_VERSION_STR));

    try {
        QDir().mkpath(chess::AppPaths::logDir());
        chess::logging::install(chess::AppPaths::logDir());
        qCInfo(chess::lcGui) << "Starting ChessQt" << CHESS_VERSION_STR;

        chess::AppSettings settings;
        chess::LanguageManager language;
        language.setLanguage(settings.language());
        chess::ThemeManager::apply(settings.theme());

        // Настройки -> применение "на лету".
        QObject::connect(&settings, &chess::AppSettings::languageChanged,
                         &language, &chess::LanguageManager::setLanguage);
        QObject::connect(&settings, &chess::AppSettings::themeChanged,
                         &app, [](chess::Theme t) { chess::ThemeManager::apply(t); });

        chess::MainWindow window(settings);
        window.show();
        return app.exec();
    } catch (const std::exception &e) {
        qCCritical(chess::lcGui) << "Fatal error:" << e.what();
        return 1;
    }
}
