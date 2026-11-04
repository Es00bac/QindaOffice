// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "comment_threads.h"
#include "calc_accessibility.h"
#include "calc_edit_ranges.h"
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Quick { class ActionModel; class MenuTree; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class CalcAccessibility;
class CalcReview final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QVariantList threads READ threads NOTIFY changed)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcAccessibility *accessibility READ accessibility CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcEditRanges *editRanges READ editRanges CONSTANT)
public:
    explicit CalcReview(CalcHost *host);
    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model);
    [[nodiscard]] QVariantList threads() const;
    [[nodiscard]] CalcAccessibility *accessibility() const { return m_accessibility; }
    [[nodiscard]] CalcEditRanges *editRanges() const { return m_editRanges; }
    // A read-only snapshot of live cells plus retained metadata. sheet=-1 uses
    // the active sheet; picking a sheet in Statistics does not activate it.
    Q_INVOKABLE QVariantMap statisticsState(int sheet = -1) const;
    Q_INVOKABLE QVariantMap threadState(const QString &rootId) const;
    Q_INVOKABLE QVariantMap post(const QString &rootId, const QString &text, const QString &author);
    Q_INVOKABLE QString editMessage(const QString &id, const QString &text);
    Q_INVOKABLE QString resolve(const QString &rootId, bool done);
    Q_INVOKABLE QString removeReply(const QString &id);
    Q_INVOKABLE QString runDeleteReply(const QString &id);
    Q_INVOKABLE QString removeThread(const QString &rootId);
    // The dialog supplies its pinned identity; menu/panel activations use the
    // cursor. Both execute the same persistent ActionEntry on the GUI thread.
    Q_INVOKABLE QString runCommentCommand(const QString &command, const QString &rootId);
    Q_INVOKABLE QString convertNotes();
    Q_INVOKABLE void showThread(const QString &rootId);
signals:
    void changed();
    void commentsRequested(const QString &rootId);
    void statisticsRequested();
    void statisticsChanged();
private:
    [[nodiscard]] int sheetOf(const QString &id) const;
    [[nodiscard]] QString currentRoot() const;
    [[nodiscard]] QString refusal(int sheet) const;
    QindaOffice::Calc::CommentPerson authorFor(const QString &name);
    void navigate(int step);
    CalcHost *m_host;
    CalcAccessibility *m_accessibility;
    CalcEditRanges *m_editRanges;
    QindaOffice::Calc::CommentPerson m_author;
    QString m_commandRoot;
    QString m_commandReply;
    QString m_commandError;
};
}
