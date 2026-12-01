// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "composerstate.h"

#include <KJob>
#include <KMime/Message>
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
    enum Error {
        KeyResolutionError = KJob::UserDefinedError,
        CryptographyError,
        UnsupportedConfiguration,
    };

    explicit MimeMessageBuilder(ComposerState::Snapshot snapshot, QString from, QObject *parent = nullptr);
    ~MimeMessageBuilder() override;

    void start() override;
    [[nodiscard]] std::shared_ptr<KMime::Message> message() const;

protected:
    bool doKill() override;

private:
    void prepare();
    void resolveKeys();
    void signContent();
    void encryptContent();
    void finishMessage();
    void fail(Error error, const QString &message);

    const ComposerState::Snapshot m_snapshot;
    const QString m_from;
    bool m_started = false;
    std::unique_ptr<KMime::Content> m_content;
    std::shared_ptr<KMime::Message> m_message;
    std::shared_ptr<Kleo::KeyCache> m_keyCache;
    QMetaObject::Connection m_keyListingConnection;
    QPointer<QGpgME::Job> m_cryptoJob;
    std::vector<GpgME::Key> m_signingKeys;
    std::vector<GpgME::Key> m_encryptionKeys;
};
