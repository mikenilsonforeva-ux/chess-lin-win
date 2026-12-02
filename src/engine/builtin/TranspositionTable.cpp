#include "engine/builtin/TranspositionTable.h"

#include <algorithm>

namespace chess {

void TranspositionTable::resize(std::size_t megabytes)
{
    megabytes = std::max<std::size_t>(megabytes, 1);
    std::size_t entries = (megabytes << 20) / sizeof(TTEntry);
    std::size_t pow2 = 1;
    while (pow2 * 2 <= entries)
        pow2 *= 2;
    m_table.assign(pow2, TTEntry());
    m_mask = pow2 - 1;
    m_age = 0;
}

void TranspositionTable::clear()
{
    std::fill(m_table.begin(), m_table.end(), TTEntry());
    m_age = 0;
}

void TranspositionTable::store(std::uint64_t key, int score, Move move, int depth, TTFlag flag)
{
    TTEntry &e = m_table[key & m_mask];
    const bool sameKey = e.key == key;
    // Не затираем глубокую запись текущего поиска мелкой записью другой позиции.
    if (!sameKey && e.flag() != TTNone && e.age() == m_age && e.depth > depth + 2)
        return;

    // Сохраняем прежний ход, если новая запись его не знает (fail-low).
    std::uint16_t m = move.data;
    if (m == 0 && sameKey)
        m = e.move;

    e.key = key;
    e.score = std::int16_t(score);
    e.move = m;
    e.depth = std::uint8_t(std::min(depth, 255));
    e.flagAge = std::uint8_t(flag | (m_age << 2));
}

} // namespace chess
