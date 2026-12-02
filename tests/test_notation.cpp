// SAN / UCI: генерация, разбор, roundtrip на всех легальных ходах.
#include <catch2/catch_test_macros.hpp>

#include "core/MoveGen.h"
#include "core/Notation.h"
#include "core/Position.h"

#include <string>
#include <vector>

using namespace chess;

namespace {

Position fromFen(const std::string &fen)
{
    Position p;
    REQUIRE(p.setFen(fen));
    return p;
}

/** Проигрывает партию из SAN-строк, проверяя, что каждый ход разбирается и пишется так же. */
void playSan(Position &pos, const std::vector<std::string> &sans)
{
    for (const auto &s : sans) {
        INFO("move " << s << " in " << pos.fen());
        const auto m = moveFromSan(pos, s);
        REQUIRE(m.has_value());
        CHECK(moveToSan(pos, *m) == s);
        pos.makeMove(*m);
    }
}

} // namespace

TEST_CASE("SAN: Ruy Lopez opening roundtrip", "[san]")
{
    Position pos;
    playSan(pos, {"e4", "e5", "Nf3", "Nc6", "Bb5", "a6", "Ba4", "Nf6", "O-O", "Be7", "Re1", "b5", "Bb3",
                  "d6", "c3", "O-O", "h3", "Nb8", "d4", "Nbd7"});
}

TEST_CASE("SAN: captures, en passant, promotion, castling long", "[san]")
{
    Position pos;
    playSan(pos, {"e4", "d5", "exd5", "Qxd5", "Nc3", "Qa5", "d4", "c6", "Bd2", "e6", "Qf3", "Nf6", "O-O-O"});

    pos = fromFen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3");
    CHECK(moveToSan(pos, *moveFromSan(pos, "dxe3")) == "dxe3");

    pos = fromFen("6k1/4P3/8/8/8/8/8/4K3 w - - 0 1");
    CHECK(moveToSan(pos, Move(squareFromName("e7"), squareFromName("e8"), Queen)) == "e8=Q+");
    CHECK(moveToSan(pos, Move(squareFromName("e7"), squareFromName("e8"), Knight)) == "e8=N");
}

TEST_CASE("SAN: disambiguation", "[san]")
{
    Position pos = fromFen("rnbqkbnr/pppppppp/8/8/8/5N2/PPP1PPPP/RNBQKB1R w KQkq - 0 1");
    CHECK(moveToSan(pos, Move(squareFromName("b1"), squareFromName("d2"))) == "Nbd2");
    CHECK(moveToSan(pos, Move(squareFromName("f3"), squareFromName("d2"))) == "Nfd2");

    pos = fromFen("4k3/8/8/8/8/R7/8/R3K3 w Q - 0 1"); // оба ладьи на a-вертикали
    CHECK(moveToSan(pos, Move(squareFromName("a1"), squareFromName("a2"))) == "R1a2");
    CHECK(moveToSan(pos, Move(squareFromName("a3"), squareFromName("a2"))) == "R3a2");

    pos = fromFen("6k1/8/8/8/Q6Q/8/8/Q3K3 w - - 0 1"); // три ферзя на d4
    CHECK(moveToSan(pos, Move(squareFromName("a4"), squareFromName("d4"))) == "Qa4d4");
    CHECK(moveToSan(pos, Move(squareFromName("h4"), squareFromName("d4"))) == "Qhd4");
    CHECK(moveToSan(pos, Move(squareFromName("a1"), squareFromName("d4"))) == "Q1d4");
    for (const char *s : {"Qa4d4", "Qhd4", "Q1d4"})
        CHECK(moveFromSan(pos, s).has_value());
}

TEST_CASE("SAN: check and mate suffixes", "[san]")
{
    Position pos;
    playSan(pos, {"f3", "e5", "g4", "Qh4#"});

    pos = fromFen("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");
    CHECK(moveToSan(pos, *moveFromSan(pos, "Ra8")) == "Ra8#");
}

TEST_CASE("SAN: tolerant parsing", "[san]")
{
    Position pos = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    const Move oo(SqE1, SqG1), ooo(SqE1, SqC1);
    CHECK(*moveFromSan(pos, "O-O") == oo);
    CHECK(*moveFromSan(pos, "0-0") == oo);
    CHECK(*moveFromSan(pos, "O-O+") == oo);
    CHECK(*moveFromSan(pos, "O-O-O") == ooo);
    CHECK(*moveFromSan(pos, "0-0-0") == ooo);

    pos = fromFen("6k1/4P3/8/8/8/8/8/4K3 w - - 0 1");
    const Move q(squareFromName("e7"), squareFromName("e8"), Queen);
    for (const char *s : {"e8=Q+", "e8=Q", "e8Q", "e8=q", "e8q", "e7e8q", "e8=Q+!!"})
        CHECK(moveFromSan(pos, s) == std::optional<Move>(q));

    Position start;
    CHECK(moveFromSan(start, "e4!?").has_value());
    CHECK(moveFromSan(start, "Nf3?!").has_value());
}

TEST_CASE("SAN: invalid input", "[san]")
{
    Position pos;
    for (const char *s : {"", "e5", "Qh5", "Nf6", "O-O", "xyz", "e9", "Kxe2", "e2e5"})
        CHECK_FALSE(moveFromSan(pos, s).has_value());
}

TEST_CASE("SAN and UCI roundtrip for every legal move", "[san][uci]")
{
    const std::vector<std::string> fens = {
        Position::kStartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "6k1/8/8/8/Q6Q/8/8/Q3K3 w - - 0 1",
        "rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3",
    };
    for (const auto &f : fens) {
        Position pos = fromFen(f);
        const MoveList moves = generateLegalMoves(pos);
        REQUIRE(moves.size() > 0);
        for (const Move m : moves) {
            INFO(f << " move " << moveToUci(m));
            const std::string san = moveToSan(pos, m);
            const auto back = moveFromSan(pos, san);
            REQUIRE(back.has_value());
            CHECK(*back == m);

            const auto u = moveFromUci(pos, moveToUci(m));
            REQUIRE(u.has_value());
            CHECK(*u == m);
        }
    }
}

TEST_CASE("UCI: names and rejects", "[uci]")
{
    Position pos;
    CHECK(moveToUci(Move(SqE1, SqG1)) == "e1g1");
    CHECK(moveToUci(Move(squareFromName("e7"), squareFromName("e8"), Queen)) == "e7e8q");
    CHECK(moveToUci(Move()) == "0000");
    CHECK(squareName(28) == "e4");
    CHECK(squareFromName("h8") == SqH8);
    CHECK(squareFromName("i1") == kNoSquare);
    CHECK_FALSE(moveFromUci(pos, "e2e5").has_value());
    CHECK_FALSE(moveFromUci(pos, "e2e4x").has_value());
    CHECK_FALSE(moveFromUci(pos, "e2").has_value());
    CHECK(moveFromUci(pos, "e2e4").has_value());
}
