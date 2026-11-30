# Сквозной проект. Этап 1 — консольное ядро FinanceTracker

## Что делали

Начали сквозной проект «Учёт домашних финансов» с консольного ядра на
`QObject`. Задача этапа — перенести механизмы ЛР1 в основу приложения,
которое затем обрастёт GUI.

- `FinanceManager` наследует `QObject` и использует `Q_OBJECT`;
- бюджет и список расходов хранятся в ядре, а не в `main.cpp`;
- объявлены собственные сигналы и слоты;
- свойства `budget`, `spent`, `expenseCount` оформлены через `Q_PROPERTY`;
- команды `budget` и `reset` вызывают слоты по строке через
  `QMetaObject::invokeMethod()`;
- интерфейс консольный: `QCoreApplication` + `QTextStream`, без GUI.

## Архитектура

```
main.cpp (QCoreApplication, stdin/stdout)
        │  разбор команд
        ▼
FinanceManager : QObject
  ├── Q_PROPERTY budget / spent / expenseCount
  ├── slots: setBudget, addExpense, removeExpense,
  │          setArchived, reset, requestReport
  └── signals: budgetChanged, spentChanged, expensesChanged,
               expenseAdded, expenseRemoved, expenseArchived,
               expensesCleared, errorOccurred, reportReady
```

`FinanceManager` ничего не знает про консоль: он сообщает об изменениях
сигналами, а `main.cpp` подписывается на них и печатает. Именно это позволит
на следующем этапе подключить к ядру графический интерфейс.

## Что демонстрирует этап

### Сигналы и слоты

- `addExpense()` после добавления испускает `expenseAdded` и `spentChanged`;
- `setBudget()` — `budgetChanged`;
- `removeExpense()`/`setArchived()` — соответствующие сигналы;
- `requestReport()` — `reportReady(QString)`.

В консоли видно `[СИГНАЛ] budgetChanged`, `[СИГНАЛ] expenseAdded` — значит,
соединения работают, а не просто вызываются функции.

### Q_PROPERTY и MOC

```cpp
Q_PROPERTY(double budget READ budget WRITE setBudget NOTIFY budgetChanged)
Q_PROPERTY(double spent READ spent NOTIFY spentChanged)
Q_PROPERTY(int expenseCount READ count NOTIFY expensesChanged)
```

Команда `meta` печатает свойства, сигналы и слоты, зарегистрированные MOC.
Это доказательство, что класс действительно прошёл через `moc`, а не просто
унаследовал `QObject`.

### invokeMethod

Команды `budget` и `reset` вызывают слоты по имени:

```cpp
QMetaObject::invokeMethod(&manager, "setBudget", Q_ARG(double, value));
```

Так работает рефлексия Qt: имя метода — строка, аргументы — `Q_ARG`.

## Команды

| Команда | Действие |
|---|---|
| `budget <сумма>` | задать бюджет (через `invokeMethod`) |
| `add <категория> <сумма> [примечание]` | добавить расход |
| `remove <id>` | удалить расход |
| `archive <id> <0\|1>` | в архив / из архива |
| `list` | список операций |
| `report` | финансовый отчёт |
| `meta` | свойства, сигналы и слоты класса |
| `reset` | сброс бюджета и расходов (через `invokeMethod`) |
| `help`, `quit` | справка, выход |

Ошибки (пустая категория, сумма ≤ 0, неизвестная команда) приходят через
сигнал `errorOccurred` и печатаются как `[ОШИБКА]`.

## Файлы

| Файл | Назначение |
|---|---|
| `main.cpp` | `QCoreApplication`, разбор команд, подписка на сигналы |
| `financemanager.h/.cpp` | бюджет, расходы, сигналы/слоты |
| `expense.h` | структура одной операции |
| `format.h` | форматирование денег и даты |
| `CMakeLists.txt` | Qt6 Core, C++17, AUTOMOC |
| `скриншоты/` | консольный снимок, лог и описание |

## Сборка и запуск

```bash
cd проект
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/FinanceTracker
```

Неинтерактивный пример:

```bash
printf 'budget 12000\nadd Еда 1250 обед\nreport\nmeta\nquit\n' | ./build/FinanceTracker
```

Локальное окружение:

```bash
source /home/master/учёба/.toolchain/env.sh
```

## Как проверить

1. `meta` — в выводе есть `Класс: FinanceManager`, свойства и сигналы/слоты.
2. `budget 12000` — печатается `[СИГНАЛ] budgetChanged → 12 000,00 ₽`.
3. `add Еда 1250 обед` — `expenseAdded`, остаток уменьшился.
4. `list`/`report` — видны операция и отчёт.
5. `remove 1`, `archive 2 1` — удаление и архив.
6. `reset` — бюджет снова 10 000, список пуст.
7. `quit` — итоговый остаток.

## Скриншоты

В [`скриншоты/`](скриншоты/) — снимок консольного вывода и полный лог сессии.
Подробное описание — в [`скриншоты/README.md`](скриншоты/README.md).

## Итог этапа

Получилось самостоятельное ядро на `QObject`, которое умеет хранить бюджет и
расходы, валидировать данные и сообщать об изменениях сигналами. На следующем
этапе к нему добавляется GUI, но сам `FinanceManager` остаётся почти без
изменений — в этом и смысл разделения логики и интерфейса.
