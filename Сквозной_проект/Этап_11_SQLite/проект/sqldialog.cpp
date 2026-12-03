#include "sqldialog.h"

#include <QDebug>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>
#include <QVariant>

#include <utility>

SqlDialog::SqlDialog(const QString &connectionName, QWidget *parent)
    : QDialog(parent)
    , m_connection(connectionName)
{
    setObjectName(QStringLiteral("sqlDialog"));
    setWindowTitle(QStringLiteral("База данных — QSqlTableModel"));
    resize(980, 560);
    setupUi();

    m_model = new QSqlTableModel(this, QSqlDatabase::database(m_connection));
    m_model->setTable(QStringLiteral("expenses"));
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("Код"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("Категория"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("Сумма"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("Дата"));
    m_model->setHeaderData(4, Qt::Horizontal, QStringLiteral("Примечание"));
    m_model->setHeaderData(5, Qt::Horizontal, QStringLiteral("Архив"));
    m_model->setSort(0, Qt::DescendingOrder);
    m_model->select();

    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(1, 180);
    m_table->setColumnWidth(2, 110);
    m_table->setColumnWidth(3, 160);
    m_table->setColumnWidth(4, 300);

    connect(m_model, &QSqlTableModel::dataChanged, this, [this] { updateStatus(); });
    connect(m_model, &QSqlTableModel::modelReset, this, [this] { updateStatus(); });

    updateStatus();
    qDebug() << "[SQL] диалог открыт, соединение:" << m_connection;
}

void SqlDialog::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 10);
    layout->setSpacing(8);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("sqlSearch"));
    m_search->setPlaceholderText(QStringLiteral("Поиск по категории или примечанию"));
    m_search->setClearButtonEnabled(true);
    layout->addWidget(m_search);

    m_table = new QTableView(this);
    m_table->setObjectName(QStringLiteral("sqlTable"));
    layout->addWidget(m_table, 1);

    auto *grid = new QGridLayout();
    auto *submit = new QPushButton(QStringLiteral("Сохранить правки"), this);
    submit->setObjectName(QStringLiteral("sqlSubmitButton"));
    auto *revert = new QPushButton(QStringLiteral("Отменить правки"), this);
    revert->setObjectName(QStringLiteral("sqlRevertButton"));
    auto *refreshButton = new QPushButton(QStringLiteral("Обновить"), this);
    auto *rollback = new QPushButton(QStringLiteral("Тест отката"), this);
    rollback->setObjectName(QStringLiteral("sqlRollbackButton"));
    auto *schema = new QPushButton(QStringLiteral("Ошибка схемы"), this);
    schema->setObjectName(QStringLiteral("sqlSchemaButton"));
    auto *close = new QPushButton(QStringLiteral("Закрыть"), this);

    grid->addWidget(submit, 0, 0);
    grid->addWidget(revert, 0, 1);
    grid->addWidget(refreshButton, 0, 2);
    grid->addWidget(rollback, 0, 3);
    grid->addWidget(schema, 0, 4);
    grid->addWidget(close, 0, 5);
    layout->addLayout(grid);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("sqlStatus"));
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    connect(m_search, &QLineEdit::textChanged, this, &SqlDialog::applyFilter);
    connect(submit, &QPushButton::clicked, this, &SqlDialog::submitChanges);
    connect(revert, &QPushButton::clicked, this, &SqlDialog::revertChanges);
    connect(refreshButton, &QPushButton::clicked, this, &SqlDialog::refresh);
    connect(rollback, &QPushButton::clicked, this, &SqlDialog::rollbackDemo);
    connect(schema, &QPushButton::clicked, this, &SqlDialog::schemaErrorDemo);
    connect(close, &QPushButton::clicked, this, &SqlDialog::hide);
}

void SqlDialog::setRefreshCallback(std::function<void()> callback)
{
    m_refreshCallback = std::move(callback);
}

void SqlDialog::applyFilter()
{
    if (!m_model)
        return;
    QString safe = m_search->text().trimmed();
    safe.replace(QLatin1Char('\''), QLatin1String("''"));
    if (safe.isEmpty()) {
        m_model->setFilter(QString());
    } else {
        m_model->setFilter(QStringLiteral("category LIKE '%1%' OR note LIKE '%1%'").arg(safe));
    }
    m_model->select();
    qDebug() << "[SQL] фильтр:" << m_model->filter();
    updateStatus();
}

int SqlDialog::rowCountInDatabase() const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM expenses")) && query.next())
        return query.value(0).toInt();
    return -1;
}

void SqlDialog::updateStatus()
{
    if (!m_model || !m_status)
        return;
    m_status->setText(QStringLiteral("Всего в базе: %1 | показано: %2 | несохранённые правки: %3")
                          .arg(rowCountInDatabase())
                          .arg(m_model->rowCount())
                          .arg(m_model->isDirty() ? QStringLiteral("есть")
                                                  : QStringLiteral("нет")));
}

void SqlDialog::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color: #c0392b; font-weight: 600;")
                                  : QString());
}

void SqlDialog::submitChanges()
{
    if (!m_model->isDirty()) {
        setStatus(QStringLiteral("Несохранённых правок нет."));
        return;
    }
    if (!m_model->submitAll()) {
        const QString error = m_model->lastError().text();
        QMessageBox::warning(this, QStringLiteral("SQL"), error);
        m_model->revertAll();
        m_model->select();
        setStatus(QStringLiteral("Правки не сохранены: %1").arg(error), true);
        return;
    }
    qDebug() << "[SQL] submitAll выполнен";
    m_model->select();
    updateStatus();
    setStatus(QStringLiteral("[SUBMIT] правки записаны в базу"));
    if (m_refreshCallback)
        m_refreshCallback();
}

void SqlDialog::revertChanges()
{
    m_model->revertAll();
    m_model->select();
    setStatus(QStringLiteral("[REVERT] правки отменены"));
    qDebug() << "[SQL] revertAll выполнен";
}

void SqlDialog::refresh()
{
    m_model->select();
    updateStatus();
    setStatus(QStringLiteral("[SELECT] данные перечитаны"));
    qDebug() << "[SQL] select";
}

void SqlDialog::rollbackDemo()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    const int before = rowCountInDatabase();

    if (!db.transaction()) {
        setStatus(QStringLiteral("Не удалось начать транзакцию."), true);
        return;
    }
    QSqlQuery query(db);
    const bool first = query.exec(
        QStringLiteral("INSERT INTO expenses (category, amount, date_time, note, archived) "
                       "VALUES ('Откат', 1.0, '2026-01-01T00:00:00', '', 0)"));
    // Вторая строка нарушает NOT NULL: транзакция должна откатиться целиком.
    const bool second = query.exec(
        QStringLiteral("INSERT INTO expenses (category, amount, date_time, note, archived) "
                       "VALUES (NULL, 1.0, '2026-01-01T00:00:00', '', 0)"));
    const QString error = query.lastError().text();
    db.rollback();

    const int after = rowCountInDatabase();
    m_model->select();
    const QString text =
        QStringLiteral("[ROLLBACK] первая вставка: %1, вторая: %2; строк было %3, стало %4 — %5")
            .arg(first ? QStringLiteral("ок") : QStringLiteral("ошибка"),
                 second ? QStringLiteral("ок") : QStringLiteral("отказ"))
            .arg(before).arg(after)
            .arg(before == after ? QStringLiteral("база не изменилась")
                                 : QStringLiteral("данные изменились!"));
    setStatus(text, before != after);
    qDebug().noquote() << text << "|" << error;
}

void SqlDialog::schemaErrorDemo()
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    if (query.exec(QStringLiteral("SELECT * FROM no_such_table"))) {
        setStatus(QStringLiteral("Запрос неожиданно выполнен."));
        return;
    }
    const QSqlError error = query.lastError();
    const QString text = QStringLiteral("[SCHEMA] тип: %1, текст: %2")
                             .arg(int(error.type()))
                             .arg(error.text());
    setStatus(text, true);
    qDebug().noquote() << text;
    QMessageBox::information(this, QStringLiteral("Ошибка схемы"),
                             QStringLiteral("Запрос к отсутствующей таблице отклонён:\n%1")
                                 .arg(error.text()));
}
