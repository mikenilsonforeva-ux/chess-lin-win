// Perft-тесты генератора ходов на классических позициях (Chess Programming Wiki).
#include <catch2/catch_test_macros.hpp>

#include "core/MoveGen.h"
#include "core/Position.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace chess;

namespace {

struct PerftCase
{
    const char *name;
    const char *fen;
    std::vector<std::uint64_t> expected; ///< expected[d-1] = perft(d)
};

void check(const PerftCase &c)
{
    Position pos;
    std::string err;
    REQUIRE(pos.setFen(c.fen, &err));
    for (size_t d = 0; d < c.expected.size(); ++d) {
        INFO(c.name << " depth " << (d + 1));
        CHECK(perft(pos, int(d + 1)) == c.expected[d]);
    }
    // После perft позиция и ключ должны вернуться в исходное состояние.
    CHECK(pos.fen() == Position(pos).fen());
    CHECK(pos.key() == pos.computeKey());
    CHECK(pos.history().empty());
}

} // namespace

TEST_CASE("perft: start position, depth 1..5", "[perft]")
{
    check({"startpos", Position::kStartFen, {20, 400, 8902, 197281, 4865609}});
}

TEST_CASE("perft: Kiwipete, depth 1..4", "[perft]")
{
    check({"kiwipete",
           "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
           {48, 2039, 97862, 4085603}});
}

TEST_CASE("perft: CPW position 3, depth 1..5", "[perft]")
{
    check({"position3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", {14, 191, 2812, 43238, 674624}});
}

TEST_CASE("perft: CPW position 4 and its mirror, depth 1..4", "[perft]")
{
    check({"position4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
           {6, 264, 9467, 422333}});
    check({"position4-mirrored", "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1",
           {6, 264, 9467, 422333}});
}

TEST_CASE("perft: CPW position 5, depth 1..4", "[perft]")
{
    check({"position5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
           {44, 1486, 62379, 2103487}});
}

TEST_CASE("perft: CPW position 6, depth 1..4", "[perft]")
{
    check({"position6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
           {46, 2079, 89890, 3894594}});
}

TEST_CASE("perftDivide sums to perft", "[perft]")
{
    Position pos;
    std::uint64_t sum = 0;
    const auto div = perftDivide(pos, 3);
    CHECK(div.size() == 20);
    for (const auto &p : div)
        sum += p.second;
    CHECK(sum == 8902);
}

TEST_CASE("Captures generation is a subset of all moves", "[movegen]")
{
    Position pos;
    REQUIRE(pos.setFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"));
    const MoveList all = generateLegalMoves(pos);
    const MoveList caps = generateLegalMoves(pos, GenType::Captures);
    CHECK(caps.size() > 0);
    CHECK(caps.size() < all.size());
    for (const Move m : caps)
        CHECK(all.contains(m));
    // Каждое взятие из полного списка присутствует в списке взятий.
    for (const Move m : all)
        if (pos.pieceOn(m.to()) != NoPiece)
            CHECK(caps.contains(m));
}
