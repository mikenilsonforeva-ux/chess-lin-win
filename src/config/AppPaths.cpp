#include "config/AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace chess {

QString AppPaths::dataDir()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.chessqt");
    QDir().mkpath(dir);
    return dir;
}

QString AppPaths::logDir()
{
    const QString dir = dataDir() + QStringLiteral("/logs");
    QDir().mkpath(dir);
    return dir;
}

QString AppPaths::resolveResource(const QString &rel)
{
    const QString onDisk = QCoreApplication::applicationDirPath()
                           + QStringLiteral("/resources/") + rel;
    if (QFileInfo::exists(onDisk))
        return onDisk;
    return QStringLiteral(":/") + rel;
}

} // namespace chess
