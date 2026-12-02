#pragma once
/**
 * @file EngineSettingsDialog.h
 * @brief Диалог «Движки»: уровень встроенного движка (1–15) и лимит времени, список внешних
 *        UCI-движков (добавить/изменить/удалить/порядок/автопоиск/проверка соединения),
 *        выбор движка для игры и для анализа.
 */
#include "config/EngineProfile.h"

#include <QDialog>
#include <QList>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;

namespace chess {

class AppSettings;
class UciEngine;

class EngineSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EngineSettingsDialog(AppSettings &settings, QWidget *parent = nullptr);

protected:
    void changeEvent(QEvent *event) override;

private slots:
    void onLevelChanged(int level);
    void addEngine();
    void editEngine();
    void removeEngine();
    void moveUp();
    void moveDown();
    void autodetect();
    void testConnection();
    void updateButtons();
    void accept() override;

private:
    void buildUi();
    void retranslateUi();
    void refreshList();
    void refreshCombos();
    int currentRow() const;
    void setStatus(const QString &text, bool ok);
    void cancelProbe();
    QString levelDescription(int level) const;

    AppSettings &m_settings;
    QList<EngineProfile> m_profiles; ///< рабочая копия; в настройки пишется по OK

    QSlider *m_levelSlider = nullptr;
    QLabel *m_levelValue = nullptr;
    QLabel *m_levelInfo = nullptr;
    QSpinBox *m_moveTime = nullptr;
    QLabel *m_levelCaption = nullptr;
    QLabel *m_moveTimeCaption = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_add = nullptr, *m_edit = nullptr, *m_remove = nullptr, *m_up = nullptr, *m_down = nullptr;
    QPushButton *m_auto = nullptr, *m_test = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_playCaption = nullptr, *m_analysisCaption = nullptr, *m_listCaption = nullptr;
    QComboBox *m_playCombo = nullptr;
    QComboBox *m_analysisCombo = nullptr;
    UciEngine *m_probe = nullptr; ///< временный движок для «Проверить соединение»
};

} // namespace chess
