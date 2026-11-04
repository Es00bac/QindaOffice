// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's date and time functions (vba_builtins.h): Now, Date, Time, Timer,
// DateSerial, TimeSerial, DateValue, TimeValue, Year … Second, Weekday,
// WeekdayName, MonthName, DateAdd, DateDiff, DatePart, IsDate.

#include "vba_builtins.h"

#include "vba_date.h"
#include "vba_interpreter.h"

#include <QLocale>

#include <cmath>

namespace QindaOffice::Vba {
namespace {

Value arg(Interpreter &vm, const Args &a, int i)
{
    return i < a.size() && !a.at(i).missing ? vm.scalar(a.at(i).value) : Value();
}

bool has(const Args &a, int i)
{
    return i < a.size() && !a.at(i).missing;
}

double nowSerial()
{
    const QDateTime now = QDateTime::currentDateTime();
    return serialOf(now.date(), QTime(now.time().hour(), now.time().minute(), now.time().second()));
}

// Day of the week, 1 = `first` (vbSunday = 1 … vbSaturday = 7).
int weekday(double serial, int first)
{
    const int dow = dateOf(serial).dayOfWeek() % 7 + 1; // Sunday = 1
    return (dow - first + 7) % 7 + 1;
}

Builtin part(int which)
{
    return {[which](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const double serial = v.toDate();
        const QDate d = dateOf(serial);
        const QTime t = timeOf(serial);
        const int values[6] = {d.year(), d.month(), d.day(), t.hour(), t.minute(), t.second()};
        return Value::integer(values[which]);
    }, 1, 1};
}

qint64 monthsBetween(const QDate &a, const QDate &b)
{
    return qint64(b.year() - a.year()) * 12 + (b.month() - a.month());
}

double dateAdd(const QString &interval, double n, double serial)
{
    const QString i = interval.toLower();
    const QDate d = dateOf(serial);
    const double time = serial - std::trunc(serial);
    const auto addMonths = [&](qint64 months) {
        const QDate moved = d.addMonths(int(months));
        if (!moved.isValid()) raise(5);
        return serialOf(moved) + time;
    };
    const qint64 whole = qint64(std::trunc(n));
    if (i == QLatin1String("yyyy")) return addMonths(whole * 12);
    if (i == QLatin1String("q")) return addMonths(whole * 3);
    if (i == QLatin1String("m")) return addMonths(whole);
    if (i == QLatin1String("y") || i == QLatin1String("d") || i == QLatin1String("w")) return serial + double(whole);
    if (i == QLatin1String("ww")) return serial + double(whole) * 7;
    if (i == QLatin1String("h")) return serial + double(whole) / 24.0;
    if (i == QLatin1String("n")) return serial + double(whole) / 1440.0;
    if (i == QLatin1String("s")) return serial + double(whole) / 86400.0;
    raise(5);
}

qint64 dateDiff(const QString &interval, double a, double b, int firstDay)
{
    const QString i = interval.toLower();
    const QDate da = dateOf(a);
    const QDate db = dateOf(b);
    if (i == QLatin1String("yyyy")) return db.year() - da.year();
    if (i == QLatin1String("q")) return (qint64(db.year()) * 4 + (db.month() - 1) / 3) - (qint64(da.year()) * 4 + (da.month() - 1) / 3);
    if (i == QLatin1String("m")) return monthsBetween(da, db);
    if (i == QLatin1String("y") || i == QLatin1String("d")) return da.daysTo(db);
    if (i == QLatin1String("w")) return da.daysTo(db) / 7;
    if (i == QLatin1String("ww")) {
        // Calendar weeks: the number of `firstDay`s crossed.
        const qint64 sa = qint64(std::floor(a)) - (weekday(a, firstDay) - 1);
        const qint64 sb = qint64(std::floor(b)) - (weekday(b, firstDay) - 1);
        return (sb - sa) / 7;
    }
    const auto seconds = [](double s) { return qint64(std::llround(s * 86400.0)); };
    if (i == QLatin1String("h")) return seconds(b) / 3600 - seconds(a) / 3600;
    if (i == QLatin1String("n")) return seconds(b) / 60 - seconds(a) / 60;
    if (i == QLatin1String("s")) return seconds(b) - seconds(a);
    raise(5);
}

} // namespace

void registerDateBuiltins(QHash<QString, Builtin> &t)
{
    t.insert(QStringLiteral("NOW"), {[](Interpreter &, const Args &) { return Value::date(nowSerial()); }, 0, 0});
    t.insert(QStringLiteral("DATE"), {[](Interpreter &, const Args &) { return Value::date(std::trunc(nowSerial())); }, 0, 0});
    t.insert(QStringLiteral("TIME"), {[](Interpreter &, const Args &) {
        const double now = nowSerial();
        return Value::date(now - std::trunc(now));
    }, 0, 0});
    t.insert(QStringLiteral("TIMER"), {[](Interpreter &, const Args &) {
        return Value::single(QTime::currentTime().msecsSinceStartOfDay() / 1000.0);
    }, 0, 0});
    t.insert(QStringLiteral("DATESERIAL"), {[](Interpreter &vm, const Args &a) {
        const auto d = dateSerial(arg(vm, a, 0).toLong(), arg(vm, a, 1).toLong(), arg(vm, a, 2).toLong());
        if (!d) raise(5);
        return Value::date(*d);
    }, 3, 3});
    t.insert(QStringLiteral("TIMESERIAL"), {[](Interpreter &vm, const Args &a) {
        const double seconds = double(arg(vm, a, 0).toLong()) * 3600 + double(arg(vm, a, 1).toLong()) * 60 + double(arg(vm, a, 2).toLong());
        return Value::date(seconds / 86400.0);
    }, 3, 3});
    t.insert(QStringLiteral("DATEVALUE"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        const double serial = v.type() == VType::String ? [&] {
            const auto d = parseDate(v.rawString());
            if (!d) raise(13);
            return *d;
        }() : v.toDate();
        return Value::date(std::trunc(serial));
    }, 1, 1});
    t.insert(QStringLiteral("TIMEVALUE"), {[](Interpreter &vm, const Args &a) {
        const double serial = arg(vm, a, 0).toDate();
        return Value::date(std::fabs(serial - std::trunc(serial)));
    }, 1, 1});
    t.insert(QStringLiteral("YEAR"), part(0));
    t.insert(QStringLiteral("MONTH"), part(1));
    t.insert(QStringLiteral("DAY"), part(2));
    t.insert(QStringLiteral("HOUR"), part(3));
    t.insert(QStringLiteral("MINUTE"), part(4));
    t.insert(QStringLiteral("SECOND"), part(5));
    t.insert(QStringLiteral("WEEKDAY"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const int first = has(a, 1) ? int(arg(vm, a, 1).toLong()) : 1;
        return Value::integer(weekday(v.toDate(), first == 0 ? 1 : first));
    }, 1, 2});
    t.insert(QStringLiteral("WEEKDAYNAME"), {[](Interpreter &vm, const Args &a) {
        const qint64 n = arg(vm, a, 0).toLong();
        const bool abbreviate = has(a, 1) && arg(vm, a, 1).toBool();
        const int first = has(a, 2) ? int(arg(vm, a, 2).toLong()) : 1;
        if (n < 1 || n > 7) raise(5);
        const int sundayBased = int((n - 1 + (first == 0 ? 1 : first) - 1) % 7); // 0 = Sunday
        const int qtDay = sundayBased == 0 ? 7 : sundayBased;
        return Value::string(QLocale(QLocale::English).dayName(qtDay, abbreviate ? QLocale::ShortFormat : QLocale::LongFormat));
    }, 1, 3});
    t.insert(QStringLiteral("MONTHNAME"), {[](Interpreter &vm, const Args &a) {
        const qint64 n = arg(vm, a, 0).toLong();
        if (n < 1 || n > 12) raise(5);
        const bool abbreviate = has(a, 1) && arg(vm, a, 1).toBool();
        return Value::string(QLocale(QLocale::English).monthName(int(n), abbreviate ? QLocale::ShortFormat : QLocale::LongFormat));
    }, 1, 2});
    t.insert(QStringLiteral("DATEADD"), {[](Interpreter &vm, const Args &a) {
        return Value::date(dateAdd(arg(vm, a, 0).toString(), arg(vm, a, 1).toDouble(), arg(vm, a, 2).toDate()));
    }, 3, 3});
    t.insert(QStringLiteral("DATEDIFF"), {[](Interpreter &vm, const Args &a) {
        const int first = has(a, 3) ? int(arg(vm, a, 3).toLong()) : 1;
        return Value::longValue(dateDiff(arg(vm, a, 0).toString(), arg(vm, a, 1).toDate(), arg(vm, a, 2).toDate(), first == 0 ? 1 : first));
    }, 3, 5});
    t.insert(QStringLiteral("DATEPART"), {[](Interpreter &vm, const Args &a) {
        const QString i = arg(vm, a, 0).toString().toLower();
        const double serial = arg(vm, a, 1).toDate();
        const int first = has(a, 2) ? int(arg(vm, a, 2).toLong()) : 1;
        const QDate d = dateOf(serial);
        const QTime time = timeOf(serial);
        if (i == QLatin1String("yyyy")) return Value::integer(d.year());
        if (i == QLatin1String("q")) return Value::integer((d.month() - 1) / 3 + 1);
        if (i == QLatin1String("m")) return Value::integer(d.month());
        if (i == QLatin1String("y")) return Value::integer(d.dayOfYear());
        if (i == QLatin1String("d")) return Value::integer(d.day());
        if (i == QLatin1String("w")) return Value::integer(weekday(serial, first == 0 ? 1 : first));
        if (i == QLatin1String("ww")) {
            const double jan1 = serialOf(QDate(d.year(), 1, 1));
            return Value::integer(int(dateDiff(QStringLiteral("ww"), jan1, serial, first == 0 ? 1 : first) + 1));
        }
        if (i == QLatin1String("h")) return Value::integer(time.hour());
        if (i == QLatin1String("n")) return Value::integer(time.minute());
        if (i == QLatin1String("s")) return Value::integer(time.second());
        raise(5);
    }, 2, 4});
    t.insert(QStringLiteral("ISDATE"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.type() == VType::Date) return Value::boolean(true);
        if (v.type() == VType::String) return Value::boolean(parseDate(v.rawString()).has_value());
        return Value::boolean(false);
    }, 1, 1});
}

} // namespace QindaOffice::Vba
