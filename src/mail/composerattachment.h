// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

// Own the attachment content so snapshots do not depend on the source file.
struct ComposerAttachment {
    QString fileName;
    QByteArray mimeType;
    QByteArray data;
    QUrl url;

    bool operator==(const ComposerAttachment &) const = default;
};
