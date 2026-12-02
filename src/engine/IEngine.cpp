#include "engine/IEngine.h"

#include <QMetaType>

#include <mutex>

namespace chess {

void IEngine::registerMetaTypes()
{
    static std::once_flag flag;
    std::call_once(flag, [] {
        qRegisterMetaType<chess::EngineInfo>("chess::EngineInfo");
        qRegisterMetaType<chess::BestMoveInfo>("chess::BestMoveInfo");
        qRegisterMetaType<chess::AnalysisInfo>("chess::AnalysisInfo");
    });
}

IEngine::IEngine(QObject *parent) : QObject(parent)
{
    registerMetaTypes();
}

IEngine::~IEngine() = default;

} // namespace chess
