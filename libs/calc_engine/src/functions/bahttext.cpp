// SPDX-License-Identifier: GPL-3.0-or-later
// BAHTTEXT (M102, D-118): a number spelled in Thai as baht and satang.
//
// Thai number words, which this follows:
//  * 0 ศูนย์; 1..9 หนึ่ง สอง สาม สี่ ห้า หก เจ็ด แปด เก้า; the places สิบ
//    (10) ร้อย (100) พัน (1,000) หมื่น (10,000) แสน (100,000) and ล้าน
//    (1,000,000, which repeats: a million million is ล้านล้าน);
//  * 10 is สิบ (not "one ten"), 20..29 are ยี่สิบ …, and a 1 in the units
//    place is เอ็ด, not หนึ่ง, whenever a higher digit stands before it
//    (11 สิบเอ็ด, 101 หนึ่งร้อยเอ็ด, 1,000,001 หนึ่งล้านเอ็ด) — a lone 1 is หนึ่ง;
//  * the amount is rounded to the satang: "<baht>บาท" and, when satang
//    remain, "<satang>สตางค์", else ถ้วน ("exactly"); less than one baht is
//    the satang alone (0.50 ห้าสิบสตางค์); a negative has ลบ in front.

#include "text_m102.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

const QString &digitWord(int d)
{
    static const QString words[] = {
        QStringLiteral("ศูนย์"), QStringLiteral("หนึ่ง"), QStringLiteral("สอง"), QStringLiteral("สาม"),
        QStringLiteral("สี่"),   QStringLiteral("ห้า"),   QStringLiteral("หก"),  QStringLiteral("เจ็ด"),
        QStringLiteral("แปด"),   QStringLiteral("เก้า")};
    return words[d];
}

const QString &placeWord(int place)
{
    static const QString words[] = {QString(),
                                    QStringLiteral("สิบ"),
                                    QStringLiteral("ร้อย"),
                                    QStringLiteral("พัน"),
                                    QStringLiteral("หมื่น"),
                                    QStringLiteral("แสน")};
    return words[place];
}

// 1 .. 999,999. `higher`: digits stand before this group.
QString group(qint64 n, bool higher)
{
    QString out;
    for (int place = 5; place >= 0; --place) {
        qint64 unit = 1;
        for (int k = 0; k < place; ++k) {
            unit *= 10;
        }
        const int d = int((n / unit) % 10);
        if (d == 0) {
            continue;
        }
        if (place == 1) {
            out += d == 1 ? placeWord(1) : (d == 2 ? QStringLiteral("ยี่") + placeWord(1) : digitWord(d) + placeWord(1));
        } else if (place == 0) {
            out += d == 1 && (n > 1 || higher) ? QStringLiteral("เอ็ด") : digitWord(d);
        } else {
            out += digitWord(d) + placeWord(place);
        }
    }
    return out;
}

QString spell(qint64 n)
{
    if (n == 0) {
        return digitWord(0);
    }
    const QString million = QStringLiteral("ล้าน");
    if (n >= 1000000) {
        const qint64 low = n % 1000000;
        return spell(n / 1000000) + million + (low != 0 ? group(low, true) : QString());
    }
    return group(n, false);
}

} // namespace

QString thaiBahtText(double value)
{
    const bool negative = value < 0;
    const qint64 satangTotal = qint64(std::llround(std::abs(value) * 100.0));
    const qint64 baht = satangTotal / 100;
    const qint64 satang = satangTotal % 100;
    QString out = negative && satangTotal != 0 ? QStringLiteral("ลบ") : QString();
    if (baht != 0 || satang == 0) {
        out += spell(baht) + QStringLiteral("บาท");
    }
    out += satang == 0 ? QStringLiteral("ถ้วน") : spell(satang) + QStringLiteral("สตางค์");
    return out;
}

} // namespace QindaOffice::Calc
