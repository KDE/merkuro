// SPDX-FileCopyrightText: 2024 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "progressmodel.h"

#include <KLocalizedString>

#include <algorithm>

using namespace Akonadi::Quick;
using namespace Qt::Literals::StringLiterals;

ProgressModel::ProgressModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void ProgressModel::setItem(const QString &id, const QString &label, const QString &status)
{
    const auto row = rowForId(id);
    if (row == -1) {
        beginInsertRows({}, m_items.count(), m_items.count());
        m_items.append({.id = id, .label = label, .status = status});
        endInsertRows();
        updateOverallProperties();
        return;
    }

    if (m_items[row].status != status) {
        m_items[row].status = status;
        Q_EMIT dataChanged(index(row), index(row), {StatusRole});
    }
}

void ProgressModel::setItemProgress(const QString &id, int progress)
{
    const auto row = rowForId(id);
    if (row == -1 || progress < 0 || m_items[row].progress == progress) {
        return;
    }
    m_items[row].progress = progress;
    Q_EMIT dataChanged(index(row), index(row), {ProgressRole});
    updateOverallProperties();
}

void ProgressModel::removeItem(const QString &id)
{
    const auto row = rowForId(id);
    if (row == -1) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    updateOverallProperties();
}

void ProgressModel::cancelItem(const QString &itemId)
{
    const auto row = rowForId(itemId);
    if (row == -1) {
        return;
    }
    m_items[row].status = i18nc("@info:status", "Aborting…");
    Q_EMIT dataChanged(index(row), index(row), {StatusRole});
    Q_EMIT cancelRequested(itemId);
}

int ProgressModel::rowForId(const QString &id) const
{
    const auto it = std::ranges::find(m_items, id, &Item::id);
    return it == m_items.cend() ? -1 : static_cast<int>(std::distance(m_items.cbegin(), it));
}

int ProgressModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_items.count();
}

QVariant ProgressModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, QAbstractItemModel::CheckIndexOption::IndexIsValid));

    const auto &item = m_items.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return item.label;
    case ProgressRole:
        return item.progress;
    case StatusRole:
        return item.status;
    case IdRole:
        return item.id;
    default:
        return {};
    }
}

QHash<int, QByteArray> ProgressModel::roleNames() const
{
    auto rolenames = QAbstractListModel::roleNames();
    rolenames.insert({
        {ProgressRole, "progress"_ba},
        {StatusRole, "status"_ba},
        {IdRole, "itemId"_ba},
    });
    return rolenames;
}

bool ProgressModel::working() const
{
    return m_working;
}

bool ProgressModel::indeterminate() const
{
    return m_indeterminate;
}

int ProgressModel::progress() const
{
    return m_progress;
}

void ProgressModel::updateOverallProperties()
{
    const auto working = !m_items.isEmpty();
    if (m_working != working) {
        m_working = working;
        Q_EMIT workingChanged();
    }

    const auto indeterminate = m_items.count() > 1;
    if (m_indeterminate != indeterminate) {
        m_indeterminate = indeterminate;
        Q_EMIT indeterminateChanged();
    }

    if (working && !indeterminate) {
        const auto progress = m_items.constFirst().progress;
        if (m_progress != progress) {
            m_progress = progress;
            Q_EMIT progressChanged();
        }
    }
}

#include "moc_progressmodel.cpp"
