#include "core/Notation.h"

#include <cctype>

namespace chess {
namespace {

char pieceLetter(PieceType t)
{
    switch (t) {
    case Knight: return 'N';
    case Bishop: return 'B';
    case Rook:   return 'R';
    case Queen:  return 'Q';
    case King:   return 'K';
    default:     return '?';
    }
}

char fileChar(Square s) { return char('a' + fileOf(s)); }
char rankChar(Square s) { return char('1' + rankOf(s)); }

/** SAN без суффикса шаха. `legal` — список легальных ходов позиции. */
std::string sanBody(const Position &pos, Move m, const MoveList &legal)
{
    const Square from = m.from(), to = m.to();
    const PieceType pt = typeOf(pos.pieceOn(from));

    if (pt == King && std::abs(to - from) == 2)
        return to > from ? "O-O" : "O-O-O";

    const bool capture = pos.pieceOn(to) != NoPiece || (pt == Pawn && fileOf(from) != fileOf(to));
    std::string s;
    if (pt == Pawn) {
        if (capture) {
            s += fileChar(from);
            s += 'x';
        }
        s += squareName(to);
        if (m.promotion() != NoPieceType) {
            s += '=';
            s += pieceLetter(m.promotion());
        }
        return s;
    }

    s += pieceLetter(pt);
    bool ambiguous = false, sameFile = false, sameRank = false;
    for (const Move o : legal) {
        if (o == m || o.to() != to || o.from() == from)
            continue;
        if (typeOf(pos.pieceOn(o.from())) != pt)
            continue;
        ambiguous = true;
        sameFile |= fileOf(o.from()) == fileOf(from);
        sameRank |= rankOf(o.from()) == rankOf(from);
    }
    if (ambiguous) {
        if (!sameFile)
            s += fileChar(from);
        else if (!sameRank)
            s += rankChar(from);
        else {
            s += fileChar(from);
            s += rankChar(from);
        }
    }
    if (capture)
        s += 'x';
    s += squareName(to);
    return s;
}

/** Нормализация для сравнения: без 'x', '=', ':', суффиксов; "0" -> "O". */
std::string normalize(std::string s)
{
    // обрезаем пробелы и суффиксы
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.pop_back();
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b])))
        ++b;
    s.erase(0, b);
    if (s.size() > 4 && s.compare(s.size() - 4, 4, "e.p.") == 0)
        s.erase(s.size() - 4);
    while (!s.empty() && (s.back() == '+' || s.back() == '#' || s.back() == '!' || s.back() == '?'))
        s.pop_back();

    std::string out;
    for (char c : s) {
        if (c == 'x' || c == 'X' || c == '=' || c == ':')
            continue; // знак взятия / превращения не участвует в сравнении
        out += c == '0' ? 'O' : c; // дефис оставляем (O-O)
    }
    // O-O в разных регистрах
    if (out == "o-o" || out == "OO")
        out = "O-O";
    if (out == "o-o-o" || out == "OOO")
        out = "O-O-O";
    // Фигура превращения: строчная -> заглавная ("e8q" -> "e8Q")
    if (out.size() >= 3) {
        char &last = out.back();
        const char prev = out[out.size() - 2];
        if ((last == 'q' || last == 'r' || last == 'b' || last == 'n') && prev >= '1' && prev <= '8'
            && (out[0] >= 'a' && out[0] <= 'h'))
            last = char(std::toupper(static_cast<unsigned char>(last)));
    }
    return out;
}

} // namespace

std::string squareName(Square s)
{
    if (!isValidSquare(s))
        return {};
    return {fileChar(s), rankChar(s)};
}

Square squareFromName(const std::string &name)
{
    if (name.size() != 2 || name[0] < 'a' || name[0] > 'h' || name[1] < '1' || name[1] > '8')
        return kNoSquare;
    return makeSquare(name[0] - 'a', name[1] - '1');
}

std::string moveToUci(Move m)
{
    if (m.isNull())
        return "0000";
    std::string s = squareName(m.from()) + squareName(m.to());
    switch (m.promotion()) {
    case Queen:  s += 'q'; break;
    case Rook:   s += 'r'; break;
    case Bishop: s += 'b'; break;
    case Knight: s += 'n'; break;
    default: break;
    }
    return s;
}

std::optional<Move> moveFromUci(const Position &pos, const std::string &uci)
{
    if (uci.size() != 4 && uci.size() != 5)
        return std::nullopt;
    const Square from = squareFromName(uci.substr(0, 2));
    const Square to = squareFromName(uci.substr(2, 2));
    if (from == kNoSquare || to == kNoSquare)
        return std::nullopt;
    PieceType promo = NoPieceType;
    if (uci.size() == 5) {
        switch (std::tolower(static_cast<unsigned char>(uci[4]))) {
        case 'q': promo = Queen; break;
        case 'r': promo = Rook; break;
        case 'b': promo = Bishop; break;
        case 'n': promo = Knight; break;
        default: return std::nullopt;
        }
    }
    const Move m(from, to, promo);
    if (!isLegalMove(pos, m))
        return std::nullopt;
    return m;
}

std::string moveToSan(Position &pos, Move m)
{
    const MoveList legal = generateLegalMoves(pos);
    std::string s = sanBody(pos, m, legal);
    pos.makeMove(m);
    if (pos.inCheck())
        s += generateLegalMoves(pos).empty() ? '#' : '+';
    pos.unmakeMove();
    return s;
}

std::string moveToSan(const Position &pos, Move m)
{
    Position copy(pos);
    return moveToSan(copy, m);
}

std::optional<Move> moveFromSan(const Position &pos, const std::string &san)
{
    const std::string want = normalize(san);
    if (want.empty())
        return std::nullopt;

    const MoveList legal = generateLegalMoves(pos);
    for (const Move m : legal)
        if (normalize(sanBody(pos, m, legal)) == want)
            return m;

    // Запасной вариант: координатная запись "e2e4" / "e7e8q".
    if (auto m = moveFromUci(pos, san))
        return m;
    return std::nullopt;
}

} // namespace chess
