// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "sievescriptmodel.h"

#include <QDateTime>

/*!
 * \brief An editable copy of a rule.
 *
 * The actions are exposed as properties and the conditions as rows.
 */
class SieveRuleDraft : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int row READ row NOTIFY changed)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
    Q_PROPERTY(bool ruleEnabled READ ruleEnabled WRITE setRuleEnabled NOTIFY changed)
    Q_PROPERTY(bool matchAll READ matchAll WRITE setMatchAll NOTIFY changed)
    Q_PROPERTY(bool markRead READ markRead WRITE setMarkRead NOTIFY changed)
    Q_PROPERTY(bool flag READ flag WRITE setFlag NOTIFY changed)
    Q_PROPERTY(bool discard READ discard WRITE setDiscard NOTIFY changed)
    Q_PROPERTY(bool continueProcessing READ continueProcessing WRITE setContinueProcessing NOTIFY changed)
    Q_PROPERTY(bool move READ move WRITE setMove NOTIFY changed)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY changed)
    Q_PROPERTY(bool createFolder READ createFolder WRITE setCreateFolder NOTIFY changed)
    Q_PROPERTY(bool copy READ copy WRITE setCopy NOTIFY changed)
    Q_PROPERTY(QString copyTo READ copyTo WRITE setCopyTo NOTIFY changed)
    Q_PROPERTY(bool keepCopy READ keepCopy WRITE setKeepCopy NOTIFY changed)
    Q_PROPERTY(bool reply READ reply WRITE setReply NOTIFY changed)
    Q_PROPERTY(QString replyMessage READ replyMessage WRITE setReplyMessage NOTIFY changed)
    Q_PROPERTY(QString replySubject READ replySubject WRITE setReplySubject NOTIFY changed)
    Q_PROPERTY(QString replyAddresses READ replyAddresses WRITE setReplyAddresses NOTIFY changed)
    Q_PROPERTY(int replyDays READ replyDays WRITE setReplyDays NOTIFY changed)
    Q_PROPERTY(QDateTime startDate READ startDate WRITE setStartDate NOTIFY changed)
    Q_PROPERTY(QDateTime endDate READ endDate WRITE setEndDate NOTIFY changed)
    Q_PROPERTY(bool validDates READ validDates NOTIFY changed)
    Q_PROPERTY(bool ended READ ended NOTIFY changed)
    Q_PROPERTY(bool canLimitDates READ canLimitDates NOTIFY changed)
    Q_PROPERTY(int count READ rowCount NOTIFY changed)
    Q_PROPERTY(bool canSearchBody READ canSearchBody NOTIFY changed)
    Q_PROPERTY(bool canSetFlags READ canSetFlags NOTIFY changed)
    Q_PROPERTY(bool canMove READ canMove NOTIFY changed)
    Q_PROPERTY(bool canCreateFolder READ canCreateFolder NOTIFY changed)
    Q_PROPERTY(bool canKeepCopy READ canKeepCopy NOTIFY changed)
    Q_PROPERTY(bool canReply READ canReply NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool modified READ modified NOTIFY changed)

public:
    enum Field {
        Anywhere = KSieve::Condition::Anywhere,
        From = KSieve::Condition::From,
        Recipient = KSieve::Condition::Recipient,
        Subject = KSieve::Condition::Subject,
        MailingList = KSieve::Condition::MailingList,
        Body = KSieve::Condition::Body,
        Header = KSieve::Condition::Header,
    };
    Q_ENUM(Field)

    enum Match {
        Contains = KSieve::Condition::Contains,
        DoesNotContain = KSieve::Condition::DoesNotContain,
        Is = KSieve::Condition::Is,
        IsNot = KSieve::Condition::IsNot,
        Matches = KSieve::Condition::Matches,
        DoesNotMatch = KSieve::Condition::DoesNotMatch,
        DomainIs = KSieve::Condition::DomainIs,
        DomainIsNot = KSieve::Condition::DomainIsNot,
    };
    Q_ENUM(Match)

    enum Roles {
        FieldRole = Qt::UserRole + 1,
        MatchRole,
        HeaderRole,
        ValueRole,
    };
    Q_ENUM(Roles)

    explicit SieveRuleDraft(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /*!
     * Loads the rule at \a row of \a script, or a new rule when \a row is -1.
     */
    Q_INVOKABLE void load(SieveScriptModel *model, const QString &script, int row);
    /*!
     * Loads a new rule for \a script, which moves the emails with \a value in \a field.
     */
    Q_INVOKABLE void loadCondition(SieveScriptModel *model, const QString &script, int field, const QString &value);
    /*!
     * Loads the automatic reply at \a row of \a script, or a new one when \a row is -1.
     */
    Q_INVOKABLE void loadOutOfOffice(SieveScriptModel *model, const QString &script, int row);
    /*!
     * Returns whether \a field contains email addresses, whose domain can be matched.
     */
    Q_INVOKABLE static bool hasDomain(int field);
    Q_INVOKABLE void addCondition();
    Q_INVOKABLE void removeCondition(int row);

    [[nodiscard]] KSieve::Rule rule() const;
    [[nodiscard]] QString script() const;
    [[nodiscard]] int row() const;
    /*!
     * Options are available when the server supports them or when the loaded rule already uses them.
     */
    [[nodiscard]] bool canSearchBody() const;
    [[nodiscard]] bool canSetFlags() const;
    [[nodiscard]] bool canMove() const;
    [[nodiscard]] bool canCreateFolder() const;
    [[nodiscard]] bool canKeepCopy() const;
    [[nodiscard]] bool canReply() const;
    [[nodiscard]] bool canLimitDates() const;
    [[nodiscard]] bool valid() const;
    [[nodiscard]] bool modified() const;

    [[nodiscard]] QString name() const;
    void setName(const QString &name);
    [[nodiscard]] bool ruleEnabled() const;
    void setRuleEnabled(bool enabled);
    [[nodiscard]] bool matchAll() const;
    void setMatchAll(bool matchAll);
    [[nodiscard]] bool markRead() const;
    void setMarkRead(bool markRead);
    [[nodiscard]] bool flag() const;
    void setFlag(bool flag);
    [[nodiscard]] bool discard() const;
    void setDiscard(bool discard);
    [[nodiscard]] bool continueProcessing() const;
    void setContinueProcessing(bool continueProcessing);
    [[nodiscard]] bool move() const;
    void setMove(bool move);
    [[nodiscard]] QString folder() const;
    void setFolder(const QString &folder);
    [[nodiscard]] bool createFolder() const;
    void setCreateFolder(bool createFolder);
    [[nodiscard]] bool copy() const;
    void setCopy(bool copy);
    [[nodiscard]] QString copyTo() const;
    void setCopyTo(const QString &copyTo);
    [[nodiscard]] bool keepCopy() const;
    void setKeepCopy(bool keepCopy);
    [[nodiscard]] bool reply() const;
    void setReply(bool reply);
    [[nodiscard]] QString replyMessage() const;
    void setReplyMessage(const QString &replyMessage);
    [[nodiscard]] QString replySubject() const;
    void setReplySubject(const QString &replySubject);
    [[nodiscard]] QString replyAddresses() const;
    void setReplyAddresses(const QString &replyAddresses);
    [[nodiscard]] int replyDays() const;
    void setReplyDays(int replyDays);
    [[nodiscard]] QDateTime startDate() const;
    void setStartDate(const QDateTime &startDate);
    [[nodiscard]] QDateTime endDate() const;
    void setEndDate(const QDateTime &endDate);
    [[nodiscard]] bool validDates() const;
    /*!
     * Returns whether the last day of the automatic reply is in the past.
     */
    [[nodiscard]] bool ended() const;

Q_SIGNALS:
    void changed();

private:
    template<typename T>
    void update(T &member, const T &value)
    {
        if (member != value) {
            member = value;
            m_modified = true;
            Q_EMIT changed();
        }
    }

    [[nodiscard]] bool supports(const QString &extension) const;
    [[nodiscard]] KSieve::Condition newCondition() const;

    KSieve::Rule m_rule;
    QStringList m_extensions;
    QString m_script;
    int m_row = -1;
    bool m_move = false;
    bool m_copy = false;
    bool m_reply = false;
    QString m_replyAddresses;
    bool m_modified = false;
};
