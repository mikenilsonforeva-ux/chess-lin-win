#pragma once
/**
 * @file UciFrontend.h
 * @brief UCI-совместимый слой встроенного движка (без Qt): разбор `position`/`go`/
 *        `setoption`, форматирование `info`/`bestmove`, обработка команд.
 *
 * Слой отделён от QThread-обёртки, поэтому при выносе движка в отдельный
 * процесс достаточно написать main(), читающий stdin и вызывающий handleLine().
 */
#include "core/Position.h"
#include "engine/EngineTypes.h"
#include "engine/builtin/BuiltinCore.h"

#include <functional>
#include <string>
#include <vector>

namespace chess {
namespace uci {

/** Параметры команды `go`. */
struct GoCommand
{
    GoParams params;
    bool ponder = false;
    std::vector<std::string> searchMoves; ///< `searchmoves` (разобранные, но поиском пока не используются)
    int mate = 0;                         ///< `go mate N`
};

/**
 * Разбирает аргументы `position` (после слова "position"):
 *   startpos [moves m1 m2 ...]  |  fen <6 полей> [moves ...]
 * @return false при ошибке (позиция `out` не меняется), причина — в *error.
 */
bool parsePosition(const std::string &args, Position &out, std::string *error = nullptr);

/** Разбор целого числа (с необязательным минусом, до 15 цифр). */
bool parseInt(const std::string &s, long long &out);

/** Разбирает аргументы `go`. Неизвестные токены игнорируются. */
GoCommand parseGo(const std::string &args);

/** "info depth 5 seldepth 7 multipv 1 score cp 25 nodes 1234 nps 5000 time 12 pv e2e4 e7e5" */
std::string formatInfo(const EngineInfo &info);
/** "bestmove e2e4 ponder e7e5"; "bestmove 0000" если ходов нет. */
std::string formatBestMove(const BestMoveInfo &best);

} // namespace uci

/**
 * Обработчик UCI-команд. Вывод идёт через `output` (по одной строке без '\n').
 * handleLine("go ...") блокирует до окончания поиска; для остановки вызовите
 * requestStop() из другого потока.
 */
class UciFrontend
{
public:
    using Output = std::function<void(const std::string &)>;

    explicit UciFrontend(Output output, std::size_t hashMb = 64);

    /** @return false — получена команда `quit`. */
    bool handleLine(const std::string &line);

    void requestStop() noexcept { m_core.requestStop(); }
    BuiltinCore &core() { return m_core; }
    const Position &position() const { return m_pos; }

private:
    void cmdUci();
    void cmdSetOption(const std::string &args);
    void cmdGo(const std::string &args);

    Output m_out;
    BuiltinCore m_core;
    Position m_pos;
};

} // namespace chess
