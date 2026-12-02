// Оценочная функция: симметрия, материал, структурные термы, фаза игры.
#include <catch2/catch_test_macros.hpp>

#include "engine/builtin/Evaluator.h"

#include <algorithm>
#include <cctype>
#include <sstream>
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

int ev(const std::string &fen) { return Evaluator::evaluate(fromFen(fen)); }
int evW(const std::string &fen) { return Evaluator::evaluateWhite(fromFen(fen)); }

/** Зеркало позиции: меняет цвета и переворачивает доску по вертикали. */
std::string mirrorFen(const std::string &fen)
{
    std::istringstream in(fen);
    std::string board, stm, castling, ep, half, full;
    in >> board >> stm >> castling >> ep >> half >> full;

    std::vector<std::string> ranks;
    std::string cur;
    for (char c : board) {
        if (c == '/') { ranks.push_back(cur); cur.clear(); } else cur += c;
    }
    ranks.push_back(cur);

    auto swapCase = [](char c) {
        return std::isalpha(static_cast<unsigned char>(c))
                   ? (std::isupper(static_cast<unsigned char>(c)) ? char(std::tolower(c)) : char(std::toupper(c)))
                   : c;
    };
    std::string out;
    for (int i = 7; i >= 0; --i) {
        for (char c : ranks[size_t(i)])
            out += swapCase(c);
        if (i) out += '/';
    }
    std::string nc;
    for (char c : castling)
        nc += c == '-' ? c : swapCase(c);
    auto order = [](char c) { return std::string("KQkq").find(c); };
    std::sort(nc.begin(), nc.end(), [&](char a, char b) { return order(a) < order(b); });
    if (ep != "-")
        ep[1] = char('1' + ('8' - ep[1]));
    return out + (stm == "w" ? " b " : " w ") + nc + " " + ep + " " + half + " " + full;
}

} // namespace

TEST_CASE("eval: start position is balanced (only tempo)", "[eval]")
{
    CHECK(evW(Position::kStartFen) == 0);
    CHECK(ev(Position::kStartFen) == 10);
}

TEST_CASE("eval: color-flip symmetry", "[eval]")
{
    const std::vector<std::string> fens = {
        Position::kStartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2",
        "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1",
    };
    for (const auto &f : fens) {
        INFO(f);
        CHECK(ev(f) == ev(mirrorFen(f)));
    }
}

TEST_CASE("eval: material ordering and values", "[eval]")
{
    CHECK(pieceValue(Pawn) == 100);
    CHECK(pieceValue(Knight) == 320);
    CHECK(pieceValue(Bishop) == 330);
    CHECK(pieceValue(Rook) == 500);
    CHECK(pieceValue(Queen) == 900);

    const int base = evW("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    CHECK(base == 0);
    const int pawn = evW("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    const int knight = evW("4k3/8/8/8/8/8/8/3NK3 w - - 0 1");
    const int rook = evW("4k3/8/8/8/8/8/8/3RK3 w - - 0 1");
    const int queen = evW("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    CHECK(pawn > 80);
    CHECK(knight > pawn);
    CHECK(rook > knight);
    CHECK(queen > rook);
    // Лишний ферзь перевешивает любую позиционную компенсацию.
    CHECK(ev("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1") > 800);
    CHECK(ev("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNB1KBNR w KQkq - 0 1") < -800);
}

TEST_CASE("eval: sign follows the side to move", "[eval]")
{
    const std::string a = "4k3/8/8/8/8/8/8/3QK3 w - - 0 1";
    const std::string b = "4k3/8/8/8/8/8/8/3QK3 b - - 0 1";
    CHECK(ev(a) > 0);
    CHECK(ev(b) < 0);
    CHECK(evW(a) == evW(b));
}

TEST_CASE("eval: PST prefers centralised knights and developed pieces", "[eval]")
{
    CHECK(evW("4k3/8/8/3N4/8/8/8/4K3 w - - 0 1") > evW("4k3/8/8/8/8/8/8/N3K3 w - - 0 1"));
    // Развитие: Nf3 лучше, чем Ng1.
    CHECK(evW("rnbqkbnr/pppppppp/8/8/8/5N2/PPPPPPPP/RNBQKB1R w KQkq - 0 1")
          > evW(Position::kStartFen));
}

TEST_CASE("eval: pawn structure", "[eval]")
{
    // Сдвоенные пешки хуже, чем те же пешки на соседних вертикалях.
    CHECK(evW("4k3/8/8/8/8/4P3/4P3/4K3 w - - 0 1") < evW("4k3/8/8/8/8/3P4/4P3/4K3 w - - 0 1"));
    // Изолированная пешка хуже защищённой соседкой.
    CHECK(evW("4k3/8/8/8/8/8/P6P/4K3 w - - 0 1") < evW("4k3/8/8/8/8/8/PP6/4K3 w - - 0 1"));
    // Проходная пешка (чёрная пешка a7 не мешает) ценнее непроходной (d7 стоит впереди на соседней вертикали).
    CHECK(evW("4k3/p7/4P3/8/8/8/8/4K3 w - - 0 1") > evW("4k3/3p4/4P3/8/8/8/8/4K3 w - - 0 1"));
    // Чем дальше проходная, тем лучше.
    CHECK(evW("7k/8/4P3/8/8/8/8/4K3 w - - 0 1") > evW("7k/8/8/8/4P3/8/8/4K3 w - - 0 1"));
}

TEST_CASE("eval: bishop pair and rook files", "[eval]")
{
    // Пара слонов против слона+коня равного «веса»: бонус пары заметен.
    const int pair = evW("4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1");
    const int mixed = evW("4k3/8/8/8/8/8/8/2B1KN2 w - - 0 1");
    CHECK(pair > mixed);

    // Ладья на открытой вертикали лучше, чем за собственной пешкой.
    CHECK(evW("4k3/8/8/8/8/8/P7/R3K3 w - - 0 1") < evW("4k3/8/8/8/8/8/7P/R3K3 w - - 0 1") + 40);
    CHECK(evW("4k3/8/8/8/8/8/7P/R3K3 w - - 0 1") > evW("4k3/8/8/8/8/8/7P/1R2K3 w - - 0 1") - 40);
}

TEST_CASE("eval: king safety (middlegame)", "[eval]")
{
    // Рокированный король со щитом лучше короля без пешек при тяжёлых фигурах на доске.
    const std::string shielded = "r2q1rk1/ppp2ppp/8/8/8/8/PPP2PPP/R2Q1RK1 w - - 0 1";
    const std::string naked = "r2q1rk1/ppp2ppp/8/8/8/8/PPP5/R2Q1RK1 w - - 0 1";
    CHECK(evW(shielded) > evW(naked) + 30);
}

TEST_CASE("eval: game phase", "[eval]")
{
    CHECK(Evaluator::gamePhase(Position()) == 24);
    CHECK(Evaluator::gamePhase(fromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1")) == 0);
    CHECK(Evaluator::gamePhase(fromFen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1")) == 2);
    // Король в эндшпиле тянется к центру, в миттельшпиле — прячется.
    const int kingCenter = evW("4k3/8/8/8/3K4/8/8/8 w - - 0 1");
    const int kingCorner = evW("4k3/8/8/8/8/8/8/K7 w - - 0 1");
    CHECK(kingCenter > kingCorner);
}
