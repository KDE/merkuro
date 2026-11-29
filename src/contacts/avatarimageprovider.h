// SPDX-FileCopyrightText: 2025 Tobias Fella <tobias.fella@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "merkuro_contact_export.h"

#include <QQuickAsyncImageProvider>
#include <qqmlintegration.h>

class MERKURO_CONTACT_EXPORT AvatarImageProvider : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static AvatarImageProvider *create(QQmlEngine *engine, QJSEngine *);
    Q_INVOKABLE void init()
    {
    } // Hack for registering the image provider

private:
    AvatarImageProvider() = default;
};

class MERKURO_CONTACT_EXPORT AvatarResponse : public QQuickImageResponse
{
public:
    AvatarResponse(const QString &itemId);
    QQuickTextureFactory *textureFactory() const override;

private:
    QImage m_image;
};
