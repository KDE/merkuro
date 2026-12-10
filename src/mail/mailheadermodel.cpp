// SPDX-FileCopyrightText: 2023 Aakarsh MJ <mj.akarsh@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL

#include "mailheadermodel.h"
using namespace Qt::Literals::StringLiterals;
MailHeaderModel::MailHeaderModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_headers.append({Header::To, QString{}});
}

QVariant MailHeaderModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, QAbstractItemModel::CheckIndexOption::IndexIsValid));

    const auto &item = m_headers[index.row()];
    switch (role) {
    case TypeRole:
        return item.type;
    case ValueRole:
        return item.value;
    }
    return {};
}

int MailHeaderModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_headers.size();
}

void MailHeaderModel::setValue(const int row, const QString &value)
{
    Q_ASSERT(row >= 0 && row < m_headers.count());

    const auto text = value.trimmed();
    if (m_headers[row].value == text) {
        return;
    }
    if (text.isEmpty() && row > 0 && row != rowCount() - 1) {
        // Delete row if it's empty and not the first nor the last one
        beginRemoveRows({}, row, row);
        m_headers.removeAt(row);
        endRemoveRows();
        return;
    }

    m_headers[row].value = text;
    Q_EMIT dataChanged(index(row, 0), index(row, 0), {ValueRole});

    if (row == rowCount() - 1) {
        beginInsertRows({}, row + 1, row + 1);
        m_headers.append(HeaderItem{Header::CC, QString{}});
        endInsertRows();
    }
}

void MailHeaderModel::setRecipients(const QStringList &to, const QStringList &cc, const QStringList &bcc, const QStringList &replyTo)
{
    beginResetModel();
    m_headers.clear();
    const auto append = [this](Header type, const QStringList &addresses) {
        for (const auto &address : addresses) {
            if (const auto value = address.trimmed(); !value.isEmpty()) {
                m_headers.append({type, value});
            }
        }
    };
    append(To, to);
    if (m_headers.isEmpty()) {
        m_headers.append(HeaderItem{To, {}});
    }
    append(CC, cc);
    append(BCC, bcc);
    append(ReplyTo, replyTo);
    if (!m_headers.constLast().value.isEmpty()) {
        m_headers.append(HeaderItem{CC, {}});
    }
    endResetModel();
}

void MailHeaderModel::setType(const int row, const Header type)
{
    Q_ASSERT(row >= 0 && row < m_headers.count());

    m_headers[row].type = type;
    Q_EMIT dataChanged(index(row, 0), index(row, 0), {TypeRole});
}

QHash<int, QByteArray> MailHeaderModel::roleNames() const
{
    return {
        {ValueRole, "value"_ba},
        {TypeRole, "type"_ba},
    };
}

#include "moc_mailheadermodel.cpp"
