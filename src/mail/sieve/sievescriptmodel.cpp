// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "sievescriptmodel.h"

#include <KLocalizedString>
#include <QLocale>

#include <algorithm>

using namespace KSieve;
using namespace Qt::Literals::StringLiterals;

namespace
{
QString fieldName(const Condition &condition)
{
    switch (condition.field) {
    case Condition::Anywhere:
        return i18nc("@info Part of an email", "Anywhere");
    case Condition::From:
        return i18nc("@info Part of an email", "From");
    case Condition::Recipient:
        return i18nc("@info Part of an email", "To or CC");
    case Condition::Subject:
        return i18nc("@info Part of an email", "Subject");
    case Condition::MailingList:
        return i18nc("@info Part of an email", "Mailing list");
    case Condition::Body:
        return i18nc("@info Part of an email", "Body");
    case Condition::Header:
        return condition.header;
    }
    Q_UNREACHABLE_RETURN({});
}

QString conditionText(const Condition &condition)
{
    const auto name = fieldName(condition);
    switch (condition.match) {
    case Condition::Contains:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 contains “%2”", name, condition.value);
    case Condition::DoesNotContain:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 does not contain “%2”", name, condition.value);
    case Condition::Is:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 is “%2”", name, condition.value);
    case Condition::IsNot:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 is not “%2”", name, condition.value);
    case Condition::Matches:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 matches “%2”", name, condition.value);
    case Condition::DoesNotMatch:
        return i18nc("@info %1 is a part of an email, e.g. Subject", "%1 does not match “%2”", name, condition.value);
    case Condition::DomainIs:
        return i18nc("@info %1 is a part of an email containing an address, e.g. From", "%1 domain is “%2”", name, condition.value);
    case Condition::DomainIsNot:
        return i18nc("@info %1 is a part of an email containing an address, e.g. From", "%1 domain is not “%2”", name, condition.value);
    }
    Q_UNREACHABLE_RETURN({});
}

bool isOutOfOffice(const Rule &rule)
{
    return rule.editable && rule.conditions.isEmpty() && !rule.replyMessage.isEmpty();
}

QString replyText(const Rule &rule)
{
    const QLocale locale;
    const auto start = locale.toString(rule.startDate, QLocale::ShortFormat);
    const auto end = locale.toString(rule.endDate, QLocale::ShortFormat);
    if (rule.startDate.isValid() && rule.endDate.isValid()) {
        return i18nc("@info Filter action, %1 and %2 are dates", "Reply automatically from %1 to %2", start, end);
    }
    if (rule.startDate.isValid()) {
        return i18nc("@info Filter action, %1 is a date", "Reply automatically from %1", start);
    }
    if (rule.endDate.isValid()) {
        return i18nc("@info Filter action, %1 is a date", "Reply automatically until %1", end);
    }
    return i18nc("@info Filter action", "Reply automatically");
}

QString title(const Rule &rule)
{
    if (!rule.name.isEmpty()) {
        return rule.name;
    }
    if (isOutOfOffice(rule)) {
        return i18nc("@info", "Out of office");
    }
    if (rule.editable && rule.conditions.isEmpty()) {
        return i18nc("@info", "All messages");
    }
    if (!rule.editable) {
        // Use the comment describing the rule.
        const auto line = QString::fromUtf8(rule.source).section(u'\n', 0, 0).trimmed();
        const auto comment = line.startsWith(u'#') ? line.sliced(1).trimmed() : QString();
        return comment.isEmpty() ? i18nc("@info", "Custom rule") : comment;
    }
    QString result;
    for (const auto &condition : rule.conditions) {
        const auto text = conditionText(condition);
        if (result.isEmpty()) {
            result = text;
        } else if (rule.matchAll) {
            result = i18nc("@info Filter conditions that all need to match", "%1 and %2", result, text);
        } else {
            result = i18nc("@info Filter conditions of which one needs to match", "%1 or %2", result, text);
        }
    }
    return result;
}

QString summary(const Rule &rule)
{
    if (!rule.editable) {
        const auto lines = QString::fromUtf8(rule.source).split(u'\n');
        for (const auto &line : lines) {
            const auto code = line.trimmed();
            if (!code.isEmpty() && !code.startsWith(u'#')) {
                return code;
            }
        }
        return {};
    }
    QStringList parts;
    if (!rule.folder.isEmpty()) {
        parts.append(i18nc("@info Filter action", "Move to %1", rule.folder));
    }
    if (rule.discard) {
        parts.append(i18nc("@info Filter action", "Delete permanently"));
    }
    if (rule.markRead) {
        parts.append(i18nc("@info Filter action", "Mark as read"));
    }
    if (rule.flag) {
        parts.append(i18nc("@info Filter action", "Mark as important"));
    }
    if (!rule.copyTo.isEmpty()) {
        parts.append(rule.keepCopy ? i18nc("@info Filter action", "Send a copy to %1", rule.copyTo)
                                   : i18nc("@info Filter action", "Forward to %1", rule.copyTo));
    }
    if (!rule.replyMessage.isEmpty()) {
        parts.append(replyText(rule));
    }
    return parts.isEmpty() ? i18nc("@info Filter action", "Keep in inbox") : parts.join(u" · "_s);
}
}

SieveScriptModel::SieveScriptModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

SieveScriptModel::~SieveScriptModel() = default;

// The indexes of the rules point to their script, the indexes of the scripts to nothing.
QModelIndex SieveScriptModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent)) {
        return {};
    }
    return parent.isValid() ? createIndex(row, column, m_scripts[parent.row()].get()) : createIndex(row, column);
}

QModelIndex SieveScriptModel::parent(const QModelIndex &index) const
{
    const auto script = static_cast<const Script *>(index.constInternalPointer());
    return script ? scriptIndex(script->name) : QModelIndex();
}

int SieveScriptModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid()) {
        return int(m_scripts.size());
    }
    return parent.constInternalPointer() || parent.column() != 0 ? 0 : int(m_scripts[parent.row()]->content.rules.size());
}

int SieveScriptModel::columnCount(const QModelIndex &) const
{
    return 1;
}

QVariant SieveScriptModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const auto parentScript = static_cast<const Script *>(index.constInternalPointer());
    const auto &script = parentScript ? *parentScript : *m_scripts[index.row()];
    switch (role) {
    case IsScriptRole:
        return !parentScript;
    case ScriptNameRole:
        return script.name;
    case ActiveRole:
        return script.name == m_activeScript;
    case ErrorRole:
        return script.content.error;
    default:
        break;
    }
    if (!parentScript) {
        switch (role) {
        case Qt::DisplayRole:
        case TitleRole:
        case SearchRole:
            return script.name;
        case EditableRole:
            return script.loaded && script.content.error.isEmpty();
        default:
            return {};
        }
    }
    const auto &rule = script.content.rules[index.row()];
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole:
        return title(rule);
    case SummaryRole:
        return summary(rule);
    case SearchRole:
        return QStringList{title(rule), summary(rule), QString::fromUtf8(rule.toSieve())}.join(u'\n');
    case EditableRole:
        return rule.editable;
    case RuleRowRole:
        return index.row();
    case RuleEnabledRole:
        return rule.enabled;
    case OutOfOfficeRole:
        return isOutOfOffice(rule);
    default:
        return {};
    }
}

QHash<int, QByteArray> SieveScriptModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {SummaryRole, "summary"},
        {SearchRole, "search"},
        {EditableRole, "editable"},
        {IsScriptRole, "isScript"},
        {ScriptNameRole, "scriptName"},
        {ActiveRole, "active"},
        {ErrorRole, "error"},
        {RuleRowRole, "ruleRow"},
        {RuleEnabledRole, "ruleEnabled"},
        {OutOfOfficeRole, "outOfOffice"},
    };
}

int SieveScriptModel::scriptRow(const QString &name) const
{
    const auto it = std::ranges::find(m_scripts, name, &Script::name);
    return it == m_scripts.cend() ? -1 : int(std::distance(m_scripts.cbegin(), it));
}

SieveScriptModel::Script *SieveScriptModel::find(const QString &name) const
{
    const int row = scriptRow(name);
    return row == -1 ? nullptr : m_scripts[row].get();
}

QModelIndex SieveScriptModel::scriptIndex(const QString &name) const
{
    return index(scriptRow(name), 0);
}

void SieveScriptModel::setScripts(const QStringList &names)
{
    for (int row = rowCount() - 1; row >= 0; --row) {
        if (!names.contains(m_scripts[row]->name)) {
            removeScript(m_scripts[row]->name);
        }
    }
    for (int row = 0; row < names.size(); ++row) {
        const int current = scriptRow(names[row]);
        if (current == -1) {
            beginInsertRows({}, row, row);
            m_scripts.insert(m_scripts.begin() + row, std::make_unique<Script>(Script{.name = names[row]}));
            endInsertRows();
        } else if (current > row) {
            beginMoveRows({}, current, current, {}, row);
            std::rotate(m_scripts.begin() + row, m_scripts.begin() + current, m_scripts.begin() + current + 1);
            endMoveRows();
        }
        m_scripts[row]->loaded = false;
        Q_EMIT dataChanged(index(row, 0), index(row, 0), {EditableRole});
    }
}

void SieveScriptModel::removeScript(const QString &name)
{
    const int row = scriptRow(name);
    if (row == -1) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_scripts.erase(m_scripts.begin() + row);
    endRemoveRows();
}

void SieveScriptModel::setActiveScript(const QString &name)
{
    if (name == m_activeScript) {
        return;
    }
    const auto previous = std::exchange(m_activeScript, name);
    for (const auto &script : {previous, name}) {
        if (const auto index = scriptIndex(script); index.isValid()) {
            Q_EMIT dataChanged(index, index, {ActiveRole});
        }
    }
}

QStringList SieveScriptModel::extensions() const
{
    return m_extensions;
}

void SieveScriptModel::setExtensions(const QStringList &extensions)
{
    m_extensions = extensions;
}

void SieveScriptModel::setScript(const QString &name, const QString &content)
{
    const auto script = find(name);
    if (!script) {
        return;
    }
    script->loaded = true;
    replaceContent(script, content);
    script->saved = content;
    if (script->content.error.isEmpty()) {
        commit(name);
    }
}

void SieveScriptModel::replaceContent(Script *script, const QString &content)
{
    const auto parent = scriptIndex(script->name);
    auto parsed = RuleScript::fromString(content);
    const int oldCount = int(script->content.rules.size());
    const int newCount = int(parsed.rules.size());
    if (newCount < oldCount) {
        beginRemoveRows(parent, newCount, oldCount - 1);
        script->content.rules.resize(newCount);
        endRemoveRows();
    } else if (newCount > oldCount) {
        beginInsertRows(parent, oldCount, newCount - 1);
        script->content = std::move(parsed);
        endInsertRows();
    }
    if (newCount <= oldCount) {
        script->content = std::move(parsed);
    }
    Q_EMIT dataChanged(parent, parent);
    rulesChanged(script);
}

void SieveScriptModel::rulesChanged(const Script *script)
{
    if (const auto parent = scriptIndex(script->name); rowCount(parent) > 0) {
        Q_EMIT dataChanged(index(0, 0, parent), index(rowCount(parent) - 1, 0, parent));
    }
}

QString SieveScriptModel::script(const QString &name) const
{
    const auto script = find(name);
    if (!script) {
        return {};
    }
    return script->content.error.isEmpty() ? script->content.toString() : script->saved;
}

bool SieveScriptModel::isModified(const QString &name) const
{
    const auto script = find(name);
    return script && (script->created || this->script(name) != script->saved);
}

void SieveScriptModel::commit(const QString &name)
{
    if (const auto script = find(name)) {
        script->saved = this->script(name);
        script->created = false;
    }
}

void SieveScriptModel::revert(const QString &name)
{
    const auto script = find(name);
    if (!script) {
        return;
    }
    if (script->created) {
        removeScript(name);
    } else {
        replaceContent(script, script->saved);
    }
}

bool SieveScriptModel::canEdit(const QString &name) const
{
    const auto script = find(name);
    return script && script->loaded && script->content.error.isEmpty();
}

Rule SieveScriptModel::rule(const QString &name, int row) const
{
    const auto script = find(name);
    return script ? script->content.rules.value(row) : Rule{};
}

int SieveScriptModel::outOfOfficeRow(const QString &name) const
{
    const auto script = find(name);
    if (!script) {
        return -1;
    }
    const auto &rules = script->content.rules;
    const auto it = std::ranges::find_if(rules, isOutOfOffice);
    return it == rules.cend() ? -1 : int(std::distance(rules.cbegin(), it));
}

void SieveScriptModel::setRule(const QString &name, int row, Rule rule)
{
    auto script = find(name);
    if (!script && row == -1) {
        beginInsertRows({}, rowCount(), rowCount());
        m_scripts.push_back(std::make_unique<Script>(Script{.name = name, .loaded = true, .created = true}));
        endInsertRows();
        script = m_scripts.back().get();
    }
    if (!canEdit(name) || row < -1 || row >= script->content.rules.size()) {
        return;
    }
    rule.source.clear();
    const auto parent = scriptIndex(name);
    if (row == -1) {
        beginInsertRows(parent, rowCount(parent), rowCount(parent));
        script->content.rules.append(std::move(rule));
        endInsertRows();
    } else {
        script->content.rules[row] = std::move(rule);
        Q_EMIT dataChanged(index(row, 0, parent), index(row, 0, parent));
    }
}

void SieveScriptModel::removeRule(const QString &name, int row)
{
    const auto script = find(name);
    if (!canEdit(name) || row < 0 || row >= script->content.rules.size()) {
        return;
    }
    beginRemoveRows(scriptIndex(name), row, row);
    script->content.rules.removeAt(row);
    endRemoveRows();
    rulesChanged(script);
}

void SieveScriptModel::moveRule(const QString &name, int from, int to)
{
    const auto script = find(name);
    if (!canEdit(name) || from < 0 || from >= script->content.rules.size()) {
        return;
    }
    to = std::clamp(to, 0, int(script->content.rules.size()) - 1);
    if (from == to) {
        return;
    }
    const auto parent = scriptIndex(name);
    beginMoveRows(parent, from, from, parent, to > from ? to + 1 : to);
    script->content.rules.move(from, to);
    endMoveRows();
    rulesChanged(script);
}

#include "moc_sievescriptmodel.cpp"
