// Game (undo/redo, исходы) и PGN (теги, комментарии, NAG, RAV).
#include <catch2/catch_test_macros.hpp>

#include "core/Game.h"
#include "core/Notation.h"
#include "core/Pgn.h"

#include <sstream>
#include <string>
#include <vector>

using namespace chess;

namespace {

void playUci(Game &g, const std::vector<std::string> &moves)
{
    for (const auto &u : moves) {
        INFO("uci " << u);
        const auto m = moveFromUci(g.position(), u);
        REQUIRE(m.has_value());
        REQUIRE(g.play(*m));
    }
}

} // namespace

// ---------------------------------------------------------------- Game

TEST_CASE("Game: undo, redo, goToPly, truncation of the redo tail", "[game]")
{
    Game g;
    playUci(g, {"e2e4", "e7e5", "g1f3"});
    CHECK(g.currentPly() == 3);
    const std::string afterThree = g.position().fen();

    CHECK(g.undo());
    CHECK(g.undo());
    CHECK(g.currentPly() == 1);
    CHECK(g.canRedo());
    CHECK(g.redo());
    CHECK(g.redo());
    CHECK(g.position().fen() == afterThree);
    CHECK_FALSE(g.canRedo());

    CHECK(g.goToPly(0));
    CHECK(g.position().fen() == Position::kStartFen);
    CHECK_FALSE(g.undo());
    CHECK(g.goToPly(2));
    CHECK(g.position().sideToMove() == White);
    CHECK_FALSE(g.goToPly(4));

    // Тот же ход — redo без потери хвоста; другой ход — хвост отбрасывается.
    REQUIRE(g.play(*moveFromUci(g.position(), "g1f3")));
    CHECK(g.totalPlies() == 3);
    REQUIRE(g.play(*moveFromUci(g.position(), "b8c6")));
    CHECK(g.totalPlies() == 4);
    g.goToPly(2);
    REQUIRE(g.play(*moveFromUci(g.position(), "b1c3")));
    CHECK(g.totalPlies() == 3);
    CHECK(g.sanMoves() == std::vector<std::string>{"e4", "e5", "Nc3"});
}

TEST_CASE("Game: illegal moves are refused", "[game]")
{
    Game g;
    CHECK_FALSE(g.play(Move(squareFromName("e2"), squareFromName("e5"))));
    CHECK_FALSE(g.play(Move()));
    CHECK(g.totalPlies() == 0);
}

TEST_CASE("Game: checkmate and stalemate", "[game]")
{
    Game g;
    playUci(g, {"f2f3", "e7e5", "g2g4", "d8h4"});
    CHECK(isCheckmate(g.position()));
    CHECK(g.outcome().result == GameResult::BlackWins);
    CHECK(g.outcome().reason == Termination::Checkmate);
    CHECK(g.isFinished());
    CHECK_FALSE(g.play(Move(squareFromName("a2"), squareFromName("a3"))));
    g.undo();
    CHECK_FALSE(g.isFinished());

    REQUIRE(g.reset("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));
    CHECK(isStalemate(g.position()));
    CHECK(g.outcome().result == GameResult::Draw);
    CHECK(g.outcome().reason == Termination::Stalemate);
}

TEST_CASE("Game: threefold repetition ends the game", "[game]")
{
    Game g;
    const std::vector<std::string> shuffle = {"g1f3", "g8f6", "f3g1", "f6g8"};
    playUci(g, shuffle);
    CHECK_FALSE(g.isFinished());
    playUci(g, {"g1f3", "g8f6", "f3g1"});
    CHECK_FALSE(g.isFinished());
    playUci(g, {"f6g8"});
    CHECK(g.outcome().result == GameResult::Draw);
    CHECK(g.outcome().reason == Termination::ThreefoldRepetition);
}

TEST_CASE("Game: fifty-move rule, and mate takes precedence", "[game]")
{
    Game g;
    REQUIRE(g.reset("4k3/8/8/8/8/8/8/R3K3 w - - 99 80"));
    CHECK_FALSE(g.isFinished());
    playUci(g, {"a1a2"});
    CHECK(g.outcome().reason == Termination::FiftyMoveRule);

    REQUIRE(g.reset("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 100 3"));
    CHECK(g.outcome().reason == Termination::Checkmate);
}

TEST_CASE("Game: insufficient material, resignation, agreed draw", "[game]")
{
    Game g;
    REQUIRE(g.reset("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1"));
    CHECK(g.outcome().reason == Termination::InsufficientMaterial);

    REQUIRE(g.reset());
    g.resign(White);
    CHECK(g.outcome().result == GameResult::BlackWins);
    CHECK(g.outcome().reason == Termination::Resignation);
    CHECK_FALSE(g.play(*moveFromUci(g.position(), "e2e4")));

    REQUIRE(g.reset());
    playUci(g, {"e2e4"});
    g.agreeDraw();
    CHECK(g.outcome().reason == Termination::DrawAgreement);
    g.undo(); // отмена хода снимает исход
    CHECK_FALSE(g.isFinished());
}

TEST_CASE("Game: reset with invalid FEN keeps the game", "[game]")
{
    Game g;
    playUci(g, {"e2e4"});
    std::string err;
    CHECK_FALSE(g.reset("garbage", &err));
    CHECK_FALSE(err.empty());
    CHECK(g.totalPlies() == 1);
}

// ---------------------------------------------------------------- PGN

TEST_CASE("PGN: simple game with tags, comments, NAG, ; and % lines", "[pgn]")
{
    const std::string text =
        "[Event \"Test \\\"Cup\\\"\"]\n"
        "[Site \"Moscow\"]\n"
        "[White \"Alice\"]\n"
        "[Black \"Bob\"]\n"
        "[Result \"1-0\"]\n"
        "\n"
        "% escape line is ignored\n"
        "{Opening comment} 1. e4 e5 $1 2. Nf3 {King's knight} Nc6 3. Bb5!? a6 ; to end of line\n"
        "4. Ba4 Nf6 1-0\n";

    PgnGame g;
    std::string err;
    REQUIRE(parsePgnGame(text, g, &err));
    INFO(err);
    CHECK(g.tag("Event") == "Test \"Cup\"");
    CHECK(g.tag("White") == "Alice");
    CHECK(g.result == "1-0");
    REQUIRE(g.moves.size() == 8);
    CHECK(g.moves[0].commentBefore == "Opening comment");
    CHECK(g.moves[1].nags == std::vector<int>{1});
    CHECK(g.moves[2].comment == "King's knight");
    CHECK(g.moves[4].san == "Bb5");
    CHECK(g.moves[4].nags == std::vector<int>{5});
    CHECK(g.moves[5].comment == "to end of line");
    CHECK(g.moves[7].san == "Nf6");

    // Запись и повторное чтение дают то же самое.
    const std::string out = writePgn(g);
    PgnGame again;
    REQUIRE(parsePgnGame(out, again, &err));
    CHECK(again.moves.size() == g.moves.size());
    CHECK(again.tag("Event") == g.tag("Event"));
    CHECK(writePgn(again) == out);
}

TEST_CASE("PGN: variations (RAV), including nested", "[pgn][rav]")
{
    const std::string text =
        "[Event \"RAV\"]\n[Result \"*\"]\n\n"
        "1. e4 e5 (1... c5 2. Nf3 {sicilian} 2... d6 (2... Nc6 3. d4)) 2. Nf3 Nc6 (2... d6 3. d4) 3. Bb5 *\n";

    PgnGame g;
    std::string err;
    REQUIRE(parsePgnGame(text, g, &err));
    INFO(err);
    REQUIRE(g.moves.size() == 5);

    const PgnMove &e5 = g.moves[1];
    REQUIRE(e5.variations.size() == 1);
    const auto &sicilian = e5.variations[0];
    REQUIRE(sicilian.size() == 3);
    CHECK(sicilian[0].san == "c5");
    CHECK(sicilian[1].san == "Nf3");
    CHECK(sicilian[1].comment == "sicilian");
    CHECK(sicilian[2].san == "d6");
    REQUIRE(sicilian[2].variations.size() == 1); // вложенный вариант к d6
    CHECK(sicilian[2].variations[0][0].san == "Nc6");
    CHECK(sicilian[2].variations[0][1].san == "d4");

    const PgnMove &nc6 = g.moves[3];
    REQUIRE(nc6.variations.size() == 1);
    CHECK(nc6.variations[0][0].san == "d6");

    // Roundtrip: текст стабилен и структура сохраняется.
    const std::string out = writePgn(g);
    PgnGame again;
    REQUIRE(parsePgnGame(out, again, &err));
    INFO(out);
    REQUIRE(again.moves.size() == 5);
    CHECK(again.moves[1].variations[0][2].variations[0][1].san == "d4");
    CHECK(writePgn(again) == out);
    CHECK(out.find("(1... c5 2. Nf3 {sicilian} 2... d6 (2... Nc6 3. d4))") != std::string::npos);
}

TEST_CASE("PGN: custom start position via FEN/SetUp", "[pgn]")
{
    const std::string text =
        "[SetUp \"1\"]\n[FEN \"6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1\"]\n\n1. Ra8# 1-0\n";
    PgnGame g;
    std::string err;
    REQUIRE(parsePgnGame(text, g, &err));
    CHECK(g.startFen == "6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");
    REQUIRE(g.moves.size() == 1);
    CHECK(g.moves[0].san == "Ra8#");
    const std::string out = writePgn(g);
    CHECK(out.find("[FEN \"6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1\"]") != std::string::npos);
    CHECK(out.find("[SetUp \"1\"]") != std::string::npos);

    Game game;
    REQUIRE(fromPgn(g, game, &err));
    CHECK(isCheckmate(game.position()));
}

TEST_CASE("PGN: errors", "[pgn]")
{
    PgnGame g;
    std::string err;
    CHECK_FALSE(parsePgnGame("1. e5 *", g, &err));
    CHECK(err.find("e5") != std::string::npos);
    CHECK_FALSE(parsePgnGame("1. e4 (", g, &err));
    CHECK_FALSE(parsePgnGame("1. e4 e5 ) *", g, &err));
    CHECK_FALSE(parsePgnGame("[Event \"x\"\n\n1. e4 *", g, &err));
    CHECK_FALSE(parsePgnGame("[FEN \"bad fen\"]\n\n1. e4 *", g, &err));
    CHECK_FALSE(parsePgnGame("   ", g, &err));
    CHECK_FALSE(parsePgnGame("(1. e4) 1. d4 *", g, &err)); // вариант без предшествующего хода
}

TEST_CASE("PGN: several games, a broken one is skipped", "[pgn]")
{
    const std::string text =
        "[Event \"One\"]\n\n1. e4 e5 1-0\n\n"
        "[Event \"Broken\"]\n\n1. e4 e4 *\n\n"
        "[Event \"Three\"]\n\n1. d4 d5 2. c4 1/2-1/2\n";
    std::vector<std::string> errors;
    const auto games = parsePgn(text, &errors);
    REQUIRE(games.size() == 2);
    CHECK(games[0].tag("Event") == "One");
    CHECK(games[0].result == "1-0");
    CHECK(games[1].tag("Event") == "Three");
    CHECK(games[1].result == "1/2-1/2");
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].find("Game 2") != std::string::npos);
}

TEST_CASE("PGN: movetext without tags, move numbers glued to moves", "[pgn]")
{
    PgnGame g;
    std::string err;
    REQUIRE(parsePgnGame("1.e4 e5 2.Nf3 2...Nc6 *", g, &err)); // "2...Nc6" — лишний номер, терпим
    CHECK(g.moves.size() == 4);
    CHECK(g.result == "*");
}

TEST_CASE("PGN: writer wraps at 80 columns and emits the Seven Tag Roster", "[pgn]")
{
    Game game;
    const std::vector<std::string> shuffle = {"g1f3", "g8f6", "f3g1", "f6g8"};
    playUci(game, shuffle); // дважды было бы троекратное повторение и конец партии
    playUci(game, {"e2e4", "e7e5", "d2d4", "d7d6", "c2c4", "c7c6", "b1c3", "b8d7"});
    game.tags = {{"White", "Белые"}}; // кириллица в значении тега допустима

    const std::string out = writePgn(toPgn(game));
    std::istringstream in(out);
    for (std::string line; std::getline(in, line);)
        CHECK(line.size() <= 80 + 8); // + запас на многобайтные символы в тегах
    CHECK(out.find("[Event \"?\"]") != std::string::npos);
    CHECK(out.find("[Date \"????.??.??\"]") != std::string::npos);
    CHECK(out.find("[White \"Белые\"]") != std::string::npos);
    CHECK(out.rfind('\n') == out.size() - 1);
}

TEST_CASE("PGN: Game <-> PgnGame conversion keeps result and moves", "[pgn]")
{
    Game game;
    playUci(game, {"f2f3", "e7e5", "g2g4", "d8h4"});
    game.tags = {{"White", "A"}, {"Black", "B"}};
    PgnGame pgn = toPgn(game);
    CHECK(pgn.result == "0-1");
    REQUIRE(pgn.moves.size() == 4);
    CHECK(pgn.moves.back().san == "Qh4#");

    Game back;
    std::string err;
    REQUIRE(fromPgn(pgn, back, &err));
    CHECK(back.line() == game.line());
    CHECK(back.tags == game.tags);
    CHECK(back.outcome().result == GameResult::BlackWins);
}
