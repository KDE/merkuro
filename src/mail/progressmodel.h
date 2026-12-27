// SPDX-FileCopyrightText: 2024 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QAbstractListModel>
#include <qqmlregistration.h>

namespace Akonadi::Quick
{
/*!
 * \brief List of running tasks with their overall progress.
 */
class ProgressModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS

    // Properties useful for progress bar displaying overall progress status
    Q_PROPERTY(bool working READ working NOTIFY workingChanged)
    Q_PROPERTY(bool indeterminate READ indeterminate NOTIFY indeterminateChanged)
    Q_PROPERTY(int progress READ progress NOTIFY progressChanged)

public:
    enum Roles {
        ProgressRole = Qt::UserRole + 1,
        StatusRole,
        IdRole,
    };
    Q_ENUM(Roles)

    explicit ProgressModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] bool working() const;
    [[nodiscard]] bool indeterminate() const;
    [[nodiscard]] int progress() const;

    /*!
     * Adds the item \a id, or updates its status if it already exists.
     */
    void setItem(const QString &id, const QString &label, const QString &status);
    void setItemProgress(const QString &id, int progress);
    void removeItem(const QString &id);

    Q_INVOKABLE void cancelItem(const QString &itemId);

Q_SIGNALS:
    void workingChanged();
    void indeterminateChanged();
    void progressChanged();
    void cancelRequested(const QString &itemId);

private:
    struct Item {
        QString id;
        QString label;
        QString status;
        int progress = 0;
    };

    [[nodiscard]] int rowForId(const QString &id) const;
    void updateOverallProperties();

    QList<Item> m_items;
    bool m_working = false;
    bool m_indeterminate = false;
    int m_progress = 0;
};
}
