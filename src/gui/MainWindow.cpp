#include "gui/MainWindow.h"

#include "config/AppSettings.h"
#include "core/Pgn.h"
#include "gui/BoardView.h"
#include "gui/EngineSettingsDialog.h"
#include "gui/EvalBarWidget.h"
#include "gui/EvalGraphWidget.h"
#include "gui/GameController.h"
#include "gui/GuiLogic.h"
#include "gui/MoveListWidget.h"
#include "gui/SettingsDialog.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QToolBar>
#include <QTextStream>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>

namespace chess {

namespace {

/** Диалог «Новая партия»: режим и цвет. */
class NewGameDialog : public QDialog
{
public:
    explicit NewGameDialog(QWidget *parent) : QDialog(parent)
    {
        setWindowTitle(QCoreApplication::translate("chess::MainWindow", "New game"));
        auto *form = new QFormLayout(this);
        m_mode = new QComboBox(this);
        m_mode->addItem(QCoreApplication::translate("chess::MainWindow", "Play against the engine"));
        m_mode->addItem(QCoreApplication::translate("chess::MainWindow", "Two players"));
        m_color = new QComboBox(this);
        m_color->addItem(QCoreApplication::translate("chess::MainWindow", "White"));
        m_color->addItem(QCoreApplication::translate("chess::MainWindow", "Black"));
        m_color->addItem(QCoreApplication::translate("chess::MainWindow", "Random"));
        form->addRow(QCoreApplication::translate("chess::MainWindow", "Mode:"), m_mode);
        form->addRow(QCoreApplication::translate("chess::MainWindow", "Your color:"), m_color);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        QObject::connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
        QObject::connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
        form->addRow(bb);
        QObject::connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int i) { m_color->setEnabled(i == 0); });
    }
    int modeIndex() const { return m_mode->currentIndex(); }
    Color color() const
    {
        const int i = m_color->currentIndex();
        if (i == 2)
            return QRandomGenerator::global()->bounded(2) == 0 ? White : Black;
        return i == 0 ? White : Black;
    }

private:
    QComboBox *m_mode = nullptr;
    QComboBox *m_color = nullptr;
};

} // namespace

MainWindow::MainWindow(AppSettings &settings, QWidget *parent) : QMainWindow(parent), m_settings(settings)
{
    m_controller = std::make_unique<GameController>(settings, this);
    buildUi();
    buildMenus();

    connect(m_controller.get(), &GameController::positionChanged, this, &MainWindow::onPositionChanged);
    connect(m_controller.get(), &GameController::gameFinished, this, &MainWindow::onGameFinished);
    connect(m_controller.get(), &GameController::thinkingChanged, this, [this](bool) {
        refreshView();
    });
    connect(m_controller.get(), &GameController::hintReady, this, [this](Move m) { m_board->setHint(m); });
    connect(m_controller.get(), &GameController::liveAnalysisStopped, this, [this] {
        QSignalBlocker blocker(m_liveAction);
        m_liveAction->setChecked(false);
        m_liveActive = false;
    });
    connect(m_controller.get(), &GameController::liveEval, this, &MainWindow::onLiveEval);
    connect(m_controller.get(), &GameController::analysisProgress, this, [this](int done, int total) {
        showMessage(tr("Analyzing: %1 / %2").arg(done).arg(total), 1500);
    });
    connect(m_controller.get(), &GameController::analysisFinished, this, &MainWindow::onAnalysisFinished);
    connect(m_controller.get(), &GameController::notice, this, [this](const QString &t) { showMessage(t, 8000); });

    connect(&m_settings, &AppSettings::boardSettingsChanged, this, &MainWindow::applyBoardSettings);
    connect(&m_settings, &AppSettings::engineSettingsChanged, m_controller.get(), &GameController::reloadEngines);

    applyBoardSettings();
    retranslateUi();
    const int bs = settings.boardSize();
    resize(bs + 420, bs + 90);
    startNewGame(1, White); // стартовая «игра вдвоём»: доска сразу рабочая
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------- построение

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *h = new QHBoxLayout(central);
    h->setContentsMargins(8, 8, 8, 8);

    m_evalBar = new EvalBarWidget(central);
    m_board = new BoardView(central);
    h->addWidget(m_evalBar);
    h->addWidget(m_board, 1);

    auto *right = new QVBoxLayout;
    m_turnLabel = new QLabel(central);
    QFont f = m_turnLabel->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    m_turnLabel->setFont(f);
    m_engineLabel = new QLabel(central);
    m_infoLabel = new QLabel(central);
    m_infoLabel->setWordWrap(true);
    m_infoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_moves = new MoveListWidget(central);
    m_graph = new EvalGraphWidget(central);
    right->addWidget(m_turnLabel);
    right->addWidget(m_engineLabel);
    right->addWidget(m_infoLabel);
    right->addWidget(m_moves, 1);
    right->addWidget(m_graph);

    auto *nav = new QHBoxLayout;
    m_first = new QPushButton(QStringLiteral("⏮"), central);
    m_prev = new QPushButton(QStringLiteral("◀"), central);
    m_next = new QPushButton(QStringLiteral("▶"), central);
    m_last = new QPushButton(QStringLiteral("⏭"), central);
    for (auto *b : {m_first, m_prev, m_next, m_last}) {
        b->setFocusPolicy(Qt::NoFocus);
        nav->addWidget(b);
    }
    right->addLayout(nav);
    auto *rightHolder = new QWidget(central);
    rightHolder->setLayout(right);
    rightHolder->setMinimumWidth(260);
    rightHolder->setMaximumWidth(380);
    h->addWidget(rightHolder);
    setCentralWidget(central);

    connect(m_board, &BoardView::moveRequested, this, [this](Move m) { m_controller->humanMove(m); });
    connect(m_moves, &MoveListWidget::plySelected, this, &MainWindow::onPlySelected);
    connect(m_graph, &EvalGraphWidget::plySelected, this, &MainWindow::onPlySelected);
    connect(m_first, &QPushButton::clicked, this, [this] { m_controller->goToPly(0); });
    connect(m_prev, &QPushButton::clicked, this, [this] { m_controller->goToPly(m_controller->game().currentPly() - 1); });
    connect(m_next, &QPushButton::clicked, this, [this] { m_controller->goToPly(m_controller->game().currentPly() + 1); });
    connect(m_last, &QPushButton::clicked, this, [this] { m_controller->goToPly(m_controller->game().totalPlies()); });

    auto *left = new QShortcut(QKeySequence(Qt::Key_Left), this);
    auto *rightKey = new QShortcut(QKeySequence(Qt::Key_Right), this);
    connect(left, &QShortcut::activated, m_prev, &QPushButton::click);
    connect(rightKey, &QShortcut::activated, m_next, &QPushButton::click);
}

void MainWindow::buildMenus()
{
    m_gameMenu = menuBar()->addMenu(QString());
    m_newAction = m_gameMenu->addAction(QString(), this, &MainWindow::newGameDialog, QKeySequence::New);
    m_openAction = m_gameMenu->addAction(QString(), this, &MainWindow::openPgn, QKeySequence::Open);
    m_saveAction = m_gameMenu->addAction(QString(), this, &MainWindow::savePgn, QKeySequence::Save);
    m_gameMenu->addSeparator();
    m_undoAction = m_gameMenu->addAction(QString(), this, [this] { m_controller->undo(); }, QKeySequence::Undo);
    m_redoAction = m_gameMenu->addAction(QString(), this, [this] { m_controller->redo(); }, QKeySequence::Redo);
    m_resignAction = m_gameMenu->addAction(QString(), this, [this] { m_controller->resign(); });
    m_drawAction = m_gameMenu->addAction(QString(), this, [this] { m_controller->offerDraw(); });
    m_flipAction = m_gameMenu->addAction(QString(), this, &MainWindow::flipBoard, QKeySequence(Qt::Key_F));
    m_gameMenu->addSeparator();
    m_quitAction = m_gameMenu->addAction(QString(), this, [] { QApplication::quit(); }, QKeySequence::Quit);

    m_settingsMenu = menuBar()->addMenu(QString());
    m_uiSettingsAction = m_settingsMenu->addAction(QString(), this, &MainWindow::showSettings);
    m_engineSettingsAction = m_settingsMenu->addAction(QString(), this, &MainWindow::showEngineSettings);

    m_analysisMenu = menuBar()->addMenu(QString());
    m_hintAction = m_analysisMenu->addAction(QString(), this, [this] { m_controller->requestHint(); }, QKeySequence(Qt::Key_H));
    m_liveAction = m_analysisMenu->addAction(QString());
    m_liveAction->setCheckable(true);
    connect(m_liveAction, &QAction::toggled, this, [this](bool on) {
        m_liveActive = on;
        m_controller->setLiveAnalysis(on);
        if (!on)
            m_infoLabel->clear();
        refreshView();
    });
    m_analyzeAction = m_analysisMenu->addAction(QString(), this, [this] {
        showMessage(tr("Analyzing the game…"), 3000);
        m_controller->analyzeGame();
    });

    m_helpMenu = menuBar()->addMenu(QString());
    m_aboutAction = m_helpMenu->addAction(QString(), this, &MainWindow::showAbout);

    // Панель инструментов: те же действия, что и в меню.
    m_toolBar = addToolBar(QString());
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->addAction(m_newAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_undoAction);
    m_toolBar->addAction(m_redoAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_hintAction);
    m_toolBar->addAction(m_liveAction);
    m_toolBar->addAction(m_analyzeAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_flipAction);
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("ChessQt"));
    m_gameMenu->setTitle(tr("&Game"));
    m_newAction->setText(tr("&New game…"));
    m_openAction->setText(tr("&Open PGN…"));
    m_saveAction->setText(tr("&Save PGN…"));
    m_undoAction->setText(tr("&Undo move"));
    m_redoAction->setText(tr("&Redo move"));
    m_resignAction->setText(tr("&Resign"));
    m_drawAction->setText(tr("Offer &draw"));
    m_flipAction->setText(tr("&Flip board"));
    m_quitAction->setText(tr("&Quit"));
    m_settingsMenu->setTitle(tr("&Settings"));
    m_uiSettingsAction->setText(tr("&Interface…"));
    m_engineSettingsAction->setText(tr("&Engines…"));
    m_analysisMenu->setTitle(tr("&Analysis"));
    m_hintAction->setText(tr("&Hint"));
    m_liveAction->setText(tr("&Live analysis"));
    m_analyzeAction->setText(tr("Analyze &game"));
    m_helpMenu->setTitle(tr("&Help"));
    m_aboutAction->setText(tr("&About"));
    m_toolBar->setWindowTitle(tr("Toolbar"));
    updateStatusLabels();
    refreshView();
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_controller->cancelGameAnalysis();
    m_controller->setLiveAnalysis(false);
    QMainWindow::closeEvent(event);
}

// ---------------------------------------------------------------- отображение

void MainWindow::refreshView()
{
    const Game &g = m_controller->game();
    m_board->setMovableColors(m_controller->humanCanMove(White), m_controller->humanCanMove(Black));
    m_undoAction->setEnabled(g.canUndo());
    m_redoAction->setEnabled(g.canRedo());
    m_resignAction->setEnabled(!g.isFinished());
    m_drawAction->setEnabled(!g.isFinished());
    m_hintAction->setEnabled(!g.isFinished() && !m_controller->engineThinking());
    m_analyzeAction->setEnabled(g.totalPlies() > 0 && !m_controller->analysisRunning());
    m_first->setEnabled(g.currentPly() > 0);
    m_prev->setEnabled(g.currentPly() > 0);
    m_next->setEnabled(g.canRedo());
    m_last->setEnabled(g.canRedo());
    updateStatusLabels();
}

QString MainWindow::outcomeText(const Outcome &o) const
{
    const QString winner = o.result == GameResult::WhiteWins ? tr("White wins") : tr("Black wins");
    switch (o.reason) {
    case Termination::Checkmate: return tr("Checkmate. %1").arg(winner);
    case Termination::Stalemate: return tr("Stalemate. Draw");
    case Termination::ThreefoldRepetition: return tr("Draw by threefold repetition");
    case Termination::FiftyMoveRule: return tr("Draw by the fifty-move rule");
    case Termination::InsufficientMaterial: return tr("Draw: insufficient material");
    case Termination::Resignation: return tr("Resignation. %1").arg(winner);
    case Termination::DrawAgreement: return tr("Draw by agreement");
    default: return tr("Game over");
    }
}

void MainWindow::updateStatusLabels()
{
    const Game &g = m_controller->game();
    const Outcome o = g.outcome();
    QString turn;
    if (o.finished()) {
        turn = outcomeText(o);
    } else {
        turn = g.position().sideToMove() == White ? tr("White to move") : tr("Black to move");
        if (g.position().inCheck())
            turn += tr(" — check");
        if (m_controller->engineThinking())
            turn += QStringLiteral(" · ") + tr("engine is thinking…");
    }
    m_turnLabel->setText(turn);
    if (m_controller->mode() == GameController::Mode::VsEngine)
        m_engineLabel->setText(tr("Engine: %1").arg(m_controller->playEngineName()));
    else
        m_engineLabel->setText(tr("Two players"));
}

void MainWindow::showMessage(const QString &text, int ms)
{
    statusBar()->showMessage(text, ms);
}

void MainWindow::onPositionChanged(Move lastMove, bool animate)
{
    const Game &g = m_controller->game();
    m_board->setPosition(g.position(), lastMove, animate);

    const std::vector<std::string> san = g.sanMoves();
    const Position start = g.positionAtPly(0);
    const bool firstBlack = start.sideToMove() == Black;
    int number = 1;
    {
        // Номер хода из последнего поля FEN.
        const std::string fen = g.startFen();
        const auto pos = fen.rfind(' ');
        if (pos != std::string::npos)
            number = std::max(1, std::atoi(fen.c_str() + pos + 1));
    }
    m_moves->setMoves(san, firstBlack, number);
    m_moves->setCurrentPly(g.currentPly());
    m_graph->setCurrentPly(g.currentPly());
    if (!m_liveActive) {
        const int ply = g.currentPly();
        if (ply < int(m_evalSeries.size()))
            m_evalBar->setEval(m_evalSeries[std::size_t(ply)]);
        else
            m_evalBar->clearEval();
    }
    refreshView();
}

void MainWindow::onGameFinished(Outcome outcome)
{
    if (m_settings.soundEnabled())
        QApplication::beep();
    showMessage(outcomeText(outcome), 10000);
    QMessageBox::information(this, tr("Game over"), outcomeText(outcome));
}

void MainWindow::onLiveEval(int cpWhite, int mateWhite, int depth, const QString &pvSan)
{
    m_evalBar->setEval(cpWhite, mateWhite);
    const QString score = QString::fromStdString(gui::formatEval(cpWhite, mateWhite));
    m_infoLabel->setText(tr("Depth %1 · %2 · %3").arg(depth).arg(score, pvSan));
}

void MainWindow::onAnalysisFinished(const std::vector<MoveAnalysis> &result, bool cancelled)
{
    m_evalSeries = Analyzer::evalSeries(result);
    m_moves->setAnalysis(result);
    m_graph->setSeries(m_evalSeries);
    if (!m_liveActive) {
        const int ply = m_controller->game().currentPly();
        if (ply < int(m_evalSeries.size()))
            m_evalBar->setEval(m_evalSeries[std::size_t(ply)]);
        else
            m_evalBar->clearEval();
    }
    refreshView();
    if (result.empty() || cancelled)
        return;

    const AnalysisSummary s = Analyzer::summarize(result);
    auto line = [&](Color c) {
        const auto &n = s.counts[std::size_t(c)];
        return tr("%1: %2 moves, avg. loss %3 cp — brilliant %4, inaccuracies %5, mistakes %6, blunders %7")
            .arg(c == White ? tr("White") : tr("Black"))
            .arg(s.moves[std::size_t(c)])
            .arg(s.averageLossCp[std::size_t(c)], 0, 'f', 0)
            .arg(n[std::size_t(MoveClass::Brilliant)])
            .arg(n[std::size_t(MoveClass::Inaccuracy)])
            .arg(n[std::size_t(MoveClass::Mistake)])
            .arg(n[std::size_t(MoveClass::Blunder)]);
    };
    QMessageBox::information(this, tr("Game analysis"), line(White) + QStringLiteral("\n") + line(Black));
}

void MainWindow::onPlySelected(int ply)
{
    if (ply >= 0)
        m_controller->goToPly(ply);
    else
        m_moves->setCurrentPly(m_controller->game().currentPly());
}

// ---------------------------------------------------------------- действия

void MainWindow::startNewGame(int modeIndex, Color human)
{
    m_evalSeries.clear();
    m_graph->clear();
    m_evalBar->clearEval();
    m_infoLabel->clear();
    const auto mode = modeIndex == 0 ? GameController::Mode::VsEngine : GameController::Mode::TwoPlayers;
    QString err;
    if (!m_controller->newGame(mode, human, Position::kStartFen, &err)) {
        QMessageBox::warning(this, tr("New game"), err);
        return;
    }
    m_board->setFlipped(mode == GameController::Mode::VsEngine && human == Black);
    m_evalBar->setFlipped(m_board->flipped());
}

void MainWindow::newGameDialog()
{
    NewGameDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted)
        startNewGame(dlg.modeIndex(), dlg.color());
}

void MainWindow::flipBoard()
{
    m_board->setFlipped(!m_board->flipped());
    m_evalBar->setFlipped(m_board->flipped());
}

void MainWindow::openPgn()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Open PGN"), QString(),
                                                      tr("PGN files (*.pgn);;All files (*)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Open PGN"), tr("Cannot read file: %1").arg(f.errorString()));
        return;
    }
    const std::string text = f.readAll().toStdString();
    std::vector<std::string> errors;
    const auto games = parsePgn(text, &errors);
    if (games.empty()) {
        QMessageBox::warning(this, tr("Open PGN"),
                             tr("No valid games found.") + (errors.empty() ? QString() : QStringLiteral("\n") + QString::fromStdString(errors.front())));
        return;
    }
    Game game;
    std::string err;
    if (!fromPgn(games.front(), game, &err)) {
        QMessageBox::warning(this, tr("Open PGN"), QString::fromStdString(err));
        return;
    }
    game.goToPly(0);
    m_evalSeries.clear();
    m_graph->clear();
    m_evalBar->clearEval();
    m_board->setFlipped(false);
    m_evalBar->setFlipped(false);
    m_controller->loadGame(game);
    if (games.size() > 1)
        showMessage(tr("File contains %1 games; the first one is loaded").arg(games.size()), 8000);
}

void MainWindow::savePgn()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Save PGN"), QStringLiteral("game.pgn"),
                                                      tr("PGN files (*.pgn)"));
    if (path.isEmpty())
        return;
    PgnGame pgn = toPgn(m_controller->game());
    if (pgn.tag("Event").empty())
        pgn.setTag("Event", "ChessQt game");
    pgn.setTag("Date", QDate::currentDate().toString(QStringLiteral("yyyy.MM.dd")).toStdString());
    if (m_controller->mode() == GameController::Mode::VsEngine) {
        const std::string human = tr("Human").toStdString();
        const std::string eng = m_controller->playEngineName().toStdString();
        pgn.setTag("White", m_controller->humanColor() == White ? human : eng);
        pgn.setTag("Black", m_controller->humanColor() == Black ? human : eng);
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Save PGN"), tr("Cannot write file: %1").arg(f.errorString()));
        return;
    }
    f.write(QByteArray::fromStdString(writePgn(pgn)));
    showMessage(tr("Saved: %1").arg(path), 5000);
}

void MainWindow::showSettings()
{
    SettingsDialog dlg(m_settings, this);
    dlg.exec();
}

void MainWindow::showEngineSettings()
{
    EngineSettingsDialog dlg(m_settings, this);
    dlg.exec();
}

void MainWindow::applyBoardSettings()
{
    m_board->setPieceSet(m_settings.pieceSet());
    m_board->setShowCoordinates(m_settings.showCoordinates());
    m_board->setAnimationEnabled(m_settings.animationEnabled());
    if (!m_board->pieceSetProblems().isEmpty())
        showMessage(tr("Some piece images could not be loaded; placeholder icons are used. See the log file."), 20000);
    const int bs = m_settings.boardSize();
    if (m_board->sizeHint().width() != bs) {
        m_board->setPreferredSize(bs);
        const QSize cur = m_board->size();
        resize(width() + (bs - cur.width()), height() + (bs - cur.height()));
    }
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("&About").remove(QLatin1Char('&')),
                       tr("ChessQt %1 — cross-platform chess (Qt %2).")
                           .arg(QStringLiteral(CHESS_VERSION_STR), QString::fromLatin1(qVersion())));
}

} // namespace chess
