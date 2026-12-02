#include "core/Pgn.h"

#include "core/Notation.h"

#include <cctype>

namespace chess {

std::string PgnGame::tag(const std::string &name) const
{
    for (const auto &t : tags)
        if (t.first == name)
            return t.second;
    return {};
}

void PgnGame::setTag(const std::string &name, const std::string &value)
{
    for (auto &t : tags)
        if (t.first == name) {
            t.second = value;
            return;
        }
    tags.emplace_back(name, value);
}

namespace {

bool isSpace(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

std::string trim(const std::string &s)
{
    size_t b = 0, e = s.size();
    while (b < e && isSpace(s[b])) ++b;
    while (e > b && isSpace(s[e - 1])) --e;
    return s.substr(b, e - b);
}

void appendComment(std::string &dst, const std::string &text)
{
    if (text.empty())
        return;
    if (!dst.empty())
        dst += ' ';
    dst += text;
}

class Parser
{
public:
    explicit Parser(const std::string &s) : m_s(s) {}

    std::vector<PgnGame> parseAll(std::vector<std::string> *errors)
    {
        std::vector<PgnGame> games;
        int index = 0;
        while (true) {
            skipSpace();
            if (eof())
                break;
            ++index;
            PgnGame g;
            std::string err;
            if (parseGame(g, err)) {
                games.push_back(std::move(g));
            } else {
                if (errors)
                    errors->push_back("Game " + std::to_string(index) + ": " + err);
                resync();
            }
        }
        return games;
    }

    bool parseOne(PgnGame &g, std::string &err)
    {
        skipSpace();
        if (eof()) {
            err = "no game found";
            return false;
        }
        return parseGame(g, err);
    }

private:
    const std::string &m_s;
    size_t m_i = 0;
    std::string m_result; ///< результат, прочитанный из movetext

    bool eof() const { return m_i >= m_s.size(); }
    void skipSpace()
    {
        while (!eof() && isSpace(m_s[m_i]))
            ++m_i;
    }
    bool atLineStart() const { return m_i == 0 || m_s[m_i - 1] == '\n'; }

    /** После ошибки: переходим к следующей строке, начинающейся с '['. */
    void resync()
    {
        size_t p = m_s.find("\n[", m_i);
        m_i = p == std::string::npos ? m_s.size() : p + 1;
    }

    bool parseTag(std::string &name, std::string &value, std::string &err)
    {
        ++m_i; // '['
        skipSpace();
        const size_t b = m_i;
        while (!eof() && !isSpace(m_s[m_i]) && m_s[m_i] != '"' && m_s[m_i] != ']')
            ++m_i;
        name = m_s.substr(b, m_i - b);
        skipSpace();
        if (eof() || m_s[m_i] != '"') {
            err = "malformed tag pair '" + name + "'";
            return false;
        }
        ++m_i;
        value.clear();
        while (!eof() && m_s[m_i] != '"') {
            if (m_s[m_i] == '\\' && m_i + 1 < m_s.size()) {
                ++m_i;
            }
            value += m_s[m_i++];
        }
        if (eof()) {
            err = "unterminated tag value";
            return false;
        }
        ++m_i; // закрывающая кавычка
        skipSpace();
        if (eof() || m_s[m_i] != ']') {
            err = "missing ']' in tag pair '" + name + "'";
            return false;
        }
        ++m_i;
        return true;
    }

    bool parseGame(PgnGame &g, std::string &err)
    {
        m_result.clear();
        while (true) {
            skipSpace();
            if (eof() || m_s[m_i] != '[')
                break;
            std::string name, value;
            if (!parseTag(name, value, err))
                return false;
            g.tags.emplace_back(name, value);
        }

        const std::string fen = g.tag("FEN");
        if (!fen.empty()) {
            Position test;
            std::string e;
            if (!test.setFen(fen, &e)) {
                err = "invalid FEN tag: " + e;
                return false;
            }
            g.startFen = fen;
        }

        Position start;
        start.setFen(g.startFen);
        if (!parseLine(start, g.moves, 0, err))
            return false;
        g.result = !m_result.empty() ? m_result : (g.tag("Result").empty() ? "*" : g.tag("Result"));
        return true;
    }

    std::string readComment()
    {
        std::string text;
        if (m_s[m_i] == '{') {
            ++m_i;
            while (!eof() && m_s[m_i] != '}')
                text += m_s[m_i++];
            if (!eof())
                ++m_i;
        } else { // ';' до конца строки
            ++m_i;
            while (!eof() && m_s[m_i] != '\n')
                text += m_s[m_i++];
        }
        return trim(text);
    }

    /**
     * Читает линию ходов, начиная с позиции `pos`. На depth 0 заканчивается на
     * результате / следующем заголовке / конце текста; на depth > 0 — на ')'.
     */
    bool parseLine(Position pos, std::vector<PgnMove> &line, int depth, std::string &err)
    {
        Position prev = pos; // позиция перед последним ходом линии
        std::string pendingBefore;

        while (true) {
            skipSpace();
            if (eof()) {
                if (depth > 0) {
                    err = "unterminated variation";
                    return false;
                }
                return true;
            }
            const char c = m_s[m_i];

            if (c == '{' || c == ';') {
                const std::string text = readComment();
                if (line.empty())
                    appendComment(pendingBefore, text);
                else
                    appendComment(line.back().comment, text);
                continue;
            }
            if (c == '%' && atLineStart()) {
                while (!eof() && m_s[m_i] != '\n')
                    ++m_i;
                continue;
            }
            if (c == '[') {
                if (depth == 0)
                    return true; // заголовок следующей партии
                err = "unexpected '[' inside a variation";
                return false;
            }
            if (c == '(') {
                if (line.empty()) {
                    err = "variation without a preceding move";
                    return false;
                }
                ++m_i;
                std::vector<PgnMove> var;
                if (!parseLine(prev, var, depth + 1, err))
                    return false;
                if (!var.empty())
                    line.back().variations.push_back(std::move(var));
                continue;
            }
            if (c == ')') {
                if (depth == 0) {
                    err = "unexpected ')'";
                    return false;
                }
                ++m_i;
                return true;
            }
            if (c == '$') {
                ++m_i;
                std::string num;
                while (!eof() && std::isdigit(static_cast<unsigned char>(m_s[m_i])))
                    num += m_s[m_i++];
                if (!num.empty() && !line.empty())
                    line.back().nags.push_back(std::stoi(num));
                continue;
            }
            if (c == '*') {
                ++m_i;
                if (depth == 0) {
                    m_result = "*";
                    return true;
                }
                continue;
            }
            if (c == '}' || c == ']') { // лишний закрывающий символ — пропускаем
                ++m_i;
                continue;
            }

            // --- токен ---
            const size_t b = m_i;
            while (!eof() && !isSpace(m_s[m_i]) && m_s[m_i] != '{' && m_s[m_i] != '}'
                   && m_s[m_i] != '(' && m_s[m_i] != ')' && m_s[m_i] != ';')
                ++m_i;
            std::string tok = m_s.substr(b, m_i - b);

            if (tok == "1-0" || tok == "0-1" || tok == "1/2-1/2" || tok == "1/2") {
                if (depth == 0) {
                    m_result = tok == "1/2" ? "1/2-1/2" : tok;
                    return true;
                }
                continue;
            }

            // Номер хода: "12." / "12..." / "12.e4"
            size_t k = 0;
            while (k < tok.size() && std::isdigit(static_cast<unsigned char>(tok[k])))
                ++k;
            if (k > 0 && k < tok.size() && tok[k] == '.') {
                while (k < tok.size() && tok[k] == '.')
                    ++k;
                tok = tok.substr(k);
                if (tok.empty())
                    continue;
            } else if (k == tok.size() && k > 0) {
                continue; // одинокое число
            } else if (tok.find_first_not_of('.') == std::string::npos) {
                continue; // "..."
            }

            // Аннотации !, ?, !!, ??, !?, ?! -> NAG
            int nag = 0;
            {
                size_t e = tok.size();
                while (e > 0 && (tok[e - 1] == '!' || tok[e - 1] == '?'))
                    --e;
                const std::string ann = tok.substr(e);
                tok.resize(e);
                if (ann == "!") nag = 1;
                else if (ann == "?") nag = 2;
                else if (ann == "!!") nag = 3;
                else if (ann == "??") nag = 4;
                else if (ann == "!?") nag = 5;
                else if (ann == "?!") nag = 6;
            }
            if (tok.empty())
                continue;

            const auto mv = moveFromSan(pos, tok);
            if (!mv) {
                err = "illegal or unreadable move '" + tok + "' at move " + std::to_string(pos.fullmoveNumber())
                      + (pos.sideToMove() == White ? "." : "...");
                return false;
            }
            PgnMove pm;
            pm.move = *mv;
            pm.san = moveToSan(pos, *mv);
            pm.commentBefore = pendingBefore;
            pendingBefore.clear();
            if (nag)
                pm.nags.push_back(nag);
            prev = pos;
            pos.makeMove(*mv);
            line.push_back(std::move(pm));
        }
    }
};

// --- Запись -----------------------------------------------------------------

std::string escapeTag(const std::string &v)
{
    std::string out;
    for (char c : v) {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c;
    }
    return out;
}

std::string sanitizeComment(const std::string &c)
{
    std::string out;
    for (char ch : c)
        out += (ch == '}') ? ')' : (ch == '\n' || ch == '\r') ? ' ' : ch;
    return out;
}

void writeLine(std::vector<std::string> &tokens, const std::vector<PgnMove> &line, Position pos)
{
    bool needNumber = true;
    for (const PgnMove &m : line) {
        if (!m.commentBefore.empty()) {
            tokens.push_back("{" + sanitizeComment(m.commentBefore) + "}");
            needNumber = true;
        }
        const Color side = pos.sideToMove();
        const int number = pos.fullmoveNumber();
        if (side == White)
            tokens.push_back(std::to_string(number) + ".");
        else if (needNumber)
            tokens.push_back(std::to_string(number) + "...");
        tokens.push_back(m.san);
        needNumber = false;

        for (int nag : m.nags)
            tokens.push_back("$" + std::to_string(nag));
        if (!m.comment.empty()) {
            tokens.push_back("{" + sanitizeComment(m.comment) + "}");
            needNumber = true;
        }
        for (const auto &var : m.variations) {
            const size_t first = tokens.size();
            writeLine(tokens, var, pos); // pos — позиция ПЕРЕД этим ходом
            if (tokens.size() > first) {
                tokens[first] = "(" + tokens[first];
                tokens.back() += ")";
            }
            needNumber = true;
        }
        pos.makeMove(m.move);
    }
}

} // namespace

std::vector<PgnGame> parsePgn(const std::string &text, std::vector<std::string> *errors)
{
    Parser p(text);
    return p.parseAll(errors);
}

bool parsePgnGame(const std::string &text, PgnGame &out, std::string *error)
{
    Parser p(text);
    std::string err;
    PgnGame g;
    if (!p.parseOne(g, err)) {
        if (error)
            *error = err;
        return false;
    }
    out = std::move(g);
    return true;
}

std::string writePgn(const PgnGame &game)
{
    static const char *roster[7] = {"Event", "Site", "Date", "Round", "White", "Black", "Result"};
    std::string out;

    auto emit = [&](const std::string &name, const std::string &value) {
        out += "[" + name + " \"" + escapeTag(value) + "\"]\n";
    };

    for (const char *name : roster) {
        std::string v = game.tag(name);
        if (std::string(name) == "Result")
            v = game.result;
        if (v.empty())
            v = std::string(name) == "Date" ? "????.??.??" : "?";
        emit(name, v);
    }
    const bool customStart = game.startFen != Position::kStartFen;
    for (const auto &t : game.tags) {
        bool isRoster = false;
        for (const char *name : roster)
            isRoster |= t.first == name;
        if (isRoster || t.first == "FEN" || t.first == "SetUp")
            continue;
        emit(t.first, t.second);
    }
    if (customStart) {
        emit("SetUp", "1");
        emit("FEN", game.startFen);
    }
    out += '\n';

    Position start;
    start.setFen(game.startFen);
    std::vector<std::string> tokens;
    writeLine(tokens, game.moves, start);
    tokens.push_back(game.result);

    std::string lineBuf;
    for (const std::string &t : tokens) {
        if (!lineBuf.empty() && lineBuf.size() + 1 + t.size() > 80) {
            out += lineBuf + '\n';
            lineBuf.clear();
        }
        if (!lineBuf.empty())
            lineBuf += ' ';
        lineBuf += t;
    }
    out += lineBuf + "\n";
    return out;
}

PgnGame toPgn(const Game &game)
{
    PgnGame g;
    g.tags = game.tags;
    g.startFen = game.startFen();
    Position p;
    p.setFen(g.startFen);
    for (const Move m : game.line()) {
        PgnMove pm;
        pm.move = m;
        pm.san = moveToSan(p, m);
        p.makeMove(m);
        g.moves.push_back(std::move(pm));
    }
    // Итог: при курсоре в конце линии учитываем сдачу/ничью по согласию.
    g.result = resultString(game.currentPly() == game.totalPlies() ? game.outcome().result
                                                                   : outcomeOf(p).result);
    return g;
}

bool fromPgn(const PgnGame &pgn, Game &game, std::string *error)
{
    Game tmp;
    if (!tmp.reset(pgn.startFen, error))
        return false;
    for (const PgnMove &m : pgn.moves) {
        if (!tmp.play(m.move)) {
            if (error)
                *error = "illegal move in PGN line: " + m.san;
            return false;
        }
    }
    tmp.tags = pgn.tags;
    game = std::move(tmp);
    return true;
}

} // namespace chess
