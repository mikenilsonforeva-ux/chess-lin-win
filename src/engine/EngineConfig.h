#pragma once
/**
 * @file EngineConfig.h
 * @brief Таблица из 15 уровней сложности встроенного движка.
 */
#include <array>

namespace chess {

/** Параметры одного уровня. */
struct LevelConfig
{
    int level;           ///< 1..15
    int depth;           ///< максимальная глубина поиска
    int noiseCp;         ///< амплитуда случайного шума оценки, сантипешки
    double blunderPct;   ///< вероятность намеренно слабого хода, %
    int maxMoveTimeMs;   ///< верхний предел времени на ход
};

/**
 * Таблица уровней. Строки 1, 2, 7, 12–15 заданы в ТЗ; остальные получены
 * плавной интерполяцией (глубина и время растут, шум и «зевки» убывают).
 */
inline constexpr std::array<LevelConfig, 15> kLevels{{
    { 1,  1, 200, 30.0,  300},
    { 2,  2, 150, 20.0,  400},
    { 3,  3, 110, 14.0,  500},
    { 4,  4,  80, 10.0,  600},
    { 5,  4,  60,  8.0,  700},
    { 6,  5,  50,  6.0,  750},
    { 7,  5,  40,  5.0,  800},
    { 8,  6,  30,  4.0,  900},
    { 9,  6,  22,  3.0, 1000},
    {10,  7,  16,  2.0, 1200},
    {11,  7,  12,  1.5, 1350},
    {12,  8,  10,  1.0, 1500},
    {13,  9,   5,  0.0, 2000},
    {14, 10,   2,  0.0, 3000},
    {15, 12,   0,  0.0, 5000},
}};

inline constexpr int kMinLevel = 1;
inline constexpr int kMaxLevel = 15;
inline constexpr int kDefaultLevel = 7;
inline constexpr int kHintTimeMs = 1500;     ///< время на подсказку
inline constexpr int kHintDepth = 14;

/** Конфигурация уровня; значение вне 1..15 приводится к границе. */
inline constexpr const LevelConfig &levelConfig(int level)
{
    return kLevels[static_cast<std::size_t>((level < kMinLevel ? kMinLevel : level > kMaxLevel ? kMaxLevel : level) - 1)];
}

} // namespace chess
