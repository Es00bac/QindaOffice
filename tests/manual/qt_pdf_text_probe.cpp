// SPDX-License-Identifier: GPL-3.0-or-later
// Independent Qt/font diagnostic; see verification.md's D-153 printing limit.
// Build with Qt6Gui/Qt6Core and pass an existing output directory. No Office
// library participates, so a failure here is not caused by native shape XML.
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPdfWriter>
#include <QTextLayout>
#include <QDir>

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    if (argc != 2 || !QDir(QString::fromLocal8Bit(argv[1])).exists()) return 2;
    const QDir output(QString::fromLocal8Bit(argv[1]));
    for (int mode = 0; mode < 4; ++mode) {
        QPdfWriter pdf(output.filePath(QStringLiteral("qt-text-%1.pdf").arg(mode)));
        pdf.setResolution(72);
        QPainter painter(&pdf);
        QFont font(QStringLiteral("Calibri")); font.setPointSizeF(11);
        font.setHintingPreference(QFont::PreferNoHinting);
        painter.setFont(font); painter.translate(50, 50); painter.rotate(8);
        const QString text = QStringLiteral("Native shape label");
        if (mode == 0) painter.drawText(QPointF(0, 0), text);
        else {
            QImage device(1, 1, QImage::Format_ARGB32_Premultiplied);
            device.setDotsPerMeterX(2835); device.setDotsPerMeterY(2835);
            QTextLayout layout(text, font, mode == 1 ? nullptr : &device);
            QTextOption option; option.setUseDesignMetrics(true); layout.setTextOption(option);
            if (mode == 3) {
                QTextCharFormat format; format.setFont(font);
                layout.setFormats({{0, int(text.size()), format}});
            }
            layout.beginLayout(); auto line = layout.createLine(); line.setLineWidth(300);
            layout.endLayout(); layout.draw(&painter, QPointF());
        }
        painter.end();
    }
}
