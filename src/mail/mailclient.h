/*
  SPDX-FileCopyrightText: 1998 Barry D Benowitz <b.benowitz@telesciences.com>
  SPDX-FileCopyrightText: 2001 Cornelius Schumacher <schumacher@kde.org>
  SPDX-FileCopyrightText: 2009 Allen Winter <winter@kde.org>
  SPDX-FileCopyrightText: 2023 Aakarsh MJ <mj.akarsh@gmail.com>

  SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "composerstate.h"
#include "mimemessagebuilder.h"
#include <Akonadi/MessageQueueBatchJob>
#include <KMime/Message>
#include <QObject>

#include <optional>

namespace KIdentityManagementCore
{
class Identity;
}

class KJob;

namespace Akonadi
{
class DispatchModeAttribute;

class MailClient : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(MailHeaderModel *headerModel READ headerModel CONSTANT)
    Q_PROPERTY(AttachmentModel *attachmentModel READ attachmentModel CONSTANT)
    Q_PROPERTY(ComposerState *state READ state CONSTANT)

public:
    enum DeliveryMode {
        Now,
        Scheduled,
        Manual
    };
    Q_ENUM(DeliveryMode)

    enum Result {
        ResultSuccess,
        ResultNoRecipients,
        ResultReallyNoRecipients,
        ResultErrorCreatingTransport,
        ResultErrorFetchingTransport,
        ResultQueueJobError,
        ResultNoSendDate,
        ResultMessageBuildError,
    };

    explicit MailClient(QObject *parent = nullptr);
    ~MailClient() override;

    [[nodiscard]] MailHeaderModel *headerModel() const;
    [[nodiscard]] AttachmentModel *attachmentModel() const;
    [[nodiscard]] ComposerState *state() const;

    Q_INVOKABLE void send(uint senderUoid, const QString &subject, const QString &body);
    Q_INVOKABLE QString signature(uint senderUoid) const;
    Q_INVOKABLE void setDeliveryMode(const DeliveryMode mode, const QDateTime &sendAfter = QDateTime());

private:
    bool setDeliveryInfo(Akonadi::DispatchModeAttribute &attribute, DeliveryMode mode, const QDateTime &sendAfter);

    std::optional<int> fetchTransportId(const KIdentityManagementCore::Identity &identity);

    bool configureQueueBatch(Akonadi::MessageQueueBatchJob *job, int transportId, const KIdentityManagementCore::Identity &identity);

    void handleQueueJobFinished(KJob *job);

    ComposerState *const m_state;
    DeliveryMode m_deliveryMode;
    QDateTime m_sendAfter;

Q_SIGNALS:
    void finished(int result, const QString &errorString);
};
}

Q_DECLARE_METATYPE(Akonadi::MailClient::Result)
