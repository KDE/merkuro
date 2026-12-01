/*
  SPDX-FileCopyrightText: 1998 Barry D Benowitz <b.benowitz@telesciences.com>
  SPDX-FileCopyrightText: 2001 Cornelius Schumacher <schumacher@kde.org>
  SPDX-FileCopyrightText: 2009 Allen Winter <winter@kde.org>
  SPDX-FileCopyrightText: 2023 Aakarsh MJ <mj.akarsh@gmail.com>

  SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "mailclient.h"
#include "merkuro_mail_debug.h"
#include "mimemessagebuilder.h"

#include <KEmailAddress>
#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>

#include <MailTransport/Transport>
#include <MailTransport/TransportManager>

#include <Akonadi/AddressAttribute>
#include <Akonadi/DispatchModeAttribute>
#include <Akonadi/SentBehaviourAttribute>
#include <Akonadi/TransportAttribute>

#include <KMime/Headers>

#include <KJob>
#include <KLocalizedString>
#include <QTextDocument>

using namespace Akonadi;
using namespace Qt::Literals::StringLiterals;

namespace
{
QStringList normalizedAddresses(const QStringList &addresses)
{
    QStringList result;
    result.reserve(addresses.size());
    for (const auto &address : addresses) {
        result.append(KEmailAddress::normalizeAddressesAndEncodeIdn(address));
    }
    return result;
}

QStringList envelopeAddresses(const QStringList &addresses)
{
    QStringList result;
    for (const auto &address : addresses) {
        const auto mailboxes = KMime::Types::Mailbox::listFromUnicodeString(address);
        for (const auto &mailbox : mailboxes) {
            result.append(QString::fromUtf8(mailbox.address()));
        }
    }
    return result;
}
}

MailClient::MailClient(QObject *parent)
    : QObject(parent)
    , m_state(new ComposerState(this))
    , m_deliveryMode(DeliveryMode::Now)
{
}

MailClient::~MailClient() = default;

QString MailClient::signature(uint senderUoid) const
{
    const auto &identity = KIdentityManagementCore::IdentityManager::self()->identityForUoid(senderUoid);
    auto signature = identity.signature();
    if (!signature.isEnabledSignature()) {
        return {};
    }

    bool ok = false;
    QString errorMessage;
    auto text = signature.rawText(&ok, &errorMessage);
    if (!ok) {
        qCWarning(MERKURO_MAIL_LOG) << "Could not load signature:" << errorMessage;
        return {};
    }
    if (signature.type() == KIdentityManagementCore::Signature::Inlined && signature.isInlinedHtml()) {
        QTextDocument document;
        document.setHtml(text);
        text = document.toPlainText();
    }
    signature.setText(text);
    signature.setInlinedHtml(false);
    return signature.withSeparator();
}

void MailClient::send(uint uoid, const QString &subject, const QString &body)
{
    if (!headerModel()->rowCount()) {
        qCWarning(MERKURO_MAIL_LOG) << "There are no recipients to e-mail";
        Q_EMIT finished(ResultNoRecipients, i18n("There are no recipients to e-mail"));
        return;
    }

    m_state->setIdentityUoid(uoid);
    m_state->setSubject(subject);
    m_state->setBody(body);
    auto snapshot = m_state->snapshot();
    snapshot.to = normalizedAddresses(snapshot.to);
    snapshot.cc = normalizedAddresses(snapshot.cc);
    snapshot.bcc = normalizedAddresses(snapshot.bcc);
    snapshot.replyTo = normalizedAddresses(snapshot.replyTo);
    if (envelopeAddresses(snapshot.to).isEmpty() && envelopeAddresses(snapshot.cc).isEmpty() && envelopeAddresses(snapshot.bcc).isEmpty()) {
        Q_EMIT finished(ResultReallyNoRecipients, i18n("There are no recipients to e-mail"));
        return;
    }

    const auto identity = KIdentityManagementCore::IdentityManager::self()->identityForUoid(snapshot.identityUoid);
    const auto transportId = fetchTransportId(identity);
    if (!transportId.has_value()) {
        qCWarning(MERKURO_MAIL_LOG) << "No transport found";
        Q_EMIT finished(ResultErrorFetchingTransport, i18n("No transport found"));
        return;
    }

    auto &crypto = snapshot.cryptography;
    const bool openPgp = crypto.protocol == ComposerState::OpenPGP;
    if (crypto.sign && crypto.signingKey.isEmpty()) {
        crypto.signingKey = QString::fromLatin1(openPgp ? identity.pgpSigningKey() : identity.smimeSigningKey());
    }
    const auto encryptionKey = openPgp ? identity.pgpEncryptionKey() : identity.smimeEncryptionKey();
    if (crypto.encrypt && !encryptionKey.isEmpty() && !crypto.encryptionKeys.contains(identity.primaryEmailAddress())) {
        crypto.encryptionKeys.insert(identity.primaryEmailAddress(), {QString::fromLatin1(encryptionKey)});
    }

    auto builder = new MimeMessageBuilder(snapshot, KEmailAddress::normalizeAddressesAndEncodeIdn(identity.fullEmailAddr()), this);
    connect(builder,
            &KJob::result,
            this,
            [this, builder, identity, transportId = transportId.value(), mode = m_deliveryMode, sendAfter = m_sendAfter](KJob *job) {
                if (job->error()) {
                    Q_EMIT finished(ResultMessageBuildError, job->errorText());
                    return;
                }
                auto queueJob = new Akonadi::MessageQueueBatchJob(this);
                if (!configureQueueBatch(queueJob, transportId, identity) || !setDeliveryInfo(queueJob->dispatchModeAttribute(), mode, sendAfter)) {
                    queueJob->deleteLater();
                    return;
                }
                Akonadi::Item::List items;
                for (const auto &message : builder->messages()) {
                    Akonadi::Item item;
                    item.setPayload<std::shared_ptr<KMime::Message>>(message.message);
                    auto address = queueJob->addressAttribute().clone();
                    address->setTo(message.to);
                    address->setCc(message.cc);
                    address->setBcc(message.bcc);
                    item.addAttribute(address);
                    // Keep one Sent copy for this logical message, including on Bcc-only sends.
                    if (!items.isEmpty()) {
                        item.addAttribute(new Akonadi::SentBehaviourAttribute(Akonadi::SentBehaviourAttribute::Delete));
                    }
                    items.append(item);
                }
                queueJob->setMessages(items);
                connect(queueJob, &KJob::result, this, &MailClient::handleQueueJobFinished);
                queueJob->start();
            });
    builder->start();
}

void MailClient::setDeliveryMode(const DeliveryMode mode, const QDateTime &sendAfter)
{
    m_deliveryMode = mode;
    m_sendAfter = sendAfter;
}

std::optional<int> MailClient::fetchTransportId(const KIdentityManagementCore::Identity &identity)
{
    const auto transportMgr = MailTransport::TransportManager::self();

    if (!identity.transport().isEmpty()) {
        return identity.transport().toInt();
    }

    qWarning(MERKURO_MAIL_LOG) << "Error while loading transport, using default transport instead";
    int transportId = transportMgr->defaultTransportId();
    if (transportId != -1) {
        return transportId;
    }

    if (!transportMgr->showTransportCreationDialog(nullptr, MailTransport::TransportManager::IfNoTransportExists)) {
        qCritical() << "Error creating transport";
        Q_EMIT finished(ResultErrorCreatingTransport, i18n("Error creating transport"));
        return std::nullopt;
    }

    // If a bug encountered during creation of the transport and not reported by the dialog
    transportId = transportMgr->defaultTransportId();
    return transportId != -1 ? std::make_optional(transportId) : std::nullopt;
}

bool MailClient::setDeliveryInfo(Akonadi::DispatchModeAttribute &attribute, const DeliveryMode mode, const QDateTime &sendAfter)
{
    if (mode == DeliveryMode::Now) {
        return true;
    }

    if (mode == DeliveryMode::Scheduled && !sendAfter.isValid()) {
        qCWarning(MERKURO_MAIL_LOG) << "sendAfter is not valid.";
        Q_EMIT finished(ResultNoSendDate, i18n("Send date is not valid."));
        return false;
    }

    auto dispatchMode = mode == DeliveryMode::Scheduled ? DispatchModeAttribute::Automatic : DispatchModeAttribute::Manual;
    attribute.setDispatchMode(dispatchMode);

    if (sendAfter.isValid()) {
        attribute.setSendAfter(sendAfter);
    }

    return true;
}

bool MailClient::configureQueueBatch(Akonadi::MessageQueueBatchJob *job, int transportId, const KIdentityManagementCore::Identity &identity)
{
    const auto transport = MailTransport::TransportManager::self()->transportById(transportId, false);
    if (!transport) {
        Q_EMIT finished(ResultErrorFetchingTransport, i18n("Error loading transport"));
        return false;
    }

    auto &sent = job->sentBehaviourAttribute();

    if (identity.disabledFcc()) {
        sent.setSentBehaviour(Akonadi::SentBehaviourAttribute::Delete);
    } else {
        const Akonadi::Collection sentCollection(identity.fcc().toLongLong());
        if (sentCollection.isValid()) {
            sent.setSentBehaviour(Akonadi::SentBehaviourAttribute::MoveToCollection);
            sent.setMoveToCollection(sentCollection);
        } else {
            sent.setSentBehaviour(Akonadi::SentBehaviourAttribute::MoveToDefaultSentCollection);
        }
    }

    job->transportAttribute().setTransportId(transportId);
    auto &address = job->addressAttribute();
    if (transport->specifySenderOverwriteAddress()) {
        address.setFrom(KEmailAddress::extractEmailAddress(KEmailAddress::normalizeAddressesAndEncodeIdn(transport->senderOverwriteAddress())));
    } else {
        address.setFrom(KEmailAddress::extractEmailAddress(KEmailAddress::normalizeAddressesAndEncodeIdn(identity.primaryEmailAddress())));
    }

    return true;
}

void MailClient::handleQueueJobFinished(KJob *job)
{
    if (job->error()) {
        qCritical() << "Error queueing message:" << job->errorText();
        Q_EMIT finished(ResultQueueJobError, i18n("Error queuing message in outbox: %1", job->errorText()));
    } else {
        Q_EMIT finished(ResultSuccess, QString());
    }
}

MailHeaderModel *MailClient::headerModel() const
{
    return m_state->headerModel();
}

AttachmentModel *MailClient::attachmentModel() const
{
    return m_state->attachmentModel();
}

ComposerState *MailClient::state() const
{
    return m_state;
}

#include "moc_mailclient.cpp"
