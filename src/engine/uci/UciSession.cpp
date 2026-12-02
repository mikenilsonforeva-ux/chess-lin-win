#include "engine/uci/UciSession.h"

#include "core/Notation.h"
#include "engine/EngineConfig.h"

#include <algorithm>
#include <cctype>

namespace chess {
namespace {

bool iequals(const std::string &a, const std::string &b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

} // namespace

UciSession::UciSession(Callbacks cb) : m_cb(std::move(cb)) {}

void UciSession::send(const std::string &cmd)
{
    if (m_cb.send)
        m_cb.send(cmd);
}

void UciSession::setReadyNotify(bool ready)
{
    if (m_notifiedReady == ready)
        return;
    m_notifiedReady = ready;
    if (m_cb.onReadyChanged)
        m_cb.onReadyChanged(ready);
}

const uci::OptionDecl *UciSession::findOption(const std::string &name) const
{
    for (const auto &o : m_options)
        if (iequals(o.name, name))
            return &o;
    return nullptr;
}

// ---------------------------------------------------------------- жизненный цикл

void UciSession::begin(std::int64_t nowMs)
{
    m_now = nowMs;
    m_quitting = false;
    m_name.clear();
    m_author.clear();
    m_options.clear();
    m_active.reset();
    m_pending.reset();
    m_readyExpected = 0;
    m_stopSent = false;
    m_newGameAfterSearch = false;
    m_haveInfo = false;
    setReadyNotify(false);
    m_state = State::Handshake;
    m_deadlineMs = nowMs + kHandshakeTimeoutMs;
    send("uci");
}

void UciSession::quit()
{
    m_quitting = true;
    m_deadlineMs = 0;
    m_active.reset();
    m_pending.reset();
    send("quit");
}

void UciSession::fail(const std::string &message, bool killProcess)
{
    m_state = State::Failed;
    m_active.reset();
    m_pending.reset();
    m_deadlineMs = 0;
    m_readyExpected = 0;
    setReadyNotify(false);
    if (killProcess && m_cb.kill)
        m_cb.kill();
    if (m_cb.onError)
        m_cb.onError(message);
}

void UciSession::processExited(const std::string &reason)
{
    if (m_quitting) {
        m_state = State::Idle;
        m_deadlineMs = 0;
        setReadyNotify(false);
        return;
    }
    if (m_state == State::Idle || m_state == State::Failed)
        return;
    fail("Engine process exited unexpectedly: " + reason, false);
}

void UciSession::checkTimeouts(std::int64_t nowMs)
{
    m_now = nowMs;
    if (m_deadlineMs == 0 || nowMs < m_deadlineMs)
        return;
    switch (m_state) {
    case State::Handshake:
    case State::Syncing:
        fail("Engine did not respond (uciok/readyok) within " + std::to_string(kHandshakeTimeoutMs / 1000) + " s", true);
        break;
    case State::Searching:
        if (!m_stopSent) {
            send("stop");
            m_stopSent = true;
            m_deadlineMs = nowMs + kStopGraceMs;
        } else {
            fail("Engine did not answer 'stop' in time", true);
        }
        break;
    default:
        m_deadlineMs = 0;
        break;
    }
}

// ---------------------------------------------------------------- запросы

bool UciSession::setPosition(const std::string &fen, const std::vector<std::string> &uciMoves, std::string *error)
{
    Position p;
    std::string err;
    if (!p.setFen(fen, &err)) {
        if (error)
            *error = "Invalid position: " + err;
        return false;
    }
    for (const auto &u : uciMoves) {
        const auto m = moveFromUci(p, u);
        if (!m) {
            if (error)
                *error = "Illegal move in position: " + u;
            return false;
        }
        p.makeMove(*m);
    }
    m_fen = fen;
    m_moves = uciMoves;
    m_pos = std::move(p);
    return true;
}

GoParams UciSession::withDefaults(const GoParams &p) const
{
    GoParams r = p;
    const bool limited = r.depth > 0 || r.nodes > 0 || r.movetimeMs > 0 || r.infinite || r.wtime >= 0 || r.btime >= 0;
    if (!limited)
        r.movetimeMs = r.purpose == SearchPurpose::Hint ? kHintTimeMs : m_defaultMoveTimeMs;
    return r;
}

std::uint64_t UciSession::go(const GoParams &params, std::int64_t nowMs)
{
    m_now = nowMs;
    Request r;
    r.id = ++m_lastId;
    r.params = withDefaults(params);
    r.fen = m_fen;
    r.moves = m_moves;
    r.position = m_pos;

    switch (m_state) {
    case State::Ready:
        startSearch(std::move(r), nowMs);
        break;
    case State::Searching:
        m_pending = std::move(r); // новый запрос вытесняет прежний «ожидающий»
        if (!m_stopSent) {
            send("stop");
            m_stopSent = true;
            m_deadlineMs = nowMs + kStopGraceMs;
        }
        break;
    case State::Handshake:
    case State::Syncing:
        m_pending = std::move(r);
        break;
    case State::Idle:
    case State::Failed:
        if (m_cb.onError)
            m_cb.onError("Engine is not running");
        break;
    }
    return m_lastId;
}

void UciSession::startSearch(Request r, std::int64_t nowMs)
{
    send(uci::buildPosition(r.fen, r.moves));
    send(uci::buildGo(r.params));

    m_deadlineMs = 0;
    if (r.params.movetimeMs > 0 && !r.params.infinite) {
        m_deadlineMs = nowMs + r.params.movetimeMs + kSearchGraceMs;
    } else if (r.params.wtime >= 0 || r.params.btime >= 0) {
        const int remaining = r.position.sideToMove() == White ? r.params.wtime : r.params.btime;
        if (remaining >= 0)
            m_deadlineMs = nowMs + remaining + kSearchGraceMs;
    }
    m_active = std::move(r);
    m_state = State::Searching;
    m_stopSent = false;
    m_haveInfo = false;
    m_lastInfo = EngineInfo();
}

void UciSession::stop()
{
    m_pending.reset(); // stop отменяет и ожидающие запросы
    if (m_state == State::Searching && !m_stopSent) {
        send("stop");
        m_stopSent = true;
        m_deadlineMs = m_now + kStopGraceMs;
    }
}

void UciSession::newGame()
{
    m_pending.reset();
    switch (m_state) {
    case State::Ready:
        send("ucinewgame");
        syncWait();
        break;
    case State::Searching:
        m_newGameAfterSearch = true;
        stop();
        break;
    default:
        m_newGameAfterSearch = true; // выполнится при первой готовности
        break;
    }
}

void UciSession::setOption(const std::string &name, const std::optional<std::string> &value)
{
    if (m_savedOptions.find(name) == m_savedOptions.end())
        m_optionOrder.push_back(name);
    m_savedOptions[name] = value;
    if (m_state == State::Ready && flushOptions())
        syncWait();
    // В остальных состояниях значение будет отправлено при ближайшей готовности.
}

bool UciSession::flushOptions()
{
    bool sent = false;
    for (const auto &name : m_optionOrder) {
        const auto it = m_savedOptions.find(name);
        if (it == m_savedOptions.end())
            continue;
        // Движок объявил список опций — неизвестные не отправляем.
        if (!m_options.empty() && !findOption(name))
            continue;
        send(uci::buildSetOption(name, it->second));
        sent = true;
    }
    m_savedOptions.clear();
    m_optionOrder.clear();
    return sent;
}

void UciSession::syncWait()
{
    ++m_readyExpected;
    m_state = State::Syncing;
    m_deadlineMs = m_now + kHandshakeTimeoutMs;
    send("isready");
}

void UciSession::becomeReady(std::int64_t nowMs)
{
    m_state = State::Ready;
    m_deadlineMs = 0;
    m_stopSent = false;
    setReadyNotify(true);

    if (m_newGameAfterSearch) {
        m_newGameAfterSearch = false;
        send("ucinewgame");
        syncWait();
        return;
    }
    if (flushOptions()) {
        syncWait();
        return;
    }
    if (m_pending) {
        Request r = std::move(*m_pending);
        m_pending.reset();
        startSearch(std::move(r), nowMs);
    }
}

// ---------------------------------------------------------------- ввод от движка

void UciSession::feed(const std::string &line, std::int64_t nowMs)
{
    m_now = nowMs;
    switch (uci::classify(line)) {
    case uci::LineKind::Id: {
        uci::IdLine id;
        if (m_state == State::Handshake && uci::parseId(line, id)) {
            if (!id.name.empty()) m_name = id.name;
            if (!id.author.empty()) m_author = id.author;
        }
        break;
    }
    case uci::LineKind::Option: {
        uci::OptionDecl d;
        if (m_state == State::Handshake && uci::parseOption(line, d))
            m_options.push_back(std::move(d));
        break;
    }
    case uci::LineKind::UciOk:
        if (m_state == State::Handshake) {
            if (m_cb.onHandshake)
                m_cb.onHandshake();
            flushOptions();
            syncWait();
        }
        break;
    case uci::LineKind::ReadyOk:
        if (m_readyExpected > 0)
            --m_readyExpected;
        if (m_readyExpected == 0 && m_state == State::Syncing)
            becomeReady(nowMs);
        break;
    case uci::LineKind::Info: {
        uci::InfoLine info;
        if (m_state == State::Searching && uci::parseInfo(line, info))
            handleInfo(info);
        break;
    }
    case uci::LineKind::BestMove: {
        uci::BestMoveLine bm;
        if (uci::parseBestMove(line, bm))
            handleBestMove(bm, nowMs);
        break;
    }
    default:
        break; // неизвестные строки (copyprotection, registration и пр.) игнорируем
    }
}

std::vector<Move> UciSession::convertPv(const Position &base, const std::vector<std::string> &pv) const
{
    Position p = base;
    std::vector<Move> out;
    for (const auto &s : pv) {
        const auto m = moveFromUci(p, s);
        if (!m)
            break; // обрезаем PV по первому нелегальному ходу
        out.push_back(*m);
        p.makeMove(*m);
    }
    return out;
}

void UciSession::handleInfo(const uci::InfoLine &info)
{
    if (!m_active || m_pending)
        return; // поиск уже вытеснен — промежуточные данные не нужны
    if (info.multipv != 1 || !info.hasScore || info.depth <= 0 || info.lowerBound || info.upperBound)
        return;

    EngineInfo e;
    e.requestId = m_active->id;
    e.depth = info.depth;
    e.seldepth = info.seldepth;
    e.multipv = 1;
    e.scoreCp = info.scoreCp;
    e.mateIn = info.mateIn;
    e.nodes = info.nodes;
    e.timeMs = info.timeMs;
    e.nps = info.nps != 0 ? info.nps
                           : (info.timeMs > 0 ? info.nodes * 1000 / std::uint64_t(info.timeMs) : 0);
    e.pv = convertPv(m_active->position, info.pv);

    m_lastInfo = e;
    m_haveInfo = true;
    if (m_cb.onInfo)
        m_cb.onInfo(e);
}

void UciSession::handleBestMove(const uci::BestMoveLine &bm, std::int64_t nowMs)
{
    if (m_state != State::Searching || !m_active)
        return; // «лишний» bestmove (например, после kill/перезапуска) — игнорируем

    const Request act = std::move(*m_active);
    m_active.reset();
    const bool superseded = m_pending.has_value() || act.id != m_lastId;

    if (!superseded) {
        Move move;
        bool ok = true;
        if (!bm.none) {
            const auto m = moveFromUci(act.position, bm.move);
            if (m)
                move = *m;
            else
                ok = false;
        }
        if (!ok) {
            if (m_cb.onError)
                m_cb.onError("Engine returned an illegal move: " + bm.move);
        } else {
            Move ponder;
            if (!bm.ponder.empty() && !move.isNull()) {
                Position after = act.position;
                after.makeMove(move);
                if (const auto pm = moveFromUci(after, bm.ponder))
                    ponder = *pm;
            }

            EngineInfo info = m_haveInfo ? m_lastInfo : EngineInfo();
            info.requestId = act.id;
            if (info.pv.empty() && !move.isNull())
                info.pv.push_back(move);

            if (act.params.purpose == SearchPurpose::Analysis) {
                AnalysisInfo a;
                static_cast<EngineInfo &>(a) = info;
                a.bestMove = move;
                a.final = true;
                if (m_cb.onAnalysis)
                    m_cb.onAnalysis(a);
            } else {
                BestMoveInfo b;
                b.requestId = act.id;
                b.move = move;
                b.ponder = ponder;
                b.score = info.scoreCp;
                b.mateIn = info.mateIn;
                b.pv = info.pv;
                b.depth = info.depth;
                b.seldepth = info.seldepth;
                b.nodes = info.nodes;
                b.timeMs = info.timeMs;
                if (m_cb.onBestMove)
                    m_cb.onBestMove(b);
            }
        }
    }
    becomeReady(nowMs);
}

} // namespace chess
