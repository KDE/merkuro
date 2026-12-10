/*
  SPDX-FileCopyrightText: 1998 Barry D Benowitz <b.benowitz@telesciences.com>
  SPDX-FileCopyrightText: 2001 Cornelius Schumacher <schumacher@kde.org>
  SPDX-FileCopyrightText: 2009 Allen Winter <winter@kde.org>
  SPDX-FileCopyrightText: 2023 Aakarsh MJ <mj.akarsh@gmail.com>

  SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "mailclient.h"
#include "mailkernel.h"
#include "merkuro_mail_debug.h"
#include "mimemessagebuilder.h"

#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>

#include <MailTransport/Transport>
#include <MailTransport/TransportManager>

#include <Akonadi/AddressAttribute>
#include <Akonadi/DispatchModeAttribute>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/ItemCreateJob>
#include <Akonadi/SentBehaviourAttribute>
#include <Akonadi/SpecialMailCollections>
#include <Akonadi/TransportAttribute>

#include <KMime/HeaderParsing>
#include <KMime/Headers>

#include <KJob>
#include <KLocalizedString>
#include <QTextDocument>
#include <QUrl>

#include <utility>

using namespace Akonadi;
using namespace Qt::Literals::StringLiterals;

namespace
{
std::optional<QStringList> normalizedAddresses(const QStringList &addresses, QString *invalidAddress = nullptr)
{
    QStringList result;
    for (const auto &address : addresses) {
        const auto invalid = [&]() -> std::optional<QStringList> {
            if (invalidAddress) {
                *invalidAddress = address;
            }
            return std::nullopt;
        };
        for (const auto character : address) {
            if ((character.unicode() < 0x20 && character != u'\t') || character.unicode() == 0x7f) {
                return invalid();
            }
        }
        const auto encoded = address.toUtf8();
        const char *cursor = encoded.constData();
        const char *end = cursor + encoded.size();
        QList<KMime::Types::Address> parsed;
        if (!KMime::HeaderParsing::parseAddressList(cursor, end, parsed) || cursor != end) {
            return invalid();
        }
        bool hasMailbox = false;
        for (const auto &entry : std::as_const(parsed)) {
            for (auto mailbox : entry.mailboxList) {
                auto spec = mailbox.addrSpec();
                if (spec.localPart.isEmpty() || spec.domain.isEmpty()) {
                    return invalid();
                }
                if (!spec.domain.startsWith(u'[')) {
                    const auto domain = QUrl::toAce(spec.domain);
                    if (domain.isEmpty()) {
                        return invalid();
                    }
                    spec.domain = QString::fromLatin1(domain);
                    mailbox.setAddress(spec);
                }
                result.append(mailbox.prettyAddress(KMime::Types::Mailbox::QuoteWhenNecessary));
                hasMailbox = true;
            }
        }
        if (!hasMailbox) {
            return invalid();
        }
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
    if (busy()) {
        return;
    }

    m_state->setIdentityUoid(uoid);
    m_state->setSubject(subject);
    m_state->setBody(body);
    auto snapshot = m_state->snapshot();
    for (auto addresses : {&snapshot.to, &snapshot.cc, &snapshot.bcc, &snapshot.replyTo}) {
        QString invalidAddress;
        const auto normalized = normalizedAddresses(*addresses, &invalidAddress);
        if (!normalized.has_value()) {
            complete(ResultInvalidRecipients, i18n("The email address is not valid: %1", invalidAddress));
            return;
        }
        *addresses = *normalized;
    }
    if (snapshot.to.isEmpty() && snapshot.cc.isEmpty() && snapshot.bcc.isEmpty()) {
        complete(ResultNoRecipients, i18n("There are no recipients to e-mail."));
        return;
    }

    const auto identity = KIdentityManagementCore::IdentityManager::self()->identityForUoid(snapshot.identityUoid);
    const auto from = normalizedAddresses({identity.fullEmailAddr()});
    if (identity.isNull() || !from.has_value() || from->size() != 1) {
        complete(ResultInvalidIdentity, i18n("Select a valid sender identity before sending."));
        return;
    }
    const auto mode = m_deliveryMode;
    const auto sendAfter = m_sendAfter;
    if (mode == DeliveryMode::Scheduled && (!sendAfter.isValid() || sendAfter <= QDateTime::currentDateTime())) {
        complete(ResultNoSendDate, i18n("Choose a send date and time in the future."));
        return;
    }
    const auto transportId = fetchTransportId(identity);
    if (!transportId.has_value()) {
        complete(ResultErrorFetchingTransport, i18n("Configure a valid outgoing mail account for this identity before sending."));
        return;
    }
    const auto transport = MailTransport::TransportManager::self()->transportById(*transportId, false);
    const auto envelope =
        normalizedAddresses({transport->specifySenderOverwriteAddress() ? transport->senderOverwriteAddress() : identity.primaryEmailAddress()});
    if (!envelope.has_value() || envelope->size() != 1) {
        complete(ResultErrorFetchingTransport, i18n("The outgoing mail account's sender address is not valid."));
        return;
    }
    const auto envelopeFrom = envelopeAddresses(*envelope).constFirst();

    auto &crypto = snapshot.cryptography;
    const bool openPgp = crypto.protocol == ComposerState::OpenPGP;
    if (crypto.sign && crypto.signingKey.isEmpty()) {
        crypto.signingKey = QString::fromLatin1(openPgp ? identity.pgpSigningKey() : identity.smimeSigningKey());
    }
    const auto encryptionKey = openPgp ? identity.pgpEncryptionKey() : identity.smimeEncryptionKey();
    if (crypto.encrypt && !encryptionKey.isEmpty() && !crypto.encryptionKeys.contains(identity.primaryEmailAddress())) {
        crypto.encryptionKeys.insert(identity.primaryEmailAddress(), {QString::fromLatin1(encryptionKey)});
    }

    auto builder = new MimeMessageBuilder(snapshot, from->constFirst(), this);
    m_builder = builder;
    connect(builder, &KJob::description, this, [this](KJob *, const QString &message) {
        setStatusMessage(message);
    });
    connect(builder, &KJob::result, this, [this, builder, identity, envelopeFrom, transportId = transportId.value(), mode, sendAfter](KJob *job) {
        if (job->error()) {
            complete(job->error() == KJob::KilledJobError ? ResultCancelled : ResultMessageBuildError,
                     job->error() == KJob::KilledJobError ? QString() : job->errorText());
            return;
        }
        auto queueJob = new Akonadi::MessageQueueBatchJob(this);
        if (!configureQueueBatch(queueJob, transportId, identity, envelopeFrom)) {
            queueJob->deleteLater();
            complete(ResultErrorFetchingTransport, i18n("The outgoing mail account is no longer available."));
            return;
        }
        setDeliveryInfo(queueJob->dispatchModeAttribute(), mode, sendAfter);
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
        m_builder = nullptr;
        setSendState(Queueing);
        setStatusMessage(i18n("Queueing message…"));
        queueJob->start();
    });
    setSendState(Preparing);
    if (m_builder == builder) {
        setStatusMessage(i18n("Preparing message…"));
        if (m_builder == builder) {
            builder->start();
        }
    }
}

void MailClient::captureInitialDraft(uint uoid, const QString &subject, const QString &body)
{
    m_initialDraft = m_state->snapshot();
    m_initialDraft->identityUoid = uoid;
    m_initialDraft->subject = subject;
    m_initialDraft->body = body;
}

bool MailClient::hasDraftChanges(uint uoid, const QString &subject, const QString &body) const
{
    if (!m_initialDraft) {
        return false;
    }

    const auto &initial = *m_initialDraft;
    const auto current = m_state->snapshot();
    return uoid != initial.identityUoid || subject != initial.subject || body != initial.body || current.to != initial.to || current.cc != initial.cc
        || current.bcc != initial.bcc || current.replyTo != initial.replyTo || !current.attachments.isEmpty()
        || current.cryptography.sign != initial.cryptography.sign || current.cryptography.encrypt != initial.cryptography.encrypt
        || ((current.cryptography.sign || current.cryptography.encrypt) && current.cryptography.protocol != initial.cryptography.protocol);
}

void MailClient::saveDraft(uint uoid, const QString &subject, const QString &body)
{
    if (busy()) {
        return;
    }

    const auto identity = KIdentityManagementCore::IdentityManager::self()->identityForUoid(uoid);
    const auto drafts = identity.drafts().toLongLong();
    const auto collection = drafts > 0 ? Collection(drafts) : SpecialMailCollections::self()->defaultCollection(SpecialMailCollections::Drafts);
    if (!collection.isValid()) {
        complete(ResultDraftSaveError, i18n("No Drafts folder is available."));
        return;
    }

    m_state->setIdentityUoid(uoid);
    m_state->setSubject(subject);
    m_state->setBody(body);
    auto builder = new MimeMessageBuilder(m_state->snapshot(), identity.fullEmailAddr(), this);
    builder->setDraft(true);
    connect(builder, &KJob::result, this, [this, builder, collection](KJob *job) {
        if (job->error()) {
            complete(ResultDraftSaveError, i18n("Could not save the draft: %1", job->errorString()));
            return;
        }

        Item item(u"message/rfc822"_s);
        item.setPayload(builder->messages().constFirst().message);
        item.setFlag(QByteArrayLiteral("\\Draft"));
        auto create = new ItemCreateJob(item, collection, this);
        connect(create, &KJob::result, this, [this, collection](KJob *job) {
            if (job->error()) {
                complete(ResultDraftSaveError, i18n("Could not save the draft: %1", job->errorString()));
            } else {
                const auto index = EntityTreeModel::modelIndexForCollection(MailKernel::self().entityTreeModel(), collection);
                const auto folderName = index.data(Qt::DisplayRole).toString();
                Q_EMIT draftSaved(folderName.isEmpty() ? collection.name() : folderName);
                complete(ResultSuccess);
            }
        });
    });
    setSendState(SavingDraft);
    setStatusMessage(i18n("Saving draft…"));
    builder->start();
}

void MailClient::cancel()
{
    if (canCancel()) {
        m_builder->kill(KJob::EmitResult);
    }
}

void MailClient::setDeliveryMode(const DeliveryMode mode, const QDateTime &sendAfter)
{
    m_deliveryMode = mode;
    m_sendAfter = sendAfter;
}

std::optional<int> MailClient::fetchTransportId(const KIdentityManagementCore::Identity &identity)
{
    const auto transportMgr = MailTransport::TransportManager::self();

    bool valid = true;
    const auto id = identity.transport().isEmpty() ? transportMgr->defaultTransportId() : identity.transport().toInt(&valid);
    const auto transport = valid ? transportMgr->transportById(id, false) : nullptr;
    if (!transport || !transport->isValid()) {
        return std::nullopt;
    }
    return id;
}

void MailClient::setDeliveryInfo(Akonadi::DispatchModeAttribute &attribute, const DeliveryMode mode, const QDateTime &sendAfter)
{
    const auto dispatchMode = mode == DeliveryMode::Manual ? DispatchModeAttribute::Manual : DispatchModeAttribute::Automatic;
    attribute.setDispatchMode(dispatchMode);

    if (mode == DeliveryMode::Scheduled) {
        attribute.setSendAfter(sendAfter);
    }
}

bool MailClient::configureQueueBatch(Akonadi::MessageQueueBatchJob *job,
                                     int transportId,
                                     const KIdentityManagementCore::Identity &identity,
                                     const QString &envelopeFrom)
{
    const auto transport = MailTransport::TransportManager::self()->transportById(transportId, false);
    if (!transport || !transport->isValid()) {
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
    job->addressAttribute().setFrom(envelopeFrom);

    return true;
}

void MailClient::handleQueueJobFinished(KJob *job)
{
    if (job->error()) {
        qCritical() << "Error queueing message:" << job->errorText();
        complete(ResultQueueJobError, i18n("Error queuing message in outbox: %1", job->errorText()));
    } else {
        complete(ResultSuccess);
    }
}

void MailClient::complete(Result result, const QString &errorString)
{
    m_builder = nullptr;
    setSendState(Idle);
    setStatusMessage({});
    Q_EMIT finished(result, errorString);
}

MailClient::SendState MailClient::sendState() const
{
    return m_sendState;
}

bool MailClient::busy() const
{
    return m_sendState != Idle;
}

bool MailClient::canCancel() const
{
    return m_sendState == Preparing && m_builder;
}

QString MailClient::statusMessage() const
{
    return m_statusMessage;
}

void MailClient::setSendState(SendState state)
{
    if (m_sendState == state) {
        return;
    }
    m_sendState = state;
    Q_EMIT sendStateChanged();
}

void MailClient::setStatusMessage(const QString &message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    Q_EMIT statusMessageChanged();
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
