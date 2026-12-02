#include "core/Game.h"

#include "core/Notation.h"

namespace chess {

Outcome outcomeOf(const Position &pos)
{
    Outcome o;
    if (generateLegalMoves(pos).empty()) {
        if (pos.inCheck()) {
            o.result = pos.sideToMove() == White ? GameResult::BlackWins : GameResult::WhiteWins;
            o.reason = Termination::Checkmate;
        } else {
            o.result = GameResult::Draw;
            o.reason = Termination::Stalemate;
        }
        return o;
    }
    if (pos.hasInsufficientMaterial()) {
        o.result = GameResult::Draw;
        o.reason = Termination::InsufficientMaterial;
    } else if (pos.repetitionCount() >= 3) {
        o.result = GameResult::Draw;
        o.reason = Termination::ThreefoldRepetition;
    } else if (pos.isFiftyMoveDraw()) {
        o.result = GameResult::Draw;
        o.reason = Termination::FiftyMoveRule;
    }
    return o;
}

std::string resultString(GameResult r)
{
    switch (r) {
    case GameResult::WhiteWins: return "1-0";
    case GameResult::BlackWins: return "0-1";
    case GameResult::Draw:      return "1/2-1/2";
    case GameResult::Ongoing:   break;
    }
    return "*";
}

Game::Game() : m_startFen(Position::kStartFen) {}

bool Game::reset(const std::string &fen, std::string *error)
{
    Position p;
    if (!p.setFen(fen, error))
        return false;
    m_pos = p;
    m_startFen = p.fen();
    m_line.clear();
    m_cursor = 0;
    m_manual = Outcome();
    m_manualAtPly = -1;
    return true;
}

bool Game::play(Move m)
{
    if (isFinished() || !isLegalMove(m_pos, m))
        return false;
    if (m_cursor < int(m_line.size())) {
        if (m_line[size_t(m_cursor)] != m)
            m_line.resize(size_t(m_cursor)); // новая ветка — redo-хвост отбрасывается
    }
    if (m_cursor == int(m_line.size()))
        m_line.push_back(m);
    m_pos.makeMove(m);
    ++m_cursor;
    return true;
}

bool Game::undo()
{
    if (!canUndo())
        return false;
    m_pos.unmakeMove();
    --m_cursor;
    return true;
}

bool Game::redo()
{
    if (!canRedo())
        return false;
    m_pos.makeMove(m_line[size_t(m_cursor)]);
    ++m_cursor;
    return true;
}

bool Game::goToPly(int ply)
{
    if (ply < 0 || ply > totalPlies())
        return false;
    while (m_cursor > ply)
        undo();
    while (m_cursor < ply)
        redo();
    return true;
}

Position Game::positionAtPly(int ply) const
{
    Position p;
    p.setFen(m_startFen);
    for (int i = 0; i < ply && i < int(m_line.size()); ++i)
        p.makeMove(m_line[size_t(i)]);
    return p;
}

std::vector<std::string> Game::sanMoves() const
{
    std::vector<std::string> out;
    out.reserve(m_line.size());
    Position p;
    p.setFen(m_startFen);
    for (const Move m : m_line) {
        out.push_back(moveToSan(p, m));
        p.makeMove(m);
    }
    return out;
}

Outcome Game::outcome() const
{
    if (m_manualAtPly == m_cursor && m_manual.finished())
        return m_manual;
    return outcomeOf(m_pos);
}

void Game::resign(Color loser)
{
    m_manual.result = loser == White ? GameResult::BlackWins : GameResult::WhiteWins;
    m_manual.reason = Termination::Resignation;
    m_manualAtPly = m_cursor;
}

void Game::agreeDraw()
{
    m_manual.result = GameResult::Draw;
    m_manual.reason = Termination::DrawAgreement;
    m_manualAtPly = m_cursor;
}

} // namespace chess
