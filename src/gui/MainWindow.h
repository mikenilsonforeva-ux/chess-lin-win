#pragma once
/**
 * @file MainWindow.h
 * @brief Главное окно: доска, шкала оценки, список ходов, график оценки, меню
 *        «Партия / Настройки / Анализ / Справка», строка состояния. Язык меняется на лету.
 */
#include "core/Game.h"
#include "engine/builtin/Analyzer.h"

#include <QMainWindow>

#include <memory>
#include <vector>

class QAction;
class QLabel;
class QMenu;
class QPushButton;
class QToolBar;

namespace chess {

class AppSettings;
class BoardView;
class EvalBarWidget;
class EvalGraphWidget;
class GameController;
class MoveListWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(AppSettings &settings, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    /** Обрабатывает QEvent::LanguageChange -> retranslateUi(). */
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void showAbout();
    void newGameDialog();
    void openPgn();
    void savePgn();
    void showSettings();
    void showEngineSettings();
    void flipBoard();
    void applyBoardSettings();

    void onPositionChanged(chess::Move lastMove, bool animate);
    void onGameFinished(chess::Outcome outcome);
    void onLiveEval(int cpWhite, int mateWhite, int depth, const QString &pvSan);
    void onAnalysisFinished(const std::vector<chess::MoveAnalysis> &result, bool cancelled);
    void onPlySelected(int ply);

private:
    void buildUi();
    void buildMenus();
    void retranslateUi();
    void refreshView();       ///< доска, список ходов, кнопки
    void updateStatusLabels();
    void showMessage(const QString &text, int ms = 5000);
    QString outcomeText(const Outcome &o) const;
    void startNewGame(int modeIndex, Color human);

    AppSettings &m_settings;
    std::unique_ptr<GameController> m_controller;

    BoardView *m_board = nullptr;
    EvalBarWidget *m_evalBar = nullptr;
    MoveListWidget *m_moves = nullptr;
    EvalGraphWidget *m_graph = nullptr;
    QLabel *m_turnLabel = nullptr;
    QLabel *m_engineLabel = nullptr;
    QLabel *m_infoLabel = nullptr;
    QPushButton *m_first = nullptr, *m_prev = nullptr, *m_next = nullptr, *m_last = nullptr;

    QToolBar *m_toolBar = nullptr;
    QMenu *m_gameMenu = nullptr, *m_settingsMenu = nullptr, *m_analysisMenu = nullptr, *m_helpMenu = nullptr;
    QAction *m_newAction = nullptr, *m_openAction = nullptr, *m_saveAction = nullptr;
    QAction *m_undoAction = nullptr, *m_redoAction = nullptr, *m_resignAction = nullptr, *m_drawAction = nullptr;
    QAction *m_flipAction = nullptr, *m_quitAction = nullptr;
    QAction *m_uiSettingsAction = nullptr, *m_engineSettingsAction = nullptr;
    QAction *m_hintAction = nullptr, *m_liveAction = nullptr, *m_analyzeAction = nullptr;
    QAction *m_aboutAction = nullptr;

    std::vector<int> m_evalSeries; ///< оценки позиций по результатам анализа (пусто — нет)
    bool m_liveActive = false;
};

} // namespace chess
