#pragma once
/**
 * @file EngineProfile.h
 * @brief Профиль внешнего UCI-движка (хранится в QSettings).
 */
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace chess {

/** Описание движка в списке движков пользователя. */
struct EngineProfile
{
    QString id;            ///< Уникальный идентификатор (UUID); "builtin" зарезервирован.
    QString name;          ///< Отображаемое имя.
    QString path;          ///< Путь к исполняемому файлу.
    QStringList arguments; ///< Аргументы командной строки.
    QVariantMap options;   ///< Значения UCI-опций (setoption name X value Y).

    bool operator==(const EngineProfile &o) const
    {
        return id == o.id && name == o.name && path == o.path
               && arguments == o.arguments && options == o.options;
    }
};

/** Идентификатор встроенного движка. */
inline const QString kBuiltinEngineId = QStringLiteral("builtin");

} // namespace chess
