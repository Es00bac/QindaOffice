// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_custom_lists.h"

#include "json_settings.h"
#include "paths.h"

#include <QDir>
#include <QFileInfo>

namespace QindaOffice::Apps::QindaCalc {

namespace {

const char kKey[] = "lists";

QList<QStringList> readLists(const QVariant &value)
{
    QList<QStringList> lists;
    for (const QVariant &entry : value.toList()) {
        const QStringList items = entry.toStringList();
        if (items.size() >= 2) {
            lists.append(items);
        }
    }
    return lists;
}

} // namespace

CalcCustomLists &CalcCustomLists::instance()
{
    static CalcCustomLists store(Core::configDirFor(Core::appLeaf()) + QStringLiteral("/custom-lists.json"));
    return store;
}

CalcCustomLists::CalcCustomLists(const QString &path)
    : m_path(path)
{
    Core::JsonSettings settings(m_path);
    if (settings.load()) {
        m_lists.setUserLists(readLists(settings.value(QString::fromLatin1(kKey))));
    }
}

void CalcCustomLists::save()
{
    Core::JsonSettings settings(m_path);
    static_cast<void>(settings.load()); // keep whatever else the file holds
    QVariantList lists;
    for (const QStringList &entries : m_lists.userLists()) {
        lists.append(QVariant(entries));
    }
    settings.setValue(QString::fromLatin1(kKey), lists);
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    m_saveFailed = !settings.save();
}

bool CalcCustomLists::add(const QStringList &entries)
{
    if (!m_lists.canAdd(entries)) {
        return false;
    }
    QList<QStringList> user = m_lists.userLists();
    user.append(entries);
    m_lists.setUserLists(user);
    save();
    return true;
}

bool CalcCustomLists::replace(qsizetype index, const QStringList &entries)
{
    QList<QStringList> user = m_lists.userLists();
    if (index < 0 || index >= user.size() || entries.size() < 2) {
        return false;
    }
    user[index] = entries;
    m_lists.setUserLists(user);
    save();
    return true;
}

bool CalcCustomLists::remove(qsizetype index)
{
    QList<QStringList> user = m_lists.userLists();
    if (index < 0 || index >= user.size()) {
        return false;
    }
    user.removeAt(index);
    m_lists.setUserLists(user);
    save();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
