# Сквозной проект. Этап 10 — файлы, JSON и каталог данных

## Что было в ЛР10 (кратко)

Лабораторная 10 — про файловую подсистему Qt: `QFile`/`QDir`/`QFileInfo`
для содержимого, каталогов и метаданных, `QFileSystemModel` + `QTreeView` для
дерева, `QTextStream` с явной UTF-8 и `QDataStream` с версией и магическим
числом, JSON через `QJsonDocument`, атомарная запись `QSaveFile`,
`QStandardPaths` для правильного места хранения, `QFileSystemWatcher` для
наблюдения и контекстное меню с копированием/переименованием/удалением.

## Что сделали в сквозном проекте

1. **Хранение переехало в `QStandardPaths::AppDataLocation`.**
   `finance_data.json` рядом с исполняемым файлом больше не используется:
   проект сохраняется в `AppData/Student/FinanceTracker/finance_project.json`.
   Старый файл при первом запуске автоматически мигрирует.
2. **Сериализация вынесена из модели в `ProjectStorage`.** Модель теперь
   отвечает только за строки и сигналы; JSON, текстовый отчёт и бинарная
   резервная копия — отдельный класс. Это позволило добавить форматы, не
   раздувая `TransactionModel`.
3. **Файловый менеджер отчётов.** Кнопка «Файлы отчётов» открывает
   немодальный диалог с `QFileSystemModel` + `QTreeView` по каталогу
   `AppData/.../reports`: метаданные, просмотр текста, контекстное меню
   (копировать/переименовать/удалить/создать папку/свойства) и
   `QFileSystemWatcher`.
4. **Экспорт отчёта TXT и резервной копии BIN** прямо в каталог отчётов,
   с автоматическим именем по дате-времени. Импорт BIN-копии проверяет
   магическое число и версию.
5. **Наблюдение за файлом проекта:** если его изменили извне, главное окно
   пишет `[WATCH]` и восстанавливает наблюдение после атомарной замены.

## Изменения по файлам

| Файл | Что изменилось и почему |
|---|---|
| `проект/projectstorage.h/.cpp` | **Новые файлы.** `ProjectStorage` — статический класс (не `QObject`): `storageDirectory()`, `defaultProjectPath()`, `reportsDirectory()`, `timestampedPath()`. JSON-сериализация перенесена сюда из модели: формат `formatVersion: 2`, чтение принимает и `1` (файл этапа 9), запись атомарная через `QSaveFile`. Текст — читаемый отчёт с итогами по категориям (`QTextStream`, UTF-8). Бинарный формат — `QDataStream` с магическим числом `FT10` и версией, тоже через `QSaveFile`. |
| `проект/transactionmodel.h/.cpp` | **Убраны** `saveToFile()`/`loadFromFile()` и все JSON-инклюды: модель больше не знает про файлы. **Добавлены** `expenses()`, `nextId()` и `replaceAll(expenses, budget, nextId)` — данные отдаются наружу и принимаются готовым списком одним `beginResetModel/endResetModel`. |
| `проект/reportsdialog.h/.cpp` | **Новые файлы.** Немодальный `QDialog` с `QFileSystemModel`/`QTreeView` по каталогу отчётов, панелью метаданных (`QFileInfo`, `QStorageInfo`, `QLocale`), предпросмотром текста, контекстным меню и `QFileSystemWatcher`. Операции `copySelected/renameSelected/deleteSelected/makeDirectory` публичные: их вызывают и меню, и сценарий проверки. У класса нет `Q_OBJECT`: сигналов он не вводит. |
| `проект/mainwindow.h` | Добавлены `ReportsDialog *m_reportsDialog`, `QFileSystemWatcher *m_projectWatcher`, кнопки «Файлы отчётов», «Экспорт TXT», «Резервная копия BIN», «Загрузить BIN…», слоты `showReportsDialog/exportTextReport/backupBinary/loadBinaryBackup/onProjectFileChanged`, метод `setupProjectWatcher()`. |
| `проект/mainwindow.cpp` | `dataFilePath()` теперь возвращает `ProjectStorage::defaultProjectPath()`. `loadData()` читает JSON из AppData; если файла нет, ищет старый `finance_data.json` рядом с бинарником, загружает его и сохраняет в AppData (`[MIGRATE]`). `saveNow()` собирает `ProjectStorage::Snapshot` из модели и пишет JSON, затем переустанавливает наблюдение за файлом. Добавлена вторая строка кнопок файловых операций. `exportTextReport()`/`backupBinary()` пишут файлы в `reports/` с меткой времени, `loadBinaryBackup()` проверяет магию и заменяет данные модели. `onProjectFileChanged()` логирует внешнее изменение. |
| `проект/CMakeLists.txt` | Версия 10.0; добавлены `projectstorage.*` и `reportsdialog.*`. |
| `проект/.gitignore` | Добавлены `finance_project.json`, `*.ftr` (данные приложения и так лежат вне репозитория, но правила полезны при локальных запусках). |

### Почему сериализацию вынесли из модели

До этапа 10 `TransactionModel` умела и строки, и JSON, и файлы. После
добавления двух новых форматов и миграции это превратилось бы в «модель,
которая знает всё». Разделение простое: модель — данные и сигналы,
`ProjectStorage` — пути, форматы и ошибки ввода-вывода. Заодно `replaceAll()`
дал удобную точку для загрузки JSON/BIN без доступа к приватному списку.

### Почему JSON-версия 2, а читается версия 1

Файл этапа 9 имел `"version": 1` (или `formatVersion` отсутствовал) и не
хранил `lastDirectory`. Загрузчик читает `formatVersion` по умолчанию как 1,
поэтому старый файл принимается и мигрирует без ручных действий. Новая
запись идёт с `formatVersion: 2` и `savedAt`; при несовместимой версии
выдаётся понятная ошибка, а не «мусор в данных».

### Файловый менеджер: почему отдельный диалог

Главное окно уже плотное (форма, график, список, таймеры, импорт).
Полноценное дерево файлов внутри него перегрузило бы интерфейс, поэтому
отчёты вынесены в немодальный диалог: его можно открыть рядом и работать с
файлами, не блокируя добавление расходов. Наблюдатель и операции — те же,
что в лабораторной.

## Как это работает

```
ProjectStorage
├── storageDirectory()      QStandardPaths::AppDataLocation
├── defaultProjectPath()    …/finance_project.json
├── reportsDirectory()      …/reports
├── saveJson/loadJson       QSaveFile + QJsonDocument, version 2 / читает 1
├── exportText              QTextStream UTF-8, отчёт по категориям
└── saveBinary/loadBinary   QDataStream + magic FT10 + версия

MainWindow
├── loadData(): AppData → иначе миграция старого finance_data.json
├── saveNow(): Snapshot из модели → QSaveFile → переустановка watcher
├── exportTextReport(): reports/report_ГГГГММДД_ЧЧММСС.txt
├── backupBinary():     reports/backup_….ftr
├── loadBinaryBackup(): проверка магии и замена данных модели
└── ReportsDialog:      QFileSystemModel + метаданные + контекстное меню
```

## Проверка

Сценарий `stage10_shots` приготовил старый JSON этапа 9 рядом с бинарником,
папку отчётов с файлами и прогнал все операции. Итог — **35 проверок,
0 ошибок**:

- старый файл мигрирован: `[MIGRATE] …/finance_data.json -> …/finance_project.json`;
- три операции восстановлены в новом каталоге;
- диалог отчётов показывает файлы и метаданные (имя, путь, размер, права, том);
- экспорт TXT создал `report_….txt` с заголовком и категориями;
- резервная копия начинается с `FT10`;
- импорт чужого файла отклонён по магическому числу, данные не пострадали;
- переименование, создание папки, копирование и удаление выполнены;
- watcher заметил внешнее изменение каталога отчётов и файла проекта;
- после перезапуска загружены те же три операции из AppData.

Фрагмент `скриншоты/scenario.log`:

```
[MIGRATE] …/finance_data.json -> …/AppData/….json
[REPORTS] каталог отчётов: …/reports
[EXPORT] TXT: …/reports/report_<дата>_<время>.txt
[BACKUP] BIN: …/reports/backup_<дата>_<время>.ftr
[BACKUP][ERROR] Это не файл FinanceTracker (не совпало магическое число)
[WATCH] reports: …/reports
[WATCH] файл проекта изменён извне: …/finance_project.json
```

## Файлы

| Файл | Назначение |
|---|---|
| `projectstorage.h/.cpp` | пути, JSON/TXT/BIN, QSaveFile |
| `reportsdialog.h/.cpp` | файловый менеджер отчётов |
| `transactionmodel.*` | без JSON; `replaceAll()` и доступ к данным |
| `mainwindow.*` | миграция, сохранение, экспорт, watcher |
| `скриншоты/` | PNG, лог и описание |

## Сборка и запуск

```bash
cd проект
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/FinanceTracker
```

Локальное окружение: `source /home/master/учёба/.toolchain/env.sh`.

Каталог данных:

- Linux: `~/.local/share/Student/FinanceTracker/`;
- Windows: `%APPDATA%/Student/FinanceTracker/`;
- macOS: `~/Library/Application Support/Student/FinanceTracker/`.

## Как проверить вручную

1. Запустить приложение после этапа 9 — в журнале `[MIGRATE]`, данные
   оказались в каталоге пользователя.
2. «Файлы отчётов» — открывается дерево `reports`; выбрать файл, увидеть
   метаданные; «Просмотр» читает текст.
3. «Экспорт TXT» — в `reports` появляется `report_…txt` с итогами.
4. «Резервная копия BIN» — появляется `backup_…ftr`; «Загрузить BIN…» с этим
   файлом возвращает данные, с чужим файлом — ошибка магии.
5. ПКМ в дереве: копировать/переименовать/удалить/создать папку.
6. Создать файл в `reports` сторонней программой — диалог покажет `[WATCH]`.
7. Изменить `finance_project.json` извне — главное окно покажет `[WATCH]`.
8. Закрыть и снова открыть приложение — данные и отчёты на месте.

## Скриншоты

Восемь PNG и `scenario.log` — в [`скриншоты/`](скриншоты/). Что на каждом
кадре — в [`скриншоты/README.md`](скриншоты/README.md).

## Итог этапа

Данные приложения перестали зависеть от каталога сборки: путь определяется
`QStandardPaths`, запись атомарна, а старый файл мигрирует сам. Файловая
подсистема вынесена в отдельный слой (`ProjectStorage`) и отдельный
интерфейс (`ReportsDialog`), поэтому модель осталась простой, а отчёты и
резервные копии можно делать в трёх форматах и наблюдать за ними.
