// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shape_spec.h"
#include "drawing_doc.h"
#include "calc_drawing_theme.h"
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
struct StylePatch;
class CalcShapes final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QUuid current READ current NOTIFY changed)
    Q_PROPERTY(bool selected READ selected NOTIFY changed)
    Q_PROPERTY(QVariantList objects READ objects NOTIFY changed)
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)
    Q_PROPERTY(bool textEditing READ textEditing NOTIFY textEditingChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
public:
    explicit CalcShapes(CalcHost *);
    void createActions();
    void insertMenus();
    void wireGrid();
    void sync();
    QUuid current() const;
    bool selected() const { return !current().isNull(); }
    QVariantList objects() const;
    QVariantList presets() const;
    Q_INVOKABLE void select(const QUuid &);
    Q_INVOKABLE QString insert(const QString &geometry, bool textBox = false);
    Q_INVOKABLE QVariantMap state() const;
    Q_INVOKABLE QVariantMap beginFormat();
    Q_INVOKABLE QString apply(const QUuid &, const QVariantMap &);
    bool applyCellPatch(const StylePatch &);
    bool textEditing() const { return !m_textId.isNull(); }
    QString problem() const { return m_problem; }
    Q_INVOKABLE bool beginText(const QString &initial = {});
    Q_INVOKABLE QString editorHtml() const;
    Q_INVOKABLE QVariantMap textStyle() const;
    Q_INVOKABLE void editText(const QString &text);
    // GUI-thread atomic native draft edit. Original UTF-16 ranges are
    // disjoint; one successful batch is one native-text Undo step.
    Q_INVOKABLE QString replaceTextRanges(const QString &expectedText, const QVariantList &edits);
    int textUndoDepth() const { return int(m_textUndo.size()); }
    Q_INVOKABLE void updateEditor(QObject *editor);
    QString pasteText(const QString &text);
    Q_INVOKABLE QString formatText(const QVariantMap &changes, int start = -1, int end = -1);
    Q_INVOKABLE void textSelection(int start, int end);
    Q_INVOKABLE bool finishText(bool commit);
    Q_INVOKABLE bool undoText(bool redo = false);
    void copyText(bool cut) { if (textEditing()) emit textCopyRequested(cut); }
signals:
    void changed();
    void insertRequested();
    void formatRequested();
    void textEditingChanged();
    void textReloadRequested(int start, int end);
    void textTypingFormatRequested(const QVariantMap &changes);
    void textCopyRequested(bool cut);
private:
    bool currentTextSource() const;
    void rememberText();
    CalcHost *m_host;
    mutable DrawingThemeCache m_theme;
    struct TextStep { Drawing::Doc doc; int start = 0, end = 0; QVariantMap typing; };
    QList<TextStep> m_textUndo, m_textRedo;
    Calc::ShapeSpec m_formatBefore, m_textBefore;
    QRectF m_formatFrame, m_textFrame;
    QUuid m_formatId, m_formatSheet, m_textId, m_textSheet;
    Drawing::Doc m_textDraft;
    int m_textStart = 0, m_textEnd = 0, m_typingPosition = -1;
    QVariantMap m_typingFormat;
    QString m_problem;
};
}
