#include "mainwindow.h"

#include <QComboBox>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>

#include <algorithm>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    QString error;
    if (!m_db.open(&error)) {
        warn(error);
        return;
    }
    m_pathLabel->setText(QStringLiteral("Файл базы: %1").arg(m_db.path()));

    if (!m_db.ensureSchema(&error)) {
        warn(error);
        return;
    }
    if (!m_db.seedIfEmpty(&error))
        log(QStringLiteral("[SEED] начальное наполнение не выполнено: %1").arg(error));

    m_model = new QSqlTableModel(this, m_db.connection());
    m_model->setTable(QStringLiteral("contacts"));
    // Ручная стратегия: пользователь правит несколько строк, затем
    // нажимает «Сохранить правки» либо «Отменить правки».
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("Код"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("Имя"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("Телефон"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("Почта"));
    m_model->setHeaderData(4, Qt::Horizontal, QStringLiteral("Группа"));
    m_model->setSort(1, Qt::AscendingOrder);
    m_model->select();

    m_view->setModel(m_model);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_view->setSortingEnabled(true);
    // setSortingEnabled(true) сам включает сортировку по индикатору заголовка,
    // поэтому явно фиксируем «Имя, по возрастанию» — иначе стартовый порядок
    // зависит от значения индикатора по умолчанию.
    m_view->sortByColumn(1, Qt::AscendingOrder);
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->setColumnHidden(0, true);   // служебный id не показываем
    // Ширины, чтобы имена, телефоны и почта читались без обрезки.
    m_view->setColumnWidth(1, 230);
    m_view->setColumnWidth(2, 160);
    m_view->setColumnWidth(3, 240);

    // Статус должен обновляться и при правке ячейки через модель, а не
    // только по кнопкам: подписываемся на сигналы модели.
    connect(m_model, &QSqlTableModel::dataChanged, this, &MainWindow::refreshStatus);
    connect(m_model, &QSqlTableModel::rowsInserted, this, &MainWindow::refreshStatus);
    connect(m_model, &QSqlTableModel::rowsRemoved, this, &MainWindow::refreshStatus);
    connect(m_model, &QSqlTableModel::modelReset, this, &MainWindow::refreshStatus);

    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[INIT] телефонная книга готова, строк: %1").arg(m_db.contactCount()));
}

MainWindow::~MainWindow()
{
    // Модель обязана умереть раньше подключения, иначе соединение ещё
    // используется и Qt пишет предупреждение.
    if (m_view)
        m_view->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Телефонная книга — Qt SQL и SQLite"));
    resize(980, 700);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(12, 12, 12, 12);
    m_rootLayout->setSpacing(8);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setObjectName(QStringLiteral("pathLabel"));
    m_pathLabel->setWordWrap(true);
    m_rootLayout->addWidget(m_pathLabel);

    auto *filterRow = new QHBoxLayout();
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("searchEdit"));
    m_search->setPlaceholderText(QStringLiteral("Поиск по имени"));
    m_groupFilter = new QComboBox(this);
    m_groupFilter->setObjectName(QStringLiteral("groupCombo"));
    m_groupFilter->setMinimumWidth(180);
    filterRow->addWidget(m_search, 1);
    filterRow->addWidget(new QLabel(QStringLiteral("Группа:"), this));
    filterRow->addWidget(m_groupFilter);
    m_rootLayout->addLayout(filterRow);

    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("tableView"));
    m_rootLayout->addWidget(m_view, 1);

    auto *grid = new QGridLayout();
    m_addBtn = new QPushButton(QStringLiteral("Добавить контакт…"), this);
    m_addBtn->setObjectName(QStringLiteral("addButton"));
    m_removeBtn = new QPushButton(QStringLiteral("Удалить выделенные"), this);
    m_removeBtn->setObjectName(QStringLiteral("removeButton"));
    m_submitBtn = new QPushButton(QStringLiteral("Сохранить правки"), this);
    m_submitBtn->setObjectName(QStringLiteral("submitButton"));
    m_revertBtn = new QPushButton(QStringLiteral("Отменить правки"), this);
    m_revertBtn->setObjectName(QStringLiteral("revertButton"));
    m_refreshBtn = new QPushButton(QStringLiteral("Обновить"), this);
    m_refreshBtn->setObjectName(QStringLiteral("refreshButton"));
    m_bulkBtn = new QPushButton(QStringLiteral("Пакетная вставка"), this);
    m_bulkBtn->setObjectName(QStringLiteral("bulkButton"));
    m_rollbackBtn = new QPushButton(QStringLiteral("Тест отката"), this);
    m_rollbackBtn->setObjectName(QStringLiteral("rollbackButton"));
    m_errorBtn = new QPushButton(QStringLiteral("Тест ошибки схемы"), this);
    m_errorBtn->setObjectName(QStringLiteral("schemaErrorButton"));
    grid->addWidget(m_addBtn, 0, 0);
    grid->addWidget(m_removeBtn, 0, 1);
    grid->addWidget(m_submitBtn, 0, 2);
    grid->addWidget(m_revertBtn, 0, 3);
    grid->addWidget(m_refreshBtn, 1, 0);
    grid->addWidget(m_bulkBtn, 1, 1);
    grid->addWidget(m_rollbackBtn, 1, 2);
    grid->addWidget(m_errorBtn, 1, 3);
    m_rootLayout->addLayout(grid);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_rootLayout->addWidget(m_status);

    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(170);
    m_rootLayout->addWidget(m_log);

    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::applyFilter);
    connect(m_groupFilter, &QComboBox::currentTextChanged, this, &MainWindow::applyFilter);
    connect(m_addBtn, &QPushButton::clicked, this, &MainWindow::addContact);
    connect(m_removeBtn, &QPushButton::clicked, this, &MainWindow::removeSelected);
    connect(m_submitBtn, &QPushButton::clicked, this, &MainWindow::submitChanges);
    connect(m_revertBtn, &QPushButton::clicked, this, &MainWindow::revertChanges);
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::refresh);
    connect(m_bulkBtn, &QPushButton::clicked, this, &MainWindow::bulkInsertDemo);
    connect(m_rollbackBtn, &QPushButton::clicked, this, &MainWindow::rollbackDemo);
    connect(m_errorBtn, &QPushButton::clicked, this, &MainWindow::missingTableDemo);
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    qDebug().noquote() << line;
}

void MainWindow::warn(const QString &message)
{
    log(QStringLiteral("[ERROR] %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка базы данных"), message);
}

bool MainWindow::modelReady() const
{
    if (m_model)
        return true;
    QMessageBox::warning(nullptr, QStringLiteral("База недоступна"),
                         QStringLiteral("Модель не создана: база не открыта"));
    return false;
}

void MainWindow::refreshGroups()
{
    if (!m_db.connection().isOpen())
        return;
    const QString current = m_groupFilter->currentText();
    const QSignalBlocker blocker(m_groupFilter);   // не запускаем фильтр при переполнении
    m_groupFilter->clear();
    m_groupFilter->addItem(QStringLiteral("Все группы"));
    m_groupFilter->addItems(m_db.groups());
    const int index = m_groupFilter->findText(current);
    m_groupFilter->setCurrentIndex(index >= 0 ? index : 0);
}

void MainWindow::refreshStatus()
{
    const int total = m_db.contactCount();
    const int shown = m_model ? m_model->rowCount() : 0;
    const bool dirty = m_model && m_model->isDirty();
    m_status->setText(QStringLiteral("Всего в базе: %1 | показано: %2 | несохранённые правки: %3")
                          .arg(total)
                          .arg(shown)
                          .arg(dirty ? QStringLiteral("есть") : QStringLiteral("нет")));
}

void MainWindow::applyFilter()
{
    if (!modelReady())
        return;

    QStringList conditions;

    const QString text = m_search->text().trimmed();
    if (!text.isEmpty()) {
        QString safe = text;
        safe.replace(QLatin1Char('\''), QLatin1String("''"));   // экранирование кавычек
        conditions << (QStringLiteral("name LIKE '%") + safe + QStringLiteral("%'"));
    }

    const QString group = m_groupFilter->currentText();
    if (!group.isEmpty() && group != QStringLiteral("Все группы")) {
        QString safe = group;
        safe.replace(QLatin1Char('\''), QLatin1String("''"));
        conditions << (QStringLiteral("grp = '") + safe + QStringLiteral("'"));
    }

    const QString filter = conditions.join(QStringLiteral(" AND "));
    m_model->setFilter(filter);
    m_model->select();
    log(QStringLiteral("[FILTER] %1")
            .arg(filter.isEmpty() ? QStringLiteral("снят") : filter));
    refreshStatus();
}

void MainWindow::addContact()
{
    if (!modelReady())
        return;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("addContactDialog"));
    dialog.setWindowTitle(QStringLiteral("Новый контакт"));
    auto *form = new QFormLayout(&dialog);
    auto *nameEdit = new QLineEdit(&dialog);
    nameEdit->setObjectName(QStringLiteral("contactName"));
    auto *phoneEdit = new QLineEdit(&dialog);
    phoneEdit->setObjectName(QStringLiteral("contactPhone"));
    auto *emailEdit = new QLineEdit(&dialog);
    emailEdit->setObjectName(QStringLiteral("contactEmail"));
    auto *groupEdit = new QLineEdit(&dialog);
    groupEdit->setObjectName(QStringLiteral("contactGroup"));
    groupEdit->setText(QStringLiteral("Общие"));
    form->addRow(QStringLiteral("Имя:"), nameEdit);
    form->addRow(QStringLiteral("Телефон:"), phoneEdit);
    form->addRow(QStringLiteral("Почта:"), emailEdit);
    form->addRow(QStringLiteral("Группа:"), groupEdit);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString name = nameEdit->text().trimmed();
    const QString phone = phoneEdit->text().trimmed();
    if (name.isEmpty() || phone.isEmpty()) {
        warn(QStringLiteral("Имя и телефон обязательны"));
        return;
    }

    // Ручной запрос с параметрами: добавление выполняется не через модель.
    QSqlQuery query(m_db.connection());
    query.prepare(QStringLiteral(
        "INSERT INTO contacts (name, phone, email, grp) VALUES (?, ?, ?, ?)"));
    query.bindValue(0, name);
    query.bindValue(1, phone);
    query.bindValue(2, emailEdit->text().trimmed());
    query.bindValue(3, groupEdit->text().trimmed());

    if (!query.exec()) {
        const QSqlError error = query.lastError();
        if (error.text().contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive))
            warn(QStringLiteral("Такой телефон уже есть в книге: %1").arg(phone));
        else
            warn(QStringLiteral("Добавление не удалось: %1").arg(error.text()));
        return;
    }

    log(QStringLiteral("[INSERT] добавлен контакт %1, код %2")
            .arg(name, query.lastInsertId().toString()));

    if (m_model->isDirty())
        m_model->submitAll();   // не теряем правки перед перечитыванием
    m_model->select();
    refreshGroups();
    refreshStatus();
}

void MainWindow::removeSelected()
{
    if (!modelReady())
        return;

    const QModelIndexList rows = m_view->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        warn(QStringLiteral("Выделите хотя бы одну строку"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить выделенные строки: %1?")
                                  .arg(rows.size()))
        != QMessageBox::Yes)
        return;

    QList<int> numbers;
    for (const QModelIndex &index : rows)
        numbers << index.row();
    std::sort(numbers.begin(), numbers.end(), std::greater<int>());   // с конца

    for (int row : numbers)
        m_model->removeRows(row, 1);

    if (!m_model->submitAll()) {
        warn(QStringLiteral("Удаление не выполнено: %1")
                 .arg(m_model->lastError().text()));
        m_model->revertAll();
        m_model->select();
        return;
    }
    log(QStringLiteral("[DELETE] удалено строк: %1").arg(numbers.size()));
    refreshGroups();
    refreshStatus();
}

void MainWindow::submitChanges()
{
    if (!modelReady())
        return;
    if (!m_model->isDirty()) {
        log(QStringLiteral("[SUBMIT] несохранённых правок нет"));
        return;
    }
    if (!m_model->submitAll()) {
        warn(QStringLiteral("Правки не сохранены: %1").arg(m_model->lastError().text()));
        m_model->revertAll();
        m_model->select();
        return;
    }
    log(QStringLiteral("[SUBMIT] правки записаны в базу"));
    refreshGroups();
    refreshStatus();
}

void MainWindow::revertChanges()
{
    if (!modelReady())
        return;
    m_model->revertAll();
    m_model->select();
    log(QStringLiteral("[REVERT] правки отменены"));
    refreshStatus();
}

void MainWindow::refresh()
{
    if (!modelReady())
        return;
    m_model->select();
    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[SELECT] данные перечитаны"));
}

void MainWindow::bulkInsertDemo()
{
    if (!modelReady())
        return;

    const int before = m_db.contactCount();
    const QString suffix = QString::number(QDateTime::currentMSecsSinceEpoch());

    const QList<Contact> batch = {
        {QStringLiteral("Пакетов Первый"), QStringLiteral("+7910") + suffix.right(7),
         QStringLiteral("one@example.com"), QStringLiteral("Пакет")},
        {QStringLiteral("Пакетов Второй"), QStringLiteral("+7911") + suffix.right(7),
         QStringLiteral("two@example.com"), QStringLiteral("Пакет")},
        {QStringLiteral("Пакетов Третий"), QStringLiteral("+7912") + suffix.right(7),
         QStringLiteral("three@example.com"), QStringLiteral("Пакет")}
    };

    QString error;
    if (!m_db.bulkInsert(batch, &error)) {
        warn(error);
        return;
    }
    const int after = m_db.contactCount();
    m_model->select();
    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[TRANSACTION] пакет зафиксирован: было %1, стало %2")
            .arg(before).arg(after));
}

void MainWindow::rollbackDemo()
{
    if (!modelReady())
        return;

    const QString existing = m_db.firstPhone();
    if (existing.isEmpty()) {
        warn(QStringLiteral("В базе нет контактов для демонстрации"));
        return;
    }

    const int before = m_db.contactCount();
    const QString suffix = QString::number(QDateTime::currentMSecsSinceEpoch());

    // Третья запись намеренно повторяет существующий телефон: сработает UNIQUE.
    const QList<Contact> batch = {
        {QStringLiteral("Откатов Первый"), QStringLiteral("+7920") + suffix.right(7),
         QStringLiteral("r1@example.com"), QStringLiteral("Откат")},
        {QStringLiteral("Откатов Второй"), QStringLiteral("+7921") + suffix.right(7),
         QStringLiteral("r2@example.com"), QStringLiteral("Откат")},
        {QStringLiteral("Дубликат"), existing,
         QStringLiteral("dup@example.com"), QStringLiteral("Откат")}
    };

    QString error;
    const bool ok = m_db.bulkInsert(batch, &error);
    const int after = m_db.contactCount();
    m_model->select();
    refreshStatus();

    if (ok) {
        log(QStringLiteral("[ROLLBACK] неожиданно зафиксировано: было %1, стало %2")
                .arg(before).arg(after));
        return;
    }
    log(QStringLiteral("[ROLLBACK] отказ: %1").arg(error));
    log(QStringLiteral("[ROLLBACK] строк было %1, стало %2 — база не изменилась")
            .arg(before).arg(after));
}

void MainWindow::missingTableDemo()
{
    QSqlQuery query(m_db.connection());
    if (query.exec(QStringLiteral("SELECT * FROM no_such_table"))) {
        log(QStringLiteral("[SCHEMA] запрос неожиданно выполнен"));
        return;
    }
    const QSqlError error = query.lastError();
    log(QStringLiteral("[SCHEMA] тип ошибки: %1").arg(int(error.type())));
    log(QStringLiteral("[SCHEMA] текст: %1").arg(error.text()));
    QMessageBox::information(this, QStringLiteral("Ошибка схемы"),
                             QStringLiteral("Запрос к отсутствующей таблице отклонён:\n%1")
                                 .arg(error.text()));
}
