#include "gui/SettingsDialog.h"

#include "config/AppSettings.h"
#include "gui/PieceSet.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace chess {

SettingsDialog::SettingsDialog(AppSettings &settings, QWidget *parent) : QDialog(parent), m_settings(settings)
{
    setModal(true);
    buildUi();
    retranslateUi();

    m_language->setCurrentIndex(std::max(0, m_language->findData(m_settings.language())));
    m_theme->setCurrentIndex(m_settings.theme() == Theme::Dark ? 1 : 0);
    m_boardSize->setValue(m_settings.boardSize());
    m_coords->setChecked(m_settings.showCoordinates());
    m_animation->setChecked(m_settings.animationEnabled());
    m_sound->setChecked(m_settings.soundEnabled());
    const int idx = PieceSet::availableSets().indexOf(PieceSet::normalized(m_settings.pieceSet()));
    m_sets->setCurrentRow(std::max(0, idx));
    updatePreview();
}

void SettingsDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    root->addWidget(m_tabs);

    // --- Интерфейс
    auto *ui = new QWidget;
    auto *form = new QFormLayout(ui);
    m_language = new QComboBox(ui);
    m_language->addItem(QStringLiteral("Русский"), QStringLiteral("ru"));
    m_language->addItem(QStringLiteral("English"), QStringLiteral("en"));
    m_theme = new QComboBox(ui);
    m_theme->addItems({QString(), QString()});
    m_boardSize = new QSpinBox(ui);
    m_boardSize->setRange(320, 1600);
    m_boardSize->setSingleStep(40);
    m_boardSize->setSuffix(QStringLiteral(" px"));
    m_coords = new QCheckBox(ui);
    m_animation = new QCheckBox(ui);
    m_sound = new QCheckBox(ui);
    m_langCaption = new QLabel(ui);
    m_themeCaption = new QLabel(ui);
    m_sizeCaption = new QLabel(ui);
    form->addRow(m_langCaption, m_language);
    form->addRow(m_themeCaption, m_theme);
    form->addRow(m_sizeCaption, m_boardSize);
    form->addRow(m_coords);
    form->addRow(m_animation);
    form->addRow(m_sound);
    m_tabs->addTab(ui, QString());

    // --- Фигуры
    auto *pieces = new QWidget;
    auto *pl = new QHBoxLayout(pieces);
    m_sets = new QListWidget(pieces);
    m_sets->setMaximumWidth(180);
    m_preview = new QLabel(pieces);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumSize(300, 110);
    pl->addWidget(m_sets);
    pl->addWidget(m_preview, 1);
    m_tabs->addTab(pieces, QString());
    for (const QString &n : PieceSet::availableSets())
        m_sets->addItem(n);
    connect(m_sets, &QListWidget::currentRowChanged, this, [this] { updatePreview(); });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    root->addWidget(buttons);
}

void SettingsDialog::retranslateUi()
{
    setWindowTitle(tr("Settings"));
    m_tabs->setTabText(0, tr("Interface"));
    m_tabs->setTabText(1, tr("Pieces"));
    m_langCaption->setText(tr("Language:"));
    m_themeCaption->setText(tr("Theme:"));
    m_sizeCaption->setText(tr("Board size:"));
    m_theme->setItemText(0, tr("Light"));
    m_theme->setItemText(1, tr("Dark"));
    m_coords->setText(tr("Show coordinates"));
    m_animation->setText(tr("Animate moves"));
    m_sound->setText(tr("Sound"));
    // Названия наборов фигур
    for (int i = 0; i < m_sets->count(); ++i) {
        const QString id = PieceSet::availableSets().at(i);
        QString title = id;
        if (id == QLatin1String("classic")) title = tr("Classic");
        else if (id == QLatin1String("minimalist")) title = tr("Minimalist");
        else if (id == QLatin1String("merida")) title = tr("Merida");
        else if (id == QLatin1String("glossy")) title = tr("Glossy");
        m_sets->item(i)->setText(title);
    }
}

void SettingsDialog::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QDialog::changeEvent(event);
}

void SettingsDialog::updatePreview()
{
    const int row = m_sets->currentRow();
    if (row < 0)
        return;
    const PieceSet set(PieceSet::availableSets().at(row));
    const int px = 48;
    const PieceType types[] = {King, Queen, Rook, Bishop, Knight, Pawn};
    QPixmap pm(px * 6, px * 2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 6; ++i) {
            p.fillRect(i * px, c * px, px, px, ((i + c) & 1) ? QColor(0xb5, 0x88, 0x63) : QColor(0xf0, 0xd9, 0xb5));
            p.drawPixmap(i * px, c * px, set.pixmap(makePiece(Color(c), types[i]), px));
        }
    p.end();
    m_preview->setPixmap(pm);
}

void SettingsDialog::accept()
{
    // Порядок: сначала всё, что не вызывает перерисовок, затем язык/тему.
    m_settings.setBoardSize(m_boardSize->value());
    m_settings.setShowCoordinates(m_coords->isChecked());
    m_settings.setAnimationEnabled(m_animation->isChecked());
    m_settings.setSoundEnabled(m_sound->isChecked());
    const int row = m_sets->currentRow();
    if (row >= 0)
        m_settings.setPieceSet(PieceSet::availableSets().at(row));
    m_settings.setTheme(m_theme->currentIndex() == 1 ? Theme::Dark : Theme::Light);
    m_settings.setLanguage(m_language->currentData().toString());
    QDialog::accept();
}

} // namespace chess
