// SPDX-License-Identifier: GPL-3.0-or-later
#include "pptx_write_text.h"
namespace QindaOffice::Show::Pptx {
namespace {
Drawing::IO::WriteContext writer(PartWriter &out)
{
    return {
        [&out](const QByteArray &bytes, const QString &mime) { return out.relate(relType("image"), out.session.media(bytes, mime)); },
        [&out](const QString &target) { return out.hyperlink(target); },
        [&out](Ooxml::XmlElement &element, const QString &part) { out.carry(element, part); }
    };
}
}
Ooxml::XmlElementPtr fillElement(PartWriter &out, const QColor &plain, const FillStyle &style)
{ auto context = writer(out); return Drawing::IO::fillElement(context, plain, style); }
Ooxml::XmlElementPtr textBodyElement(PartWriter &out, const QString &ns, const QList<TextParagraph> &paragraphs,
                                     const TextBodyStyle &body, const TextSource &source)
{ auto context = writer(out); return Drawing::IO::textBodyElement(context, ns, paragraphs, body, source); }
Ooxml::XmlElementPtr backgroundElement(PartWriter &out, const Background &background)
{
    auto bg = std::make_shared<Ooxml::XmlElement>(nsP(), QStringLiteral("bg"));
    auto &pr = bg->appendElement(nsP(), QStringLiteral("bgPr"));
    pr.appendElement(fillElement(out, background.color, background.style));
    pr.appendElement(nsA(), QStringLiteral("effectLst"));
    return bg;
}
}
