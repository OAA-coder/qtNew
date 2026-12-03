#ifndef TRANSACTIONFILTERPROXY_H
#define TRANSACTIONFILTERPROXY_H

#include <QSortFilterProxyModel>
#include <QString>

// Прокси-модель — второй слой Model-View: фильтрация по тексту и архиву,
// сортировка. Исходная модель при этом не меняется.
class TransactionFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    enum class ArchiveFilter { All, Active, Archived };
    Q_ENUM(ArchiveFilter)

    explicit TransactionFilterProxy(QObject *parent = nullptr);

    void setSearchText(const QString &text);
    QString searchText() const { return m_searchText; }

    void setArchiveFilter(ArchiveFilter filter);
    ArchiveFilter archiveFilter() const { return m_archiveFilter; }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString m_searchText;
    ArchiveFilter m_archiveFilter = ArchiveFilter::All;
};

#endif // TRANSACTIONFILTERPROXY_H
