// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "sieveclient.h"
#include "sieveruledraft.h"
#include "sievescriptmodel.h"

#include <QPointer>
#include <QQuickTextDocument>
#include <QVariantMap>
#include <QtQmlIntegration>

namespace KSyntaxHighlighting
{
class SyntaxHighlighter;
}

class SieveManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList accounts READ accounts NOTIFY accountsChanged)
    Q_PROPERTY(bool loadingAccounts READ loadingAccounts NOTIFY loadingAccountsChanged)
    Q_PROPERTY(QString accountId READ accountId NOTIFY changed)
    Q_PROPERTY(bool configured READ configured NOTIFY changed)
    Q_PROPERTY(bool connectedToServer READ connectedToServer NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QStringList scripts READ scripts NOTIFY changed)
    Q_PROPERTY(QString activeScript READ activeScript NOTIFY changed)
    Q_PROPERTY(QString selectedScript READ selectedScript NOTIFY changed)
    Q_PROPERTY(QString scriptText READ scriptText WRITE setScriptText NOTIFY changed)
    Q_PROPERTY(bool newScript READ newScript NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(SieveScriptModel *scriptModel READ scriptModel CONSTANT)
    Q_PROPERTY(QStringList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY changed)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY changed)

public:
    explicit SieveManager(QObject *parent = nullptr);

    /*!
     * Returns the IMAP accounts with Sieve support enabled.
     */
    QVariantList accounts() const;
    bool loadingAccounts() const;
    QString accountId() const;
    bool configured() const;
    bool connectedToServer() const;
    bool busy() const;
    QStringList scripts() const;
    QString activeScript() const;
    QString selectedScript() const;
    QString scriptText() const;
    bool newScript() const;
    bool dirty() const;
    SieveScriptModel *scriptModel() const;
    /*!
     * Returns the full names of the mailboxes of the account.
     */
    QStringList folders() const;
    QString errorMessage() const;
    QString statusMessage() const;
    void setScriptText(const QString &text);

    Q_INVOKABLE void selectAccount(const QString &identifier);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void openScript(const QString &name);
    Q_INVOKABLE void createScript(const QString &name);
    Q_INVOKABLE void saveScript();
    Q_INVOKABLE void discardChanges();
    Q_INVOKABLE void checkScript();
    /*!
     * Activates or deactivates the script \a name. Only one script can be active at a time.
     */
    Q_INVOKABLE void setScriptActive(const QString &name, bool active);
    Q_INVOKABLE void deleteScript();
    Q_INVOKABLE bool canEditRules(const QString &script) const;
    /*!
     * Returns the script new rules should be added to: preferably the active one, empty if there is none.
     */
    Q_INVOKABLE QString scriptForNewRule() const;
    /*!
     * Saves \a draft to the server, rulesSaved() is emitted on success.
     */
    Q_INVOKABLE void saveRule(SieveRuleDraft *draft);
    Q_INVOKABLE void setRuleEnabled(const QString &script, int row, bool enabled);
    Q_INVOKABLE void removeRule(const QString &script, int row);
    Q_INVOKABLE void moveRule(const QString &script, int from, int to);
    Q_INVOKABLE void highlight(QQuickTextDocument *document, bool dark);

Q_SIGNALS:
    void accountsChanged();
    void loadingAccountsChanged();
    void changed();
    void foldersChanged();
    void rulesSaved();

private:
    friend class SieveManagerTest;

    void loadNextScript();
    void loadAccounts();
    void setAccounts(const QVariantList &accounts);
    void saveRules(const QString &script);
    void loadFolders();
    void readSettings();
    void connectToServer();
    void run(SieveClient::Command command);
    void commandCompleted(SieveClient::Command command, const QStringList &scripts, const QString &activeScript, const QString &script, const QString &warning);
    void fail(const QString &message);
    void startOperation();
    void clearEditor();

    QVariantList m_accounts;
    int m_accountsRequest = 0;
    bool m_loadingAccounts = false;
    QString m_accountId;
    QVariantMap m_settings;
    SieveClient m_client;
    QUrl m_server;
    QStringList m_scripts;
    QString m_activeScript;
    QString m_selectedScript;
    QString m_openingScript;
    QString m_scriptText;
    QString m_savedText;
    QString m_errorMessage;
    QString m_statusMessage;
    SieveScriptModel *const m_scriptModel;
    QStringList m_scriptsToLoad;
    QString m_savingScript;
    QString m_activatingScript;
    QStringList m_folders;
    bool m_busy = false;
    bool m_connected = false;
    bool m_newScript = false;
    QPointer<KSyntaxHighlighting::SyntaxHighlighter> m_highlighter;
};
