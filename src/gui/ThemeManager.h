#pragma once
/**
 * @file ThemeManager.h
 * @brief Светлая/тёмная тема через стиль Fusion и QPalette.
 */
#include "config/AppSettings.h"

namespace chess {

class ThemeManager
{
public:
    /** Применяет тему ко всему приложению (мгновенно, без перезапуска). */
    static void apply(Theme theme);
};

} // namespace chess
