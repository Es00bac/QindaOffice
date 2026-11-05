// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_snapshot.h"
#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <cmath>
namespace QindaOffice::Chart {
QByteArray snapshotPng(const Model &model, const QSizeF &logical, const PaintOptions &options, QString *error)
{
    const auto fail = [&](const QString &reason) { if (error) *error = reason; return QByteArray(); };
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        return fail(QStringLiteral("Chart compatibility images need an initialized GUI font service."));
    if (!std::isfinite(logical.width()) || !std::isfinite(logical.height()) || logical.width() <= 0 || logical.height() <= 0)
        return fail(QStringLiteral("The chart compatibility image has invalid dimensions."));
    if (model.plots.isEmpty() || model.series.isEmpty())
        return fail(QStringLiteral("The chart has no supported series to render as a compatibility image."));
    const qreal scale = qMin(qreal(2), qMin(4096 / logical.width(), 4096 / logical.height()));
    const QSize pixels(qMax(1, qRound(logical.width() * scale)), qMax(1, qRound(logical.height() * scale)));
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return fail(QStringLiteral("The chart compatibility image could not be allocated."));
    image.fill(options.surface.isValid() ? options.surface : QColor(Qt::white));
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing); painter.setRenderHint(QPainter::TextAntialiasing);
    painter.scale(pixels.width() / logical.width(), pixels.height() / logical.height());
    paint(&painter, QRectF(QPointF(), logical), model, options); painter.end();
    QByteArray bytes; QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return fail(QStringLiteral("The chart compatibility image could not be encoded."));
    return bytes;
}
}
