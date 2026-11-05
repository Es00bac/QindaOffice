// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_proof_text.h"
#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <memory>
namespace Sonnet { class Speller; }
namespace QindaOffice::Quick { class ActionModel; class MenuTree; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class CalcSpelling final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    Q_PROPERTY(bool draftActive READ draftActive NOTIFY changed)
public:
    explicit CalcSpelling(CalcHost *host);
    ~CalcSpelling() override;
    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    [[nodiscard]] QVariantMap state() const;
    [[nodiscard]] QVariantList languages() const;
    [[nodiscard]] bool draftActive() const { return !m_draftSource.isEmpty(); }
    Q_INVOKABLE void begin(const QString &scope = QStringLiteral("auto"));
    Q_INVOKABLE void beginDraft(const QString &text, int from, int to, const QString &source);
    Q_INVOKABLE void setLanguage(const QString &code);
    Q_INVOKABLE void setOptions(bool ignoreUppercase, bool ignoreNumbers);
    Q_INVOKABLE QString runCommand(const QString &id, const QString &replacement = {});
    Q_INVOKABLE void finish();
signals:
    void changed();
    void beginRequested();
    void dialogRequested();
    void draftUpdated(const QString &source, const QString &text);
    void draftFinished(const QString &source);
private:
    struct History { QList<ProofText> texts; int index = 0; int offset = 0; int undoIndex = -1; int shapeUndoDepth = -1; };
    void advance();
    void notify();
    void ignore(bool all);
    void addWord();
    void addAutoCorrect();
    void reloadOptions(bool restart = true);
    void change(bool all);
    void undoLast();
    [[nodiscard]] bool skipped(const QString &word) const;
    [[nodiscard]] bool hasIssue() const;
    [[nodiscard]] bool canUndoSpelling() const;
    CalcHost *m_host;
    std::unique_ptr<Sonnet::Speller> m_speller;
    QList<ProofText> m_texts;
    QList<History> m_history;
    QSet<QString> m_ignored;
    QSet<QString> m_personal;
    int m_index = 0;
    int m_offset = 0;
    int m_length = 0;
    QString m_word, m_error, m_proposed, m_scope, m_draftSource;
    QUuid m_draftShape;
    int m_draftStart = 0;
    int m_draftEnd = 0;
    bool m_ignoreUppercase = true;
    bool m_ignoreNumbers = true;
    bool m_ignoreAddresses = true;
    bool m_repeatedWords = true;
    bool m_repeatedIssue = false;
    bool m_changingOptions = false;
    QVariantMap m_proofOptions;
    bool m_running = false;
    bool m_applying = false;
};
} // namespace QindaOffice::Apps::QindaCalc
