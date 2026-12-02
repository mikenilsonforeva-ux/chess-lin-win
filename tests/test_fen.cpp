// FEN, Zobrist-ключи, make/unmake, null-move, правила ничьей по материалу.
#include <catch2/catch_test_macros.hpp>

#include "core/MoveGen.h"
#include "core/Notation.h"
#include "core/Position.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace chess;

namespace {

Position fromFen(const std::string &fen)
{
    Position p;
    std::string err;
    INFO(fen << " -> " << err);
    REQUIRE(p.setFen(fen, &err));
    return p;
}

} // namespace

TEST_CASE("FEN: roundtrip", "[fen]")
{
    const std::vector<std::string> fens = {
        Position::kStartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2",
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1",
        "4k3/8/8/8/8/8/8/4K3 b - - 37 120",
    };
    for (const auto &f : fens)
        CHECK(fromFen(f).fen() == f);
}

TEST_CASE("FEN: optional counters and tolerance", "[fen]")
{
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w - -").fen() == "4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    // Права рокировки без короля/ладьи на месте отбрасываются.
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w KQkq - 0 1").fen() == "4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    // Несогласованный en passant (нет пешки, давшей ход) отбрасывается.
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w - e6 0 1").epSquare() == kNoSquare);
}

TEST_CASE("FEN: invalid input is rejected and the position is untouched", "[fen]")
{
    Position p;
    const std::string before = p.fen();
    const std::vector<std::string> bad = {
        "",
        "not a fen",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP w KQkq - 0 1",                     // 7 рангов
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNRR w KQkq - 0 1",           // длинный ранг
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBN w KQkq - 0 1",             // короткий ранг
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNX w KQkq - 0 1",            // неверная фигура
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1",            // сторона
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkqZ - 0 1",           // рокировка
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq e3 0 1",           // ep не на том ранге
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - x 1",            // счётчик
        "4k3/8/8/8/8/8/8/8 w - - 0 1",                                         // нет белого короля
        "4k2k/8/8/8/8/8/8/4K3 w - - 0 1",                                      // два чёрных короля
        "P3k3/8/8/8/8/8/8/4K3 w - - 0 1",                                      // пешка на 8-м ранге
        "4k3/8/8/8/8/8/8/4K2P w - - 0 1",                                      // пешка на 1-м ранге
        "4k3/8/8/8/8/8/4R3/4K3 w - - 0 1",                                     // чёрный под шахом, ход белых
    };
    for (const auto &f : bad) {
        std::string err;
        INFO("FEN: '" << f << "'");
        CHECK_FALSE(p.setFen(f, &err));
        CHECK_FALSE(err.empty());
        CHECK(p.fen() == before);
    }
}

TEST_CASE("Zobrist: en passant enters the key only when capturable", "[zobrist]")
{
    Position a;
    a.makeMove(*moveFromUci(a, "e2e4")); // черные пешки не могут взять на e3
    CHECK(a.epSquare() == squareFromName("e3"));
    Position b = fromFen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    CHECK(a.key() == b.key());

    // Здесь взятие возможно -> ключ отличается от позиции без ep.
    Position c = fromFen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3");
    Position d = fromFen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 3");
    CHECK(c.epSquare() == squareFromName("e3"));
    CHECK(c.key() != d.key());
}

TEST_CASE("make/unmake: random games keep key and FEN consistent", "[position]")
{
    std::uint64_t rng = 0x1234567ULL;
    auto next = [&rng]() {
        rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
        return std::uint32_t(rng >> 33);
    };

    int castles = 0, eps = 0, promos = 0;
    for (int game = 0; game < 150; ++game) {
        Position pos;
        std::vector<std::string> fens{pos.fen()};
        std::vector<std::uint64_t> keys{pos.key()};
        for (int ply = 0; ply < 200; ++ply) {
            const MoveList moves = generateLegalMoves(pos);
            if (moves.empty())
                break;
            const Move m = moves[int(next() % std::uint32_t(moves.size()))];
            const Piece pc = pos.pieceOn(m.from());
            castles += typeOf(pc) == King && std::abs(m.to() - m.from()) == 2;
            eps += typeOf(pc) == Pawn && m.to() == pos.epSquare() && fileOf(m.from()) != fileOf(m.to());
            promos += m.promotion() != NoPieceType;

            pos.makeMove(m);
            REQUIRE(pos.key() == pos.computeKey());
            // FEN должен восстанавливаться в ту же позицию с тем же ключом.
            Position re;
            REQUIRE(re.setFen(pos.fen()));
            REQUIRE(re.key() == pos.key());
            fens.push_back(pos.fen());
            keys.push_back(pos.key());
        }
        // Откат до начала с проверкой каждого шага.
        while (!pos.history().empty()) {
            pos.unmakeMove();
            fens.pop_back();
            keys.pop_back();
            REQUIRE(pos.fen() == fens.back());
            REQUIRE(pos.key() == keys.back());
        }
    }
    // Тест имеет смысл, только если встретились особые ходы.
    CHECK(castles > 0);
    CHECK(eps > 0);
    CHECK(promos > 0);
}

TEST_CASE("null move restores the position", "[position]")
{
    Position pos = fromFen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3");
    const std::string fen = pos.fen();
    const auto key = pos.key();
    pos.makeNullMove();
    CHECK(pos.sideToMove() == White);
    CHECK(pos.epSquare() == kNoSquare);
    CHECK(pos.key() == pos.computeKey());
    pos.unmakeNullMove();
    CHECK(pos.fen() == fen);
    CHECK(pos.key() == key);
}

TEST_CASE("repetitionCount counts earlier identical positions", "[position]")
{
    Position pos;
    for (int i = 0; i < 2; ++i)
        for (const char *u : {"g1f3", "g8f6", "f3g1", "f6g8"})
            pos.makeMove(*moveFromUci(pos, u));
    CHECK(pos.repetitionCount() == 3);
    pos.makeMove(*moveFromUci(pos, "g1f3")); // позиция после 1.Nf3 уже была на плиях 1 и 5
    CHECK(pos.repetitionCount() == 3);
    pos.makeMove(*moveFromUci(pos, "b8c6")); // новая позиция
    CHECK(pos.repetitionCount() == 1);
}

TEST_CASE("insufficient material", "[position]")
{
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1").hasInsufficientMaterial());             // K v K
    CHECK(fromFen("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1").hasInsufficientMaterial());           // KB v K
    CHECK(fromFen("4k3/8/8/8/8/8/8/1N2K3 w - - 0 1").hasInsufficientMaterial());           // KN v K
    CHECK(fromFen("4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1").hasInsufficientMaterial());          // KB v KB, одинаковый цвет
    CHECK_FALSE(fromFen("2b1k3/8/8/8/8/8/8/2B1K3 w - - 0 1").hasInsufficientMaterial());   // KB v KB, разный цвет
    CHECK_FALSE(fromFen("4k3/8/8/8/8/8/8/1NN1K3 w - - 0 1").hasInsufficientMaterial());    // KNN v K
    CHECK_FALSE(fromFen("4k3/8/8/8/8/8/8/1N2K2R w - - 0 1").hasInsufficientMaterial());    // есть ладья
    CHECK_FALSE(fromFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1").hasInsufficientMaterial());     // есть пешка
    CHECK_FALSE(fromFen("4kn2/8/8/8/8/8/8/2B1K3 w - - 0 1").hasInsufficientMaterial());    // KB v KN
}

TEST_CASE("check detection and legality filter", "[position]")
{
    // Ладья a1 даёт шах по первой горизонтали: рокировка из-под шаха запрещена.
    Position pos = fromFen("4k3/8/8/8/8/8/8/r3K2R w K - 0 1");
    CHECK(pos.inCheck());
    const MoveList moves = generateLegalMoves(pos);
    CHECK_FALSE(moves.contains(Move(SqE1, SqG1))); // рокировка из-под шаха запрещена
    CHECK_FALSE(isCheckmate(pos));
}

TEST_CASE("en passant that exposes the king is illegal", "[position]")
{
    // Классический случай: оба пешки на 5-й горизонтали между королём и ладьёй.
    Position pos = fromFen("8/8/8/KPp4r/8/8/8/4k3 w - c6 0 1");
    CHECK_FALSE(isLegalMove(pos, Move(squareFromName("b5"), squareFromName("c6"))));
    CHECK(isLegalMove(pos, Move(squareFromName("b5"), squareFromName("b6"))));
}
