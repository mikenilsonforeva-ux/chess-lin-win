#include "config/Logging.h"

#include <QDateTime>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QtGlobal>

#include <cstdio>

namespace chess {

Q_LOGGING_CATEGORY(lcCore, "chess.core")
Q_LOGGING_CATEGORY(lcEngine, "chess.engine")
Q_LOGGING_CATEGORY(lcUci, "chess.uci")
Q_LOGGING_CATEGORY(lcGui, "chess.gui")

namespace logging {
namespace {

// Message handler в Qt — свободная функция без контекста, поэтому состояние
// файла вынужденно живёт здесь. Оно изолировано в этом .cpp и защищено мьютексом.
struct State
{
    QMutex mutex;
    QFile file;
    QString path;
    qint64 maxBytes = 1024 * 1024;
    int keep = 3;
    QtMsgType minLevel = QtInfoMsg;
};

State &state()
{
    static State s;
    return s;
}

int severity(QtMsgType t)
{
    switch (t) {
    case QtDebugMsg:    return 0;
    case QtInfoMsg:     return 1;
    case QtWarningMsg:  return 2;
    case QtCriticalMsg: return 3;
    case QtFatalMsg:    return 4;
    }
    return 1;
}

const char *levelName(QtMsgType t)
{
    switch (t) {
    case QtDebugMsg:    return "DEBUG";
    case QtInfoMsg:     return "INFO";
    case QtWarningMsg:  return "WARN";
    case QtCriticalMsg: return "ERROR";
    case QtFatalMsg:    return "FATAL";
    }
    return "?";
}

QtMsgType levelFromEnv()
{
    const QByteArray v = qgetenv("CHESS_LOG_LEVEL").trimmed().toLower();
    if (v == "debug")    return QtDebugMsg;
    if (v == "warning")  return QtWarningMsg;
    if (v == "critical") return QtCriticalMsg;
    return QtInfoMsg;
}

/** Вызывается под мьютексом. */
void rotateLocked(State &s)
{
    s.file.close();
    QFile::remove(QStringLiteral("%1.%2").arg(s.path).arg(s.keep));
    for (int i = s.keep - 1; i >= 1; --i)
        QFile::rename(QStringLiteral("%1.%2").arg(s.path).arg(i),
                      QStringLiteral("%1.%2").arg(s.path).arg(i + 1));
    QFile::rename(s.path, s.path + QStringLiteral(".1"));
    s.file.setFileName(s.path);
    s.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
}

void handler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg)
{
    State &s = state();
    if (severity(type) < severity(s.minLevel))
        return;

    const QString line = QStringLiteral("%1 [%2] %3: %4\n")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")),
                                  QString::fromLatin1(levelName(type)),
                                  QString::fromLatin1(ctx.category ? ctx.category : "default"),
                                  msg);
    const QByteArray bytes = line.toUtf8();

    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stderr);

    QMutexLocker lock(&s.mutex);
    if (s.file.isOpen()) {
        if (s.file.size() + bytes.size() > s.maxBytes)
            rotateLocked(s);
        if (s.file.isOpen()) {
            s.file.write(bytes);
            s.file.flush();
        }
    }
    if (type == QtFatalMsg)
        std::abort();
}

} // namespace

bool install(const QString &logDir)
{
    State &s = state();
    {
        QMutexLocker lock(&s.mutex);
        s.minLevel = levelFromEnv();
        s.path = logDir + QStringLiteral("/chess.log");
        if (s.file.isOpen())
            s.file.close();
        s.file.setFileName(s.path);
        s.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    }
    if (s.minLevel == QtDebugMsg)
        QLoggingCategory::setFilterRules(QStringLiteral("chess.*.debug=true"));
    qInstallMessageHandler(handler);
    return state().file.isOpen();
}

QString currentLogFile()
{
    State &s = state();
    QMutexLocker lock(&s.mutex);
    return s.file.isOpen() ? s.path : QString();
}

void shutdown()
{
    State &s = state();
    QMutexLocker lock(&s.mutex);
    if (s.file.isOpen())
        s.file.close();
}

} // namespace logging
} // namespace chess
