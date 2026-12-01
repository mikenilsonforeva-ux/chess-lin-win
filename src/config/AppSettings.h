#pragma once
/**
 * @file AppSettings.h
 * @brief Типизированная обёртка над QSettings. Все значения валидируются
 *        (clamp / whitelist), изменения сообщаются сигналами.
 */
#include "config/EngineProfile.h"

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

class QSettings;

namespace chess {

enum class Theme { Light, Dark };

/**
 * Настройки приложения. Экземпляр создаётся в main() и передаётся
 * компонентам по ссылке (глобального состояния нет).
 */
class AppSettings : public QObject
{
    Q_OBJECT
public:
    /** Настройки в стандартном месте (реестр / ~/.config). */
    explicit AppSettings(QObject *parent = nullptr);
    /** Настройки в ini-файле (для тестов и portable-режима). */
    explicit AppSettings(const QString &iniFilePath, QObject *parent = nullptr);
    ~AppSettings() override;

    // --- Интерфейс --------------------------------------------------------
    QString language() const;               ///< "ru" (по умолчанию) | "en"
    void setLanguage(const QString &lang);

    Theme theme() const;                    ///< по умолчанию Light
    void setTheme(Theme t);

    int boardSize() const;                  ///< пикселей, 320..1600, по умолчанию 640
    void setBoardSize(int px);

    bool showCoordinates() const;           ///< по умолчанию true
    void setShowCoordinates(bool on);

    bool animationEnabled() const;          ///< по умолчанию true
    void setAnimationEnabled(bool on);

    bool soundEnabled() const;              ///< по умолчанию true
    void setSoundEnabled(bool on);

    QString pieceSet() const;               ///< "classic" | "minimalist" | "merida"
    void setPieceSet(const QString &name);

    // --- Встроенный движок ------------------------------------------------
    int builtinLevel() const;               ///< 1..15, по умолчанию 7
    void setBuiltinLevel(int level);

    /** Лимит времени на ход, мс. 0 = по таблице уровня. */
    int moveTimeMs() const;
    void setMoveTimeMs(int ms);

    // --- Внешние движки ---------------------------------------------------
    QList<EngineProfile> engines() const;
    void setEngines(const QList<EngineProfile> &list);

    QString activePlayEngineId() const;     ///< по умолчанию "builtin"
    void setActivePlayEngineId(const QString &id);

    QString activeAnalysisEngineId() const; ///< по умолчанию "builtin"
    void setActiveAnalysisEngineId(const QString &id);

    /** Сбрасывает данные на диск. */
    void sync();

signals:
    void languageChanged(const QString &lang);
    void themeChanged(chess::Theme theme);
    void boardSettingsChanged();   ///< размер, координаты, анимация, набор фигур
    void soundSettingsChanged();
    void engineSettingsChanged();  ///< уровень, время, список/выбор движков

private:
    std::unique_ptr<QSettings> m_s;
};

} // namespace chess
