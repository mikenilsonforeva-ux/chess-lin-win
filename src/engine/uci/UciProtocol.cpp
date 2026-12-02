#include "engine/uci/UciProtocol.h"

#include "core/Position.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace chess {
namespace uci {
namespace {

bool parseLL(const std::string &s, long long &out)
{
    if (s.empty() || s.size() > 18)
        return false;
    size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (i == s.size())
        return false;
    for (size_t k = i; k < s.size(); ++k)
        if (!std::isdigit(static_cast<unsigned char>(s[k])))
            return false;
    out = std::stoll(s);
    return true;
}

/** Похоже ли слово на UCI-ход (e2e4, e7e8q, 0000). */
bool looksLikeMove(const std::string &t)
{
    if (t == "0000")
        return true;
    if (t.size() != 4 && t.size() != 5)
        return false;
    auto file = [](char c) { return c >= 'a' && c <= 'h'; };
    auto rank = [](char c) { return c >= '1' && c <= '8'; };
    if (!(file(t[0]) && rank(t[1]) && file(t[2]) && rank(t[3])))
        return false;
    return t.size() == 4 || std::string("qrbnQRBN").find(t[4]) != std::string::npos;
}

std::string join(const std::vector<std::string> &t, size_t from, size_t to)
{
    std::string s;
    for (size_t i = from; i < to && i < t.size(); ++i) {
        if (!s.empty())
            s += ' ';
        s += t[i];
    }
    return s;
}

} // namespace

std::vector<std::string> tokenize(const std::string &s)
{
    std::istringstream in(s);
    std::vector<std::string> t;
    for (std::string tok; in >> tok;)
        t.push_back(tok);
    return t;
}

LineKind classify(const std::string &line)
{
    const auto t = tokenize(line);
    if (t.empty())
        return LineKind::Empty;
    const std::string &k = t[0];
    if (k == "id") return LineKind::Id;
    if (k == "uciok") return LineKind::UciOk;
    if (k == "readyok") return LineKind::ReadyOk;
    if (k == "option") return LineKind::Option;
    if (k == "info") return LineKind::Info;
    if (k == "bestmove") return LineKind::BestMove;
    return LineKind::Unknown;
}

bool parseId(const std::string &line, IdLine &out)
{
    const auto t = tokenize(line);
    if (t.size() < 3 || t[0] != "id")
        return false;
    IdLine r;
    if (t[1] == "name")
        r.name = join(t, 2, t.size());
    else if (t[1] == "author")
        r.author = join(t, 2, t.size());
    else
        return false;
    out = std::move(r);
    return true;
}

bool parseOption(const std::string &line, OptionDecl &out)
{
    const auto t = tokenize(line);
    if (t.empty() || t[0] != "option")
        return false;

    static const std::set<std::string> kKeys = {"name", "type", "default", "min", "max", "var"};
    OptionDecl d;
    bool haveName = false, haveType = false;
    std::string typeStr;

    for (size_t i = 1; i < t.size();) {
        if (!kKeys.count(t[i])) {
            ++i;
            continue;
        }
        const std::string key = t[i];
        size_t j = i + 1;
        // Значение — слова до следующего ключа. Для имени/значений допускаем слова,
        // совпадающие с ключами только если их не распознать нельзя (редкость) — берём как ключ.
        while (j < t.size() && !kKeys.count(t[j]))
            ++j;
        const std::string value = join(t, i + 1, j);
        if (key == "name") { d.name = value; haveName = !value.empty(); }
        else if (key == "type") { typeStr = value; haveType = true; }
        else if (key == "default") d.defaultValue = value == "<empty>" ? std::string() : value;
        else if (key == "min") parseLL(value, d.min);
        else if (key == "max") parseLL(value, d.max);
        else if (key == "var") d.vars.push_back(value);
        i = j;
    }
    if (!haveName || !haveType)
        return false;
    if (typeStr == "check") d.type = OptionType::Check;
    else if (typeStr == "spin") d.type = OptionType::Spin;
    else if (typeStr == "combo") d.type = OptionType::Combo;
    else if (typeStr == "button") d.type = OptionType::Button;
    else if (typeStr == "string") d.type = OptionType::String;
    else return false;
    out = std::move(d);
    return true;
}

bool parseInfo(const std::string &line, InfoLine &out)
{
    const auto t = tokenize(line);
    if (t.empty() || t[0] != "info")
        return false;

    InfoLine r;
    auto num = [&](size_t &i, long long &v) {
        if (i + 1 < t.size() && parseLL(t[i + 1], v)) {
            ++i;
            return true;
        }
        return false;
    };

    for (size_t i = 1; i < t.size(); ++i) {
        const std::string &k = t[i];
        long long v = 0;
        if (k == "string") {
            r.text = join(t, i + 1, t.size());
            break;
        } else if (k == "depth" && num(i, v)) r.depth = int(v);
        else if (k == "seldepth" && num(i, v)) r.seldepth = int(v);
        else if (k == "multipv" && num(i, v)) r.multipv = int(std::max(1LL, v));
        else if (k == "nodes" && num(i, v)) r.nodes = std::uint64_t(std::max(0LL, v));
        else if (k == "nps" && num(i, v)) r.nps = std::uint64_t(std::max(0LL, v));
        else if (k == "time" && num(i, v)) r.timeMs = v;
        else if (k == "hashfull" && num(i, v)) r.hashfull = int(v);
        else if (k == "score") {
            if (i + 2 < t.size() && (t[i + 1] == "cp" || t[i + 1] == "mate") && parseLL(t[i + 2], v)) {
                if (t[i + 1] == "cp") {
                    r.scoreCp = int(std::clamp(v, -29000LL, 29000LL));
                    r.mateIn = 0;
                } else {
                    r.mateIn = int(v);
                    r.scoreCp = v > 0 ? 30000 : -30000;
                    if (v == 0) // "mate 0": сторона на ходу уже в мате
                        r.scoreCp = -30000;
                }
                r.hasScore = true;
                i += 2;
                while (i + 1 < t.size() && (t[i + 1] == "lowerbound" || t[i + 1] == "upperbound")) {
                    (t[i + 1] == "lowerbound" ? r.lowerBound : r.upperBound) = true;
                    ++i;
                }
            }
        } else if (k == "currmove" && i + 1 < t.size()) {
            r.currMove = t[++i];
        } else if (k == "pv") {
            r.pv.clear();
            while (i + 1 < t.size() && looksLikeMove(t[i + 1]))
                r.pv.push_back(t[++i]);
        }
        // остальные ключи (tbhits, currmovenumber, refutation, currline, cpuload) пропускаются
    }
    out = std::move(r);
    return true;
}

bool parseBestMove(const std::string &line, BestMoveLine &out)
{
    const auto t = tokenize(line);
    if (t.size() < 2 || t[0] != "bestmove")
        return false;
    BestMoveLine r;
    if (t[1] == "(none)" || t[1] == "0000" || t[1] == "none") {
        r.none = true;
    } else if (looksLikeMove(t[1])) {
        r.move = t[1];
    } else {
        return false;
    }
    for (size_t i = 2; i + 1 < t.size(); ++i)
        if (t[i] == "ponder" && looksLikeMove(t[i + 1]) && t[i + 1] != "0000")
            r.ponder = t[i + 1];
    out = std::move(r);
    return true;
}

std::string buildPosition(const std::string &fen, const std::vector<std::string> &uciMoves)
{
    std::string s = "position ";
    if (fen == Position::kStartFen || fen.empty())
        s += "startpos";
    else
        s += "fen " + fen;
    if (!uciMoves.empty()) {
        s += " moves";
        for (const auto &m : uciMoves)
            s += ' ' + m;
    }
    return s;
}

std::string buildGo(const GoParams &p)
{
    std::string s = "go";
    bool limited = false;
    if (p.depth > 0) { s += " depth " + std::to_string(p.depth); limited = true; }
    if (p.nodes > 0) { s += " nodes " + std::to_string(p.nodes); limited = true; }
    if (p.movetimeMs > 0) { s += " movetime " + std::to_string(p.movetimeMs); limited = true; }
    if (p.wtime >= 0 || p.btime >= 0) {
        if (p.wtime >= 0) s += " wtime " + std::to_string(p.wtime);
        if (p.btime >= 0) s += " btime " + std::to_string(p.btime);
        if (p.winc > 0) s += " winc " + std::to_string(p.winc);
        if (p.binc > 0) s += " binc " + std::to_string(p.binc);
        if (p.movestogo > 0) s += " movestogo " + std::to_string(p.movestogo);
        limited = true;
    }
    if (p.infinite || !limited)
        s += " infinite";
    return s;
}

std::string buildSetOption(const std::string &name, const std::optional<std::string> &value)
{
    std::string s = "setoption name " + name;
    if (value)
        s += " value " + *value;
    return s;
}

} // namespace uci
} // namespace chess
