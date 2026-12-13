/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSortFilterProxyModel>

/**
 * A QSortFilterProxyModel with a filter-only refresh that works across Qt
 * versions. Base of AppGrid's filtering proxies; it adds no signals, slots or
 * properties.
 */
class FilterProxyModel : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

protected:
    /** Re-run only the filter, not the sort: call this instead of
     *  invalidate() when only the filter changed. begin/endFilterChange()
     *  exist at the Qt floor (6.11); invalidateFilter(), deprecated in 6.13,
     *  is not needed (review 2026-12-13, B7-DS). */
    void refilter()
    {
        beginFilterChange();
        endFilterChange();
    }
};
