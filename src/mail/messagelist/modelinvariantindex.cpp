/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#include "modelinvariantindex.h"
#include "modelinvariantindex_p.h"
#include "modelinvariantrowmapper_p.h"

using namespace MessageList;

ModelInvariantIndex::ModelInvariantIndex()
    : d(new ModelInvariantIndexPrivate)
{
}

ModelInvariantIndex::~ModelInvariantIndex()
{
    if (d->mRowMapper) {
        d->mRowMapper->d->indexDead(this);
    }
}

bool ModelInvariantIndex::isValid() const
{
    return d->mRowMapper != nullptr;
}

int ModelInvariantIndex::currentModelIndexRow()
{
    if (d->mRowMapper) {
        return d->mRowMapper->modelInvariantIndexToModelIndexRow(this);
    }
    return -1;
}
