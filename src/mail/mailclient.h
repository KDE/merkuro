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
#include <Akonadi/Item>
#include <Akonadi/MessageQueueBatchJob>
#include <KMime/Message>
#include <QObject>
#include <QPointer>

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
    Q_PROPERTY(SendState sendState READ sendState NOTIFY sendStateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY sendStateChanged)
    Q_PROPERTY(bool canCancel READ canCancel NOTIFY sendStateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    enum DeliveryMode {
        Now,
        Scheduled,
        Manual
    };
    Q_ENUM(DeliveryMode)

    enum SendState {
        Idle,
        Preparing,
        Queueing,
        SavingDraft,
    };
    Q_ENUM(SendState)

    enum Result {
        ResultSuccess,
        ResultNoRecipients,
        ResultReallyNoRecipients,
        ResultErrorCreatingTransport,
        ResultErrorFetchingTransport,
        ResultQueueJobError,
        ResultNoSendDate,
        ResultMessageBuildError,
        ResultInvalidRecipients,
        ResultInvalidIdentity,
        ResultCancelled,
        ResultDraftSaveError,
    };
    Q_ENUM(Result)

    explicit MailClient(QObject *parent = nullptr);
    ~MailClient() override;

    [[nodiscard]] MailHeaderModel *headerModel() const;
    [[nodiscard]] AttachmentModel *attachmentModel() const;
    [[nodiscard]] ComposerState *state() const;
    [[nodiscard]] SendState sendState() const;
    [[nodiscard]] bool busy() const;
    [[nodiscard]] bool canCancel() const;
    [[nodiscard]] QString statusMessage() const;

    Q_INVOKABLE void send(uint senderUoid, const QString &subject, const QString &body);
    Q_INVOKABLE QString loadDraft(const Akonadi::Item &item);
    Q_INVOKABLE void captureInitialDraft(uint senderUoid, const QString &subject, const QString &body);
    Q_INVOKABLE bool hasDraftChanges(uint senderUoid, const QString &subject, const QString &body) const;
    Q_INVOKABLE void saveDraft(uint senderUoid, const QString &subject, const QString &body);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE QString signature(uint senderUoid) const;
    Q_INVOKABLE void setDeliveryMode(const DeliveryMode mode, const QDateTime &sendAfter = QDateTime());

private:
    void setDeliveryInfo(Akonadi::DispatchModeAttribute &attribute, DeliveryMode mode, const QDateTime &sendAfter);

    std::optional<int> fetchTransportId(const KIdentityManagementCore::Identity &identity);

    bool
    configureQueueBatch(Akonadi::MessageQueueBatchJob *job, int transportId, const KIdentityManagementCore::Identity &identity, const QString &envelopeFrom);

    void handleQueueJobFinished(KJob *job);
    void complete(Result result, const QString &errorString = {});
    void setSendState(SendState state);
    void setStatusMessage(const QString &message);

    ComposerState *const m_state;
    Akonadi::Item m_draft;
    std::optional<ComposerState::Snapshot> m_initialDraft;
    DeliveryMode m_deliveryMode;
    QDateTime m_sendAfter;
    SendState m_sendState = Idle;
    QString m_statusMessage;
    QPointer<MimeMessageBuilder> m_builder;

Q_SIGNALS:
    void finished(int result, const QString &errorString);
    void draftSaved(const QString &folderName);
    void draftRemoved();
    void draftCleanupFailed(const QString &error);
    void sendStateChanged();
    void statusMessageChanged();
};
}

Q_DECLARE_METATYPE(Akonadi::MailClient::Result)
