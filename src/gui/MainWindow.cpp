#include "gui/MainWindow.h"

#include "config/AppSettings.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>

namespace chess {

MainWindow::MainWindow(AppSettings &settings, QWidget *parent)
    : QMainWindow(parent), m_settings(settings)
{
    buildUi();
    retranslateUi();
    resize(settings.boardSize(), settings.boardSize());
}

void MainWindow::buildUi()
{
    m_placeholder = new QLabel(this);
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    setCentralWidget(m_placeholder);

    m_gameMenu = menuBar()->addMenu(QString());
    m_quitAction = m_gameMenu->addAction(QString());
    m_quitAction->setShortcut(QKeySequence::Quit);
    connect(m_quitAction, &QAction::triggered, qApp, &QApplication::quit);

    m_helpMenu = menuBar()->addMenu(QString());
    m_aboutAction = m_helpMenu->addAction(QString());
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("ChessQt"));
    m_placeholder->setText(
        tr("Skeleton build: the board, engines and analysis arrive in the next parts."));
    m_gameMenu->setTitle(tr("&Game"));
    m_quitAction->setText(tr("&Quit"));
    m_helpMenu->setTitle(tr("&Help"));
    m_aboutAction->setText(tr("&About"));
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QMainWindow::changeEvent(event);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("&About").remove(QLatin1Char('&')),
                       tr("ChessQt %1 — cross-platform chess (Qt %2).")
                           .arg(QStringLiteral(CHESS_VERSION_STR), QString::fromLatin1(qVersion())));
}

} // namespace chess
