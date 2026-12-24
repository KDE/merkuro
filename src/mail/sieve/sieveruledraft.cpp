// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "sieveruledraft.h"

#include <algorithm>

using namespace KSieve;
using namespace Qt::Literals::StringLiterals;

SieveRuleDraft::SieveRuleDraft(QObject *parent)
    : QAbstractListModel(parent)
{
    m_rule.conditions.append(Condition{});
}

int SieveRuleDraft::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rule.conditions.size();
}

QVariant SieveRuleDraft::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const auto &condition = m_rule.conditions[index.row()];
    switch (role) {
    case FieldRole:
        return int(condition.field);
    case MatchRole:
        return int(condition.match);
    case HeaderRole:
        return condition.header;
    case ValueRole:
        return condition.value;
    default:
        return {};
    }
}

bool SieveRuleDraft::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return false;
    }
    auto condition = m_rule.conditions[index.row()];
    switch (role) {
    case FieldRole:
        condition.field = static_cast<Condition::Field>(value.toInt());
        if (!hasDomain(condition.field) && condition.match == Condition::DomainIs) {
            condition.match = Condition::Is;
        } else if (!hasDomain(condition.field) && condition.match == Condition::DomainIsNot) {
            condition.match = Condition::IsNot;
        }
        break;
    case MatchRole:
        condition.match = static_cast<Condition::Match>(value.toInt());
        break;
    case HeaderRole:
        condition.header = value.toString();
        break;
    case ValueRole:
        condition.value = value.toString();
        break;
    default:
        return false;
    }
    if (condition != m_rule.conditions[index.row()]) {
        update(m_rule.conditions[index.row()], condition);
        Q_EMIT dataChanged(index, index);
    }
    return true;
}

QHash<int, QByteArray> SieveRuleDraft::roleNames() const
{
    return {
        {FieldRole, "field"},
        {MatchRole, "match"},
        {HeaderRole, "header"},
        {ValueRole, "value"},
    };
}

void SieveRuleDraft::load(SieveScriptModel *model, const QString &script, int row)
{
    beginResetModel();
    m_script = script;
    m_row = row;
    m_extensions = model->extensions();
    m_rule = row == -1 ? Rule{.conditions = {newCondition()}} : model->rule(script, row);
    if (!m_extensions.isEmpty()) {
        auto rule = m_rule;
        rule.source.clear();
        m_extensions.append(rule.requiredExtensions());
    }
    m_move = !m_rule.folder.isEmpty();
    m_copy = !m_rule.copyTo.isEmpty();
    m_reply = !m_rule.replyMessage.isEmpty();
    m_replyAddresses = m_rule.replyAddresses.join(u", "_s);
    m_modified = false;
    endResetModel();
    Q_EMIT changed();
}

void SieveRuleDraft::loadCondition(SieveScriptModel *model, const QString &script, int field, const QString &value)
{
    load(model, script, -1);
    auto &condition = m_rule.conditions.first();
    condition.field = static_cast<Condition::Field>(field);
    condition.match = condition.field == Condition::From ? Condition::Is : Condition::Contains;
    condition.value = value;
    m_move = canMove();
    Q_EMIT dataChanged(index(0), index(0));
    Q_EMIT changed();
}

void SieveRuleDraft::loadOutOfOffice(SieveScriptModel *model, const QString &script, int row)
{
    load(model, script, row);
    if (row != -1) {
        return;
    }
    beginResetModel();
    m_rule = Rule{.enabled = false, .continueProcessing = true};
    m_reply = true;
    endResetModel();
    Q_EMIT changed();
}

bool SieveRuleDraft::hasDomain(int field)
{
    return field == Condition::From || field == Condition::Recipient || field == Condition::Header;
}

void SieveRuleDraft::addCondition()
{
    beginInsertRows({}, rowCount(), rowCount());
    m_rule.conditions.append(newCondition());
    endInsertRows();
    m_modified = true;
    Q_EMIT changed();
}

void SieveRuleDraft::removeCondition(int row)
{
    if (row < 0 || row >= rowCount() || rowCount() == 1) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_rule.conditions.removeAt(row);
    endRemoveRows();
    m_modified = true;
    Q_EMIT changed();
}

Rule SieveRuleDraft::rule() const
{
    auto rule = m_rule;
    rule.name = rule.name.trimmed();
    rule.copyTo = m_copy ? rule.copyTo.trimmed() : QString();
    rule.keepCopy = keepCopy();
    if (!m_move) {
        rule.folder.clear();
    }
    rule.replyAddresses.clear();
    if (m_reply) {
        const auto addresses = m_replyAddresses.split(u',');
        for (const auto &address : addresses) {
            if (const auto trimmed = address.trimmed(); !trimmed.isEmpty()) {
                rule.replyAddresses.append(trimmed);
            }
        }
    } else {
        rule.replyMessage.clear();
        rule.replySubject.clear();
        rule.replyDays = 0;
    }
    for (auto &condition : rule.conditions) {
        condition.header = condition.header.trimmed();
    }
    return rule;
}

QString SieveRuleDraft::script() const
{
    return m_script;
}

int SieveRuleDraft::row() const
{
    return m_row;
}

bool SieveRuleDraft::supports(const QString &extension) const
{
    return m_extensions.isEmpty() || m_extensions.contains(extension);
}

Condition SieveRuleDraft::newCondition() const
{
    Condition condition;
    if (!canSearchBody()) {
        condition.field = Condition::Subject;
    }
    return condition;
}

bool SieveRuleDraft::canSearchBody() const
{
    return supports(u"body"_s);
}

bool SieveRuleDraft::canSetFlags() const
{
    return supports(u"imap4flags"_s);
}

bool SieveRuleDraft::canMove() const
{
    return supports(u"fileinto"_s);
}

bool SieveRuleDraft::canCreateFolder() const
{
    return supports(u"mailbox"_s);
}

bool SieveRuleDraft::canKeepCopy() const
{
    return supports(u"copy"_s);
}

bool SieveRuleDraft::canReply() const
{
    return supports(u"vacation"_s);
}

bool SieveRuleDraft::canLimitDates() const
{
    return supports(u"date"_s) && supports(u"relational"_s);
}

bool SieveRuleDraft::valid() const
{
    const auto result = rule();
    const bool validConditions = std::ranges::all_of(result.conditions, [](const Condition &condition) {
        const bool validHeader = !condition.header.isEmpty() && std::ranges::all_of(condition.header, [](QChar character) {
            return character > u' ' && character < u'\x7f' && character != u':';
        });
        return !condition.value.isEmpty() && (condition.field != Condition::Header || validHeader);
    });
    const bool hasAction = result.markRead || result.flag || result.discard || m_move || m_copy || m_reply || !result.continueProcessing;
    return validConditions && validDates() && hasAction && !(m_move && result.folder.isEmpty()) && !(m_copy && !result.copyTo.contains(u'@'))
        && !(m_reply && result.replyMessage.trimmed().isEmpty());
}

bool SieveRuleDraft::modified() const
{
    return m_modified;
}

QString SieveRuleDraft::name() const
{
    return m_rule.name;
}

void SieveRuleDraft::setName(const QString &name)
{
    update(m_rule.name, name);
}

bool SieveRuleDraft::ruleEnabled() const
{
    return m_rule.enabled;
}

void SieveRuleDraft::setRuleEnabled(bool enabled)
{
    update(m_rule.enabled, enabled);
}

bool SieveRuleDraft::matchAll() const
{
    return m_rule.matchAll;
}

void SieveRuleDraft::setMatchAll(bool matchAll)
{
    update(m_rule.matchAll, matchAll);
}

bool SieveRuleDraft::markRead() const
{
    return m_rule.markRead;
}

void SieveRuleDraft::setMarkRead(bool markRead)
{
    update(m_rule.markRead, markRead);
}

bool SieveRuleDraft::flag() const
{
    return m_rule.flag;
}

void SieveRuleDraft::setFlag(bool flag)
{
    update(m_rule.flag, flag);
}

bool SieveRuleDraft::discard() const
{
    return m_rule.discard;
}

void SieveRuleDraft::setDiscard(bool discard)
{
    if (discard) {
        m_move = false;
    }
    update(m_rule.discard, discard);
}

bool SieveRuleDraft::continueProcessing() const
{
    return m_rule.continueProcessing;
}

void SieveRuleDraft::setContinueProcessing(bool continueProcessing)
{
    update(m_rule.continueProcessing, continueProcessing);
}

bool SieveRuleDraft::move() const
{
    return m_move;
}

void SieveRuleDraft::setMove(bool move)
{
    if (move) {
        m_rule.discard = false;
    }
    update(m_move, move);
}

QString SieveRuleDraft::folder() const
{
    return m_rule.folder;
}

void SieveRuleDraft::setFolder(const QString &folder)
{
    update(m_rule.folder, folder);
}

bool SieveRuleDraft::createFolder() const
{
    return m_rule.createFolder;
}

void SieveRuleDraft::setCreateFolder(bool createFolder)
{
    update(m_rule.createFolder, createFolder);
}

bool SieveRuleDraft::copy() const
{
    return m_copy;
}

void SieveRuleDraft::setCopy(bool copy)
{
    update(m_copy, copy);
}

QString SieveRuleDraft::copyTo() const
{
    return m_rule.copyTo;
}

void SieveRuleDraft::setCopyTo(const QString &copyTo)
{
    update(m_rule.copyTo, copyTo);
}

bool SieveRuleDraft::keepCopy() const
{
    return m_rule.keepCopy && canKeepCopy();
}

void SieveRuleDraft::setKeepCopy(bool keepCopy)
{
    update(m_rule.keepCopy, keepCopy);
}

bool SieveRuleDraft::reply() const
{
    return m_reply;
}

void SieveRuleDraft::setReply(bool reply)
{
    update(m_reply, reply);
}

QString SieveRuleDraft::replyMessage() const
{
    return m_rule.replyMessage;
}

void SieveRuleDraft::setReplyMessage(const QString &replyMessage)
{
    update(m_rule.replyMessage, replyMessage);
}

QString SieveRuleDraft::replySubject() const
{
    return m_rule.replySubject;
}

void SieveRuleDraft::setReplySubject(const QString &replySubject)
{
    update(m_rule.replySubject, replySubject);
}

QString SieveRuleDraft::replyAddresses() const
{
    return m_replyAddresses;
}

void SieveRuleDraft::setReplyAddresses(const QString &replyAddresses)
{
    update(m_replyAddresses, replyAddresses);
}

int SieveRuleDraft::replyDays() const
{
    return m_rule.replyDays;
}

void SieveRuleDraft::setReplyDays(int replyDays)
{
    update(m_rule.replyDays, replyDays);
}

QDateTime SieveRuleDraft::startDate() const
{
    return m_rule.startDate.startOfDay();
}

void SieveRuleDraft::setStartDate(const QDateTime &startDate)
{
    update(m_rule.startDate, startDate.toLocalTime().date());
}

QDateTime SieveRuleDraft::endDate() const
{
    return m_rule.endDate.startOfDay();
}

void SieveRuleDraft::setEndDate(const QDateTime &endDate)
{
    update(m_rule.endDate, endDate.toLocalTime().date());
}

bool SieveRuleDraft::validDates() const
{
    return m_rule.startDate.isNull() || m_rule.endDate.isNull() || m_rule.startDate <= m_rule.endDate;
}

bool SieveRuleDraft::ended() const
{
    return m_rule.endDate.isValid() && m_rule.endDate < QDate::currentDate();
}

#include "moc_sieveruledraft.cpp"
