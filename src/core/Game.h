#pragma once
/**
 * @file Game.h
 * @brief Партия: стартовая позиция, линия ходов, курсор (undo/redo), исход.
 */
#include "core/MoveGen.h"
#include "core/Position.h"

#include <string>
#include <utility>
#include <vector>

namespace chess {

enum class GameResult { Ongoing, WhiteWins, BlackWins, Draw };

enum class Termination {
    None,
    Checkmate,
    Stalemate,
    ThreefoldRepetition,
    FiftyMoveRule,
    InsufficientMaterial,
    Resignation,
    DrawAgreement
};

struct Outcome
{
    GameResult result = GameResult::Ongoing;
    Termination reason = Termination::None;
    bool finished() const { return result != GameResult::Ongoing; }
};

/** Исход по самой позиции (мат, пат, повтор, 50 ходов, недостаток материала). */
Outcome outcomeOf(const Position &pos);

/** "1-0", "0-1", "1/2-1/2" или "*". */
std::string resultString(GameResult r);

/**
 * Партия с историей. Undo/Redo реализованы курсором по линии ходов поверх
 * Position::makeMove/unmakeMove (эквивалент стека снимков, но без копирования).
 */
class Game
{
public:
    Game();

    /** Новая партия из FEN. При ошибке партия не меняется. */
    bool reset(const std::string &fen = Position::kStartFen, std::string *error = nullptr);

    /** Позиция в точке курсора. */
    const Position &position() const { return m_pos; }
    const std::string &startFen() const { return m_startFen; }

    /**
     * Делает легальный ход в точке курсора. Если дальше есть «redo»-хвост и ход
     * совпадает с ним — просто перемещает курсор, иначе хвост отбрасывается.
     * @return false, если ход нелегален или партия окончена.
     */
    bool play(Move m);
    bool undo();
    bool redo();
    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor < int(m_line.size()); }
    /** Переход к плиу 0..totalPlies(). */
    bool goToPly(int ply);

    int currentPly() const { return m_cursor; }
    int totalPlies() const { return int(m_line.size()); }
    /** Вся линия, включая redo-хвост. */
    const std::vector<Move> &line() const { return m_line; }
    /** SAN всей линии. */
    std::vector<std::string> sanMoves() const;
    /** Позиция после `ply` полуходов (0 — стартовая). */
    Position positionAtPly(int ply) const;

    /** Исход в точке курсора, учитывая сдачу/согласие на ничью. */
    Outcome outcome() const;
    bool isFinished() const { return outcome().finished(); }
    void resign(Color loser);
    void agreeDraw();

    /** Теги PGN (White, Black, Event, ...) — переносятся при сохранении/загрузке. */
    std::vector<std::pair<std::string, std::string>> tags;

private:
    Position m_pos;
    std::string m_startFen;
    std::vector<Move> m_line;
    int m_cursor = 0;
    Outcome m_manual; ///< сдача / ничья по согласию (действует на конце линии)
    int m_manualAtPly = -1;
};

} // namespace chess
