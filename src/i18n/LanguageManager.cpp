#include "i18n/LanguageManager.h"

#include "config/Logging.h"

#include <QCoreApplication>
#include <QTranslator>

namespace chess {

LanguageManager::LanguageManager(QObject *parent) : QObject(parent) {}

LanguageManager::~LanguageManager()
{
    if (m_translator)
        QCoreApplication::removeTranslator(m_translator.get());
}

void LanguageManager::setLanguage(const QString &lang)
{
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator.get());
        m_translator.reset();
    }

    auto tr = std::make_unique<QTranslator>();
    // qt_add_translations(... RESOURCE_PREFIX "/i18n") кладёт :/i18n/chess_<lang>.qm
    const QString resource = QStringLiteral(":/i18n/chess_%1.qm").arg(lang);
    if (tr->load(resource)) {
        QCoreApplication::installTranslator(tr.get());
        m_translator = std::move(tr);
        qCInfo(lcGui) << "Language set to" << lang;
    } else {
        qCWarning(lcGui) << "Translation not found:" << resource << "- using source strings";
    }
    m_lang = lang;
}

} // namespace chess
