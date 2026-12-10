// SPDX-FileCopyrightText: 2025 Tobias Fella <tobias.fella@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "attachmentmodel.h"

#include <QFile>
#include <QMimeDatabase>
#include <QMimeType>
#include <QUrl>

AttachmentModel::AttachmentModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

QList<ComposerAttachment> AttachmentModel::attachments() const
{
    return m_attachments;
}

void AttachmentModel::setAttachments(const QList<ComposerAttachment> &attachments)
{
    beginResetModel();
    m_attachments = attachments;
    endResetModel();
}

bool AttachmentModel::addAttachment(const QUrl &path)
{
    if (!path.isLocalFile()) {
        return false;
    }
    QFile file(path.toLocalFile());
    if (!file.open(QFile::ReadOnly)) {
        return false;
    }

    ComposerAttachment attachment;
    attachment.fileName = path.fileName();
    attachment.url = path;
    attachment.data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        return false;
    }
    attachment.mimeType = QMimeDatabase().mimeTypeForFileNameAndData(attachment.fileName, attachment.data).name().toLatin1();

    beginInsertRows({}, rowCount(), rowCount());
    m_attachments.append(attachment);
    endInsertRows();
    return true;
}

void AttachmentModel::remove(int index)
{
    if (index < 0 || index >= m_attachments.size()) {
        return;
    }
    beginRemoveRows({}, index, index);
    m_attachments.removeAt(index);
    endRemoveRows();
}

QHash<int, QByteArray> AttachmentModel::roleNames() const
{
    return {
        {FileNameRole, "fileName"},
        {UrlRole, "url"},
    };
}

QVariant AttachmentModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= m_attachments.size() || index.column() != 0) {
        return {};
    }
    if (role == FileNameRole) {
        return m_attachments[index.row()].fileName;
    }
    if (role == UrlRole) {
        return m_attachments[index.row()].url;
    }
    return {};
}

int AttachmentModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_attachments.size();
}

#include "moc_attachmentmodel.cpp"
