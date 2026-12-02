#pragma once
/**
 * @file BuiltinCore.h
 * @brief «Мозг» встроенного движка без Qt: уровни сложности, управление временем,
 *        шум и намеренные «зевки», подсказка. Его вызывает Qt-обёртка BuiltinEngine
 *        (в рабочем потоке) и UCI-слой UciFrontend.
 */
#include "engine/EngineConfig.h"
#include "engine/EngineTypes.h"
#include "engine/builtin/Search.h"

#include <cstdint>
#include <random>

namespace chess {

class BuiltinCore
{
public:
    explicit BuiltinCore(std::size_t hashMb = 64);

    void setLevel(int level) { m_level = level < kMinLevel ? kMinLevel : level > kMaxLevel ? kMaxLevel : level; }
    int level() const { return m_level; }
    /** Лимит времени на ход (мс) для Play; 0 = брать из таблицы уровня. */
    void setMoveTimeOverrideMs(int ms) { m_moveTimeOverrideMs = ms < 0 ? 0 : ms; }
    void setHashMb(std::size_t mb) { m_search.setHashSizeMb(mb); }
    /** Фиксирует генератор случайных чисел (для воспроизводимых тестов). */
    void seed(std::uint64_t s) { m_rng.seed(s); m_noiseSeed = s; }

    void newGame() { m_search.clear(); }
    void requestStop() noexcept { m_search.requestStop(); }
    void clearStop() noexcept { m_search.clearStop(); }

    /**
     * Выполняет поиск согласно `go` и уровню. Блокирующий вызов.
     * Для Play к результату применяются шум и «зевки» уровня.
     */
    BestMoveInfo think(const Position &pos, const GoParams &go, const InfoCallback &onInfo = {});

    /** Подсказка: максимальная сила, фиксированное время (по умолчанию kHintTimeMs). */
    BestMoveInfo getHint(const Position &pos, int movetimeMs = kHintTimeMs, const InfoCallback &onInfo = {});

    Search &search() { return m_search; }

private:
    int allocateTimeMs(const Position &pos, const GoParams &go, const LevelConfig &cfg) const;

    Search m_search;
    std::mt19937_64 m_rng;
    std::uint64_t m_noiseSeed;
    int m_level = kDefaultLevel;
    int m_moveTimeOverrideMs = 0;
};

} // namespace chess
