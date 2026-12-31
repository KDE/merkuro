// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "attachmentmodel.h"
#include "mailheadermodel.h"

#include <QMap>
#include <QObject>
#include <QStringList>
#include <qqmlregistration.h>

// Editable state for one composer, independent of MIME generation and delivery.
class ComposerState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(uint identityUoid READ identityUoid WRITE setIdentityUoid NOTIFY identityUoidChanged)
    Q_PROPERTY(QString subject READ subject WRITE setSubject NOTIFY subjectChanged)
    Q_PROPERTY(QString body READ body WRITE setBody NOTIFY bodyChanged)
    Q_PROPERTY(MailHeaderModel *headerModel READ headerModel CONSTANT)
    Q_PROPERTY(AttachmentModel *attachmentModel READ attachmentModel CONSTANT)
    Q_PROPERTY(bool sign READ sign WRITE setSign NOTIFY cryptographyChanged)
    Q_PROPERTY(bool encrypt READ encrypt WRITE setEncrypt NOTIFY cryptographyChanged)
    Q_PROPERTY(CryptoProtocol cryptoProtocol READ cryptoProtocol WRITE setCryptoProtocol NOTIFY cryptographyChanged)

public:
    enum CryptoProtocol : int {
        OpenPGP,
        SMime,
    };
    Q_ENUM(CryptoProtocol)

    struct Cryptography {
        bool sign = false;
        bool encrypt = false;
        CryptoProtocol protocol = OpenPGP;
        QString signingKey;
        // Optional per-address fingerprint overrides, including the sender's encryption key.
        QMap<QString, QStringList> encryptionKeys;

        bool operator==(const Cryptography &) const = default;
    };

    struct Snapshot {
        uint identityUoid = 0;
        QString subject;
        QString body;
        QStringList to;
        QStringList cc;
        QStringList bcc;
        QStringList replyTo;
        QList<ComposerAttachment> attachments;
        Cryptography cryptography;
    };

    explicit ComposerState(QObject *parent = nullptr);

    [[nodiscard]] uint identityUoid() const;
    void setIdentityUoid(uint identityUoid);
    [[nodiscard]] QString subject() const;
    void setSubject(const QString &subject);
    [[nodiscard]] QString body() const;
    void setBody(const QString &body);
    [[nodiscard]] MailHeaderModel *headerModel() const;
    [[nodiscard]] AttachmentModel *attachmentModel() const;
    [[nodiscard]] Snapshot snapshot() const;
    Q_INVOKABLE QStringList sendWarnings(const QString &subject, const QString &body, const QString &signature) const;
    [[nodiscard]] bool sign() const;
    void setSign(bool sign);
    [[nodiscard]] bool encrypt() const;
    void setEncrypt(bool encrypt);
    [[nodiscard]] CryptoProtocol cryptoProtocol() const;
    void setCryptoProtocol(CryptoProtocol protocol);
    [[nodiscard]] Cryptography cryptography() const;
    void setCryptography(const Cryptography &cryptography);

Q_SIGNALS:
    void identityUoidChanged();
    void subjectChanged();
    void bodyChanged();
    void cryptographyChanged();

private:
    uint m_identityUoid = 0;
    QString m_subject;
    QString m_body;
    Cryptography m_cryptography;
    MailHeaderModel *const m_headerModel;
    AttachmentModel *const m_attachmentModel;
};
