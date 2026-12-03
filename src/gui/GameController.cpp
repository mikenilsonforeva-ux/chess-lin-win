#include "gui/GameController.h"

#include "config/AppSettings.h"
#include "config/Logging.h"
#include "core/Notation.h"
#include "engine/EngineConfig.h"

#include <QApplication>

#include <algorithm>

namespace chess {

namespace {
// Движок нельзя удалять синхронно: вызов может идти из его собственного сигнала.
void retireEngine(std::unique_ptr<IEngine> &e, QObject *ctx)
{
    if (!e)
        return;
    e->disconnect(ctx);
    e->shutdown();
    e.release()->deleteLater();
}
} // namespace

GameController::GameController(AppSettings &settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_manager(settings, this)
{
    IEngine::registerMetaTypes();
    m_gameAnalyzer = new GameAnalyzer(this);
    connect(m_gameAnalyzer, &GameAnalyzer::progress, this, &GameController::analysisProgress);
    connect(m_gameAnalyzer, &GameAnalyzer::finished, this, [this](const AnalysisResult &r, bool cancelled) {
        m_analysis = r;
        emit analysisFinished(r, cancelled);
    });
    connect(m_gameAnalyzer, &GameAnalyzer::failed, this, [this](const QString &m) {
        emit notice(tr("Analysis failed: %1").arg(m));
        emit analysisFinished({}, true);
    });
}

GameController::~GameController()
{
    if (m_play)
        m_play->shutdown();
    if (m_live)
        m_live->shutdown();
}

QString GameController::playEngineName() const
{
    return m_play ? m_play->name() : m_manager.choices().value(0).title;
}

bool GameController::humanCanMove(Color c) const
{
    if (m_game.isFinished())
        return false;
    if (m_game.position().sideToMove() != c)
        return false;
    if (m_mode == Mode::TwoPlayers)
        return true;
    return c == m_human && m_game.currentPly() == m_game.totalPlies() && !m_thinking;
}

// ---------------------------------------------------------------- движки

void GameController::connectEngine(IEngine *e, bool live)
{
    connect(e, &IEngine::bestMoveReady, this, [this, live](const BestMoveInfo &b) {
        if (!live)
            onBestMove(b);
    });
    connect(e, &IEngine::infoUpdated, this, [this, live](const EngineInfo &i) {
        if (live) {
            if (i.requestId != m_liveId)
                return;
            const Position pos = m_game.position();
            Position tmp = pos;
            QStringList san;
            for (const Move &m : i.pv) {
                if (!generateLegalMoves(tmp).contains(m))
                    break;
                san << QString::fromStdString(moveToSan(tmp, m));
                tmp.makeMove(m);
                if (san.size() >= 8)
                    break;
            }
            const Color stm = pos.sideToMove();
            emit liveEval(toWhitePov(i.scoreCp, stm), toWhitePov(i.mateIn, stm), i.depth, san.join(QLatin1Char(' ')));
        } else if (i.requestId == m_playId) {
            m_lastEngineScore = i.mateIn != 0 ? (i.mateIn > 0 ? 10000 : -10000) : i.scoreCp;
        }
    });
    connect(e, &IEngine::errorOccurred, this, [this, live](const QString &m) { onEngineError(m, live); });
}

IEngine *GameController::ensurePlay()
{
    if (!m_play) {
        QString reason;
        m_play = m_manager.createPlayEngine(this, &reason);
        connectEngine(m_play.get(), false);
        m_play->start();
        if (!reason.isEmpty())
            emit notice(reason);
    }
    return m_play.get();
}

IEngine *GameController::ensureLive()
{
    if (!m_live) {
        QString reason;
        m_live = m_manager.createAnalysisEngine(this, &reason);
        connectEngine(m_live.get(), true);
        m_live->start();
        if (!reason.isEmpty())
            emit notice(reason);
    }
    return m_live.get();
}

void GameController::reloadEngines()
{
    invalidateEngineRequests();
    retireEngine(m_play, this);
    retireEngine(m_live, this);
    m_playFallbackDone = false;
    emit notice(tr("Engine settings applied"));
    if (m_liveOn)
        restartLiveAnalysis();
    maybeRequestEngineMove();
}

void GameController::onEngineError(const QString &msg, bool live)
{
    qCWarning(lcEngine) << "engine error:" << msg;
    emit notice(tr("Engine error: %1").arg(msg));
    if (live) {
        // Анализ — необязательная функция: просто выключаем.
        retireEngine(m_live, this);
        if (m_liveOn) {
            m_liveOn = false;
            m_liveId = 0;
            emit liveAnalysisStopped();
        }
        return;
    }
    // Сбой движка-соперника: один раз переключаемся на встроенный и продолжаем партию.
    const bool wasThinking = m_thinking;
    invalidateEngineRequests();
    retireEngine(m_play, this);
    if (!m_playFallbackDone) {
        m_playFallbackDone = true;
        m_play = m_manager.create(kBuiltinEngineId, this);
        connectEngine(m_play.get(), false);
        m_play->start();
        emit notice(tr("Switched to the built-in engine"));
        if (wasThinking)
            maybeRequestEngineMove();
    }
}

void GameController::invalidateEngineRequests()
{
    m_playId = 0;
    m_hintId = 0;
    if (m_play)
        m_play->stop();
    setThinking(false);
}

void GameController::setThinking(bool t)
{
    if (m_thinking == t)
        return;
    m_thinking = t;
    emit thinkingChanged(t);
}

QStringList GameController::uciLineUpToCursor() const
{
    QStringList out;
    const auto &line = m_game.line();
    for (int i = 0; i < m_game.currentPly(); ++i)
        out << QString::fromStdString(moveToUci(line[std::size_t(i)]));
    return out;
}

void GameController::maybeRequestEngineMove()
{
    if (m_mode != Mode::VsEngine || m_game.isFinished() || m_thinking)
        return;
    if (m_game.currentPly() != m_game.totalPlies() || m_game.position().sideToMove() == m_human)
        return;
    IEngine *e = ensurePlay();
    if (!e || !e->setPosition(QString::fromStdString(m_game.startFen()), uciLineUpToCursor()))
        return;
    GoParams p;
    p.purpose = SearchPurpose::Play;
    p.movetimeMs = m_settings.moveTimeMs();
    m_playPly = m_game.currentPly();
    m_playId = e->go(p);
    setThinking(true);
}

void GameController::onBestMove(const BestMoveInfo &b)
{
    if (b.requestId == m_hintId && m_hintId != 0) {
        m_hintId = 0;
        if (!b.move.isNull())
            emit hintReady(b.move);
        return;
    }
    if (b.requestId != m_playId || m_playId == 0)
        return; // устаревший ответ
    m_playId = 0;
    setThinking(false);
    if (m_game.currentPly() != m_playPly || m_game.currentPly() != m_game.totalPlies())
        return;
    if (b.move.isNull()) {
        afterChange(Move(), false);
        return;
    }
    m_lastEngineScore = b.mateIn != 0 ? (b.mateIn > 0 ? 10000 : -10000) : b.score;
    if (!m_game.play(b.move)) {
        emit notice(tr("Engine returned an illegal move"));
        return;
    }
    afterChange(b.move, true);
}

// ---------------------------------------------------------------- партия

void GameController::afterChange(Move lastMove, bool animate)
{
    emit positionChanged(lastMove, animate);
    const Outcome o = m_game.outcome();
    if (o.finished()) {
        if (!m_finishedNotified) {
            m_finishedNotified = true;
            emit gameFinished(o);
        }
    } else {
        m_finishedNotified = false;
    }
    if (m_liveOn)
        restartLiveAnalysis();
}

bool GameController::newGame(Mode mode, Color human, const std::string &fen, QString *error)
{
    std::string err;
    Game fresh;
    if (!fresh.reset(fen, &err)) {
        if (error)
            *error = QString::fromStdString(err);
        return false;
    }
    invalidateEngineRequests();
    m_game = std::move(fresh);
    m_mode = mode;
    m_human = human;
    m_analysis.clear();
    m_finishedNotified = false;
    m_playFallbackDone = false;
    if (m_gameAnalyzer->isRunning())
        m_gameAnalyzer->cancel();
    if (m_play)
        m_play->newGame();
    afterChange(Move(), false);
    emit analysisFinished({}, true); // очистить отметки
    maybeRequestEngineMove();
    return true;
}

void GameController::loadGame(const Game &game)
{
    invalidateEngineRequests();
    m_game = game;
    m_mode = Mode::TwoPlayers;
    m_analysis.clear();
    m_finishedNotified = m_game.isFinished();
    if (m_gameAnalyzer->isRunning())
        m_gameAnalyzer->cancel();
    emit analysisFinished({}, true);
    const Move last = m_game.currentPly() > 0 ? m_game.line()[std::size_t(m_game.currentPly() - 1)] : Move();
    afterChange(last, false);
}

bool GameController::humanMove(Move m)
{
    if (!humanCanMove(m_game.position().sideToMove()))
        return false;
    // В игре вдвоём ход «из прошлого» отбрасывает хвост — отметки анализа устаревают.
    const bool truncating = m_game.currentPly() < m_game.totalPlies();
    if (!m_game.play(m))
        return false;
    if (truncating && !m_analysis.empty()) {
        m_analysis.clear();
        emit analysisFinished({}, true);
    }
    invalidateEngineRequests();
    afterChange(m, true);
    maybeRequestEngineMove();
    return true;
}

void GameController::undo()
{
    const int cur = m_game.currentPly();
    int t = cur - 1;
    if (t < 0)
        return;
    if (m_mode == Mode::VsEngine) {
        while (t > 0 && m_game.positionAtPly(t).sideToMove() != m_human)
            --t;
        if (m_game.positionAtPly(t).sideToMove() != m_human)
            return; // нельзя откатить первый ход движка
    }
    goToPly(t);
}

void GameController::redo()
{
    if (m_game.canRedo())
        goToPly(m_game.currentPly() + 1);
}

void GameController::goToPly(int ply)
{
    ply = std::max(0, std::min(ply, m_game.totalPlies()));
    if (ply == m_game.currentPly())
        return;
    const bool forwardOne = ply == m_game.currentPly() + 1;
    invalidateEngineRequests();
    m_game.goToPly(ply);
    const Move last = ply > 0 ? m_game.line()[std::size_t(ply - 1)] : Move();
    afterChange(last, forwardOne);
    maybeRequestEngineMove();
}

void GameController::resign()
{
    if (m_game.isFinished())
        return;
    invalidateEngineRequests();
    const Color loser = m_mode == Mode::VsEngine ? m_human : m_game.position().sideToMove();
    m_game.resign(loser);
    afterChange(Move(), false);
}

bool GameController::offerDraw()
{
    if (m_game.isFinished())
        return false;
    bool accept = true;
    if (m_mode == Mode::VsEngine)
        accept = m_lastEngineScore <= 20;
    if (!accept) {
        emit notice(tr("The engine declined the draw offer"));
        return false;
    }
    invalidateEngineRequests();
    m_game.agreeDraw();
    afterChange(Move(), false);
    return true;
}

// ---------------------------------------------------------------- подсказки и анализ

void GameController::requestHint()
{
    if (m_game.isFinished() || m_thinking)
        return;
    IEngine *e = ensurePlay();
    if (!e || !e->setPosition(QString::fromStdString(m_game.startFen()), uciLineUpToCursor()))
        return;
    GoParams p;
    p.purpose = SearchPurpose::Hint;
    p.movetimeMs = kHintTimeMs;
    m_hintId = e->go(p);
}

void GameController::restartLiveAnalysis()
{
    if (!m_liveOn)
        return;
    IEngine *e = ensureLive();
    if (!e)
        return;
    if (m_game.isFinished()) {
        e->stop();
        m_liveId = 0;
        return;
    }
    if (!e->setPosition(QString::fromStdString(m_game.startFen()), uciLineUpToCursor()))
        return;
    GoParams p;
    p.purpose = SearchPurpose::Analysis;
    p.infinite = true;
    m_liveId = e->go(p);
}

void GameController::setLiveAnalysis(bool on)
{
    if (m_liveOn == on)
        return;
    m_liveOn = on;
    if (on) {
        restartLiveAnalysis();
    } else {
        m_liveId = 0;
        if (m_live)
            m_live->stop();
    }
}

void GameController::analyzeGame()
{
    if (m_game.totalPlies() == 0) {
        emit notice(tr("Nothing to analyze: the game has no moves"));
        return;
    }
    m_analysis.clear();
    AnalyzerConfig cfg;
    cfg.depth = 12;
    cfg.movetimeMs = 800;
    m_gameAnalyzer->start(m_game, cfg);
}

void GameController::cancelGameAnalysis()
{
    m_gameAnalyzer->cancel();
}

} // namespace chess
