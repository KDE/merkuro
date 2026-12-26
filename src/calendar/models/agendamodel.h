// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "incidenceoccurrencemodel.h"
#include <QPointer>
#include <QVariantMap>

/** A flat, date-ordered agenda. Multiday occurrences have one row per occupied day. */
class AgendaModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(IncidenceOccurrenceModel *sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(bool hideEmptyDays READ hideEmptyDays WRITE setHideEmptyDays NOTIFY hideEmptyDaysChanged)
    Q_PROPERTY(bool showTodos READ showTodos WRITE setShowTodos NOTIFY showTodosChanged)
    Q_PROPERTY(bool showSubTodos READ showSubTodos WRITE setShowSubTodos NOTIFY showSubTodosChanged)

public:
    enum Role {
        DateKeyRole = Qt::UserRole + 1,
        PeriodStartDateRole,
        IncidenceDataRole,
        EmptyRole,
        RowKeyRole,
    };

    explicit AgendaModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    IncidenceOccurrenceModel *sourceModel() const;
    void setSourceModel(IncidenceOccurrenceModel *model);
    bool hideEmptyDays() const;
    void setHideEmptyDays(bool hide);
    bool showTodos() const;
    void setShowTodos(bool show);
    bool showSubTodos() const;
    void setShowSubTodos(bool show);

    Q_INVOKABLE int indexForDate(const Merkuro::KDateTime &date) const;
    Q_INVOKABLE int indexForKey(const QString &key) const;
    Q_INVOKABLE Merkuro::KDateTime dateAt(int row) const;
    Q_INVOKABLE QString keyAt(int row) const;
    Q_INVOKABLE bool loadAround(const Merkuro::KDateTime &date);
    Q_INVOKABLE void extendRange(bool forward);

Q_SIGNALS:
    void sourceModelChanged();
    void hideEmptyDaysChanged();
    void showTodosChanged();
    void showSubTodosChanged();
    void aboutToRebuild();
    void rebuilt();

private:
    void rebuild();
    struct Row {
        QDate date;
        QString key;
        QVariantMap incidence;
    };
    QPointer<IncidenceOccurrenceModel> m_source;
    QList<Row> m_rows;
    bool m_rebuildPending = false;
    bool m_hideEmptyDays = true;
    bool m_showTodos = true;
    bool m_showSubTodos = true;
};
