#pragma once
/**
 * @file TranspositionTable.h
 * @brief Таблица транспозиций (Zobrist, один слот на индекс, 16 байт на запись).
 */
#include "core/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace chess {

enum TTFlag : std::uint8_t { TTNone = 0, TTExact = 1, TTLower = 2, TTUpper = 3 };

struct TTEntry
{
    std::uint64_t key = 0;
    std::int16_t score = 0;
    std::uint16_t move = 0;
    std::uint8_t depth = 0;
    std::uint8_t flagAge = 0; ///< биты 0–1: TTFlag, биты 2–7: «возраст» поиска
    std::int16_t reserved = 0;

    TTFlag flag() const { return TTFlag(flagAge & 3); }
    std::uint8_t age() const { return std::uint8_t(flagAge >> 2); }
};
static_assert(sizeof(TTEntry) == 16, "TTEntry must be 16 bytes");

class TranspositionTable
{
public:
    explicit TranspositionTable(std::size_t megabytes = 64) { resize(megabytes); }

    /** Меняет размер (степень двойки записей, не больше `megabytes`), очищает таблицу. */
    void resize(std::size_t megabytes);
    void clear();
    /** Вызывается в начале каждого поиска: записи прошлых поисков становятся «старыми». */
    void newSearch() { m_age = std::uint8_t((m_age + 1) & 63); }

    bool probe(std::uint64_t key, TTEntry &out) const
    {
        const TTEntry &e = m_table[key & m_mask];
        if (e.key != key || e.flag() == TTNone)
            return false;
        out = e;
        return true;
    }

    void store(std::uint64_t key, int score, Move move, int depth, TTFlag flag);

    std::size_t entryCount() const { return m_table.size(); }
    std::size_t sizeMb() const { return m_table.size() * sizeof(TTEntry) >> 20; }

private:
    std::vector<TTEntry> m_table;
    std::uint64_t m_mask = 0;
    std::uint8_t m_age = 0;
};

} // namespace chess
