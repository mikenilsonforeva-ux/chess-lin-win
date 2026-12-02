#include "gui/EngineSettingsDialog.h"

#include "config/AppSettings.h"
#include "engine/EngineConfig.h"
#include "engine/UciEngine.h"
#include "engine/uci/EngineDiscovery.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>

namespace chess {

namespace {
constexpr int kProbeTimeoutMs = 12000;
}

EngineSettingsDialog::EngineSettingsDialog(AppSettings &settings, QWidget *parent)
    : QDialog(parent), m_settings(settings), m_profiles(settings.engines())
{
    setModal(true);
    buildUi();
    m_levelSlider->setValue(m_settings.builtinLevel());
    m_moveTime->setValue(m_settings.moveTimeMs());
    onLevelChanged(m_levelSlider->value());
    refreshList();
    refreshCombos();
    retranslateUi();
    updateButtons();
}

void EngineSettingsDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);

    // --- встроенный движок
    auto *builtinBox = new QGroupBox(this);
    builtinBox->setObjectName(QStringLiteral("builtinBox"));
    auto *bl = new QVBoxLayout(builtinBox);
    auto *row = new QHBoxLayout;
    m_levelCaption = new QLabel(builtinBox);
    m_levelSlider = new QSlider(Qt::Horizontal, builtinBox);
    m_levelSlider->setRange(kMinLevel, kMaxLevel);
    m_levelSlider->setTickPosition(QSlider::TicksBelow);
    m_levelSlider->setTickInterval(1);
    m_levelValue = new QLabel(builtinBox);
    m_levelValue->setMinimumWidth(28);
    row->addWidget(m_levelCaption);
    row->addWidget(m_levelSlider, 1);
    row->addWidget(m_levelValue);
    bl->addLayout(row);
    m_levelInfo = new QLabel(builtinBox);
    m_levelInfo->setWordWrap(true);
    bl->addWidget(m_levelInfo);
    auto *trow = new QHBoxLayout;
    m_moveTimeCaption = new QLabel(builtinBox);
    m_moveTime = new QSpinBox(builtinBox);
    m_moveTime->setRange(0, 600000);
    m_moveTime->setSingleStep(100);
    m_moveTime->setSuffix(QStringLiteral(" ms"));
    trow->addWidget(m_moveTimeCaption);
    trow->addWidget(m_moveTime);
    trow->addStretch(1);
    bl->addLayout(trow);
    root->addWidget(builtinBox);
    connect(m_levelSlider, &QSlider::valueChanged, this, &EngineSettingsDialog::onLevelChanged);

    // --- внешние движки
    auto *extBox = new QGroupBox(this);
    extBox->setObjectName(QStringLiteral("extBox"));
    auto *el = new QHBoxLayout(extBox);
    m_list = new QListWidget(extBox);
    el->addWidget(m_list, 1);
    auto *col = new QVBoxLayout;
    m_add = new QPushButton(extBox);
    m_edit = new QPushButton(extBox);
    m_remove = new QPushButton(extBox);
    m_up = new QPushButton(extBox);
    m_down = new QPushButton(extBox);
    m_auto = new QPushButton(extBox);
    m_test = new QPushButton(extBox);
    for (auto *b : {m_add, m_edit, m_remove, m_up, m_down, m_auto, m_test})
        col->addWidget(b);
    col->addStretch(1);
    el->addLayout(col);
    root->addWidget(extBox, 1);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    connect(m_add, &QPushButton::clicked, this, &EngineSettingsDialog::addEngine);
    connect(m_edit, &QPushButton::clicked, this, &EngineSettingsDialog::editEngine);
    connect(m_remove, &QPushButton::clicked, this, &EngineSettingsDialog::removeEngine);
    connect(m_up, &QPushButton::clicked, this, &EngineSettingsDialog::moveUp);
    connect(m_down, &QPushButton::clicked, this, &EngineSettingsDialog::moveDown);
    connect(m_auto, &QPushButton::clicked, this, &EngineSettingsDialog::autodetect);
    connect(m_test, &QPushButton::clicked, this, &EngineSettingsDialog::testConnection);
    connect(m_list, &QListWidget::currentRowChanged, this, &EngineSettingsDialog::updateButtons);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &EngineSettingsDialog::editEngine);

    // --- выбор активных
    auto *form = new QFormLayout;
    m_playCaption = new QLabel(this);
    m_analysisCaption = new QLabel(this);
    m_playCombo = new QComboBox(this);
    m_analysisCombo = new QComboBox(this);
    form->addRow(m_playCaption, m_playCombo);
    form->addRow(m_analysisCaption, m_analysisCombo);
    root->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &EngineSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &EngineSettingsDialog::reject);
    root->addWidget(buttons);
    resize(560, 560);
}

void EngineSettingsDialog::retranslateUi()
{
    setWindowTitle(tr("Engines"));
    if (auto *g = findChild<QGroupBox *>(QStringLiteral("builtinBox")))
        g->setTitle(tr("Built-in engine"));
    if (auto *g = findChild<QGroupBox *>(QStringLiteral("extBox")))
        g->setTitle(tr("External UCI engines"));
    m_levelCaption->setText(tr("Level:"));
    m_moveTimeCaption->setText(tr("Move time limit (0 = by level):"));
    m_add->setText(tr("Add…"));
    m_edit->setText(tr("Edit…"));
    m_remove->setText(tr("Remove"));
    m_up->setText(tr("Move up"));
    m_down->setText(tr("Move down"));
    m_auto->setText(tr("Auto-detect"));
    m_test->setText(tr("Test connection"));
    m_playCaption->setText(tr("Engine for play:"));
    m_analysisCaption->setText(tr("Engine for analysis:"));
    onLevelChanged(m_levelSlider->value());
    refreshCombos();
}

void EngineSettingsDialog::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QDialog::changeEvent(event);
}

QString EngineSettingsDialog::levelDescription(int level) const
{
    const LevelConfig &c = levelConfig(level);
    QString s = tr("Depth up to %1, up to %2 ms per move, noise ±%3 cp").arg(c.depth).arg(c.maxMoveTimeMs).arg(c.noiseCp);
    if (c.blunderPct > 0)
        s += tr(", blunders %1%").arg(c.blunderPct, 0, 'f', 1);
    return s;
}

void EngineSettingsDialog::onLevelChanged(int level)
{
    m_levelValue->setText(QString::number(level));
    m_levelInfo->setText(levelDescription(level));
}

int EngineSettingsDialog::currentRow() const
{
    return m_list->currentRow();
}

void EngineSettingsDialog::refreshList()
{
    const int keep = m_list->currentRow();
    m_list->clear();
    for (const EngineProfile &p : m_profiles)
        m_list->addItem(QStringLiteral("%1 — %2").arg(p.name, p.path));
    if (!m_profiles.isEmpty())
        m_list->setCurrentRow(qBound(0, keep, int(m_profiles.size()) - 1));
}

void EngineSettingsDialog::refreshCombos()
{
    const QString play = m_playCombo->count() ? m_playCombo->currentData().toString() : m_settings.activePlayEngineId();
    const QString ana = m_analysisCombo->count() ? m_analysisCombo->currentData().toString() : m_settings.activeAnalysisEngineId();
    for (QComboBox *c : {m_playCombo, m_analysisCombo}) {
        c->clear();
        c->addItem(tr("Built-in engine"), kBuiltinEngineId);
        for (const EngineProfile &p : m_profiles)
            c->addItem(p.name.isEmpty() ? p.path : p.name, p.id);
    }
    auto select = [](QComboBox *c, const QString &id) {
        const int i = c->findData(id);
        c->setCurrentIndex(i >= 0 ? i : 0); // удалённый движок → встроенный
    };
    select(m_playCombo, play);
    select(m_analysisCombo, ana);
}

void EngineSettingsDialog::updateButtons()
{
    const int r = currentRow();
    const bool has = r >= 0 && r < m_profiles.size();
    m_edit->setEnabled(has);
    m_remove->setEnabled(has);
    m_up->setEnabled(has && r > 0);
    m_down->setEnabled(has && r < m_profiles.size() - 1);
    m_test->setEnabled(has && !m_probe);
}

void EngineSettingsDialog::setStatus(const QString &text, bool ok)
{
    m_status->setText(QStringLiteral("<span style=\"color:%1\">%2 %3</span>")
                          .arg(ok ? QStringLiteral("#2e9e44") : QStringLiteral("#c0392b"),
                               ok ? QStringLiteral("●") : QStringLiteral("●"), text.toHtmlEscaped()));
}

void EngineSettingsDialog::addEngine()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Select UCI engine executable"));
    if (path.isEmpty())
        return;
    EngineProfile p;
    p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.path = path;
    p.name = QFileInfo(path).completeBaseName();
    m_profiles.push_back(p);
    refreshList();
    m_list->setCurrentRow(int(m_profiles.size()) - 1);
    refreshCombos();
    updateButtons();
}

void EngineSettingsDialog::editEngine()
{
    const int r = currentRow();
    if (r < 0 || r >= m_profiles.size())
        return;
    EngineProfile &p = m_profiles[r];
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Engine name"), tr("Name:"), QLineEdit::Normal, p.name, &ok);
    if (!ok)
        return;
    const QString path = QInputDialog::getText(this, tr("Engine path"), tr("Executable path:"), QLineEdit::Normal, p.path, &ok);
    if (!ok)
        return;
    const QString args = QInputDialog::getText(this, tr("Engine arguments"), tr("Command line arguments (optional):"),
                                               QLineEdit::Normal, p.arguments.join(QLatin1Char(' ')), &ok);
    if (!ok)
        return;
    p.name = name.trimmed().isEmpty() ? QFileInfo(path).completeBaseName() : name.trimmed();
    p.path = path.trimmed();
    p.arguments = args.simplified().isEmpty() ? QStringList() : args.simplified().split(QLatin1Char(' '));
    refreshList();
    refreshCombos();
}

void EngineSettingsDialog::removeEngine()
{
    const int r = currentRow();
    if (r < 0 || r >= m_profiles.size())
        return;
    m_profiles.removeAt(r);
    refreshList();
    refreshCombos();
    updateButtons();
}

void EngineSettingsDialog::moveUp()
{
    const int r = currentRow();
    if (r <= 0 || r >= m_profiles.size())
        return;
    m_profiles.swapItemsAt(r, r - 1);
    refreshList();
    m_list->setCurrentRow(r - 1);
    refreshCombos();
}

void EngineSettingsDialog::moveDown()
{
    const int r = currentRow();
    if (r < 0 || r >= m_profiles.size() - 1)
        return;
    m_profiles.swapItemsAt(r, r + 1);
    refreshList();
    m_list->setCurrentRow(r + 1);
    refreshCombos();
}

void EngineSettingsDialog::autodetect()
{
    const auto found = discovery::scanDirectories(discovery::defaultSearchDirs());
    int added = 0;
    for (const auto &d : found) {
        const QString path = QString::fromStdString(d.path.string());
        bool dup = false;
        for (const EngineProfile &p : m_profiles)
            if (QFileInfo(p.path) == QFileInfo(path))
                dup = true;
        if (dup)
            continue;
        EngineProfile p;
        p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        p.path = path;
        p.name = QString::fromStdString(d.name);
        m_profiles.push_back(p);
        ++added;
    }
    refreshList();
    refreshCombos();
    updateButtons();
    if (added > 0)
        setStatus(tr("Engines found: %1").arg(added), true);
    else
        setStatus(tr("No new engines found. Use \"Add…\" to select an executable manually."), false);
}

void EngineSettingsDialog::cancelProbe()
{
    if (!m_probe)
        return;
    UciEngine *p = m_probe;
    m_probe = nullptr;
    p->disconnect(this);
    p->shutdown();
    p->deleteLater();
}

void EngineSettingsDialog::testConnection()
{
    const int r = currentRow();
    if (r < 0 || r >= m_profiles.size() || m_probe)
        return;
    const EngineProfile prof = m_profiles[r];
    const QString err = UciEngine::checkExecutable(prof.path);
    if (!err.isEmpty()) {
        setStatus(err, false);
        return;
    }
    setStatus(tr("Connecting…"), true);
    m_probe = new UciEngine(prof, this);
    UciEngine *probe = m_probe;

    auto finish = [this, probe](const QString &msg, bool ok) {
        if (m_probe != probe)
            return;
        setStatus(msg, ok);
        cancelProbe();
        updateButtons();
    };
    connect(probe, &UciEngine::readyChanged, this, [this, probe, finish](bool ready) {
        if (ready) {
            const QString n = probe->name();
            const QString a = probe->author();
            finish(tr("Connected: %1%2 (%3 options)")
                       .arg(n, a.isEmpty() ? QString() : QStringLiteral(" — ") + a)
                       .arg(int(probe->declaredOptions().size())),
                   true);
        }
    });
    connect(probe, &UciEngine::errorOccurred, this, [finish](const QString &m) { finish(m, false); });
    QTimer::singleShot(kProbeTimeoutMs, this, [this, probe, finish] {
        if (m_probe == probe)
            finish(tr("Engine did not respond in time"), false);
    });
    updateButtons();
    probe->start();
}

void EngineSettingsDialog::accept()
{
    cancelProbe();
    m_settings.setBuiltinLevel(m_levelSlider->value());
    m_settings.setMoveTimeMs(m_moveTime->value());
    m_settings.setEngines(m_profiles);
    m_settings.setActivePlayEngineId(m_playCombo->currentData().toString());
    m_settings.setActiveAnalysisEngineId(m_analysisCombo->currentData().toString());
    QDialog::accept();
}

} // namespace chess
