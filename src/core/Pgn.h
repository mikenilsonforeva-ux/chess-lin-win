#pragma once
/**
 * @file Pgn.h
 * @brief PGN: чтение и запись партий с комментариями, NAG и вариантами (RAV).
 *        Варианты только сохраняются/читаются — анализа они не касаются.
 */
#include "core/Game.h"
#include "core/Position.h"

#include <string>
#include <utility>
#include <vector>

namespace chess {

/** Один ход PGN вместе с аннотациями и альтернативами. */
struct PgnMove
{
    Move move;
    std::string san;           ///< канонический SAN (с '+'/'#')
    std::string commentBefore; ///< комментарий до хода (например, в начале варианта)
    std::string comment;       ///< комментарий после хода
    std::vector<int> nags;     ///< $1 ... ($1 = "!", $2 = "?", ...)
    /// Альтернативы ЭТОМУ ходу: каждая — линия, начинающаяся из той же позиции, что и этот ход.
    std::vector<std::vector<PgnMove>> variations;
};

struct PgnGame
{
    std::vector<std::pair<std::string, std::string>> tags;
    std::string startFen = Position::kStartFen;
    std::vector<PgnMove> moves; ///< главная линия
    std::string result = "*";   ///< "1-0" | "0-1" | "1/2-1/2" | "*"

    /** Значение тега или пустая строка. */
    std::string tag(const std::string &name) const;
    void setTag(const std::string &name, const std::string &value);
};

/**
 * Разбирает все партии из текста. Партии с ошибками пропускаются, сообщения
 * (с номером партии и причиной) добавляются в *errors.
 */
std::vector<PgnGame> parsePgn(const std::string &text, std::vector<std::string> *errors = nullptr);

/** Разбирает первую партию. @return false при ошибке (текст — в *error). */
bool parsePgnGame(const std::string &text, PgnGame &out, std::string *error = nullptr);

/** Сериализует партию (Seven Tag Roster, перенос строк на 80 символах). */
std::string writePgn(const PgnGame &game);

/** Game -> PgnGame (главная линия, итог из outcome()). */
PgnGame toPgn(const Game &game);
/** PgnGame -> Game (только главная линия). */
bool fromPgn(const PgnGame &pgn, Game &game, std::string *error = nullptr);

} // namespace chess
