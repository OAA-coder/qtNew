# Сквозной проект. Этап 2 — GUI и дерево объектов

## Что делали

К консольному ядру добавили графический интерфейс и применили механизмы ЛР2:

- `MainWindow` — корень визуального дерева; он владеет `FinanceManager`,
  вкладками, панелями, формой и кнопками;
- каждый расход — карточка `TransactionWidget`, ребёнок панели; её `QLabel`
  и `QToolButton` — дети карточки;
- перемещение в архив сделано через `setParent()`: виджет меняет владельца,
  но остаётся тем же объектом;
- удаление карточек — `deleteLater()` из обработчика сигнала;
- `QPointer` в `QHash` защищает от висячих указателей;
- кнопка «Дерево объектов» открывает `QTreeWidget` с рекурсивным обходом
  `QObject::children()` и дополнительно печатает `dumpObjectTree()`.

## Дерево объектов

```
MainWindow
├── FinanceManager
├── QTabWidget
│   ├── ExpensePanel (текущие)
│   │   └── QWidget-контейнер
│   │       └── TransactionWidget «Продукты»
│   │           ├── QLabel (категория)
│   │           ├── QLabel (примечание)
│   │           ├── QLabel (сумма)
│   │           ├── QLabel (дата)
│   │           ├── QToolButton «→»
│   │           └── QToolButton «×»
│   └── ExpensePanel (архив) ...
├── QLineEdit, QDoubleSpinBox, QPushButton ...
└── QLabel (статус)
```

`ObjectTreeDialog` показывает это дерево в колонках «Объект / Класс / Детей».
На скриншоте `03b` видно, что у `TransactionWidget` семь детей — ровно те,
что созданы в конструкторе карточки.

## Ключевые решения

### Владение вместо delete

```cpp
auto *card = new TransactionWidget(*expense);
panel->addCard(card);   // setParent + layout->insertWidget
```

Панель становится владельцем карточки; при удалении панели или окна Qt
удалит карточку и всех её детей. В коде нет `delete card`.

### setParent при перемещении в архив

```cpp
source->removeCard(card);            // убрать из старого layout
card->setParent(target->container()); // сменить владельца
target->addCard(card);               // вставить в новый layout
```

В логе: `[MOVE] setParent: card id= 3 из "currentPanelContainer" в
"archivePanelContainer"`. Виджет остаётся тем же, меняется только родитель.

### deleteLater и QPointer

Удаление инициируется из `clicked` кнопки «×». Удалять отправителя сигнала
через `delete` в этот момент опасно, поэтому используется `deleteLater()`:
объект удалится, когда управление вернётся в цикл событий. `QPointer` в
`m_cards` автоматически становится `nullptr` после удаления.

## Что получилось

- бюджет и добавление расходов;
- вкладки «Текущие»/«Архив»;
- карточки с категорией, суммой, датой и примечанием;
- перемещение в архив и обратно, удаление, очистка;
- каскадное удаление карточек при закрытии окна;
- наглядное дерево QObject и логи `[CREATE]`, `[DESTROY]`, `[MOVE]`, `[TREE]`.

## Файлы

| Файл | Назначение |
|---|---|
| `main.cpp` | `QApplication`, UTF-8 для Windows, Fusion |
| `mainwindow.h/.cpp` | окно, вкладки, карточки, диалог дерева |
| `financemanager.h/.cpp` | ядро бюджета и расходов |
| `transactionwidget.h/.cpp` | карточка расхода |
| `expensepanel.h/.cpp` | прокручиваемая панель-владелец карточек |
| `objecttreedialog.h/.cpp` | диалог с деревом QObject |
| `expense.h`, `format.h` | данные операции и форматирование |
| `скриншоты/` | PNG, лог и описание |

## Сборка и запуск

```bash
cd проект
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/FinanceTracker
```

Локальное окружение: `source /home/master/учёба/.toolchain/env.sh`.

## Как проверить

1. Добавить три-четыре расхода — появляются карточки.
2. Нажать «→» у карточки — она переезжает на вкладку «Архив»; там есть «←».
3. Открыть «Дерево объектов» — видно `MainWindow → ExpensePanel →
   TransactionWidget → QLabel/QToolButton`.
4. Нажать «Очистить всё» — в консоли каскад `[DESTROY]`, карточки исчезают.
5. Закрыть окно — `[DESTROY] MainWindow`, затем удаление оставшихся детей.

## Скриншоты

Пять PNG и `scenario.log` — в [`скриншоты/`](скриншоты/), подробное описание —
в [`скриншоты/README.md`](скриншоты/README.md).

## Итог этапа

Дерево QObject — это одновременно владение памятью и визуальная иерархия.
Правильный родитель даёт автоматическое удаление, безопасное перемещение
виджетов и предсказуемый жизненный цикл. `deleteLater()` и `QPointer`
закрывают оставшиеся опасные места.
