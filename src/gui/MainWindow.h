#pragma once
/**
 * @file MainWindow.h
 * @brief Главное окно. В части 1 — рабочая заглушка (меню, смена языка на лету);
 *        полноценный интерфейс появится в части 5.
 */
#include <QMainWindow>

class QLabel;
class QMenu;
class QAction;

namespace chess {

class AppSettings;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(AppSettings &settings, QWidget *parent = nullptr);

protected:
    /** Обрабатывает QEvent::LanguageChange -> retranslateUi(). */
    void changeEvent(QEvent *event) override;

private slots:
    void showAbout();

private:
    void buildUi();
    void retranslateUi();

    AppSettings &m_settings;
    QLabel *m_placeholder = nullptr;
    QMenu *m_gameMenu = nullptr;
    QMenu *m_helpMenu = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_aboutAction = nullptr;
};

} // namespace chess
