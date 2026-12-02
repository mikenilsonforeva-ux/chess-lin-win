#pragma once
/**
 * @file Evaluator.h
 * @brief Статическая оценка позиции: материал, PST (середина/эндшпиль),
 *        мобильность, безопасность короля, пешечная структура, пара слонов.
 */
#include "core/Position.h"

namespace chess {

/** Стоимость фигуры в сантипешках (король — условно большая). */
int pieceValue(PieceType t);

class Evaluator
{
public:
    /** Фаза игры 0 (эндшпиль) .. 24 (дебют) по оставшемуся легкому/тяжелому материалу. */
    static int gamePhase(const Position &pos);

    /** Оценка с точки зрения БЕЛЫХ, сантипешки (без бонуса за ход). */
    static int evaluateWhite(const Position &pos);

    /** Оценка с точки зрения стороны, чей ход (включает бонус за право хода). */
    static int evaluate(const Position &pos);
};

} // namespace chess
