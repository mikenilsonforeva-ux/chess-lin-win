#include "gui/MoveListWidget.h"

#include "gui/GuiLogic.h"

#include <QHeaderView>

namespace chess {

MoveListWidget::MoveListWidget(QWidget *parent) : QTableWidget(parent)
{
    setColumnCount(3);
    verticalHeader()->hide();
    horizontalHeader()->hide();
    horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setShowGrid(false);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QTableWidget::cellClicked, this, [this](int row, int col) {
        if (col == 0)
            return;
        const int ply = gui::cellToPly(row, col - 1, m_firstBlack, int(m_san.size()));
        if (ply > 0)
            emit plySelected(ply);
    });
}

QString MoveListWidget::classSymbol(MoveClass c)
{
    switch (c) {
    case MoveClass::Brilliant: return QStringLiteral("!!");
    case MoveClass::Inaccuracy: return QStringLiteral("?!");
    case MoveClass::Mistake: return QStringLiteral("?");
    case MoveClass::Blunder: return QStringLiteral("??");
    default: return QString();
    }
}

QString MoveListWidget::className(MoveClass c)
{
    switch (c) {
    case MoveClass::Brilliant: return tr("Brilliant");
    case MoveClass::Best: return tr("Best");
    case MoveClass::Good: return tr("Good");
    case MoveClass::Inaccuracy: return tr("Inaccuracy");
    case MoveClass::Mistake: return tr("Mistake");
    case MoveClass::Blunder: return tr("Blunder");
    }
    return QString();
}

void MoveListWidget::setMoves(const std::vector<std::string> &san, bool firstMoveBlack, int firstMoveNumber)
{
    m_san = san;
    m_firstBlack = firstMoveBlack;
    m_firstNumber = firstMoveNumber;
    if (m_analysis.size() > san.size())
        m_analysis.clear();
    rebuild();
}

void MoveListWidget::setAnalysis(const std::vector<MoveAnalysis> &analysis)
{
    m_analysis = analysis;
    rebuild();
}

void MoveListWidget::rebuild()
{
    const int total = int(m_san.size());
    const int rows = (total + (m_firstBlack ? 1 : 0) + 1) / 2;
    clearContents();
    setRowCount(rows);
    for (int r = 0; r < rows; ++r) {
        auto *num = new QTableWidgetItem(QString::number(m_firstNumber + r) + QLatin1Char('.'));
        num->setForeground(palette().color(QPalette::PlaceholderText));
        num->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        setItem(r, 0, num);
    }
    for (int ply = 1; ply <= total; ++ply)
        refreshCell(ply);
    setCurrentPly(m_currentPly);
}

void MoveListWidget::refreshCell(int ply)
{
    int row, col;
    gui::plyToCell(ply, m_firstBlack, row, col);
    QString text = QString::fromStdString(m_san[std::size_t(ply - 1)]);
    QColor color = palette().color(QPalette::Text);
    QString tip;
    if (ply - 1 < int(m_analysis.size())) {
        const MoveAnalysis &a = m_analysis[std::size_t(ply - 1)];
        text += classSymbol(a.classification);
        switch (a.classification) {
        case MoveClass::Brilliant: color = QColor(0x1b, 0xa0, 0x9c); break;
        case MoveClass::Inaccuracy: color = QColor(0xd9, 0x9a, 0x00); break;
        case MoveClass::Mistake: color = QColor(0xe0, 0x6c, 0x00); break;
        case MoveClass::Blunder: color = QColor(0xcc, 0x22, 0x22); break;
        default: break;
        }
        tip = className(a.classification);
        if (a.classification >= MoveClass::Inaccuracy && !a.bestSan.empty())
            tip += tr(" — best was %1 (−%2)").arg(QString::fromStdString(a.bestSan)).arg(a.cpLoss / 100.0, 0, 'f', 2);
    }
    auto *item = new QTableWidgetItem(text);
    item->setForeground(color);
    item->setToolTip(tip);
    setItem(row, col + 1, item);
}

void MoveListWidget::setCurrentPly(int ply)
{
    m_currentPly = ply;
    const QColor hi = palette().color(QPalette::Highlight);
    for (int r = 0; r < rowCount(); ++r)
        for (int c = 1; c <= 2; ++c)
            if (QTableWidgetItem *it = item(r, c))
                it->setBackground(Qt::NoBrush);
    if (ply >= 1 && ply <= int(m_san.size())) {
        int row, col;
        gui::plyToCell(ply, m_firstBlack, row, col);
        if (QTableWidgetItem *it = item(row, col + 1)) {
            QColor bg = hi;
            bg.setAlpha(90);
            it->setBackground(bg);
            scrollToItem(it);
        }
    } else if (ply == 0) {
        scrollToTop();
    }
}

} // namespace chess
