# Сквозной проект. Этап 11 — SQLite и QSqlTableModel

## Что было в ЛР11 (кратко)

Лабораторная 11 — про модуль Qt SQL: подключение к SQLite через
`QSqlDatabase`, схема и CRUD через `QSqlQuery` с параметрами, отображение и
правка таблицы через `QSqlTableModel` + `QTableView`, фильтрация
`setFilter()`, транзакции `transaction/commit/rollback`, `QSqlError` и
правильное время жизни соединения относительно моделей.

## Что сделали в сквозном проекте

1. **Основным хранилищем стала SQLite.** Финансовые операции лежат в
   `AppData/Student/FinanceTracker/finance.db`, в таблице `expenses`, бюджет —
   в таблице `settings`.
2. **JSON этапа 10 мигрирует в базу.** При первом запуске, если таблица
   пуста, `finance_project.json` читается и одной транзакцией заливается в
   SQLite (`[MIGRATE] JSON -> SQLite`).
3. **Модель списка стала write-through.** `TransactionModel` по-прежнему
   держит кэш строк для карточек и графика, но каждая вставка, правка,
   удаление, очистка и смена бюджета сразу пишутся в базу. Если запись в
   базу не удалась, модель не показывает «фантомную» строку.
4. **Добавлен SQL-диалог на `QSqlTableModel`.** Кнопка «База данных (SQL)»
   открывает немодальную таблицу `expenses` с правкой ячеек
   (`OnManualSubmit`), поиском, `submitAll()/revertAll()`, демонстрацией
   отката и ошибки схемы. После сохранения правок модель списка
   перечитывается.
5. **JSON остался как резервная копия.** `Ctrl+S`/таймер/выход пишут
   `finance_project.json` в каталог данных, но источник истины — база.
   Экспорт TXT/BIN из этапа 10 продолжает работать.

## Изменения по файлам

| Файл | Что изменилось и почему |
|---|---|
| `проект/database.h/.cpp` | **Новые файлы.** Слой доступа к SQLite: именованное соединение `financetracker`, `open()`, `ensureSchema()` (`expenses` + `settings` + индекс), `loadAll()`, `addExpense()`, `updateExpense()`, `removeExpenses()` (транзакция), `clearExpenses()`, `bulkInsert()` (одна транзакция на пакет), `replaceAll()` (транзакция + бюджет), `saveBudget()`, `expenseCount()`. Ошибки — через `QSqlError::text()`, драйвер проверяется до открытия. |
| `проект/transactionmodel.h/.cpp` | **Переписано хранение.** Добавлены `setDatabase(Database*)`, `loadFromDatabase()`, поле `m_db`. `addExpense/addExpenses/setData/removeRows/clear/setBudget/replaceAll` сначала пишут в базу, затем меняют кэш и шлют сигналы. `replaceAll()` теперь транзакционно заменяет содержимое базы (загрузка BIN-копии). Кэш нужен, чтобы `QListView` и график не ходили в SQL на каждую роль. |
| `проект/sqldialog.h/.cpp` | **Новые файлы.** Немодальный `QDialog` с `QSqlTableModel` на той же базе: `OnManualSubmit`, заголовки, скрывать не стали (в SQL-таблице полезно видеть `id`), поиск по категории/примечанию через `setFilter()`, `submitAll()/revertAll()`, «Тест отката» (вставка валидной строки + нарушение `NOT NULL` и `rollback()`), «Ошибка схемы» (`SELECT` из несуществующей таблицы → тип и текст `QSqlError`). Callback `std::function` сообщает главному окну, что данные изменились. |
| `проект/mainwindow.h` | Появились `Database m_db`, `SqlDialog *m_sqlDialog`, кнопка `m_sqlButton`, слот `showSqlDialog()`. Заголовок подключает `database.h`, потому что `Database` — поле-значение. |
| `проект/mainwindow.cpp` | `loadData()` открывает базу, создаёт схему, ставит её модели, при пустой таблице переносит JSON и вызывает `loadFromDatabase()`; статус показывает путь к `finance.db`. `saveNow()` теперь пишет **JSON-резервную копию** (не основное хранилище) и переустанавливает наблюдение. Добавлена кнопка «База данных (SQL)», диалог создаётся лениво и получает callback перечитывания модели. В деструкторе SQL-диалог и модель удаляются **до** `Database`, иначе Qt предупредит, что соединение ещё используется. Тексты таймера/статуса уточнены: «резервная копия JSON». |
| `проект/CMakeLists.txt` | Версия 11.0; добавлен компонент `Qt6::Sql`, файлы `database.*` и `sqldialog.*`. |

### Почему модель не стала `QSqlTableModel`

Список расходов — это карточки с кастомными ролями (`CategoryRole`,
`AmountRole`, `DateTimeRole`, …), делегатом и прокси-сортировкой. Замена
`QAbstractListModel` на `QSqlTableModel` потребовала бы переписать делегат и
прокси под колонки. Поэтому сделан компромисс: **кэш + write-through** для
списка и **чистый `QSqlTableModel`** в отдельном диалоге. Это даёт и
привычный интерфейс, и полноценную работу с SQL, и `OnManualSubmit` там, где
он уместен.

### Почему запись идёт в базу первой

Если сначала добавить строку в кэш, а `INSERT` упадёт (нет прав, диск, ошибка
схемы), пользователь увидит расход, которого нет в базе. Поэтому порядок
обратный: `Database::addExpense()` → при успехе `beginInsertRows()` и
`append`. Так же с правкой и удалением.

### Транзакции

- `bulkInsert()` — импорт CSV на 40 000 строк: одна транзакция, откат всего
  пакета при ошибке.
- `removeExpenses()` — удаление нескольких строк одной транзакцией.
- `replaceAll()` — загрузка BIN-копии: `DELETE` + вставка в одной транзакции.
- «Тест отката» в SQL-диалоге: валидная вставка + нарушение `NOT NULL`,
  затем `rollback()`; количество строк до и после совпадает.

### Время жизни соединения

`QSqlTableModel` держит ссылку на соединение. Если `Database` умрёт раньше,
Qt напишет «connection is still in use». Поэтому в деструкторе
`MainWindow` сначала удаляются `m_sqlDialog` и `m_model`, и только потом
разрушается поле `m_db`. В `Database::~Database()` соединение закрывается во
вложенной области видимости и удаляется по имени.

## Как это работает

```
GUI-поток
MainWindow
├── Database m_db ── QSqlDatabase("financetracker") ── finance.db
│      ├── expenses(id, category, amount, date_time, note, archived)
│      └── settings(key, value)  — бюджет
├── TransactionModel (кэш строк)  ──write-through──► Database
│      └── QListView / прокси / делегат / график
└── SqlDialog
       └── QSqlTableModel(expenses) + QTableView
              submitAll() → callback → TransactionModel::loadFromDatabase()
```

## Проверка

Сценарий `stage11_shots` подготовил JSON этапа 10, запустил приложение и
прошёл SQL-сценарии. Итог — **30 проверок, 0 ошибок**:

- JSON мигрирован: `[MIGRATE] JSON -> SQLite: … (3 операций)`;
- `finance.db` создан в AppData, в модели три операции;
- SQL-диалог показывает три строки;
- правка ячейки: `isDirty() == true`, статус «несохранённые правки: есть»;
- `submitAll()` записал значение в SQLite, статус `[SUBMIT]`;
- фильтр «Жильё» оставил одну строку;
- «Тест отката»: строк было 3, стало 3, `NOT NULL constraint failed`;
- «Ошибка схемы»: тип `2`, текст `no such table: no_such_table`;
- после перезапуска правка «Жильё (обновлено)» видна в списке и графике.

Фрагмент `скриншоты/scenario.log`:

```
[DB] база открыта: …/finance.db
[MIGRATE] JSON -> SQLite: …/finance_project.json (3 операций)
[SQL] диалог открыт, соединение: "financetracker"
[SQL] submitAll выполнен
[SQL] фильтр: "category LIKE 'Жильё%' OR note LIKE 'Жильё%'"
[ROLLBACK] первая вставка: ок, вторая: отказ; строк было 3, стало 3 — база не изменилась
[SCHEMA] тип: 2, текст: no such table: no_such_table
[LOAD] SQLite: 3 операций, файл …/finance.db
```

## Файлы

| Файл | Назначение |
|---|---|
| `database.h/.cpp` | слой SQLite: схема, CRUD, транзакции, бюджет |
| `sqldialog.h/.cpp` | `QSqlTableModel` + `QTableView`, фильтр, submit/revert, откат |
| `transactionmodel.*` | кэш + write-through в базу |
| `mainwindow.*` | миграция JSON→SQLite, SQL-кнопка, резервная копия JSON |
| `projectstorage.*` | JSON/TXT/BIN как раньше (резервные копии) |
| `скриншоты/` | PNG, лог и описание |

## Сборка и запуск

```bash
cd проект
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/FinanceTracker
```

Локальное окружение: `source /home/master/учёба/.toolchain/env.sh`.
Нужен драйвер `QSQLITE` (входит в поставку Qt). Файл базы создаётся сам:

- Linux: `~/.local/share/Student/FinanceTracker/finance.db`;
- Windows: `%APPDATA%/Student/FinanceTracker/finance.db`;
- macOS: `~/Library/Application Support/Student/FinanceTracker/finance.db`.

## Как проверить вручную

1. Запустить после этапа 10 — в журнале `[MIGRATE] JSON -> SQLite`, данные
   в базе, статус показывает путь к `finance.db`.
2. «База данных (SQL)» — таблица `expenses`; изменить категорию двойным
   кликом; статус покажет несохранённые правки.
3. «Сохранить правки» — значение попадает в базу, основной список
   обновляется; «Отменить правки» возвращает прежнее.
4. Ввести «Жильё» в поиск — остаются только подходящие строки.
5. «Тест отката» — сообщение «строк было N, стало N», база не изменилась.
6. «Ошибка схемы» — диалог с типом и текстом `QSqlError`.
7. Перезапустить приложение — данные и правки на месте.
8. Добавить расход в основном окне, открыть SQL-диалог — строка уже в базе.

## Скриншоты

Восемь PNG и `scenario.log` — в [`скриншоты/`](скриншоты/). Что на каждом
кадре — в [`скриншоты/README.md`](скриншоты/README.md).

## Итог этапа

Основным хранилищем стала SQLite: схема создаётся идемпотентно, данные
мигрируют из JSON, а каждая правка пишется транзакционно. Кэш модели
сохраняет карточный интерфейс, а `QSqlTableModel` в отдельном диалоге даёт
прямую работу с таблицей, ручную стратегию правок и наглядную демонстрацию
транзакций и ошибок. JSON/BIN остались как резервные копии — данные больше
не зависят от одного формата.
