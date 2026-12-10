// SPDX-FileCopyrightText: 2025 Tobias Fella <tobias.fella@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "composerattachment.h"

#include <QAbstractListModel>
#include <QList>
#include <qqmlintegration.h>

class AttachmentModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

public:
    enum RoleNames {
        FileNameRole = Qt::DisplayRole,
        UrlRole,
    };
    Q_ENUM(RoleNames)
    explicit AttachmentModel(QObject *parent);
    [[nodiscard]] QList<ComposerAttachment> attachments() const;
    void setAttachments(const QList<ComposerAttachment> &attachments);

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role) const override;
    int rowCount(const QModelIndex &parent = {}) const override;

    Q_INVOKABLE bool addAttachment(const QUrl &path);
    Q_INVOKABLE void remove(int index);

private:
    QList<ComposerAttachment> m_attachments;
};
