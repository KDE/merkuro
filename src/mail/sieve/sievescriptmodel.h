// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <KSieve/RuleScript>

#include <QAbstractItemModel>
#include <QtQmlIntegration>

#include <memory>
#include <vector>

/*!
 * \brief Tree of the Sieve scripts of an account, with their rules as children.
 */
class SieveScriptModel : public QAbstractItemModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by SieveManager")

public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        SummaryRole,
        SearchRole,
        EditableRole,
        IsScriptRole,
        ScriptNameRole,
        ActiveRole,
        ErrorRole,
        RuleRowRole,
        RuleEnabledRole,
        OutOfOfficeRole,
    };
    Q_ENUM(Roles)

    explicit SieveScriptModel(QObject *parent = nullptr);
    ~SieveScriptModel() override;

    [[nodiscard]] QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    [[nodiscard]] QModelIndex parent(const QModelIndex &index) const override;
    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QModelIndex scriptIndex(const QString &name) const;
    /*!
     * Sets the names of the scripts. Their rules can't be modified until setScript() is called.
     */
    void setScripts(const QStringList &names);
    void removeScript(const QString &name);
    void setActiveScript(const QString &name);

    /*!
     * Returns the Sieve extensions supported by the server, empty if unknown.
     */
    [[nodiscard]] QStringList extensions() const;
    void setExtensions(const QStringList &extensions);

    /*!
     * Sets the content of the script \a name, as stored on the server.
     */
    void setScript(const QString &name, const QString &content);
    [[nodiscard]] QString script(const QString &name) const;
    [[nodiscard]] bool isModified(const QString &name) const;
    /*!
     * Marks the current content of the script \a name as stored on the server.
     */
    void commit(const QString &name);
    /*!
     * Restores the content stored on the server.
     */
    void revert(const QString &name);

    /*!
     * Returns whether the script \a name was loaded and could be parsed.
     */
    [[nodiscard]] bool canEdit(const QString &name) const;
    [[nodiscard]] KSieve::Rule rule(const QString &name, int row) const;
    /*!
     * Returns the row of the rule replying to all messages in the script \a name, or -1.
     */
    Q_INVOKABLE int outOfOfficeRow(const QString &name) const;
    /*!
     * Replaces the rule at \a row, or appends it when \a row is -1. The script is created if needed.
     */
    void setRule(const QString &name, int row, KSieve::Rule rule);
    void removeRule(const QString &name, int row);
    /*!
     * Moves a rule inside of its script, \a to is limited to the existing rows.
     */
    void moveRule(const QString &name, int from, int to);

private:
    struct Script {
        QString name;
        QString saved = {};
        KSieve::RuleScript content = {};
        bool loaded = false;
        bool created = false;
    };

    [[nodiscard]] int scriptRow(const QString &name) const;
    [[nodiscard]] Script *find(const QString &name) const;
    void replaceContent(Script *script, const QString &content);
    void rulesChanged(const Script *script);

    std::vector<std::unique_ptr<Script>> m_scripts;
    QString m_activeScript;
    QStringList m_extensions;
};
