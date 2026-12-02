/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

namespace MessageList::Core
{
/**
 * Describes how messages are threaded in the Model.
 */
class Aggregation
{
public:
    enum Threading {
        NoThreading, ///< Perform no threading at all
        PerfectOnly, ///< Thread by "In-Reply-To" field only
        PerfectAndReferences, ///< Thread by "In-Reply-To" and "References" fields
        PerfectReferencesAndSubject ///< Thread by all of the above and try to match subjects too
    };

    [[nodiscard]] Threading threading() const
    {
        return mThreading;
    }
    void setThreading(Threading threading)
    {
        mThreading = threading;
    }

private:
    Threading mThreading = NoThreading;
};
} // namespace MessageList::Core
