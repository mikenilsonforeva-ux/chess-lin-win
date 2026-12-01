#pragma once
/**
 * @file LanguageManager.h
 * @brief Загрузка/смена QTranslator на лету. Установка/снятие переводчика
 *        автоматически рассылает QEvent::LanguageChange всем виджетам.
 */
#include <QObject>
#include <QString>

#include <memory>

class QTranslator;

namespace chess {

class LanguageManager : public QObject
{
    Q_OBJECT
public:
    explicit LanguageManager(QObject *parent = nullptr);
    ~LanguageManager() override;

    /** Текущий код языка ("ru" | "en"). */
    QString language() const { return m_lang; }

public slots:
    /**
     * Переключает язык. Исходные строки в коде — английские, поэтому для "en"
     * переводчик всё равно ставится (chess_en.qm) — это даёт единообразие.
     * @return через сигнал/лог; при отсутствии .qm остаётся английский.
     */
    void setLanguage(const QString &lang);

private:
    std::unique_ptr<QTranslator> m_translator;
    QString m_lang;
};

} // namespace chess
