// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "composerstate.h"

#include <KJob>
#include <KMime/Message>
#include <QDateTime>
#include <QPointer>

#include <gpgme++/key.h>

#include <memory>
#include <vector>

namespace Kleo
{
class KeyCache;
}
namespace QGpgME
{
class Job;
}

// Builds outgoing MIME without accessing identities, transports, or Akonadi.
// The caller supplies validated addresses with IDN domains normalized.
class MimeMessageBuilder : public KJob
{
    Q_OBJECT

public:
    struct PreparedMessage {
        std::shared_ptr<KMime::Message> message;
        QStringList to;
        QStringList cc;
        QStringList bcc;
    };

    enum Error {
        KeyResolutionError = KJob::UserDefinedError,
        CryptographyError,
        UnsupportedConfiguration,
    };

    explicit MimeMessageBuilder(ComposerState::Snapshot snapshot, QString from, QObject *parent = nullptr);
    ~MimeMessageBuilder() override;

    void start() override;
    void setDraft(bool draft);
    [[nodiscard]] QList<PreparedMessage> messages() const;

protected:
    bool doKill() override;

private:
    void prepare();
    bool prepareVariants();
    void resolveKeys();
    void signContent();
    void encryptContent();
    void finishMessage();
    void fail(Error error, const QString &message);
    bool reportActivity(const QString &message);

    const ComposerState::Snapshot m_snapshot;
    const QString m_from;
    bool m_started = false;
    bool m_draft = false;
    std::unique_ptr<KMime::Content> m_content;
    struct Variant {
        PreparedMessage message;
        std::vector<GpgME::Key> encryptionKeys;
    };
    QList<Variant> m_variants;
    qsizetype m_currentVariant = 0;
    QList<PreparedMessage> m_messages;
    QByteArray m_encryptionInput;
    QByteArray m_messageId;
    QDateTime m_date;
    std::shared_ptr<Kleo::KeyCache> m_keyCache;
    QMetaObject::Connection m_keyListingConnection;
    QPointer<QGpgME::Job> m_cryptoJob;
    std::vector<GpgME::Key> m_signingKeys;
};
