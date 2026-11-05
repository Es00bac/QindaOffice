// SPDX-License-Identifier: GPL-3.0-or-later
#include "pptx_context.h"
namespace QindaOffice::Show::Pptx {
QString appLayoutName(const QString &type)
{
    if (type == u"title" || type == u"secHead" || type == u"titleOnly") {
        return QStringLiteral("title");
    }
    if (type == u"blank") {
        return QStringLiteral("blank");
    }
    if (type == u"objOnly") {
        return QStringLiteral("content");
    }
    if (type.startsWith(QLatin1String("two")) || type == u"objAndTx" || type == u"txAndObj" || type == u"fourObj") {
        return QStringLiteral("title+2content");
    }
    return QStringLiteral("title+content");
}

}
