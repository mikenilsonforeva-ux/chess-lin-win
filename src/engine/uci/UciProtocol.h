#pragma once
/**
 * @file UciProtocol.h
 * @brief Разбор строк, которые присылает UCI-движок (id, option, info, bestmove),
 *        и построение команд для него (position, go, setoption). Чистый C++ без Qt.
 */
#include "engine/EngineTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace chess {
namespace uci {

enum class LineKind { Empty, Unknown, Id, UciOk, ReadyOk, Option, Info, BestMove };

/** Определяет тип строки по первому слову (учитывает лишние пробелы/'\r'). */
LineKind classify(const std::string &line);

// --- id ---------------------------------------------------------------------
struct IdLine
{
    std::string name;   ///< непусто для "id name ..."
    std::string author; ///< непусто для "id author ..."
};
bool parseId(const std::string &line, IdLine &out);

// --- option -----------------------------------------------------------------
enum class OptionType { Check, Spin, Combo, Button, String };

struct OptionDecl
{
    std::string name;            ///< может содержать пробелы ("Skill Level")
    OptionType type = OptionType::String;
    std::string defaultValue;
    long long min = 0;
    long long max = 0;
    std::vector<std::string> vars; ///< варианты для combo
};
/** "option name Hash type spin default 16 min 1 max 33554432" */
bool parseOption(const std::string &line, OptionDecl &out);

// --- info -------------------------------------------------------------------
struct InfoLine
{
    int depth = 0;
    int seldepth = 0;
    int multipv = 1;
    bool hasScore = false;
    int scoreCp = 0;         ///< при мате — ±30000
    int mateIn = 0;          ///< != 0 для "score mate N"
    bool lowerBound = false;
    bool upperBound = false;
    std::uint64_t nodes = 0;
    std::uint64_t nps = 0;
    std::int64_t timeMs = 0;
    int hashfull = 0;
    std::vector<std::string> pv; ///< ходы в UCI-записи (как прислал движок)
    std::string currMove;
    std::string text;            ///< "info string ..."
};
/**
 * Разбирает "info ...". Устойчив к неизвестным токенам и порядку ключей;
 * `pv` читается, пока токены похожи на ходы. @return false, если это не info-строка.
 */
bool parseInfo(const std::string &line, InfoLine &out);

// --- bestmove ---------------------------------------------------------------
struct BestMoveLine
{
    std::string move;   ///< "e2e4"; пусто, если ходов нет
    std::string ponder;
    bool none = false;  ///< "(none)" / "0000"
};
bool parseBestMove(const std::string &line, BestMoveLine &out);

// --- команды для движка -----------------------------------------------------

/** "position startpos [moves ...]" либо "position fen <fen> [moves ...]". */
std::string buildPosition(const std::string &fen, const std::vector<std::string> &uciMoves);

/**
 * "go ..." из GoParams: depth/nodes/movetime/infinite/часы. Если ни одно ограничение
 * не задано, вернёт "go infinite" — вызывающий должен подставить лимит заранее.
 */
std::string buildGo(const GoParams &p);

/** "setoption name <имя> [value <значение>]"; без значения — для кнопок. */
std::string buildSetOption(const std::string &name, const std::optional<std::string> &value);

/** Нормализует значение опции: "true"/"false" для bool, остальное как есть. */
inline std::string boolToUci(bool b) { return b ? "true" : "false"; }

/** Разбивает строку на слова (по пробелам/табам). */
std::vector<std::string> tokenize(const std::string &s);

} // namespace uci
} // namespace chess
