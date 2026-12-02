#include "core/MoveGen.h"

namespace chess {
namespace {

void addPromotions(MoveList &out, Square from, Square to, GenType type)
{
    out.push(Move(from, to, Queen));
    if (type == GenType::All) {
        out.push(Move(from, to, Rook));
        out.push(Move(from, to, Bishop));
        out.push(Move(from, to, Knight));
    }
}

} // namespace

void generatePseudoLegal(const Position &pos, MoveList &out, GenType type)
{
    const Color us = pos.sideToMove(), them = !us;
    const Bitboard own = pos.pieces(us), enemy = pos.pieces(them), occ = pos.occupied();
    const bool all = type == GenType::All;

    // --- Пешки ---
    const int up = us == White ? 8 : -8;
    const int startRank = us == White ? 1 : 6;
    const int promoRank = us == White ? 6 : 1; // ранг пешки перед превращением
    Bitboard pawns = pos.pieces(us, Pawn);
    while (pawns) {
        const Square from = popLsb(pawns);
        const bool promo = rankOf(from) == promoRank;

        Bitboard caps = pawnAttacks(us, from) & enemy;
        while (caps) {
            const Square to = popLsb(caps);
            if (promo)
                addPromotions(out, from, to, type);
            else
                out.push(Move(from, to));
        }
        if (pos.epSquare() != kNoSquare && (pawnAttacks(us, from) & bit(pos.epSquare())))
            out.push(Move(from, pos.epSquare()));

        const Square one = from + up;
        if (!(occ & bit(one))) {
            if (promo) {
                addPromotions(out, from, one, type);
            } else if (all) {
                out.push(Move(from, one));
                if (rankOf(from) == startRank && !(occ & bit(one + up)))
                    out.push(Move(from, one + up));
            }
        }
    }

    // --- Фигуры ---
    const Bitboard targets = all ? ~own : enemy;
    for (PieceType pt : {Knight, Bishop, Rook, Queen, King}) {
        Bitboard b = pos.pieces(us, pt);
        while (b) {
            const Square from = popLsb(b);
            Bitboard att = attacksOf(pt, from, occ) & targets;
            while (att)
                out.push(Move(from, popLsb(att)));
        }
    }

    // --- Рокировка ---
    if (all && pos.castlingRights() != NoCastling && !pos.inCheck()) {
        const Square base = us == White ? SqA1 : SqA8;
        const Square e = base + 4;
        const int ooBit = us == White ? WhiteOO : BlackOO;
        const int oooBit = us == White ? WhiteOOO : BlackOOO;
        const Piece king = makePiece(us, King), rook = makePiece(us, Rook);

        if (pos.pieceOn(e) == king) {
            if ((pos.castlingRights() & ooBit) && pos.pieceOn(base + 7) == rook
                && !(occ & (bit(e + 1) | bit(e + 2)))
                && !pos.isAttacked(e + 1, them) && !pos.isAttacked(e + 2, them))
                out.push(Move(e, e + 2));
            if ((pos.castlingRights() & oooBit) && pos.pieceOn(base) == rook
                && !(occ & (bit(e - 1) | bit(e - 2) | bit(e - 3)))
                && !pos.isAttacked(e - 1, them) && !pos.isAttacked(e - 2, them))
                out.push(Move(e, e - 2));
        }
    }
}

MoveList generateLegalMoves(const Position &pos, GenType type)
{
    MoveList pseudo;
    generatePseudoLegal(pos, pseudo, type);
    MoveList legal;
    for (const Move m : pseudo)
        if (pos.isLegal(m))
            legal.push(m);
    return legal;
}

bool isLegalMove(const Position &pos, Move m)
{
    if (m.isNull())
        return false;
    return generateLegalMoves(pos).contains(m);
}

bool isInCheck(const Position &pos) { return pos.inCheck(); }

bool isCheckmate(const Position &pos)
{
    return pos.inCheck() && generateLegalMoves(pos).empty();
}

bool isStalemate(const Position &pos)
{
    return !pos.inCheck() && generateLegalMoves(pos).empty();
}

std::uint64_t perft(Position &pos, int depth)
{
    if (depth <= 0)
        return 1;
    const MoveList moves = generateLegalMoves(pos);
    if (depth == 1)
        return std::uint64_t(moves.size());
    std::uint64_t nodes = 0;
    for (const Move m : moves) {
        pos.makeMove(m);
        nodes += perft(pos, depth - 1);
        pos.unmakeMove();
    }
    return nodes;
}

std::vector<std::pair<Move, std::uint64_t>> perftDivide(Position &pos, int depth)
{
    std::vector<std::pair<Move, std::uint64_t>> result;
    const MoveList moves = generateLegalMoves(pos);
    for (const Move m : moves) {
        pos.makeMove(m);
        result.emplace_back(m, perft(pos, depth - 1));
        pos.unmakeMove();
    }
    return result;
}

} // namespace chess
