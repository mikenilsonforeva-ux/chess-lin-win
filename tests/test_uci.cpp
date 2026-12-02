// UCI-клиент: разбор строк, построение команд, конечный автомат сессии
// (на скриптовых ответах с поддельным временем и в петле с встроенным движком).
#include <catch2/catch_test_macros.hpp>

#include "core/Notation.h"
#include "engine/builtin/UciFrontend.h"
#include "engine/uci/UciProtocol.h"
#include "engine/uci/UciSession.h"

#include <deque>
#include <string>
#include <vector>

using namespace chess;

TEST_CASE("UCI: classify и id", "[uci]")
{
    CHECK(uci::classify("uciok") == uci::LineKind::UciOk);
    CHECK(uci::classify("  readyok\r") == uci::LineKind::ReadyOk);
    CHECK(uci::classify("") == uci::LineKind::Empty);
    CHECK(uci::classify("foo bar") == uci::LineKind::Unknown);
    uci::IdLine id;
    REQUIRE(uci::parseId("id name Stockfish 16.1", id));
    CHECK(id.name == "Stockfish 16.1");
    REQUIRE(uci::parseId("id author The SF developers", id));
    CHECK(id.author == "The SF developers");
    CHECK_FALSE(uci::parseId("id", id));
}

TEST_CASE("UCI: option", "[uci]")
{
    uci::OptionDecl d;
    REQUIRE(uci::parseOption("option name Hash type spin default 16 min 1 max 33554432", d));
    CHECK(d.name == "Hash");
    CHECK(d.type == uci::OptionType::Spin);
    CHECK(d.defaultValue == "16");
    CHECK(d.min == 1);
    CHECK(d.max == 33554432);

    REQUIRE(uci::parseOption("option name Skill Level type spin default 20 min 0 max 20", d));
    CHECK(d.name == "Skill Level");

    REQUIRE(uci::parseOption("option name Style type combo default Normal var Solid var Normal var Risky", d));
    CHECK(d.type == uci::OptionType::Combo);
    CHECK(d.vars.size() == 3);

    REQUIRE(uci::parseOption("option name Clear Hash type button", d));
    CHECK(d.type == uci::OptionType::Button);
    REQUIRE(uci::parseOption("option name Ponder type check default false", d));
    CHECK(d.type == uci::OptionType::Check);
    CHECK(d.defaultValue == "false");
    REQUIRE(uci::parseOption("option name SyzygyPath type string default <empty>", d));
    CHECK(d.defaultValue.empty());
    CHECK_FALSE(uci::parseOption("option name X type weird", d));
    CHECK_FALSE(uci::parseOption("option type spin", d));
}

TEST_CASE("UCI: info", "[uci]")
{
    uci::InfoLine i;
    REQUIRE(uci::parseInfo("info depth 12 seldepth 18 multipv 1 score cp -35 nodes 123456 nps 2000000 hashfull 10 "
                           "tbhits 0 time 61 pv e2e4 e7e5 g1f3 b8c6",
                           i));
    CHECK(i.depth == 12);
    CHECK(i.seldepth == 18);
    CHECK(i.hasScore);
    CHECK(i.scoreCp == -35);
    CHECK(i.mateIn == 0);
    CHECK(i.nodes == 123456);
    CHECK(i.nps == 2000000);
    CHECK(i.timeMs == 61);
    CHECK(i.pv.size() == 4);

    REQUIRE(uci::parseInfo("info depth 3 score mate 2 pv d1h5", i));
    CHECK(i.mateIn == 2);
    CHECK(i.scoreCp == 30000);
    REQUIRE(uci::parseInfo("info depth 3 score mate -1 pv a1a2", i));
    CHECK(i.mateIn == -1);
    CHECK(i.scoreCp == -30000);

    REQUIRE(uci::parseInfo("info depth 9 score cp 20 lowerbound pv e2e4", i));
    CHECK(i.lowerBound);
    REQUIRE(uci::parseInfo("info string NNUE evaluation using nn.nnue", i));
    CHECK(i.text == "NNUE evaluation using nn.nnue");
    CHECK_FALSE(i.hasScore);
    REQUIRE(uci::parseInfo("info depth 5 score cp 10 pv e7e8q a1a2 garbage e2e4", i));
    CHECK(i.pv.size() == 2); // обрезается на первом «не-ходе»
    REQUIRE(uci::parseInfo("info depth x score cp y nodes", i)); // мусор не роняет разбор
    CHECK_FALSE(uci::parseInfo("bestmove e2e4", i));
}

TEST_CASE("UCI: bestmove", "[uci]")
{
    uci::BestMoveLine b;
    REQUIRE(uci::parseBestMove("bestmove e2e4 ponder e7e5", b));
    CHECK(b.move == "e2e4");
    CHECK(b.ponder == "e7e5");
    REQUIRE(uci::parseBestMove("bestmove e7e8q", b));
    CHECK(b.move == "e7e8q");
    CHECK(b.ponder.empty());
    REQUIRE(uci::parseBestMove("bestmove (none)", b));
    CHECK(b.none);
    REQUIRE(uci::parseBestMove("bestmove 0000", b));
    CHECK(b.none);
    CHECK_FALSE(uci::parseBestMove("bestmove", b));
    CHECK_FALSE(uci::parseBestMove("bestmove zzz", b));
}

TEST_CASE("UCI: построение команд", "[uci]")
{
    CHECK(uci::buildPosition(Position::kStartFen, {}) == "position startpos");
    CHECK(uci::buildPosition(Position::kStartFen, {"e2e4", "e7e5"}) == "position startpos moves e2e4 e7e5");
    CHECK(uci::buildPosition("8/8/8/8/8/8/8/K6k w - - 0 1", {"a1a2"}) ==
          "position fen 8/8/8/8/8/8/8/K6k w - - 0 1 moves a1a2");

    GoParams g;
    g.movetimeMs = 500;
    CHECK(uci::buildGo(g) == "go movetime 500");
    g = GoParams();
    g.depth = 8;
    CHECK(uci::buildGo(g) == "go depth 8");
    g = GoParams();
    g.wtime = 60000; g.btime = 59000; g.winc = 1000; g.binc = 1000;
    CHECK(uci::buildGo(g) == "go wtime 60000 btime 59000 winc 1000 binc 1000");
    CHECK(uci::buildGo(GoParams()) == "go infinite");

    CHECK(uci::buildSetOption("Hash", std::string("64")) == "setoption name Hash value 64");
    CHECK(uci::buildSetOption("Clear Hash", std::nullopt) == "setoption name Clear Hash");
    CHECK(uci::boolToUci(true) == "true");
}

namespace {

/** Скриптовый «движок»: все команды сессии копятся в sent, ответы подаёт тест. */
struct Harness
{
    std::vector<std::string> sent;
    std::vector<BestMoveInfo> best;
    std::vector<AnalysisInfo> analysis;
    std::vector<EngineInfo> infos;
    std::vector<std::string> errors;
    std::vector<bool> ready;
    int kills = 0;
    int handshakes = 0;
    UciSession session;

    Harness() : session(makeCallbacks()) {}

    UciSession::Callbacks makeCallbacks()
    {
        UciSession::Callbacks cb;
        cb.send = [this](const std::string &s) { sent.push_back(s); };
        cb.kill = [this] { ++kills; };
        cb.onInfo = [this](const EngineInfo &i) { infos.push_back(i); };
        cb.onBestMove = [this](const BestMoveInfo &b) { best.push_back(b); };
        cb.onAnalysis = [this](const AnalysisInfo &a) { analysis.push_back(a); };
        cb.onError = [this](const std::string &e) { errors.push_back(e); };
        cb.onReadyChanged = [this](bool r) { ready.push_back(r); };
        cb.onHandshake = [this] { ++handshakes; };
        return cb;
    }

    bool sentHas(const std::string &s) const
    {
        for (const auto &x : sent)
            if (x == s)
                return true;
        return false;
    }
    int indexOf(const std::string &s) const
    {
        for (size_t i = 0; i < sent.size(); ++i)
            if (sent[i] == s)
                return int(i);
        return -1;
    }

    void handshake(std::int64_t t = 0)
    {
        session.begin(t);
        session.feed("id name Fake 1.0", t);
        session.feed("id author Me", t);
        session.feed("option name Hash type spin default 16 min 1 max 1024", t);
        session.feed("option name Skill Level type spin default 20 min 0 max 20", t);
        session.feed("uciok", t);
        session.feed("readyok", t);
    }
};

} // namespace

TEST_CASE("UciSession: рукопожатие", "[uci][session]")
{
    Harness h;
    h.session.setOption("Hash", std::string("64"));
    h.session.setOption("Unknown Opt", std::string("1"));
    h.handshake();
    CHECK(h.session.state() == UciSession::State::Ready);
    CHECK(h.session.engineName() == "Fake 1.0");
    CHECK(h.session.engineAuthor() == "Me");
    CHECK(h.session.options().size() == 2);
    CHECK(h.handshakes == 1);
    REQUIRE(h.sent.size() >= 3);
    CHECK(h.sent[0] == "uci");
    CHECK(h.sentHas("setoption name Hash value 64"));
    CHECK_FALSE(h.sentHas("setoption name Unknown Opt value 1")); // неизвестная опция не отправляется
    CHECK(h.indexOf("isready") > h.indexOf("setoption name Hash value 64"));
    REQUIRE_FALSE(h.ready.empty());
    CHECK(h.ready.back());
    CHECK(h.errors.empty());
}

TEST_CASE("UciSession: тайм-аут рукопожатия", "[uci][session]")
{
    Harness h;
    h.session.begin(1000);
    h.session.checkTimeouts(5000);
    CHECK(h.session.state() == UciSession::State::Handshake);
    h.session.checkTimeouts(1000 + UciSession::kHandshakeTimeoutMs);
    CHECK(h.session.state() == UciSession::State::Failed);
    CHECK(h.kills == 1);
    REQUIRE(h.errors.size() == 1);

    // Повторный запуск возможен.
    h.session.begin(20000);
    CHECK(h.session.state() == UciSession::State::Handshake);
}

TEST_CASE("UciSession: go откладывается до готовности и возвращает ход", "[uci][session]")
{
    Harness h;
    std::string err;
    REQUIRE(h.session.setPosition(Position::kStartFen, {"e2e4"}, &err));
    GoParams g;
    g.movetimeMs = 100;
    h.session.begin(0);
    const auto id = h.session.go(g, 0); // во время рукопожатия запрос ставится в очередь
    CHECK(id == 1);
    h.session.feed("uciok", 0);
    CHECK_FALSE(h.sentHas("go movetime 100"));
    h.session.feed("readyok", 0);
    CHECK(h.session.state() == UciSession::State::Searching);
    CHECK(h.sentHas("position startpos moves e2e4"));
    CHECK(h.sentHas("go movetime 100"));

    h.session.feed("info depth 5 seldepth 7 score cp 30 nodes 1000 time 10 pv e7e5 g1f3 b8c6", 50);
    h.session.feed("info depth 6 multipv 2 score cp 10 pv c7c5", 50); // не основная линия — игнор
    REQUIRE(h.infos.size() == 1);
    CHECK(h.infos[0].requestId == id);
    CHECK(h.infos[0].pv.size() == 3);
    CHECK(h.infos[0].scoreCp == 30);

    h.session.feed("bestmove e7e5 ponder g1f3", 60);
    REQUIRE(h.best.size() == 1);
    CHECK(h.best[0].requestId == id);
    CHECK(moveToUci(h.best[0].move) == "e7e5");
    CHECK(moveToUci(h.best[0].ponder) == "g1f3");
    CHECK(h.best[0].depth == 5);
    CHECK(h.session.state() == UciSession::State::Ready);
}

TEST_CASE("UciSession: новый go вытесняет идущий, старый bestmove отбрасывается", "[uci][session]")
{
    Harness h;
    h.handshake();
    GoParams g;
    g.movetimeMs = 5000;
    const auto id1 = h.session.go(g, 0);
    CHECK(h.session.state() == UciSession::State::Searching);

    h.session.setPosition(Position::kStartFen, {"d2d4"});
    const auto id2 = h.session.go(g, 10);
    CHECK(id2 == id1 + 1);
    CHECK(h.sentHas("stop"));
    h.session.feed("bestmove e2e4", 20); // ответ на первый запрос
    CHECK(h.best.empty());
    CHECK(h.session.state() == UciSession::State::Searching); // второй уже запущен
    CHECK(h.sentHas("position startpos moves d2d4"));
    h.session.feed("bestmove d7d5", 30);
    REQUIRE(h.best.size() == 1);
    CHECK(h.best[0].requestId == id2);
}

TEST_CASE("UciSession: stop отменяет запрос; лишний bestmove игнорируется", "[uci][session]")
{
    Harness h;
    h.handshake();
    GoParams g;
    g.infinite = true;
    h.session.go(g, 0);
    h.session.stop();
    h.session.feed("bestmove e2e4", 5);
    CHECK(h.session.state() == UciSession::State::Ready);
    // Ответ на уже завершённый запрос — «лишний».
    h.session.feed("bestmove e2e4", 6);
    CHECK(h.session.state() == UciSession::State::Ready);
    CHECK(h.errors.empty());
}

TEST_CASE("UciSession: нелегальный ход движка — ошибка, сессия жива", "[uci][session]")
{
    Harness h;
    h.handshake();
    GoParams g;
    g.depth = 3;
    h.session.go(g, 0);
    h.session.feed("bestmove e2e5", 5);
    CHECK(h.best.empty());
    REQUIRE(h.errors.size() == 1);
    CHECK(h.session.state() == UciSession::State::Ready);
}

TEST_CASE("UciSession: анализ приходит через onAnalysis", "[uci][session]")
{
    Harness h;
    h.handshake();
    GoParams g;
    g.purpose = SearchPurpose::Analysis;
    g.depth = 10;
    h.session.go(g, 0);
    h.session.feed("info depth 10 score cp 55 pv e2e4 e7e5", 5);
    h.session.feed("bestmove e2e4", 6);
    REQUIRE(h.analysis.size() == 1);
    CHECK(h.analysis[0].final);
    CHECK(moveToUci(h.analysis[0].bestMove) == "e2e4");
    CHECK(h.analysis[0].scoreCp == 55);
    CHECK(h.best.empty());
}

TEST_CASE("UciSession: тайм-ауты поиска и stop", "[uci][session]")
{
    Harness h;
    h.handshake();
    GoParams g;
    g.movetimeMs = 1000;
    h.session.go(g, 0);
    h.session.checkTimeouts(1000 + UciSession::kSearchGraceMs - 1);
    CHECK_FALSE(h.sentHas("stop"));
    h.session.checkTimeouts(1000 + UciSession::kSearchGraceMs);
    CHECK(h.sentHas("stop"));
    CHECK(h.kills == 0);
    h.session.checkTimeouts(1000 + UciSession::kSearchGraceMs + UciSession::kStopGraceMs);
    CHECK(h.kills == 1);
    CHECK(h.session.state() == UciSession::State::Failed);
    CHECK_FALSE(h.errors.empty());
    CHECK_FALSE(h.ready.back());
}

TEST_CASE("UciSession: падение процесса и quit", "[uci][session]")
{
    {
        Harness h;
        h.handshake();
        h.session.processExited("code 1");
        CHECK(h.session.state() == UciSession::State::Failed);
        CHECK(h.errors.size() == 1);
    }
    {
        Harness h;
        h.handshake();
        h.session.quit();
        h.session.processExited("code 0");
        CHECK(h.session.state() == UciSession::State::Idle);
        CHECK(h.errors.empty());
        CHECK(h.sentHas("quit"));
    }
    {
        Harness h; // go в неработающем движке — ошибка, а не зависание
        h.session.go(GoParams(), 0);
        CHECK(h.errors.size() == 1);
    }
}

TEST_CASE("UciSession: setOption и newGame в рабочем режиме", "[uci][session]")
{
    Harness h;
    h.handshake();
    h.sent.clear();
    h.session.setOption("Skill Level", std::string("5"));
    CHECK(h.sent.size() == 2);
    CHECK(h.sent[0] == "setoption name Skill Level value 5");
    CHECK(h.sent[1] == "isready");
    CHECK(h.session.state() == UciSession::State::Syncing);
    h.session.feed("readyok", 1);
    CHECK(h.session.state() == UciSession::State::Ready);
    h.session.newGame();
    CHECK(h.sentHas("ucinewgame"));
    h.session.feed("readyok", 2);
    CHECK(h.session.state() == UciSession::State::Ready);
}

TEST_CASE("UciSession: setPosition проверяет ввод", "[uci][session]")
{
    Harness h;
    std::string err;
    CHECK_FALSE(h.session.setPosition("garbage", {}, &err));
    CHECK_FALSE(err.empty());
    CHECK_FALSE(h.session.setPosition(Position::kStartFen, {"e2e5"}, &err));
    CHECK(h.session.setPosition(Position::kStartFen, {"e2e4", "e7e5"}, &err));
}

TEST_CASE("UciSession: петля со встроенным движком (UciFrontend)", "[uci][session][slow]")
{
    std::deque<std::string> fromEngine;
    UciFrontend engine([&](const std::string &l) { fromEngine.push_back(l); });
    Harness h;
    // Команды сессии исполняются движком синхронно: `go` блокирует до bestmove.
    UciSession::Callbacks cb = h.makeCallbacks();
    UciSession *sp = nullptr;
    std::deque<std::string> toEngine;
    cb.send = [&](const std::string &s) { h.sent.push_back(s); toEngine.push_back(s); };
    UciSession session(cb);
    sp = &session;

    auto pump = [&] {
        while (!toEngine.empty()) {
            const std::string cmd = toEngine.front();
            toEngine.pop_front();
            engine.handleLine(cmd);
            while (!fromEngine.empty()) {
                const std::string l = fromEngine.front();
                fromEngine.pop_front();
                sp->feed(l, 0);
            }
        }
    };

    session.setOption("Level", std::string("3"));
    session.begin(0);
    pump();
    CHECK(session.state() == UciSession::State::Ready);
    CHECK_FALSE(session.engineName().empty());

    // Мат в один ход: Qh5xf7#.
    const std::string fen = "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4";
    REQUIRE(session.setPosition(fen, {}));
    GoParams g;
    g.depth = 4;
    session.go(g, 0);
    pump();
    REQUIRE(h.best.size() == 1);
    CHECK(moveToUci(h.best[0].move) == "h5f7");
    CHECK(session.state() == UciSession::State::Ready);
}
