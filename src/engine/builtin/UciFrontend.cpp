#include "engine/builtin/UciFrontend.h"

#include "core/Notation.h"
#include "engine/EngineConfig.h"

#include <algorithm>
#include <cctype>
#include <sstream>

#ifndef CHESS_VERSION_STR
#define CHESS_VERSION_STR "dev"
#endif

namespace chess {
namespace uci {
namespace {

std::vector<std::string> tokenize(const std::string &s)
{
    std::istringstream in(s);
    std::vector<std::string> t;
    for (std::string tok; in >> tok;)
        t.push_back(tok);
    return t;
}

} // namespace

bool parseInt(const std::string &s, long long &out)
{
    if (s.empty())
        return false;
    const size_t i = s[0] == '-' ? 1 : 0;
    if (i == s.size() || s.size() - i > 15)
        return false;
    for (size_t k = i; k < s.size(); ++k)
        if (!std::isdigit(static_cast<unsigned char>(s[k])))
            return false;
    out = std::stoll(s);
    return true;
}

bool parsePosition(const std::string &args, Position &out, std::string *error)
{
    auto fail = [&](const std::string &msg) {
        if (error)
            *error = msg;
        return false;
    };
    const auto tok = tokenize(args);
    if (tok.empty())
        return fail("position: missing 'startpos' or 'fen'");

    size_t i = 0;
    std::string fen;
    if (tok[0] == "startpos") {
        fen = Position::kStartFen;
        i = 1;
    } else if (tok[0] == "fen") {
        i = 1;
        while (i < tok.size() && tok[i] != "moves") {
            if (!fen.empty())
                fen += ' ';
            fen += tok[i++];
        }
    } else {
        return fail("position: expected 'startpos' or 'fen', got '" + tok[0] + "'");
    }

    Position p;
    std::string err;
    if (!p.setFen(fen, &err))
        return fail("position: " + err);

    if (i < tok.size()) {
        if (tok[i] != "moves")
            return fail("position: unexpected token '" + tok[i] + "'");
        for (++i; i < tok.size(); ++i) {
            const auto m = moveFromUci(p, tok[i]);
            if (!m)
                return fail("position: illegal move '" + tok[i] + "'");
            p.makeMove(*m);
        }
    }
    out = std::move(p);
    return true;
}

GoCommand parseGo(const std::string &args)
{
    GoCommand cmd;
    cmd.params.purpose = SearchPurpose::Play;
    const auto t = tokenize(args);
    auto num = [&](size_t &i, long long &v) {
        if (i + 1 < t.size() && parseInt(t[i + 1], v)) {
            ++i;
            return true;
        }
        return false;
    };

    for (size_t i = 0; i < t.size(); ++i) {
        long long v = 0;
        const std::string &k = t[i];
        if (k == "depth" && num(i, v)) cmd.params.depth = int(std::max(0LL, std::min(v, 1000LL)));
        else if (k == "movetime" && num(i, v)) cmd.params.movetimeMs = int(std::max(0LL, std::min(v, 86'400'000LL)));
        else if (k == "wtime" && num(i, v)) cmd.params.wtime = int(std::max(0LL, std::min(v, 86'400'000LL)));
        else if (k == "btime" && num(i, v)) cmd.params.btime = int(std::max(0LL, std::min(v, 86'400'000LL)));
        else if (k == "winc" && num(i, v)) cmd.params.winc = int(std::max(0LL, std::min(v, 86'400'000LL)));
        else if (k == "binc" && num(i, v)) cmd.params.binc = int(std::max(0LL, std::min(v, 86'400'000LL)));
        else if (k == "movestogo" && num(i, v)) cmd.params.movestogo = int(std::max(0LL, std::min(v, 1000LL)));
        else if (k == "nodes" && num(i, v)) cmd.params.nodes = std::uint64_t(std::max(0LL, v));
        else if (k == "mate" && num(i, v)) cmd.mate = int(v);
        else if (k == "infinite") cmd.params.infinite = true;
        else if (k == "ponder") cmd.ponder = true;
        else if (k == "searchmoves") {
            while (i + 1 < t.size() && t[i + 1].size() >= 4 && std::isalpha(static_cast<unsigned char>(t[i + 1][0]))
                   && std::isdigit(static_cast<unsigned char>(t[i + 1][1])))
                cmd.searchMoves.push_back(t[++i]);
        }
    }
    return cmd;
}

std::string formatInfo(const EngineInfo &info)
{
    std::ostringstream o;
    o << "info depth " << info.depth;
    if (info.seldepth > 0)
        o << " seldepth " << info.seldepth;
    o << " multipv " << info.multipv;
    if (info.mateIn != 0)
        o << " score mate " << info.mateIn;
    else
        o << " score cp " << info.scoreCp;
    o << " nodes " << info.nodes << " nps " << info.nps << " time " << info.timeMs;
    if (!info.pv.empty()) {
        o << " pv";
        for (const Move m : info.pv)
            o << ' ' << moveToUci(m);
    }
    return o.str();
}

std::string formatBestMove(const BestMoveInfo &best)
{
    if (best.move.isNull())
        return "bestmove 0000";
    std::string s = "bestmove " + moveToUci(best.move);
    if (!best.ponder.isNull())
        s += " ponder " + moveToUci(best.ponder);
    return s;
}

} // namespace uci

UciFrontend::UciFrontend(Output output, std::size_t hashMb) : m_out(std::move(output)), m_core(hashMb) {}

void UciFrontend::cmdUci()
{
    m_out("id name ChessQt Builtin " CHESS_VERSION_STR);
    m_out("id author ChessQt");
    m_out("option name Level type spin default " + std::to_string(kDefaultLevel) + " min " + std::to_string(kMinLevel)
          + " max " + std::to_string(kMaxLevel));
    m_out("option name Hash type spin default 64 min 1 max 4096");
    m_out("option name MoveTime type spin default 0 min 0 max 600000");
    m_out("uciok");
}

void UciFrontend::cmdSetOption(const std::string &args)
{
    // setoption name <id> [value <x>]; имя может состоять из нескольких слов.
    std::istringstream in(args);
    std::string tok, name, value;
    bool inValue = false;
    in >> tok; // "name"
    while (in >> tok) {
        if (tok == "value" && !inValue) {
            inValue = true;
            continue;
        }
        std::string &dst = inValue ? value : name;
        if (!dst.empty())
            dst += ' ';
        dst += tok;
    }
    std::string lname = name;
    std::transform(lname.begin(), lname.end(), lname.begin(), [](unsigned char c) { return std::tolower(c); });
    long long v = 0;
    const bool numeric = uci::parseInt(value, v);
    if (lname == "level" && numeric)
        m_core.setLevel(int(v));
    else if (lname == "hash" && numeric)
        m_core.setHashMb(std::size_t(std::max(1LL, std::min(v, 4096LL))));
    else if (lname == "movetime" && numeric)
        m_core.setMoveTimeOverrideMs(int(v));
}

void UciFrontend::cmdGo(const std::string &args)
{
    const uci::GoCommand cmd = uci::parseGo(args);
    m_core.clearStop();
    const BestMoveInfo best = m_core.think(m_pos, cmd.params, [this](const EngineInfo &i) { m_out(uci::formatInfo(i)); });
    m_out(uci::formatBestMove(best));
}

bool UciFrontend::handleLine(const std::string &line)
{
    std::istringstream in(line);
    std::string cmd;
    if (!(in >> cmd))
        return true;
    std::string rest;
    std::getline(in, rest);
    const size_t b = rest.find_first_not_of(" \t");
    rest = b == std::string::npos ? std::string() : rest.substr(b);

    if (cmd == "uci") {
        cmdUci();
    } else if (cmd == "isready") {
        m_out("readyok");
    } else if (cmd == "ucinewgame") {
        m_core.newGame();
        m_pos = Position();
    } else if (cmd == "position") {
        std::string err;
        if (!uci::parsePosition(rest, m_pos, &err))
            m_out("info string " + err);
    } else if (cmd == "go") {
        cmdGo(rest);
    } else if (cmd == "setoption") {
        cmdSetOption(rest);
    } else if (cmd == "stop") {
        requestStop();
    } else if (cmd == "quit") {
        return false;
    }
    // неизвестные команды UCI требует молча игнорировать
    return true;
}

} // namespace chess
