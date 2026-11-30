#include "transactionfilterproxy.h"

#include "transactionmodel.h"

// Прокси не меняет исходную модель: он лишь решает, какие строки показывать,
// и сортирует их по выбранной роли (по умолчанию — по дате).
TransactionFilterProxy::TransactionFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortRole(TransactionModel::DateTimeRole);
    sort(0, Qt::DescendingOrder);
}

void TransactionFilterProxy::setSearchText(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (m_searchText == trimmed)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_searchText = trimmed;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_searchText = trimmed;
    invalidateFilter();
#endif
}

void TransactionFilterProxy::setArchiveFilter(ArchiveFilter filter)
{
    if (m_archiveFilter == filter)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_archiveFilter = filter;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_archiveFilter = filter;
    invalidateFilter();
#endif
}

// Главный метод прокси: true — строку видно. Проверяем архивный фильтр
// и вхождение поисковой строки в категорию или примечание.
bool TransactionFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!index.isValid())
        return false;

    // Роли берём у исходной модели, а не у копии данных.
    const bool archived = index.data(TransactionModel::ArchivedRole).toBool();
    if (m_archiveFilter == ArchiveFilter::Active && archived)
        return false;
    if (m_archiveFilter == ArchiveFilter::Archived && !archived)
        return false;

    if (m_searchText.isEmpty())
        return true;

    const QString category = index.data(TransactionModel::CategoryRole).toString();
    const QString note = index.data(TransactionModel::NoteRole).toString();
    return category.contains(m_searchText, Qt::CaseInsensitive)
           || note.contains(m_searchText, Qt::CaseInsensitive);
}
