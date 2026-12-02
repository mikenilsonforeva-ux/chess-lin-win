#include "core/Position.h"

#include <cctype>
#include <sstream>

namespace chess {
namespace {

/** Zobrist-ключи: детерминированный генератор splitmix64 (воспроизводимые хэши). */
struct Zobrist
{
    std::uint64_t psq[PieceNB][64];
    std::uint64_t castle[16];
    std::uint64_t ep[8];
    std::uint64_t side;

    Zobrist()
    {
        std::uint64_t x = 0x9E3779B97F4A7C15ULL;
        auto next = [&x]() {
            std::uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        for (auto &row : psq)
            for (auto &k : row)
                k = next();
        for (auto &k : castle)
            k = next();
        for (auto &k : ep)
            k = next();
        side = next();
    }
};

const Zobrist kZ;

/// Какие права рокировки сохраняются, если фигура ушла с клетки / была взята на клетке.
struct CastleMask
{
    int m[64];
    CastleMask()
    {
        for (int &v : m)
            v = AllCastling;
        m[SqA1] = AllCastling & ~WhiteOOO;
        m[SqH1] = AllCastling & ~WhiteOO;
        m[SqE1] = AllCastling & ~(WhiteOO | WhiteOOO);
        m[SqA8] = AllCastling & ~BlackOOO;
        m[SqH8] = AllCastling & ~BlackOO;
        m[SqE8] = AllCastling & ~(BlackOO | BlackOOO);
    }
};
const CastleMask kCastleMask;

Piece charToPiece(char c)
{
    const Color col = std::isupper(static_cast<unsigned char>(c)) ? White : Black;
    switch (std::tolower(static_cast<unsigned char>(c))) {
    case 'p': return makePiece(col, Pawn);
    case 'n': return makePiece(col, Knight);
    case 'b': return makePiece(col, Bishop);
    case 'r': return makePiece(col, Rook);
    case 'q': return makePiece(col, Queen);
    case 'k': return makePiece(col, King);
    default:  return NoPiece;
    }
}

} // namespace

char pieceToChar(Piece p)
{
    static const char *w = "?PNBRQK";
    if (p == NoPiece)
        return '?';
    const char c = w[typeOf(p)];
    return colorOf(p) == White ? c : char(std::tolower(static_cast<unsigned char>(c)));
}

Position::Position()
{
    clear(); // setFen() делает резервную копию *this — члены должны быть инициализированы
    setFen(kStartFen);
}

void Position::clear()
{
    for (auto &p : m_board)
        p = NoPiece;
    for (auto &b : m_byType)
        b = 0;
    for (auto &b : m_byColor)
        b = 0;
    m_stm = White;
    m_castling = 0;
    m_ep = kNoSquare;
    m_halfmove = 0;
    m_fullmove = 1;
    m_key = 0;
    m_history.clear();
}

void Position::put(Square s, Piece p)
{
    m_board[s] = p;
    m_byType[typeOf(p)] |= bit(s);
    m_byColor[colorOf(p)] |= bit(s);
}

void Position::remove(Square s)
{
    const Piece p = m_board[s];
    m_board[s] = NoPiece;
    m_byType[typeOf(p)] &= ~bit(s);
    m_byColor[colorOf(p)] &= ~bit(s);
}

bool Position::epCapturable() const
{
    return m_ep != kNoSquare && (pawnAttacks(!m_stm, m_ep) & pieces(m_stm, Pawn)) != 0;
}

std::uint64_t Position::computeKey() const
{
    std::uint64_t k = 0;
    for (Square s = 0; s < 64; ++s)
        if (m_board[s] != NoPiece)
            k ^= kZ.psq[m_board[s]][s];
    if (m_stm == Black)
        k ^= kZ.side;
    k ^= kZ.castle[m_castling];
    if (epCapturable())
        k ^= kZ.ep[fileOf(m_ep)];
    return k;
}

// --- FEN --------------------------------------------------------------------

bool Position::setFen(const std::string &fen, std::string *error)
{
    auto fail = [&](const std::string &msg) {
        if (error)
            *error = msg;
        return false;
    };

    std::istringstream in(fen);
    std::vector<std::string> f;
    for (std::string tok; in >> tok;)
        f.push_back(tok);
    if (f.size() < 4 || f.size() > 6)
        return fail("FEN must have 4 to 6 fields");

    return [&]() -> bool {
        Position &t = *this;
        // Работаем на копии, чтобы при ошибке не испортить текущую позицию.
        Position backup = t;
        t.clear();
        auto restore = [&](const std::string &msg) {
            t = backup;
            return fail(msg);
        };

        // 1. Расстановка
        std::vector<std::string> ranks;
        {
            std::string cur;
            for (char c : f[0]) {
                if (c == '/') {
                    ranks.push_back(cur);
                    cur.clear();
                } else {
                    cur += c;
                }
            }
            ranks.push_back(cur);
        }
        if (ranks.size() != 8)
            return restore("FEN board must have 8 ranks");
        for (int i = 0; i < 8; ++i) {
            const int rank = 7 - i;
            int file = 0;
            for (char c : ranks[size_t(i)]) {
                if (c >= '1' && c <= '8') {
                    file += c - '0';
                    if (file > 8)
                        return restore("FEN rank is too long");
                } else {
                    const Piece pc = charToPiece(c);
                    if (pc == NoPiece)
                        return restore(std::string("FEN: invalid piece character '") + c + "'");
                    if (file >= 8)
                        return restore("FEN rank is too long");
                    if (typeOf(pc) == Pawn && (rank == 0 || rank == 7))
                        return restore("FEN: pawn on the first or last rank");
                    t.put(makeSquare(file, rank), pc);
                    ++file;
                }
            }
            if (file != 8)
                return restore("FEN rank does not have 8 squares");
        }
        if (popcount(t.pieces(White, King)) != 1 || popcount(t.pieces(Black, King)) != 1)
            return restore("FEN: each side must have exactly one king");

        // 2. Очередь хода
        if (f[1] == "w")
            t.m_stm = White;
        else if (f[1] == "b")
            t.m_stm = Black;
        else
            return restore("FEN: side to move must be 'w' or 'b'");

        // 3. Рокировка (права без короля/ладьи на месте молча отбрасываются)
        if (f[2] != "-") {
            for (char c : f[2]) {
                switch (c) {
                case 'K': t.m_castling |= WhiteOO; break;
                case 'Q': t.m_castling |= WhiteOOO; break;
                case 'k': t.m_castling |= BlackOO; break;
                case 'q': t.m_castling |= BlackOOO; break;
                default: return restore("FEN: invalid castling field");
                }
            }
        }
        if (t.pieceOn(SqE1) != WhiteKing || t.pieceOn(SqH1) != WhiteRook) t.m_castling &= ~WhiteOO;
        if (t.pieceOn(SqE1) != WhiteKing || t.pieceOn(SqA1) != WhiteRook) t.m_castling &= ~WhiteOOO;
        if (t.pieceOn(SqE8) != BlackKing || t.pieceOn(SqH8) != BlackRook) t.m_castling &= ~BlackOO;
        if (t.pieceOn(SqE8) != BlackKing || t.pieceOn(SqA8) != BlackRook) t.m_castling &= ~BlackOOO;

        // 4. En passant (несогласованная клетка молча отбрасывается)
        if (f[3] != "-") {
            if (f[3].size() != 2 || f[3][0] < 'a' || f[3][0] > 'h' || f[3][1] < '1' || f[3][1] > '8')
                return restore("FEN: invalid en passant square");
            const Square ep = makeSquare(f[3][0] - 'a', f[3][1] - '1');
            const int needRank = t.m_stm == White ? 5 : 2;
            if (rankOf(ep) != needRank)
                return restore("FEN: en passant square on wrong rank");
            const Square pawnSq = t.m_stm == White ? ep - 8 : ep + 8;
            if (t.pieceOn(ep) == NoPiece && t.pieceOn(pawnSq) == makePiece(!t.m_stm, Pawn))
                t.m_ep = ep;
        }

        // 5–6. Счётчики
        auto parseNum = [](const std::string &s, int &out) {
            if (s.empty() || s.size() > 6)
                return false;
            for (char c : s)
                if (!std::isdigit(static_cast<unsigned char>(c)))
                    return false;
            out = std::stoi(s);
            return true;
        };
        t.m_halfmove = 0;
        t.m_fullmove = 1;
        if (f.size() >= 5 && !parseNum(f[4], t.m_halfmove))
            return restore("FEN: invalid halfmove clock");
        if (f.size() >= 6 && !parseNum(f[5], t.m_fullmove))
            return restore("FEN: invalid fullmove number");
        if (t.m_fullmove < 1)
            t.m_fullmove = 1;

        // Сторона, не имеющая хода, не может стоять под шахом.
        if (t.isAttacked(t.kingSquare(!t.m_stm), t.m_stm))
            return restore("FEN: the side not to move is in check");

        t.m_key = t.computeKey();
        return true;
    }();
}

std::string Position::fen() const
{
    std::string s;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece p = m_board[makeSquare(file, rank)];
            if (p == NoPiece) {
                ++empty;
                continue;
            }
            if (empty) {
                s += char('0' + empty);
                empty = 0;
            }
            s += pieceToChar(p);
        }
        if (empty)
            s += char('0' + empty);
        if (rank)
            s += '/';
    }
    s += m_stm == White ? " w " : " b ";
    if (m_castling == 0) {
        s += '-';
    } else {
        if (m_castling & WhiteOO) s += 'K';
        if (m_castling & WhiteOOO) s += 'Q';
        if (m_castling & BlackOO) s += 'k';
        if (m_castling & BlackOOO) s += 'q';
    }
    s += ' ';
    if (m_ep == kNoSquare) {
        s += '-';
    } else {
        s += char('a' + fileOf(m_ep));
        s += char('1' + rankOf(m_ep));
    }
    s += ' ' + std::to_string(m_halfmove) + ' ' + std::to_string(m_fullmove);
    return s;
}

// --- Атаки --------------------------------------------------------------------

Bitboard Position::attackersTo(Square s, Bitboard occ) const
{
    return (pawnAttacks(Black, s) & pieces(White, Pawn))
           | (pawnAttacks(White, s) & pieces(Black, Pawn))
           | (knightAttacks(s) & pieces(Knight))
           | (kingAttacks(s) & pieces(King))
           | (bishopAttacks(s, occ) & (pieces(Bishop) | pieces(Queen)))
           | (rookAttacks(s, occ) & (pieces(Rook) | pieces(Queen)));
}

bool Position::isAttacked(Square s, Color by) const
{
    const Bitboard occ = occupied();
    return (pawnAttacks(!by, s) & pieces(by, Pawn))
           || (knightAttacks(s) & pieces(by, Knight))
           || (kingAttacks(s) & pieces(by, King))
           || (bishopAttacks(s, occ) & (pieces(by, Bishop) | pieces(by, Queen)))
           || (rookAttacks(s, occ) & (pieces(by, Rook) | pieces(by, Queen)));
}

Bitboard Position::checkers() const
{
    return attackersTo(kingSquare(m_stm), occupied()) & pieces(!m_stm);
}

bool Position::isLegal(Move m) const
{
    const Color us = m_stm, them = !us;
    const Square from = m.from(), to = m.to();
    const PieceType pt = typeOf(m_board[from]);

    const Square ksq = pt == King ? to : kingSquare(us);
    Bitboard occ = (occupied() ^ bit(from)) | bit(to);
    Bitboard captured = bit(to); // взятая фигура (для не-взятия клетка пуста — безвредно)

    if (pt == Pawn && to == m_ep && fileOf(from) != fileOf(to)) {
        const Square capSq = us == White ? to - 8 : to + 8;
        occ ^= bit(capSq);
        captured |= bit(capSq);
    }

    const Bitboard keep = ~captured;
    if (knightAttacks(ksq) & pieces(them, Knight) & keep)
        return false;
    if (kingAttacks(ksq) & pieces(them, King))
        return false;
    if (pawnAttacks(us, ksq) & pieces(them, Pawn) & keep)
        return false;
    if (bishopAttacks(ksq, occ) & (pieces(them, Bishop) | pieces(them, Queen)) & keep)
        return false;
    if (rookAttacks(ksq, occ) & (pieces(them, Rook) | pieces(them, Queen)) & keep)
        return false;
    return true;
}

// --- make / unmake -------------------------------------------------------------

void Position::makeMove(Move m)
{
    StateInfo st;
    st.move = m;
    st.castling = m_castling;
    st.ep = m_ep;
    st.halfmove = m_halfmove;
    st.key = m_key;

    const Color us = m_stm;
    const Square from = m.from(), to = m.to();
    const Piece pc = m_board[from];
    const PieceType pt = typeOf(pc);
    Piece captured = m_board[to];

    // Убираем из ключа старые ep и права.
    if (epCapturable())
        m_key ^= kZ.ep[fileOf(m_ep)];
    m_key ^= kZ.castle[m_castling];

    ++m_halfmove;
    Square newEp = kNoSquare;

    if (pt == Pawn) {
        m_halfmove = 0;
        if (to == m_ep && captured == NoPiece && fileOf(from) != fileOf(to)) {
            const Square capSq = us == White ? to - 8 : to + 8;
            captured = m_board[capSq];
            m_key ^= kZ.psq[captured][capSq];
            remove(capSq);
        }
        if (std::abs(to - from) == 16)
            newEp = (from + to) / 2;
    }

    if (captured != NoPiece && m_board[to] != NoPiece) { // обычное взятие
        m_key ^= kZ.psq[captured][to];
        remove(to);
    }
    if (captured != NoPiece)
        m_halfmove = 0;
    st.captured = captured;

    // Ход фигуры (с превращением)
    m_key ^= kZ.psq[pc][from];
    remove(from);
    const Piece placed = m.promotion() != NoPieceType ? makePiece(us, m.promotion()) : pc;
    put(to, placed);
    m_key ^= kZ.psq[placed][to];

    // Рокировка: двигаем ладью
    if (pt == King && std::abs(to - from) == 2) {
        const bool kingSide = to > from;
        const Square rFrom = kingSide ? from + 3 : from - 4;
        const Square rTo = kingSide ? from + 1 : from - 1;
        const Piece rook = makePiece(us, Rook);
        remove(rFrom);
        put(rTo, rook);
        m_key ^= kZ.psq[rook][rFrom] ^ kZ.psq[rook][rTo];
    }

    m_castling &= kCastleMask.m[from] & kCastleMask.m[to];
    m_ep = newEp;
    m_stm = !us;
    if (us == Black)
        ++m_fullmove;

    m_key ^= kZ.side;
    m_key ^= kZ.castle[m_castling];
    if (epCapturable())
        m_key ^= kZ.ep[fileOf(m_ep)];

    m_history.push_back(st);
}

void Position::unmakeMove()
{
    const StateInfo st = m_history.back();
    m_history.pop_back();

    const Move m = st.move;
    const Square from = m.from(), to = m.to();
    m_stm = !m_stm;
    const Color us = m_stm;

    const Piece onTo = m_board[to];
    const Piece orig = m.promotion() != NoPieceType ? makePiece(us, Pawn) : onTo;
    remove(to);
    put(from, orig);

    if (typeOf(orig) == King && std::abs(to - from) == 2) {
        const bool kingSide = to > from;
        const Square rFrom = kingSide ? from + 3 : from - 4;
        const Square rTo = kingSide ? from + 1 : from - 1;
        remove(rTo);
        put(rFrom, makePiece(us, Rook));
    }

    if (st.captured != NoPiece) {
        if (typeOf(orig) == Pawn && to == st.ep && fileOf(from) != fileOf(to)) {
            const Square capSq = us == White ? to - 8 : to + 8;
            put(capSq, st.captured);
        } else {
            put(to, st.captured);
        }
    }

    m_castling = st.castling;
    m_ep = st.ep;
    m_halfmove = st.halfmove;
    m_key = st.key;
    if (us == Black)
        --m_fullmove;
}

void Position::makeNullMove()
{
    StateInfo st;
    st.castling = m_castling;
    st.ep = m_ep;
    st.halfmove = m_halfmove;
    st.key = m_key;

    if (epCapturable())
        m_key ^= kZ.ep[fileOf(m_ep)];
    m_ep = kNoSquare;
    m_stm = !m_stm;
    m_key ^= kZ.side;
    m_halfmove = 0; // обрывает поиск повторений через null-ход
    m_history.push_back(st);
}

void Position::unmakeNullMove()
{
    const StateInfo st = m_history.back();
    m_history.pop_back();
    m_stm = !m_stm;
    m_castling = st.castling;
    m_ep = st.ep;
    m_halfmove = st.halfmove;
    m_key = st.key;
}

// --- Повторения / ничьи -----------------------------------------------------------

int Position::repetitionCount() const
{
    int count = 1;
    const int n = int(m_history.size());
    // Позиция на плие j имеет ключ m_history[j].key (до хода j). Сравниваем j = n-2, n-4, ...
    for (int j = n - 2; j >= 0 && n - j <= m_halfmove; j -= 2)
        if (m_history[size_t(j)].key == m_key)
            ++count;
    return count;
}

bool Position::hasInsufficientMaterial() const
{
    if (pieces(Pawn) | pieces(Rook) | pieces(Queen))
        return false;
    const Bitboard n = pieces(Knight), b = pieces(Bishop);
    if (popcount(n) + popcount(b) <= 1)
        return true; // K v K, K+B v K, K+N v K
    if (n == 0)      // только слоны: все на клетках одного цвета
        return (b & kDarkSquares) == b || (b & ~kDarkSquares) == b;
    return false;
}

bool Position::operator==(const Position &o) const
{
    return m_key == o.m_key && m_stm == o.m_stm && m_castling == o.m_castling
           && m_byColor[White] == o.m_byColor[White] && m_byColor[Black] == o.m_byColor[Black]
           && m_ep == o.m_ep;
}

} // namespace chess
