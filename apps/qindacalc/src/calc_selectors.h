// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector_author.h"
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>
namespace QindaOffice::Quick { class ActionModel; class MenuTree; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
// Window-scoped commands for native slicers/timelines. The engine owns atomic
// connected filtering; this boundary owns protection, Undo, and QML values.
class CalcSelectors final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
public:
    explicit CalcSelectors(CalcHost *);
    void createActions(Quick::ActionModel *);
    void insertMenus(Quick::MenuTree *);
    void wireGrid();
    bool sync(Quick::ActionModel *);
    [[nodiscard]] QUuid current() const;
    [[nodiscard]] QVariantMap state() const;
    Q_INVOKABLE QVariantMap insertState(bool timeline) const;
    Q_INVOKABLE QString insert(const QVariantMap &source, const QStringList &fields);
    Q_INVOKABLE QString applySettings(const QVariantMap &options);
    Q_INVOKABLE QVariantList connections() const;
    Q_INVOKABLE QString applyConnections(const QStringList &reports);
    Q_INVOKABLE QStringList styles() const;
    Q_INVOKABLE QString clear();
    Q_INVOKABLE QString remove();
    Q_INVOKABLE QString setDates(const QString &first, const QString &last);
    Q_INVOKABLE QString chooseItems(const QStringList &keys);
    Q_INVOKABLE QVariantList items() const;
    void activate(const QUuid &, const QVariantMap &, int modifiers);
    void setFrame(const QUuid &, const QRectF &);
signals:
    void changed();
    void insertRequested(bool timeline);
    void settingsRequested();
    void connectionsRequested();
private:
    const Calc::SelectorView *view() const;
    QString viewProblem(const Calc::SelectorView &, bool geometry = false) const;
    QString changesProblem(const QList<Calc::SelectorChange> &) const;
    QString run(const QString &label, const std::function<bool(Calc::Workbook &, QString *)> &);
    QString applyCache(const Calc::SelectorCache &, const QString &label);
    CalcHost *m_host;
    qint32 m_selectionAnchor = -1;
    QUuid m_anchorView;
};
}
