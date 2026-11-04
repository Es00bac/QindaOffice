// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The Format Cells previews (M107, D-124) drawn with the grid's own painter,
// so what the Font, Fill and Alignment tabs show is what the cell will look
// like, and the Border tab's diagram draws the real line styles:
//
//  * "sample": one cell of text — the draft's font, alignment, rotation, fill
//    (colour, pattern, gradient) and borders on paper;
//  * "borders": the Border tab's picture — a block of cells (one, or two by
//    two when the selection has inside lines) with the draft's lines, the
//    diagonals across the whole block and faint guides at the corners; a
//    click near a line, or on a diagonal, asks for it (edgeClicked).
//
// `fields` is the dialog's draft in the keys of CalcFormatCells::state().
// The document colours are fixed (paper white, black ink, D-004); the guides
// are chrome and come from the QML.

#include <QColor>
#include <QQuickPaintedItem>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Apps::QindaCalc {

class FormatPreviewItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantMap fields READ fields WRITE setFields NOTIFY fieldsChanged)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool insideLines READ insideLines WRITE setInsideLines NOTIFY modeChanged)
    // "sample" mode draws the cell's lines too when asked (the Font and Fill tabs show the text and
    // the fill only, as Excel's do).
    Q_PROPERTY(bool showBorders READ showBorders WRITE setShowBorders NOTIFY modeChanged)
    Q_PROPERTY(QColor guideColor READ guideColor WRITE setGuideColor NOTIFY modeChanged)
public:
    explicit FormatPreviewItem(QQuickItem *parent = nullptr);

    [[nodiscard]] QVariantMap fields() const { return m_fields; }
    void setFields(const QVariantMap &fields);
    [[nodiscard]] QString text() const { return m_text; }
    void setText(const QString &text);
    [[nodiscard]] QString mode() const { return m_mode; }
    void setMode(const QString &mode);
    [[nodiscard]] bool insideLines() const { return m_inside; }
    void setInsideLines(bool inside);
    [[nodiscard]] bool showBorders() const { return m_showBorders; }
    void setShowBorders(bool show);
    [[nodiscard]] QColor guideColor() const { return m_guide; }
    void setGuideColor(const QColor &color);

    void paint(QPainter *painter) override;

signals:
    void fieldsChanged();
    void textChanged();
    void modeChanged();
    // "left", "right", "top", "bottom", "insideV", "insideH", "diagUp" or "diagDown".
    void edgeClicked(const QString &edge);

protected:
    void mousePressEvent(QMouseEvent *event) override;

private:
    [[nodiscard]] QRectF blockRect() const;
    void paintSample(QPainter &p);
    void paintBorders(QPainter &p);

    QVariantMap m_fields;
    QString m_text = QStringLiteral("AaBbCc");
    QString m_mode = QStringLiteral("sample");
    bool m_inside = true;
    bool m_showBorders = false;
    QColor m_guide = QColor(0x80, 0x80, 0x88);
};

} // namespace QindaOffice::Apps::QindaCalc
