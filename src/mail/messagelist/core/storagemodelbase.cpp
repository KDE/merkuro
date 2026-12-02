/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#include "core/storagemodelbase.h"

using namespace MessageList::Core;

StorageModel::StorageModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

StorageModel::~StorageModel() = default;

#include "moc_storagemodelbase.cpp"
