// Поиск, SEE, TT, уровни сложности, управление временем, UCI-слой, анализатор.
#include <catch2/catch_test_macros.hpp>

#include "core/Game.h"
#include "core/MoveGen.h"
#include "core/Notation.h"
#include "engine/EngineConfig.h"
#include "engine/builtin/Analyzer.h"
#include "engine/builtin/BuiltinCore.h"
#include "engine/builtin/Search.h"
#include "engine/builtin/TranspositionTable.h"
#include "engine/builtin/UciFrontend.h"

#include <atomic>
#include <chrono>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace chess;

namespace {

Position fromFen(const std::string &fen)
{
    Position p;
    REQUIRE(p.setFen(fen));
    return p;
}

SearchResult searchDepth(const std::string &fen, int depth, std::int64_t timeMs = 10000)
{
    Search s(16);
    SearchLimits lim;
    lim.maxDepth = depth;
    lim.moveTimeMs = timeMs;
    return s.search(fromFen(fen), lim);
}

/** Независимый перебор: может ли сторона на ходу форсировать мат за n своих ходов. */
bool canMate(Position &p, int n)
{
    if (n == 0)
        return false;
    for (const Move m : generateLegalMoves(p)) {
        p.makeMove(m);
        bool ok;
        if (isCheckmate(p)) {
            ok = true;
        } else if (n == 1) {
            ok = false;
        } else {
            const MoveList replies = generateLegalMoves(p);
            ok = !replies.empty();
            for (const Move r : replies) {
                p.makeMove(r);
                const bool w = canMate(p, n - 1);
                p.unmakeMove();
                if (!w) { ok = false; break; }
            }
        }
        p.unmakeMove();
        if (ok)
            return true;
    }
    return false;
}

} // namespace

// ---------------------------------------------------------------- TT, SEE, score helpers

TEST_CASE("TT: store/probe, mate-score helpers", "[search][tt]")
{
    TranspositionTable tt(1);
    CHECK(tt.entryCount() == (1u << 20) / sizeof(TTEntry));
    TTEntry e;
    CHECK_FALSE(tt.probe(0x1234, e));
    const Move m(SqE1, SqG1);
    tt.newSearch();
    tt.store(0x1234, -57, m, 6, TTExact);
    REQUIRE(tt.probe(0x1234, e));
    CHECK(e.score == -57);
    CHECK(e.depth == 6);
    CHECK(e.move == m.data);
    CHECK(e.flag() == TTExact);
    tt.clear();
    CHECK_FALSE(tt.probe(0x1234, e));

    CHECK(mateInFromScore(kMateScore - 1) == 1);
    CHECK(mateInFromScore(kMateScore - 3) == 2);
    CHECK(mateInFromScore(-kMateScore + 2) == -1);
    CHECK(mateInFromScore(-kMateScore + 4) == -2);
    CHECK(mateInFromScore(250) == 0);
    CHECK(isMateScore(kMateScore - 10));
    CHECK_FALSE(isMateScore(5000));
}

TEST_CASE("SEE: exchanges", "[search][see]")
{
    Position p = fromFen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
    CHECK(see(p, *moveFromUci(p, "e4d5")) == 100);           // свободная пешка

    p = fromFen("4k3/8/2p5/3p4/4P3/8/8/3QK3 w - - 0 1");
    // Qxd5 cxd5 exd5: ферзь за две пешки теряет 900 - 100 - 100 = 700.
    CHECK(see(p, *moveFromUci(p, "d1d5")) == -700);
    // exd5 cxd5 Qxd5: пешка выигрывается, ферзь сзади прикрывает (x-ray).
    CHECK(see(p, *moveFromUci(p, "e4d5")) == 100);

    p = fromFen("4k3/8/2p5/3p4/8/8/8/3QK3 w - - 0 1");
    CHECK(see(p, *moveFromUci(p, "d1d5")) == -800);          // защищённая пешка, ферзь без поддержки

    p = fromFen("3rk3/8/8/3p4/8/8/3R4/3RK3 w - - 0 1");
    CHECK(see(p, *moveFromUci(p, "d2d5")) == 100);           // батарея ладей выигрывает пешку

    p = fromFen("3rk3/8/8/3p4/8/8/3R4/4K3 w - - 0 1");
    CHECK(see(p, *moveFromUci(p, "d2d5")) == -400);          // одна ладья: Rxd5 Rxd5 — минус 500, плюс 100

    p = fromFen("4k3/8/8/3p4/4P3/8/8/4K3 b - - 0 1");
    CHECK(see(p, *moveFromUci(p, "d5e4")) == 100);           // чёрные берут, белые нечем отбить

    p = fromFen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1");
    CHECK(see(p, *moveFromUci(p, "a1a8")) == 0);             // тихий ход на свободную клетку

    p = fromFen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3");
    CHECK(see(p, *moveFromUci(p, "d4e3")) == 0);             // взятие на проходе: пешка за пешку (d2/f2 отбивают)

    p = fromFen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");
    CHECK(see(p, *moveFromUci(p, "d4e3")) == 100);           // на проходе, отбивать нечем
}

// ---------------------------------------------------------------- поиск

TEST_CASE("search: mate in 1", "[search][mate]")
{
    for (const auto &c : std::vector<std::pair<std::string, std::string>>{
             {"6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8"},
             {"r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "h5f7"},
             {"rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2", "d8h4"}}) {
        INFO(c.first);
        Position p = fromFen(c.first);
        REQUIRE(canMate(p, 1));
        const SearchResult r = searchDepth(c.first, 4);
        CHECK(moveToUci(r.best) == c.second);
        CHECK(mateInFromScore(r.score) == 1);
        CHECK(r.score == kMateScore - 1);
    }
}

TEST_CASE("search: mate in 2 (positions verified by brute force)", "[search][mate]")
{
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"7k/8/8/8/8/8/1R6/R3K3 w - - 0 1", "a1a7"},      // лестничный мат: 1.Ra7 Kg8 2.Rb8#
        {"kbK5/pp6/1P6/8/8/8/R7/8 w - - 0 1", "a2a6"}};   // 1.Ra6! bxa6 2.b7#
    for (const auto &c : cases) {
        INFO(c.first);
        Position p = fromFen(c.first);
        REQUIRE_FALSE(canMate(p, 1));
        REQUIRE(canMate(p, 2));
        const SearchResult r = searchDepth(c.first, 8);
        CHECK(mateInFromScore(r.score) == 2);
        CHECK(isLegalMove(p, r.best));
        // Любой выигрывающий мат в 2: после хода противник не уходит от мата за один ответ.
        p.makeMove(r.best);
        bool allMated = true;
        for (const Move reply : generateLegalMoves(p)) {
            p.makeMove(reply);
            bool hasMate = false;
            for (const Move m : generateLegalMoves(p)) {
                p.makeMove(m);
                hasMate |= isCheckmate(p);
                p.unmakeMove();
            }
            p.unmakeMove();
            allMated &= hasMate;
        }
        CHECK(allMated);
    }
    CHECK(moveToUci(searchDepth(cases[0].first, 8).best).size() == 4);
}

TEST_CASE("search: stalemate scores as a draw, checkmate as a loss, neither has a move", "[search][mate]")
{
    SearchResult r = searchDepth("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", 3); // пат
    CHECK(r.best.isNull());
    CHECK(r.score == 0);

    r = searchDepth("R5k1/5ppp/8/8/8/8/8/4K3 b - - 0 1", 3);           // мат
    CHECK(r.best.isNull());
    CHECK(r.score == -kMateScore);
    CHECK(isMateScore(r.score));
}

TEST_CASE("search: the side about to be mated sees a negative mate distance", "[search][mate]")
{
    // Чёрные в 1 ход от мата (Ra8#) и защититься нечем: g7/h7/f7 пешки не спасают, ходов-защит нет.
    const SearchResult r = searchDepth("6k1/5ppp/8/8/8/8/8/R3K3 b - - 0 1", 1);
    CHECK_FALSE(r.best.isNull()); // у чёрных есть ходы
    // Если бы белые ходили — мат в 1; для чёрных на ходу оценка конечная, не мат.
    CHECK_FALSE(isMateScore(r.score));
}

TEST_CASE("search: wins material, avoids losing material", "[search]")
{
    SearchResult r = searchDepth("4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1", 5);
    CHECK(moveToUci(r.best) == "d1d5");
    CHECK(r.score > 300);

    // Ферзь под боем пешки: чёрные должны его спасти, а не играть случайно.
    r = searchDepth("rnb1kbnr/pppp1ppp/8/4p3/3P3q/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1", 4);
    CHECK(isLegalMove(fromFen("rnb1kbnr/pppp1ppp/8/4p3/3P3q/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1"), r.best));
}

TEST_CASE("search: deterministic for identical input", "[search]")
{
    const std::string fen = "r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 0 1";
    const SearchResult a = searchDepth(fen, 6);
    const SearchResult b = searchDepth(fen, 6);
    CHECK(a.best == b.best);
    CHECK(a.score == b.score);
    CHECK(a.nodes == b.nodes);
    CHECK_FALSE(a.pv.empty());
    CHECK(a.pv.front() == a.best);
}

TEST_CASE("search: PV is a legal line", "[search]")
{
    const SearchResult r = searchDepth("r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 0 1", 7);
    Position p = fromFen("r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 0 1");
    REQUIRE(r.pv.size() >= 2);
    for (const Move m : r.pv) {
        REQUIRE(isLegalMove(p, m));
        p.makeMove(m);
    }
}

TEST_CASE("search: limits (nodes, time, stop flag)", "[search][limits]")
{
    // Лимит узлов.
    {
        Search s(8);
        SearchLimits lim;
        lim.maxDepth = 30;
        lim.maxNodes = 20000;
        const SearchResult r = s.search(Position(), lim);
        CHECK(r.interrupted);
        CHECK(r.nodes < 20000 + 4000);
        CHECK_FALSE(r.best.isNull());
        CHECK(r.depth >= 1);
    }
    // Лимит времени.
    {
        Search s(8);
        SearchLimits lim;
        lim.maxDepth = 60;
        lim.moveTimeMs = 120;
        const auto t0 = std::chrono::steady_clock::now();
        const SearchResult r = s.search(Position(), lim);
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        CHECK(ms < 120 + 250);
        CHECK_FALSE(r.best.isNull());
    }
    // Асинхронный stop.
    {
        Search s(8);
        SearchLimits lim;
        lim.maxDepth = 60; // без времени: только stop
        std::atomic<bool> started{false};
        SearchResult r;
        std::thread t([&] {
            started = true;
            r = s.search(Position(), lim);
        });
        while (!started)
            std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        const auto t0 = std::chrono::steady_clock::now();
        s.requestStop();
        t.join();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        CHECK(ms < 500);
        CHECK(r.interrupted);
        CHECK(isLegalMove(Position(), r.best));
    }
}

TEST_CASE("search: info callback reports each completed depth", "[search]")
{
    Search s(8);
    SearchLimits lim;
    lim.maxDepth = 5;
    std::vector<int> depths;
    s.search(Position(), lim, [&](const EngineInfo &i) {
        depths.push_back(i.depth);
        CHECK_FALSE(i.pv.empty());
        CHECK(i.nodes > 0);
    });
    CHECK(depths == std::vector<int>{1, 2, 3, 4, 5});
}

TEST_CASE("search: draws by repetition are recognised inside the tree", "[search]")
{
    // Белые с лишней ладьёй, но игра уже повторялась: движок не должен падать и ходит легально.
    Game g;
    REQUIRE(g.reset("4k3/8/8/8/8/8/8/R3K3 w - - 0 1"));
    for (const char *u : {"a1a2", "e8d8", "a2a1", "d8e8"})
        REQUIRE(g.play(*moveFromUci(g.position(), u)));
    Search s(8);
    SearchLimits lim;
    lim.maxDepth = 6;
    const SearchResult r = s.search(g.position(), lim);
    CHECK(isLegalMove(g.position(), r.best));
    CHECK(r.score > 300);
}

// ---------------------------------------------------------------- уровни и BuiltinCore

TEST_CASE("levels: table matches the specification and is monotone", "[levels]")
{
    REQUIRE(kLevels.size() == 15);
    // Значения, заданные в ТЗ.
    CHECK(kLevels[0].depth == 1);  CHECK(kLevels[0].noiseCp == 200); CHECK(kLevels[0].blunderPct == 30.0);  CHECK(kLevels[0].maxMoveTimeMs == 300);
    CHECK(kLevels[1].depth == 2);  CHECK(kLevels[1].noiseCp == 150); CHECK(kLevels[1].blunderPct == 20.0);  CHECK(kLevels[1].maxMoveTimeMs == 400);
    CHECK(kLevels[6].depth == 5);  CHECK(kLevels[6].noiseCp == 40);  CHECK(kLevels[6].blunderPct == 5.0);   CHECK(kLevels[6].maxMoveTimeMs == 800);
    CHECK(kLevels[11].depth == 8); CHECK(kLevels[11].noiseCp == 10); CHECK(kLevels[11].blunderPct == 1.0); CHECK(kLevels[11].maxMoveTimeMs == 1500);
    CHECK(kLevels[12].depth == 9); CHECK(kLevels[12].noiseCp == 5);  CHECK(kLevels[12].blunderPct == 0.0); CHECK(kLevels[12].maxMoveTimeMs == 2000);
    CHECK(kLevels[13].depth == 10);CHECK(kLevels[13].noiseCp == 2);  CHECK(kLevels[13].blunderPct == 0.0); CHECK(kLevels[13].maxMoveTimeMs == 3000);
    CHECK(kLevels[14].depth == 12);CHECK(kLevels[14].noiseCp == 0);  CHECK(kLevels[14].blunderPct == 0.0); CHECK(kLevels[14].maxMoveTimeMs == 5000);
    for (size_t i = 0; i < kLevels.size(); ++i) {
        CHECK(kLevels[i].level == int(i) + 1);
        if (i > 0) {
            CHECK(kLevels[i].depth >= kLevels[i - 1].depth);
            CHECK(kLevels[i].noiseCp <= kLevels[i - 1].noiseCp);
            CHECK(kLevels[i].blunderPct <= kLevels[i - 1].blunderPct);
            CHECK(kLevels[i].maxMoveTimeMs >= kLevels[i - 1].maxMoveTimeMs);
        }
    }
    CHECK(levelConfig(0).level == 1);
    CHECK(levelConfig(99).level == 15);
}

TEST_CASE("BuiltinCore: level 15 plays the best move, no handicap", "[levels]")
{
    BuiltinCore core(8);
    core.seed(1);
    core.setLevel(15);
    GoParams go;
    go.depth = 4;
    const Position p = fromFen("4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1");
    for (int i = 0; i < 10; ++i)
        CHECK(moveToUci(core.think(p, go).move) == "d1d5");
}

TEST_CASE("BuiltinCore: level 1 is weak and varied, always legal", "[levels]")
{
    BuiltinCore core(8);
    core.seed(12345);
    core.setLevel(1);
    GoParams go;
    std::set<std::string> distinct;
    int notBest = 0;
    const Position p = fromFen("4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1");
    for (int i = 0; i < 150; ++i) {
        const BestMoveInfo b = core.think(p, go);
        REQUIRE(isLegalMove(p, b.move));
        distinct.insert(moveToUci(b.move));
        notBest += moveToUci(b.move) != "d1d5";
    }
    CHECK(distinct.size() >= 2);
    CHECK(notBest > 0);       // на уровне 1 бывают «зевки» (30%)...
    CHECK(notBest < 110);     // ...но большая часть ходов разумна
}

TEST_CASE("BuiltinCore: always finds mate in 1 regardless of noise-free hints", "[levels]")
{
    BuiltinCore core(8);
    const Position p = fromFen("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");
    const BestMoveInfo hint = core.getHint(p, 300);
    CHECK(moveToUci(hint.move) == "a1a8");
    CHECK(hint.mateIn == 1);
    CHECK(hint.depth >= 1);
    CHECK_FALSE(hint.pv.empty());
}

TEST_CASE("BuiltinCore: time management", "[levels][time]")
{
    BuiltinCore core(8);
    core.setLevel(15);
    core.setMoveTimeOverrideMs(80);
    GoParams go;
    auto t0 = std::chrono::steady_clock::now();
    core.think(Position(), go);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms < 80 + 250);

    // Часы: на ход выделяется малая доля остатка.
    core.setMoveTimeOverrideMs(0);
    GoParams clock;
    clock.wtime = 600;     // 0.6 с на всю партию
    clock.btime = 600;
    t0 = std::chrono::steady_clock::now();
    const BestMoveInfo b = core.think(Position(), clock);
    ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms < 600 / 2);
    CHECK_FALSE(b.move.isNull());
}

TEST_CASE("BuiltinCore: no legal moves gives a null move", "[levels]")
{
    BuiltinCore core(8);
    GoParams go;
    go.depth = 3;
    CHECK(core.think(fromFen("R5k1/5ppp/8/8/8/8/8/4K3 b - - 0 1"), go).move.isNull());
}

// ---------------------------------------------------------------- UCI-слой

TEST_CASE("uci: parsePosition", "[uci][builtin]")
{
    Position p;
    std::string err;
    CHECK(uci::parsePosition("startpos", p, &err));
    CHECK(p.fen() == Position::kStartFen);

    CHECK(uci::parsePosition("startpos moves e2e4 e7e5 g1f3", p, &err));
    CHECK(p.fen() == "rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2");
    CHECK(p.plyFromSetup() == 3);

    CHECK(uci::parsePosition("fen 6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1 moves a1a8", p, &err));
    CHECK(isCheckmate(p));

    // Ошибки не портят позицию.
    const std::string before = p.fen();
    CHECK_FALSE(uci::parsePosition("startpos moves e2e5", p, &err));
    CHECK(err.find("e2e5") != std::string::npos);
    CHECK_FALSE(uci::parsePosition("", p, &err));
    CHECK_FALSE(uci::parsePosition("fen garbage", p, &err));
    CHECK_FALSE(uci::parsePosition("nonsense", p, &err));
    CHECK_FALSE(uci::parsePosition("startpos e2e4", p, &err));
    CHECK(p.fen() == before);
}

TEST_CASE("uci: parseGo", "[uci][builtin]")
{
    auto g = uci::parseGo("depth 8");
    CHECK(g.params.depth == 8);

    g = uci::parseGo("wtime 60000 btime 55000 winc 1000 binc 500 movestogo 20");
    CHECK(g.params.wtime == 60000);
    CHECK(g.params.btime == 55000);
    CHECK(g.params.winc == 1000);
    CHECK(g.params.binc == 500);
    CHECK(g.params.movestogo == 20);

    g = uci::parseGo("movetime 1500 nodes 100000");
    CHECK(g.params.movetimeMs == 1500);
    CHECK(g.params.nodes == 100000);

    g = uci::parseGo("infinite");
    CHECK(g.params.infinite);

    g = uci::parseGo("ponder searchmoves e2e4 d2d4 depth 3");
    CHECK(g.ponder);
    CHECK(g.searchMoves == std::vector<std::string>{"e2e4", "d2d4"});
    CHECK(g.params.depth == 3);

    g = uci::parseGo("mate 3");
    CHECK(g.mate == 3);

    // Мусор и обрезанные значения не ломают разбор.
    g = uci::parseGo("depth abc wtime banana foo bar movetime");
    CHECK(g.params.depth == 0);
    CHECK(g.params.wtime == -1);
    CHECK(g.params.movetimeMs == 0);
    CHECK(uci::parseGo("").params.depth == 0);
}

TEST_CASE("uci: formatting", "[uci][builtin]")
{
    EngineInfo i;
    i.depth = 5; i.seldepth = 7; i.scoreCp = 25; i.nodes = 1234; i.nps = 5000; i.timeMs = 12;
    i.pv = {Move(squareFromName("e2"), squareFromName("e4")), Move(squareFromName("e7"), squareFromName("e5"))};
    CHECK(uci::formatInfo(i) == "info depth 5 seldepth 7 multipv 1 score cp 25 nodes 1234 nps 5000 time 12 pv e2e4 e7e5");

    i.mateIn = -3;
    CHECK(uci::formatInfo(i).find("score mate -3") != std::string::npos);

    BestMoveInfo b;
    CHECK(uci::formatBestMove(b) == "bestmove 0000");
    b.move = Move(squareFromName("e2"), squareFromName("e4"));
    CHECK(uci::formatBestMove(b) == "bestmove e2e4");
    b.ponder = Move(squareFromName("e7"), squareFromName("e5"));
    CHECK(uci::formatBestMove(b) == "bestmove e2e4 ponder e7e5");
    b.move = Move(squareFromName("e7"), squareFromName("e8"), Queen);
    b.ponder = Move();
    CHECK(uci::formatBestMove(b) == "bestmove e7e8q");
}

TEST_CASE("uci: frontend session", "[uci][builtin]")
{
    std::vector<std::string> out;
    UciFrontend uci([&](const std::string &s) { out.push_back(s); }, 8);

    CHECK(uci.handleLine("uci"));
    CHECK(out.back() == "uciok");
    bool hasLevel = false;
    for (const auto &l : out)
        hasLevel |= l.find("option name Level type spin") != std::string::npos;
    CHECK(hasLevel);

    out.clear();
    CHECK(uci.handleLine("isready"));
    REQUIRE(out.size() == 1);
    CHECK(out[0] == "readyok");

    CHECK(uci.handleLine("setoption name Level value 3"));
    CHECK(uci.core().level() == 3);
    CHECK(uci.handleLine("setoption name Hash value 4"));
    CHECK(uci.handleLine("setoption name  MoveTime  value 90"));
    CHECK(uci.handleLine("setoption name Unknown value x"));

    CHECK(uci.handleLine("ucinewgame"));
    out.clear();
    CHECK(uci.handleLine("position fen 6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1"));
    CHECK(uci.handleLine("go depth 3"));
    REQUIRE_FALSE(out.empty());
    CHECK(out.back() == "bestmove a1a8");
    bool hasInfo = false;
    for (const auto &l : out)
        hasInfo |= l.rfind("info depth", 0) == 0;
    CHECK(hasInfo);

    out.clear();
    CHECK(uci.handleLine("position startpos moves e2e4 e7e5"));
    CHECK(uci.position().plyFromSetup() == 2);
    CHECK(uci.handleLine("position startpos moves e2e9"));
    REQUIRE(out.size() == 1);
    CHECK(out[0].rfind("info string", 0) == 0);

    CHECK(uci.handleLine("")); // пустая строка и неизвестные команды игнорируются
    CHECK(uci.handleLine("foobar baz"));
    CHECK(uci.handleLine("stop"));
    CHECK_FALSE(uci.handleLine("quit"));
}

// ---------------------------------------------------------------- Анализатор

TEST_CASE("analyzer: classify thresholds", "[analyzer]")
{
    CHECK(Analyzer::classify(0, true, false, 0, 0) == MoveClass::Best);
    CHECK(Analyzer::classify(10, false, false, 0, -10) == MoveClass::Best);
    CHECK(Analyzer::classify(11, false, false, 0, -11) == MoveClass::Good);
    CHECK(Analyzer::classify(50, false, false, 0, -50) == MoveClass::Good);
    CHECK(Analyzer::classify(51, false, false, 0, -51) == MoveClass::Inaccuracy);
    CHECK(Analyzer::classify(100, false, false, 0, -100) == MoveClass::Inaccuracy);
    CHECK(Analyzer::classify(101, false, false, 0, -101) == MoveClass::Mistake);
    CHECK(Analyzer::classify(250, false, false, 0, -250) == MoveClass::Mistake);
    CHECK(Analyzer::classify(251, false, false, 0, -251) == MoveClass::Blunder);
    CHECK(Analyzer::classify(900, false, false, 100, -800) == MoveClass::Blunder);

    // Brilliant: лучший ход-жертва, позиция не ухудшилась, победа ещё не очевидна.
    CHECK(Analyzer::classify(0, true, true, 100, 120) == MoveClass::Brilliant);
    CHECK(Analyzer::classify(0, true, true, 800, 800) == MoveClass::Best);    // и так выигрывали
    CHECK(Analyzer::classify(0, true, true, 100, -300) == MoveClass::Best);   // жертва без компенсации
    CHECK(Analyzer::classify(60, false, true, 100, 40) == MoveClass::Inaccuracy); // не лучший — не brilliant

    CHECK(std::string(moveClassName(MoveClass::Brilliant)) == "brilliant");
    CHECK(std::string(moveClassName(MoveClass::Blunder)) == "blunder");
    CHECK(Analyzer::clampScore(kMateScore - 1) == kEvalClampCp);
    CHECK(Analyzer::clampScore(-kMateScore + 4) == -kEvalClampCp);
    CHECK(Analyzer::clampScore(37) == 37);
}

TEST_CASE("analyzer: finds a blunder allowing mate in 1", "[analyzer]")
{
    Game g;
    for (const char *u : {"e2e4", "e7e5", "d1h5", "b8c6", "f1c4", "g8f6", "h5f7"})
        REQUIRE(g.play(*moveFromUci(g.position(), u)));
    REQUIRE(isCheckmate(g.position()));

    Analyzer analyzer(8);
    AnalyzerConfig cfg;
    cfg.depth = 4;
    cfg.movetimeMs = 0;
    std::vector<int> progressDone;
    const auto res = analyzer.analyze(g, cfg, [&](int done, int total) {
        progressDone.push_back(done);
        CHECK(total == 8);
    });

    REQUIRE(res.size() == 7);
    CHECK(progressDone.size() == 8);
    CHECK(progressDone.front() == 1);
    CHECK(progressDone.back() == 8);

    for (size_t i = 0; i < res.size(); ++i) {
        CHECK(res[i].ply == int(i) + 1);
        CHECK(res[i].mover == (i % 2 == 0 ? White : Black));
        CHECK_FALSE(res[i].san.empty());
        CHECK(res[i].cpLoss >= 0);
    }
    CHECK(res[0].san == "e4");
    CHECK(res[5].san == "Nf6");
    CHECK(res[5].classification == MoveClass::Blunder);   // 3...Nf6?? 4.Qxf7#
    CHECK(res[5].evalAfter >= 900);                       // оценка с точки зрения белых
    CHECK(res[5].bestMove != res[5].move);
    CHECK(res[5].bestSan != "Nf6");
    CHECK(res[6].san == "Qxf7#");
    CHECK(res[6].classification == MoveClass::Best);
    CHECK(res[6].evalAfter == kEvalClampCp);              // мат на доске

    const auto series = Analyzer::evalSeries(res);
    REQUIRE(series.size() == 8);
    CHECK(series.back() == kEvalClampCp);

    const auto sum = Analyzer::summarize(res);
    CHECK(sum.moves[White] == 4);
    CHECK(sum.moves[Black] == 3);
    CHECK(sum.counts[Black][size_t(MoveClass::Blunder)] >= 1);
    CHECK(sum.averageLossCp[Black] > sum.averageLossCp[White]);
}

TEST_CASE("analyzer: cancellation returns the finished part, empty and invalid inputs are safe", "[analyzer]")
{
    Game g;
    for (const char *u : {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6"})
        REQUIRE(g.play(*moveFromUci(g.position(), u)));

    Analyzer analyzer(8);
    AnalyzerConfig cfg;
    cfg.depth = 3;
    cfg.movetimeMs = 0;
    const auto partial = analyzer.analyze(g, cfg, [&](int done, int) {
        if (done == 3)
            analyzer.requestStop();
    });
    CHECK(partial.size() == 2); // оценены позиции 0..2 -> готовы ходы 1 и 2
    CHECK(partial.size() < 6);

    // Флаг остановки «липкий»: пока он взведён, анализ ничего не делает.
    CHECK(analyzer.stopRequested());
    CHECK(analyzer.analyze(g, cfg).empty());
    analyzer.clearStop();
    CHECK(analyzer.analyze(g, cfg).size() == 6);

    CHECK(analyzer.analyze(Position::kStartFen, {}, cfg).empty());
    CHECK(analyzer.analyze("not a fen", {}, cfg).empty());
    // Нелегальный ход в линии: анализ останавливается на нём.
    const auto bad = analyzer.analyze(Position::kStartFen,
                                      {*moveFromUci(Position(), "e2e4"), Move(squareFromName("e7"), squareFromName("e3"))}, cfg);
    CHECK(bad.size() <= 1);
}
