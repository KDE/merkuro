// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "sievemanager.h"

#include <Akonadi/AgentInstance>
#include <Akonadi/AgentManager>
#include <Akonadi/CollectionFetchJob>
#include <Akonadi/CollectionFetchScope>
#include <Akonadi/ServerManager>
#include <KLocalizedString>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>
#include <MailTransport/Transport>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QTextDocument>
#include <QUrlQuery>
#include <qt6keychain/keychain.h>

#include <algorithm>
#include <memory>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr auto enabledKey = "sieveSupport"_L1;
constexpr auto reuseKey = "sieveReuseConfig"_L1;
constexpr auto hostKey = "sieveAlternateUrl"_L1;
constexpr auto portKey = "sievePort"_L1;
constexpr auto loginKey = "sieveCustomAuthentification"_L1;
constexpr auto usernameKey = "sieveCustomUsername"_L1;
constexpr auto reuseLogin = "ImapUserPassword"_L1;
constexpr auto customLogin = "CustomUserPassword"_L1;
constexpr auto defaultScript = "Merkuro"_L1;
constexpr auto anonymousLogin = "NoAuthentification"_L1;

QDBusMessage settingsCall(const QString &account, const QString &method)
{
    return QDBusMessage::createMethodCall(Akonadi::ServerManager::agentServiceName(Akonadi::ServerManager::Resource, account),
                                          u"/Settings"_s,
                                          u"org.kde.Akonadi.Imap.Settings"_s,
                                          method);
}

QString authenticationMechanism(int mode)
{
    switch (mode) {
    case MailTransport::Transport::LOGIN:
        return u"LOGIN"_s;
    case MailTransport::Transport::PLAIN:
    case MailTransport::Transport::CLEAR:
        return u"PLAIN"_s;
    case MailTransport::Transport::CRAM_MD5:
        return u"CRAM-MD5"_s;
    case MailTransport::Transport::DIGEST_MD5:
        return u"DIGEST-MD5"_s;
    case MailTransport::Transport::GSSAPI:
        return u"GSSAPI"_s;
    case MailTransport::Transport::ANONYMOUS:
        return u"ANONYMOUS"_s;
    default:
        return {};
    }
}

QString keychainKey(const QString &identifier, bool custom)
{
    return (custom ? u"custom_sieve_"_s : QString()) + identifier + u"rc"_s;
}
}

SieveManager::SieveManager(QObject *parent)
    : QObject(parent)
    , m_scriptModel(new SieveScriptModel(this))
{
    const auto manager = Akonadi::AgentManager::self();
    connect(manager, &Akonadi::AgentManager::instanceAdded, this, &SieveManager::loadAccounts);
    connect(manager, &Akonadi::AgentManager::instanceRemoved, this, &SieveManager::loadAccounts);
    connect(manager, &Akonadi::AgentManager::instanceNameChanged, this, &SieveManager::loadAccounts);
    // The IMAP resource reconnects after its settings changed.
    connect(manager, &Akonadi::AgentManager::instanceOnline, this, &SieveManager::loadAccounts);
    connect(&m_client, &SieveClient::completed, this, &SieveManager::commandCompleted);
    connect(&m_client, &SieveClient::failed, this, &SieveManager::fail);
    loadAccounts();
}

QVariantList SieveManager::accounts() const
{
    return m_accounts;
}

bool SieveManager::loadingAccounts() const
{
    return m_loadingAccounts;
}

void SieveManager::loadAccounts()
{
    struct Request {
        QVariantList accounts;
        QList<bool> enabled;
        qsizetype remaining = 0;
    };
    const auto request = std::make_shared<Request>();
    const int id = ++m_accountsRequest;
    const auto instances = Akonadi::AgentManager::self()->instances();
    for (const auto &instance : instances) {
        if (instance.type().identifier() == "akonadi_imap_resource"_L1) {
            request->accounts.append(QVariantMap{{u"name"_s, instance.name()}, {u"id"_s, instance.identifier()}});
        }
    }
    request->remaining = request->accounts.size();
    request->enabled.resize(request->remaining);
    if (request->remaining == 0) {
        setAccounts({});
        return;
    }
    m_loadingAccounts = true;
    Q_EMIT loadingAccountsChanged();
    for (qsizetype i = 0; i < request->accounts.size(); ++i) {
        const auto account = request->accounts[i].toMap().value(u"id"_s).toString();
        auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(settingsCall(account, enabledKey), 5000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, request, id, i](QDBusPendingCallWatcher *reply) {
            const QDBusPendingReply<bool> enabled = *reply;
            reply->deleteLater();
            request->enabled[i] = enabled.isValid() && enabled.value();
            if (--request->remaining != 0 || id != m_accountsRequest) {
                return;
            }
            QVariantList accounts;
            for (qsizetype j = 0; j < request->accounts.size(); ++j) {
                if (request->enabled[j]) {
                    accounts.append(request->accounts[j]);
                }
            }
            setAccounts(accounts);
        });
    }
}

void SieveManager::setAccounts(const QVariantList &accounts)
{
    const bool modified = accounts != m_accounts;
    m_accounts = accounts;
    const bool listed = std::ranges::any_of(accounts, [this](const QVariant &account) {
        return account.toMap().value(u"id"_s) == m_accountId;
    });
    if (!m_accountId.isEmpty() && !listed && !m_busy && !dirty()) {
        selectAccount({});
    }
    if (modified) {
        Q_EMIT accountsChanged();
    }
    m_loadingAccounts = false;
    Q_EMIT loadingAccountsChanged();
}

QString SieveManager::accountId() const
{
    return m_accountId;
}
bool SieveManager::configured() const
{
    return m_settings.value(enabledKey).toBool();
}
bool SieveManager::connectedToServer() const
{
    return m_connected;
}
bool SieveManager::busy() const
{
    return m_busy;
}
QStringList SieveManager::scripts() const
{
    return m_scripts;
}
QString SieveManager::activeScript() const
{
    return m_activeScript;
}
QString SieveManager::selectedScript() const
{
    return m_selectedScript;
}
QString SieveManager::scriptText() const
{
    return m_scriptText;
}
bool SieveManager::newScript() const
{
    return m_newScript;
}
bool SieveManager::dirty() const
{
    return m_newScript || m_scriptText != m_savedText;
}
SieveScriptModel *SieveManager::scriptModel() const
{
    return m_scriptModel;
}
QStringList SieveManager::folders() const
{
    return m_folders;
}
QString SieveManager::errorMessage() const
{
    return m_errorMessage;
}
QString SieveManager::statusMessage() const
{
    return m_statusMessage;
}

void SieveManager::setScriptText(const QString &text)
{
    if (!m_busy && !m_selectedScript.isEmpty() && text != m_scriptText) {
        m_scriptText = text;
        Q_EMIT changed();
    }
}

void SieveManager::selectAccount(const QString &identifier)
{
    if (m_busy || dirty() || identifier == m_accountId) {
        return;
    }
    m_accountId = identifier;
    m_folders.clear();
    Q_EMIT foldersChanged();
    clearEditor();
    refresh();
}

void SieveManager::refresh()
{
    if (m_busy || dirty()) {
        return;
    }
    m_client.close();
    m_server.clear();
    m_scripts.clear();
    m_activeScript.clear();
    m_settings.clear();
    m_connected = false;
    m_scriptModel->setScripts({});
    clearEditor();
    if (m_accountId.isEmpty()) {
        Q_EMIT changed();
        return;
    }
    startOperation();
    readSettings();
    loadFolders();
}

void SieveManager::loadFolders()
{
    auto job = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive, this);
    job->fetchScope().setResource(m_accountId);
    connect(job, &KJob::result, this, [this, job, account = m_accountId] {
        if (job->error() || account != m_accountId) {
            return;
        }
        // The IMAP resource uses the separator followed by the name as remote id.
        const auto collections = job->collections();
        QHash<Akonadi::Collection::Id, Akonadi::Collection> byId;
        for (const auto &collection : collections) {
            byId.insert(collection.id(), collection);
        }
        QStringList folders;
        for (const auto &collection : collections) {
            QString path;
            for (auto it = byId.constFind(collection.id()); it != byId.cend() && it->parentCollection() != Akonadi::Collection::root();
                 it = byId.constFind(it->parentCollection().id())) {
                path.prepend(it->remoteId());
            }
            if (!path.isEmpty() && collection.contentMimeTypes().contains("message/rfc822"_L1)) {
                folders.append(path.sliced(1));
            }
        }
        folders.sort(Qt::CaseInsensitive);
        if (folders != m_folders) {
            m_folders = folders;
            Q_EMIT foldersChanged();
        }
    });
}

void SieveManager::loadNextScript()
{
    if (m_scriptsToLoad.isEmpty()) {
        m_busy = false;
        Q_EMIT changed();
        return;
    }
    m_client.execute(m_server, SieveClient::Get, m_scriptsToLoad.first());
}

bool SieveManager::canEditRules(const QString &script) const
{
    return m_connected && !m_busy && !dirty() && (m_scripts.isEmpty() || m_scriptModel->canEdit(script));
}

QString SieveManager::scriptForNewRule() const
{
    if (m_scriptModel->canEdit(m_activeScript)) {
        return m_activeScript;
    }
    const auto script = std::ranges::find_if(m_scripts, [this](const QString &name) {
        return m_scriptModel->canEdit(name);
    });
    return script == m_scripts.cend() ? QString() : *script;
}

void SieveManager::saveRule(SieveRuleDraft *draft)
{
    if (!draft || !draft->valid() || !canEditRules(draft->script())) {
        return;
    }
    const auto script = m_scripts.isEmpty() ? QString(defaultScript) : draft->script();
    m_scriptModel->setRule(script, draft->row(), draft->rule());
    if (const int row = m_scriptModel->outOfOfficeRow(script); draft->row() == -1 && draft->rule().conditions.isEmpty() && row != -1) {
        // The other rules might stop the script.
        m_scriptModel->moveRule(script, row, 0);
    }
    saveRules(script);
}

void SieveManager::setRuleEnabled(const QString &script, int row, bool enabled)
{
    auto rule = m_scriptModel->rule(script, row);
    if (!canEditRules(script) || !rule.editable || rule.enabled == enabled) {
        return;
    }
    rule.enabled = enabled;
    m_scriptModel->setRule(script, row, rule);
    saveRules(script);
}

void SieveManager::removeRule(const QString &script, int row)
{
    if (canEditRules(script)) {
        m_scriptModel->removeRule(script, row);
        saveRules(script);
    }
}

void SieveManager::moveRule(const QString &script, int from, int to)
{
    if (canEditRules(script)) {
        m_scriptModel->moveRule(script, from, to);
        saveRules(script);
    }
}

void SieveManager::saveRules(const QString &script)
{
    if (!m_scriptModel->isModified(script)) {
        return;
    }
    startOperation();
    m_savingScript = script;
    m_client.execute(m_server, SieveClient::Put, script, m_scriptModel->script(script));
}

void SieveManager::readSettings()
{
    const QStringList keys = {enabledKey,
                              reuseKey,
                              hostKey,
                              portKey,
                              loginKey,
                              usernameKey,
                              u"imapServer"_s,
                              u"userName"_s,
                              u"safety"_s,
                              u"authentication"_s,
                              u"alternateAuthentication"_s};
    struct Read {
        QVariantMap values;
        qsizetype remaining;
        qsizetype expected;
        QString error;
    };
    const auto read = std::make_shared<Read>(QVariantMap{}, keys.size(), keys.size(), QString());
    for (const auto &key : keys) {
        const auto call = QDBusConnection::sessionBus().asyncCall(settingsCall(m_accountId, key), 5000);
        auto watcher = new QDBusPendingCallWatcher(call, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, key, read](QDBusPendingCallWatcher *reply) {
            const auto response = reply->reply();
            reply->deleteLater();
            if (response.type() == QDBusMessage::ErrorMessage || response.arguments().isEmpty()) {
                read->error = response.errorMessage();
            } else {
                read->values.insert(key, response.arguments().first());
            }
            if (--read->remaining != 0) {
                return;
            }
            if (read->values.size() != read->expected) {
                fail(i18n("Could not read the IMAP account settings: %1", read->error));
                return;
            }
            m_settings = std::move(read->values);
            if (configured()) {
                connectToServer();
            } else {
                m_busy = false;
                Q_EMIT changed();
                loadAccounts();
            }
        });
    }
}

void SieveManager::connectToServer()
{
    const bool reuse = m_settings.value(reuseKey).toBool();
    const QString login = reuse ? reuseLogin : m_settings.value(loginKey).toString();
    const bool custom = login == customLogin;
    const bool anonymous = login == anonymousLogin;
    const int auth = m_settings.value(reuse ? "authentication"_L1 : "alternateAuthentication"_L1).toInt();
    QUrl server;
    server.setScheme(u"sieve"_s);
    server.setHost(m_settings.value(reuse ? "imapServer"_L1 : hostKey).toString().trimmed());
    server.setPort(m_settings.value(portKey).toInt());
    if (!server.isValid() || server.host().isEmpty() || server.port() < 1) {
        fail(i18n("Enter a valid ManageSieve server and port in the account settings."));
        return;
    }
    QUrlQuery options;
    const auto mechanism = anonymous ? u"ANONYMOUS"_s : authenticationMechanism(auth);
    if (!mechanism.isEmpty()) {
        options.addQueryItem(u"x-mech"_s, mechanism);
    }
    if (m_settings.value("safety"_L1).toString() == "None"_L1) {
        options.addQueryItem(u"x-allow-unencrypted"_s, u"true"_s);
    }
    server.setQuery(options);
    if (anonymous) {
        m_server = server;
        m_client.execute(m_server, SieveClient::List);
        return;
    }

    server.setUserName(m_settings.value(custom ? usernameKey : "userName"_L1).toString());
    if (server.userName().isEmpty()) {
        fail(i18n("Enter a username in the account settings."));
        return;
    }
    if (auth == MailTransport::Transport::GSSAPI || auth == MailTransport::Transport::ANONYMOUS) {
        m_server = server;
        m_client.execute(m_server, SieveClient::List);
        return;
    }

    auto job = new QKeychain::ReadPasswordJob(u"imap"_s, this);
    job->setKey(keychainKey(m_accountId, custom));
    connect(job, &QKeychain::Job::finished, this, [this, job, server]() mutable {
        if (job->error() || job->textData().isEmpty()) {
            fail(i18n("No password is available for ManageSieve. Check the account settings."));
            return;
        }
        server.setPassword(job->textData());
        m_server = server;
        m_client.execute(m_server, SieveClient::List);
    });
    job->start();
}

void SieveManager::openScript(const QString &name)
{
    if (m_busy || dirty() || !m_scripts.contains(name)) {
        return;
    }
    clearEditor();
    m_openingScript = name;
    run(SieveClient::Get);
}

void SieveManager::createScript(const QString &name)
{
    if (m_busy || dirty() || !m_connected) {
        return;
    }
    const auto scriptName = name.trimmed();
    if (scriptName.isEmpty() || scriptName.contains(u'\n') || scriptName.contains(u'\r') || scriptName.contains(QChar::Null)
        || m_scripts.contains(scriptName)) {
        fail(i18n("Enter a unique script name."));
        return;
    }
    clearEditor();
    m_selectedScript = scriptName;
    m_newScript = true;
    m_errorMessage.clear();
    m_statusMessage.clear();
    Q_EMIT changed();
}

void SieveManager::saveScript()
{
    if (dirty()) {
        run(SieveClient::Put);
    }
}

void SieveManager::discardChanges()
{
    if (m_busy) {
        return;
    }
    if (m_newScript) {
        clearEditor();
    } else {
        m_scriptText = m_savedText;
    }
    Q_EMIT changed();
}

void SieveManager::checkScript()
{
    run(SieveClient::Check);
}

void SieveManager::setScriptActive(const QString &name, bool active)
{
    if (m_busy || !m_connected || dirty() || !m_scripts.contains(name) || (name == m_activeScript) == active) {
        return;
    }
    m_activatingScript = name;
    startOperation();
    m_client.execute(m_server, active ? SieveClient::Activate : SieveClient::Deactivate, name);
}

void SieveManager::deleteScript()
{
    if (!dirty() && m_selectedScript != m_activeScript) {
        run(SieveClient::Delete);
    }
}

void SieveManager::run(SieveClient::Command command)
{
    const auto name = command == SieveClient::Get ? m_openingScript : m_selectedScript;
    if (m_busy || !m_connected || name.isEmpty()) {
        return;
    }
    startOperation();
    m_client.execute(m_server, command, name, m_scriptText);
}

void SieveManager::commandCompleted(SieveClient::Command command,
                                    const QStringList &scripts,
                                    const QString &activeScript,
                                    const QString &script,
                                    const QString &warning)
{
    switch (command) {
    case SieveClient::List:
        m_scripts = scripts;
        m_activeScript = activeScript;
        m_connected = true;
        m_scriptModel->setExtensions(m_client.extensions());
        m_scriptModel->setScripts(scripts);
        m_scriptModel->setActiveScript(activeScript);
        m_scriptsToLoad = scripts;
        loadNextScript();
        return;
    case SieveClient::Get:
        if (!m_scriptsToLoad.isEmpty()) {
            m_scriptModel->setScript(m_scriptsToLoad.takeFirst(), script);
            loadNextScript();
            return;
        }
        m_selectedScript = m_openingScript;
        m_scriptText = script;
        m_savedText = script;
        break;
    case SieveClient::Put:
        if (!m_savingScript.isEmpty()) {
            const auto saved = std::exchange(m_savingScript, {});
            m_scriptModel->commit(saved);
            m_statusMessage = warning.isEmpty() ? QString() : Qt::convertFromPlainText(warning, Qt::WhiteSpaceNormal);
            const bool created = !m_scripts.contains(saved);
            Q_EMIT rulesSaved();
            if (created) {
                m_scripts.append(saved);
                m_activatingScript = saved;
                m_client.execute(m_server, SieveClient::Activate, saved);
                return;
            }
            break;
        }
        m_savedText = m_scriptText;
        m_newScript = false;
        m_statusMessage = warning.isEmpty() ? i18n("Script saved.") : Qt::convertFromPlainText(warning, Qt::WhiteSpaceNormal);
        m_client.execute(m_server, SieveClient::List);
        return;
    case SieveClient::Activate:
        m_activeScript = m_activatingScript;
        m_scriptModel->setActiveScript(m_activeScript);
        break;
    case SieveClient::Deactivate:
        m_activeScript.clear();
        m_scriptModel->setActiveScript({});
        break;
    case SieveClient::Delete:
        m_scripts.removeAll(m_selectedScript);
        m_scriptModel->removeScript(m_selectedScript);
        clearEditor();
        break;
    case SieveClient::Check:
        m_statusMessage = warning.isEmpty() ? i18n("The script is valid.") : Qt::convertFromPlainText(warning, Qt::WhiteSpaceNormal);
        break;
    }
    m_activatingScript.clear();
    m_busy = false;
    Q_EMIT changed();
}

void SieveManager::startOperation()
{
    m_busy = true;
    m_errorMessage.clear();
    m_statusMessage.clear();
    Q_EMIT changed();
}

void SieveManager::fail(const QString &message)
{
    m_activatingScript.clear();
    m_scriptsToLoad.clear();
    if (!m_savingScript.isEmpty()) {
        m_scriptModel->revert(std::exchange(m_savingScript, {}));
    }
    m_busy = false;
    m_errorMessage = Qt::convertFromPlainText(message, Qt::WhiteSpaceNormal);
    Q_EMIT changed();
}

void SieveManager::clearEditor()
{
    m_selectedScript.clear();
    m_scriptText.clear();
    m_savedText.clear();
    m_newScript = false;
}

void SieveManager::highlight(QQuickTextDocument *document, bool dark)
{
    if (!document || !document->textDocument()) {
        return;
    }
    static KSyntaxHighlighting::Repository repository;
    if (!m_highlighter || m_highlighter->document() != document->textDocument()) {
        delete m_highlighter;
        m_highlighter = new KSyntaxHighlighting::SyntaxHighlighter(document->textDocument());
        m_highlighter->setDefinition(repository.definitionForName(u"Sieve"_s));
    }
    m_highlighter->setTheme(repository.defaultTheme(dark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));
    m_highlighter->rehighlight();
}

#include "moc_sievemanager.cpp"
