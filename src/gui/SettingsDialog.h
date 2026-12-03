#pragma once
/**
 * @file SettingsDialog.h
 * @brief Настройки интерфейса: вкладки «Интерфейс» (язык, тема, размер доски, координаты,
 *        анимация, звук) и «Фигуры» (выбор набора с превью). Применяется по OK.
 */
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QSpinBox;
class QTabWidget;

namespace chess {

class AppSettings;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(AppSettings &settings, QWidget *parent = nullptr);

protected:
    void changeEvent(QEvent *event) override;
    void accept() override;

private:
    void buildUi();
    void retranslateUi();
    void updatePreview();

    AppSettings &m_settings;
    QTabWidget *m_tabs = nullptr;
    QComboBox *m_language = nullptr;
    QComboBox *m_theme = nullptr;
    QSpinBox *m_boardSize = nullptr;
    QCheckBox *m_coords = nullptr;
    QCheckBox *m_animation = nullptr;
    QCheckBox *m_sound = nullptr;
    QListWidget *m_sets = nullptr;
    QLabel *m_preview = nullptr;
    QLabel *m_langCaption = nullptr, *m_themeCaption = nullptr, *m_sizeCaption = nullptr;
};

} // namespace chess
