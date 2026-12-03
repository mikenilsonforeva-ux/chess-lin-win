#pragma once
/**
 * @file GameController.h
 * @brief Логика партии для GUI: Game + движок-соперник + подсказки + живой анализ позиции +
 *        анализ всей партии. Не содержит виджетов — MainWindow подписывается на сигналы.
 *
 * Устаревшие ответы движка отбрасываются по requestId; при сбое внешнего движка контроллер
 * переключается на встроенный и сообщает об этом через notice().
 */
#include "core/Game.h"
#include "engine/EngineManager.h"
#include "engine/GameAnalyzer.h"
#include "engine/IEngine.h"

#include <QObject>
#include <QString>

#include <memory>
#include <vector>

namespace chess {

class AppSettings;

class GameController : public QObject
{
    Q_OBJECT
public:
    enum class Mode { VsEngine, TwoPlayers };

    explicit GameController(AppSettings &settings, QObject *parent = nullptr);
    ~GameController() override;

    const Game &game() const { return m_game; }
    Mode mode() const { return m_mode; }
    Color humanColor() const { return m_human; }
    bool engineThinking() const { return m_thinking; }
    bool liveAnalysisOn() const { return m_liveOn; }
    bool analysisRunning() const { return m_gameAnalyzer && m_gameAnalyzer->isRunning(); }
    const std::vector<MoveAnalysis> &analysis() const { return m_analysis; }
    QString playEngineName() const;

    /** Может ли пользователь сейчас ходить (для включения ввода на доске). */
    bool humanCanMove(Color c) const;

    // --- управление партией
    bool newGame(Mode mode, Color human, const std::string &fen = Position::kStartFen, QString *error = nullptr);
    /** Загружает готовую партию (PGN); режим — игра вдвоём. */
    void loadGame(const Game &game);
    bool humanMove(Move m);
    void undo();
    void redo();
    void goToPly(int ply);
    void resign();
    /** Предложение ничьей: в игре с движком принимается, если движок не лучше (≤ 0.2 пешки). */
    bool offerDraw();

    // --- подсказки и анализ
    void requestHint();
    void setLiveAnalysis(bool on);
    void analyzeGame();
    void cancelGameAnalysis();

public slots:
    /** Настройки движков изменились: пересоздать движки. */
    void reloadEngines();

signals:
    /** Позиция/линия изменились. lastMove — для подсветки, animate — плавный ход. */
    void positionChanged(chess::Move lastMove, bool animate);
    void gameFinished(chess::Outcome outcome);
    void thinkingChanged(bool thinking);
    void hintReady(chess::Move move);
    /** Живой анализ выключен самим контроллером (сбой движка). */
    void liveAnalysisStopped();
    /** Оценка живого анализа (с точки зрения белых) и главная линия в SAN. */
    void liveEval(int cpWhite, int mateWhite, int depth, const QString &pvSan);
    void analysisProgress(int done, int total);
    void analysisFinished(const std::vector<chess::MoveAnalysis> &result, bool cancelled);
    /** Некритичное сообщение для строки состояния (сбой движка, подсказка недоступна и т.п.). */
    void notice(const QString &text);

private:
    IEngine *ensurePlay();
    IEngine *ensureLive();
    void connectEngine(IEngine *e, bool live);
    void invalidateEngineRequests();
    void setThinking(bool t);
    void afterChange(Move lastMove, bool animate);
    void maybeRequestEngineMove();
    void restartLiveAnalysis();
    QStringList uciLineUpToCursor() const;
    void onBestMove(const BestMoveInfo &b);
    void onEngineError(const QString &msg, bool live);
    static int toWhitePov(int value, Color sideToMove) { return sideToMove == White ? value : -value; }

    AppSettings &m_settings;
    EngineManager m_manager;
    Game m_game;
    Mode m_mode = Mode::TwoPlayers;
    Color m_human = White;

    std::unique_ptr<IEngine> m_play;
    std::unique_ptr<IEngine> m_live;
    quint64 m_playId = 0;
    quint64 m_hintId = 0;
    quint64 m_liveId = 0;
    int m_playPly = -1;
    int m_lastEngineScore = 0; ///< с точки зрения движка, для ответа на предложение ничьей
    bool m_thinking = false;
    bool m_liveOn = false;
    bool m_finishedNotified = false;
    bool m_playFallbackDone = false;

    GameAnalyzer *m_gameAnalyzer = nullptr;
    std::vector<MoveAnalysis> m_analysis;
};

} // namespace chess
