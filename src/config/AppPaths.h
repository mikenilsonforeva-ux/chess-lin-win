#pragma once
/**
 * @file AppPaths.h
 * @brief Пути приложения: каталоги данных/логов и поиск ресурсов.
 */
#include <QString>

namespace chess {

/** Помощники для путей. Не содержат состояния. */
class AppPaths
{
public:
    /** Каталог пользовательских данных приложения (создаётся при необходимости). */
    static QString dataDir();

    /** Каталог логов: <dataDir>/logs. */
    static QString logDir();

    /**
     * Находит ресурс по относительному пути (например "pieces/classic/wK.svg").
     *
     * Порядок поиска:
     *  1. <applicationDirPath>/resources/<rel>  — позволяет подкладывать свои
     *     наборы фигур/звуки рядом с exe, работает и в build-каталоге, и в
     *     развёрнутом приложении (windeployqt, AppImage);
     *  2. встроенный QRC: ":/<rel>".
     *
     * @return путь, пригодный для QFile/QSvgRenderer/QIcon.
     */
    static QString resolveResource(const QString &rel);
};

} // namespace chess
