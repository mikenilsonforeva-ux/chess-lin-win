#pragma once
/**
 * @file EngineManager.h
 * @brief Фабрика движков по настройкам: создаёт встроенный или внешний UCI-движок
 *        для игры/анализа и применяет к нему уровень, время и опции профиля.
 */
#include "config/EngineProfile.h"
#include "engine/IEngine.h"

#include <QList>
#include <QObject>

#include <memory>

namespace chess {

class AppSettings;

class EngineManager : public QObject
{
    Q_OBJECT
public:
    struct Choice
    {
        QString id;
        QString title;
    };

    explicit EngineManager(AppSettings &settings, QObject *parent = nullptr);

    /** "Встроенный движок" + все профили из настроек. */
    QList<Choice> choices() const;

    /**
     * Создаёт движок по идентификатору; для неизвестного id или профиля с неверным путём
     * возвращает встроенный (причина — в `fallbackReason`). start() вызывает владелец.
     */
    std::unique_ptr<IEngine> create(const QString &id, QObject *parent = nullptr, QString *fallbackReason = nullptr) const;
    std::unique_ptr<IEngine> createPlayEngine(QObject *parent = nullptr, QString *fallbackReason = nullptr) const;
    std::unique_ptr<IEngine> createAnalysisEngine(QObject *parent = nullptr, QString *fallbackReason = nullptr) const;

    /** Профиль по id; пустой id результата — не найден. */
    EngineProfile profile(const QString &id) const;

private:
    AppSettings &m_settings;
};

} // namespace chess
