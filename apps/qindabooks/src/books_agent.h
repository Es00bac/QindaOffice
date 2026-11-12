// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "agent_provider.h"
#include "agent_service.h"
#include <QMap>
#include <QSet>

namespace QindaOffice::Apps::Books {
class BooksHost;

// Host-owned, GUI-thread provider over the same services as the human UI.
// Accounting posts immediately: corrections are audited void/replacement
// operations, never a synthetic undo stack or direct SQL from an agent.
class BooksAgent final : public QindaTK::AgentProvider {
public:
    explicit BooksAgent(BooksHost *host);
    QJsonObject state() const override;
    QJsonArray actions() const override;
    QJsonObject execute(const QString &action, const QJsonObject &arguments) override;

private:
    void registerServices();
    QJsonArray workflow() const;
    QJsonArray workflowActions() const;
    QString blockedReason() const;
    QJsonObject executeWorkflow(const QString &action, const QJsonObject &arguments);
    QJsonArray printActions() const;
    QJsonObject executePrint(const QString &action, const QJsonObject &arguments);
    QJsonObject serviceSchemas(const QString &domain, const QString &method) const;
    QJsonObject serviceResult(const QVariant &value, const QJsonObject &page, bool readOnly) const;
    void jobFinished(const QString &id, const QVariantMap &result);

    BooksHost *m_host;
    QindaTK::AgentServiceCatalog m_services;
    QSet<QString> m_withoutCompany;
    QStringList m_registrationErrors;
    QMap<QString, QJsonObject> m_jobs;
    QStringList m_jobOrder;
    QJsonArray m_notices;
    quint64 m_noticeSequence = 0;
    bool m_executing = false;
};
} // namespace QindaOffice::Apps::Books
