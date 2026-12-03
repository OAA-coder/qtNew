#include "mainwindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStorageInfo>
#include <QStringConverter>
#include <QTextStream>
#include <QTreeView>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    // Наблюдение за файлом проекта и за текущим каталогом.
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged,
            this, &MainWindow::onDirectoryChanged);
    connect(m_watcher, &QFileSystemWatcher::fileChanged,
            this, &MainWindow::onProjectFileChanged);

    const QString jsonPath = ProjectData::defaultJsonPath();
    if (QFile::exists(jsonPath))
        m_watcher->addPath(jsonPath);

    // Восстановление проекта при запуске.
    if (QFile::exists(jsonPath)) {
        QString error;
        if (m_project.loadJson(jsonPath, &error)) {
            refreshProjectList();
            log(QStringLiteral("[PROJECT] восстановлен проект: %1").arg(jsonPath));
            if (!m_project.lastDirectory.isEmpty()
                && QDir(m_project.lastDirectory).exists()) {
                m_model->setRootPath(m_project.lastDirectory);
                m_tree->setRootIndex(m_model->index(m_project.lastDirectory));
            }
        } else {
            log(QStringLiteral("[PROJECT] восстановление не удалось: %1").arg(error));
        }
    } else {
        log(QStringLiteral("[PROJECT] автосохранение не найдено, проект пуст"));
    }

    refreshMeta();
    log(QStringLiteral("[INIT] каталог данных: %1").arg(ProjectData::storageDirectory()));
}

MainWindow::~MainWindow()
{
    qDebug().noquote() << QStringLiteral("[DESTROY] MainWindow");
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Файловый менеджер и проект в JSON"));
    resize(1080, 720);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(12, 12, 12, 12);
    m_rootLayout->setSpacing(8);

    auto *topRow = new QHBoxLayout();
    m_rootBtn = new QPushButton(QStringLiteral("Корень…"), this);
    m_rootBtn->setObjectName(QStringLiteral("rootButton"));
    m_mkdirBtn = new QPushButton(QStringLiteral("Создать папку…"), this);
    m_mkdirBtn->setObjectName(QStringLiteral("mkdirButton"));
    m_previewBtn = new QPushButton(QStringLiteral("Просмотр текста"), this);
    m_previewBtn->setObjectName(QStringLiteral("previewButton"));
    topRow->addWidget(m_rootBtn);
    topRow->addWidget(m_mkdirBtn);
    topRow->addWidget(m_previewBtn);
    topRow->addStretch();
    m_rootLayout->addLayout(topRow);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setObjectName(QStringLiteral("pathLabel"));
    m_pathLabel->setWordWrap(true);
    m_rootLayout->addWidget(m_pathLabel);

    m_splitter = new QSplitter(Qt::Horizontal, this);

    // ---- Дерево каталогов -------------------------------------------
    m_model = new QFileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_model->setReadOnly(false);
    const QString root = QDir::homePath();
    m_model->setRootPath(root);

    m_tree = new QTreeView(this);
    m_tree->setObjectName(QStringLiteral("treeView"));
    m_tree->setModel(m_model);
    m_tree->setRootIndex(m_model->index(root));
    m_tree->hideColumn(1);          // размер
    m_tree->hideColumn(2);          // тип
    m_tree->hideColumn(3);          // дата
    m_tree->header()->setStretchLastSection(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_splitter->addWidget(m_tree);

    // ---- Правая панель: метаданные и проект --------------------------
    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(6);

    rightLayout->addWidget(new QLabel(QStringLiteral("Метаданные / просмотр текста"), right));
    m_meta = new QPlainTextEdit(right);
    m_meta->setObjectName(QStringLiteral("metaView"));
    m_meta->setReadOnly(true);
    rightLayout->addWidget(m_meta, 1);

    rightLayout->addWidget(new QLabel(QStringLiteral("Элементы проекта"), right));
    m_projectList = new QListWidget(right);
    m_projectList->setObjectName(QStringLiteral("projectList"));
    m_projectList->setWordWrap(true);   // длинные заголовки не обрезаются
    rightLayout->addWidget(m_projectList, 1);

    auto *grid = new QGridLayout();
    auto *addBtn = new QPushButton(QStringLiteral("Добавить элемент"), right);
    addBtn->setObjectName(QStringLiteral("addItemButton"));
    auto *delBtn = new QPushButton(QStringLiteral("Удалить элемент"), right);
    delBtn->setObjectName(QStringLiteral("removeItemButton"));
    auto *saveBtn = new QPushButton(QStringLiteral("Сохранить JSON…"), right);
    saveBtn->setObjectName(QStringLiteral("saveJsonButton"));
    auto *loadBtn = new QPushButton(QStringLiteral("Загрузить JSON…"), right);
    loadBtn->setObjectName(QStringLiteral("loadJsonButton"));
    auto *expTxtBtn = new QPushButton(QStringLiteral("Экспорт TXT…"), right);
    expTxtBtn->setObjectName(QStringLiteral("exportTextButton"));
    auto *impTxtBtn = new QPushButton(QStringLiteral("Импорт TXT…"), right);
    impTxtBtn->setObjectName(QStringLiteral("importTextButton"));
    auto *expBinBtn = new QPushButton(QStringLiteral("Экспорт BIN…"), right);
    expBinBtn->setObjectName(QStringLiteral("exportBinaryButton"));
    auto *impBinBtn = new QPushButton(QStringLiteral("Импорт BIN…"), right);
    impBinBtn->setObjectName(QStringLiteral("importBinaryButton"));
    grid->addWidget(addBtn, 0, 0);
    grid->addWidget(delBtn, 0, 1);
    grid->addWidget(saveBtn, 1, 0);
    grid->addWidget(loadBtn, 1, 1);
    grid->addWidget(expTxtBtn, 2, 0);
    grid->addWidget(impTxtBtn, 2, 1);
    grid->addWidget(expBinBtn, 3, 0);
    grid->addWidget(impBinBtn, 3, 1);
    rightLayout->addLayout(grid);

    right->setMinimumWidth(360);
    m_splitter->addWidget(right);
    m_splitter->setStretchFactor(0, 2);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({680, 380});
    m_rootLayout->addWidget(m_splitter, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_rootLayout->addWidget(m_status);

    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(160);
    m_rootLayout->addWidget(m_log);

    connect(m_tree, &QTreeView::customContextMenuRequested,
            this, &MainWindow::showContextMenu);
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &, const QModelIndex &) { refreshMeta(); });

    connect(m_rootBtn, &QPushButton::clicked, this, &MainWindow::chooseRoot);
    connect(m_mkdirBtn, &QPushButton::clicked, this, &MainWindow::makeDirectory);
    connect(m_previewBtn, &QPushButton::clicked, this, &MainWindow::previewText);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addItem);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::removeItem);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveProject);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::loadProject);
    connect(expTxtBtn, &QPushButton::clicked, this, &MainWindow::exportTextFile);
    connect(impTxtBtn, &QPushButton::clicked, this, &MainWindow::importTextFile);
    connect(expBinBtn, &QPushButton::clicked, this, &MainWindow::exportBinaryFile);
    connect(impBinBtn, &QPushButton::clicked, this, &MainWindow::importBinaryFile);
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    if (m_status)
        m_status->setText(line);
    qDebug().noquote() << line;
}

void MainWindow::warn(const QString &message)
{
    log(QStringLiteral("[ERROR] %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка файловой операции"), message);
}

QString MainWindow::currentPath() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid())
        return m_model->rootPath();
    return m_model->filePath(index);
}

QString MainWindow::currentDirectory() const
{
    // Для восстановления проекта нужен именно каталог: выбранный объект
    // может быть файлом (а может и уже не существовать).
    const QFileInfo info(currentPath());
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

void MainWindow::watchDirectory(const QString &path)
{
    if (path == m_watchedDir)
        return;
    if (!m_watchedDir.isEmpty())
        m_watcher->removePath(m_watchedDir);
    m_watchedDir.clear();
    if (!path.isEmpty() && QDir(path).exists() && m_watcher->addPath(path)) {
        m_watchedDir = path;
        qDebug().noquote() << QStringLiteral("[WATCH] наблюдение за каталогом: %1").arg(path);
    }
}

void MainWindow::refreshMeta()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;

    const QFileInfo info(path);
    QString text;
    text += QStringLiteral("Имя: %1\n").arg(info.fileName().isEmpty()
                                                   ? info.absoluteFilePath()
                                                   : info.fileName());
    text += QStringLiteral("Путь: %1\n").arg(info.absoluteFilePath());
    text += QStringLiteral("Тип: %1\n")
                .arg(info.isDir() ? QStringLiteral("каталог")
                                  : info.isSymLink() ? QStringLiteral("ссылка")
                                                     : QStringLiteral("файл"));
    text += QStringLiteral("Размер: %1\n").arg(QLocale().formattedDataSize(info.size()));
    text += QStringLiteral("Изменён: %1\n").arg(info.lastModified().toString(Qt::ISODate));
    text += QStringLiteral("Создан: %1\n").arg(info.birthTime().toString(Qt::ISODate));
    text += QStringLiteral("Права: чтение %1, запись %2, исполнение %3\n")
                .arg(info.isReadable() ? QStringLiteral("да") : QStringLiteral("нет"),
                     info.isWritable() ? QStringLiteral("да") : QStringLiteral("нет"),
                     info.isExecutable() ? QStringLiteral("да") : QStringLiteral("нет"));
    if (info.isDir()) {
        const int count = QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).count();
        text += QStringLiteral("Элементов внутри: %1\n").arg(count);
    }
    const QStorageInfo storage(path);
    if (storage.isValid()) {
        text += QStringLiteral("Том: %1, свободно %2\n")
                    .arg(storage.displayName(),
                         QLocale().formattedDataSize(storage.bytesAvailable()));
    }

    m_meta->setPlainText(text);
    m_pathLabel->setText(path);
    watchDirectory(info.isDir() ? path : info.absolutePath());
}

void MainWindow::refreshProjectList()
{
    m_projectList->clear();
    for (const ProjectItem &item : m_project.items) {
        m_projectList->addItem(QStringLiteral("%1 [приоритет %2] — %3")
                                   .arg(item.title)
                                   .arg(item.priority)
                                   .arg(item.comment));
    }
}

void MainWindow::showContextMenu(const QPoint &pos)
{
    const QModelIndex index = m_tree->indexAt(pos);
    if (index.isValid())
        m_tree->setCurrentIndex(index);

    QMenu menu(this);
    QAction *copyAction = menu.addAction(QStringLiteral("Копировать…"));
    QAction *renameAction = menu.addAction(QStringLiteral("Переименовать…"));
    QAction *deleteAction = menu.addAction(QStringLiteral("Удалить"));
    menu.addSeparator();
    QAction *mkdirAction = menu.addAction(QStringLiteral("Создать папку…"));
    QAction *propsAction = menu.addAction(QStringLiteral("Свойства"));

    copyAction->setEnabled(index.isValid());
    renameAction->setEnabled(index.isValid());
    deleteAction->setEnabled(index.isValid());

    // Точка приходит в координатах области просмотра представления.
    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == copyAction)
        copySelected();
    else if (chosen == renameAction)
        renameSelected();
    else if (chosen == deleteAction)
        deleteSelected();
    else if (chosen == mkdirAction)
        makeDirectory();
    else if (chosen == propsAction)
        refreshMeta();
}

void MainWindow::chooseRoot()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Выберите корневой каталог"), QDir::homePath());
    if (dir.isEmpty())
        return;
    m_model->setRootPath(dir);
    m_tree->setRootIndex(m_model->index(dir));
    log(QStringLiteral("[TREE] корень изменён: %1").arg(dir));
}

void MainWindow::copySelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        warn(QStringLiteral("Файл не найден: %1").arg(source));
        return;
    }
    if (info.isDir()) {
        warn(QStringLiteral("Копирование каталогов в базовой версии не поддерживается"));
        return;
    }

    const QString target = QFileDialog::getSaveFileName(
        this, QStringLiteral("Куда скопировать"),
        QDir::homePath() + QStringLiteral("/") + info.fileName());
    if (target.isEmpty())
        return;

    // Предупреждаем о нехватке места заранее, а не после частичной записи.
    const QStorageInfo storage(QFileInfo(target).absolutePath());
    if (storage.isValid() && storage.bytesAvailable() < info.size()) {
        warn(QStringLiteral("На диске назначения недостаточно места"));
        return;
    }

    // QFile::copy не перезаписывает существующий файл — решаем явно.
    if (QFile::exists(target)) {
        if (QMessageBox::question(this, QStringLiteral("Перезапись"),
                                  QStringLiteral("Файл существует. Перезаписать?"))
            != QMessageBox::Yes)
            return;
        if (!QFile::remove(target)) {
            warn(QStringLiteral("Не удалось удалить существующий файл назначения"));
            return;
        }
    }

    if (!QFile::copy(source, target)) {
        warn(QStringLiteral("Копирование не удалось (права, место или путь)"));
        return;
    }
    log(QStringLiteral("[COPY] %1 -> %2").arg(source, target));
}

void MainWindow::renameSelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        warn(QStringLiteral("Объект не найден: %1").arg(source));
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Переименование"),
                                               QStringLiteral("Новое имя:"),
                                               QLineEdit::Normal, info.fileName(), &ok);
    if (!ok || name.isEmpty() || name == info.fileName())
        return;

    const QString target = info.absolutePath() + QStringLiteral("/") + name;
    if (QFile::exists(target)) {
        warn(QStringLiteral("Имя занято: %1").arg(target));
        return;
    }
    if (!QFile::rename(source, target)) {
        warn(QStringLiteral("Переименование не удалось (права или файл занят)"));
        return;
    }
    log(QStringLiteral("[RENAME] %1 -> %2").arg(source, target));
}

void MainWindow::deleteSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists()) {
        warn(QStringLiteral("Объект не найден: %1").arg(path));
        return;
    }

    const QString question = info.isDir()
        ? QStringLiteral("Удалить каталог со всем содержимым?\n%1").arg(path)
        : QStringLiteral("Удалить файл?\n%1").arg(path);
    if (QMessageBox::question(this, QStringLiteral("Подтверждение удаления"), question)
        != QMessageBox::Yes)
        return;

    bool ok = false;
    if (info.isDir()) {
        QDir dir(path);
        ok = dir.removeRecursively();   // удаление каталога — только так
    } else {
        QFile file(path);
        ok = file.remove();
        if (!ok)
            warn(QStringLiteral("Удаление не удалось: %1").arg(file.errorString()));
    }

    if (!ok) {
        if (info.isDir())
            warn(QStringLiteral("Не удалось удалить каталог (права или файлы заняты)"));
        return;
    }
    log(QStringLiteral("[DELETE] удалено: %1").arg(path));
    refreshMeta();
}

void MainWindow::makeDirectory()
{
    const QFileInfo info(currentPath());
    const QString base = info.isDir() ? info.absoluteFilePath() : info.absolutePath();

    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Новая папка"),
                                               QStringLiteral("Имя каталога:"),
                                               QLineEdit::Normal, QString(), &ok);
    if (!ok || name.isEmpty())
        return;

    QDir dir(base);
    if (dir.exists(name)) {
        warn(QStringLiteral("Каталог уже существует: %1").arg(name));
        return;
    }
    if (!dir.mkpath(name)) {
        warn(QStringLiteral("Не удалось создать каталог (права или путь)"));
        return;
    }
    log(QStringLiteral("[MKDIR] создан каталог: %1/%2").arg(base, name));
}

void MainWindow::previewText()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.isFile()) {
        warn(QStringLiteral("Выберите текстовый файл"));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        warn(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    QString text = QStringLiteral("Просмотр (первые 100 строк): %1\n\n").arg(path);
    int lines = 0;
    while (!in.atEnd() && lines < 100) {
        text += in.readLine() + QLatin1Char('\n');
        ++lines;
    }
    m_meta->setPlainText(text);
    log(QStringLiteral("[TEXT] прочитано строк: %1").arg(lines));
}

void MainWindow::addItem()
{
    bool ok = false;
    const QString title = QInputDialog::getText(this, QStringLiteral("Новый элемент"),
                                                QStringLiteral("Название:"),
                                                QLineEdit::Normal, QString(), &ok);
    if (!ok || title.isEmpty())
        return;

    const QString comment = QInputDialog::getText(this, QStringLiteral("Новый элемент"),
                                                  QStringLiteral("Комментарий:"),
                                                  QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;

    const int priority = QInputDialog::getInt(this, QStringLiteral("Новый элемент"),
                                              QStringLiteral("Приоритет:"), 1, 0, 10, 1, &ok);
    if (!ok)
        return;

    ProjectItem item;
    item.title = title;
    item.comment = comment;
    item.priority = priority;
    item.created = QDateTime::currentDateTime();
    m_project.items.append(item);
    refreshProjectList();
    log(QStringLiteral("[PROJECT] добавлен элемент: %1").arg(title));
}

void MainWindow::removeItem()
{
    const int row = m_projectList->currentRow();
    if (row < 0 || row >= m_project.items.size()) {
        warn(QStringLiteral("Выберите элемент проекта"));
        return;
    }
    const QString title = m_project.items.at(row).title;
    m_project.items.removeAt(row);
    refreshProjectList();
    log(QStringLiteral("[PROJECT] удалён элемент: %1").arg(title));
}

void MainWindow::saveProject()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить проект"), ProjectData::defaultJsonPath(),
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return;
    m_project.lastDirectory = currentDirectory();
    QString error;
    if (!m_project.saveJson(path, &error)) {
        warn(error);
        return;
    }
    if (!m_watcher->files().contains(path))
        m_watcher->addPath(path);
    log(QStringLiteral("[PROJECT] сохранён JSON: %1").arg(path));
}

void MainWindow::loadProject()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Загрузить проект"), ProjectData::storageDirectory(),
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_project.loadJson(path, &error)) {
        warn(error);
        return;
    }
    refreshProjectList();
    log(QStringLiteral("[PROJECT] загружен JSON: %1 (элементов: %2)")
            .arg(path).arg(m_project.items.size()));
}

void MainWindow::exportTextFile()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт в текст"),
        QDir(ProjectData::storageDirectory()).filePath(QStringLiteral("project.txt")),
        QStringLiteral("Текст (*.txt)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_project.exportText(path, &error)) {
        warn(error);
        return;
    }
    log(QStringLiteral("[TEXT] экспорт выполнен: %1").arg(path));
}

void MainWindow::importTextFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт из текста"), ProjectData::storageDirectory(),
        QStringLiteral("Текст (*.txt)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_project.importText(path, &error)) {
        warn(error);
        return;
    }
    refreshProjectList();
    log(QStringLiteral("[TEXT] импорт выполнен: %1 (элементов: %2)")
            .arg(path).arg(m_project.items.size()));
}

void MainWindow::exportBinaryFile()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт в бинарный формат"),
        QDir(ProjectData::storageDirectory()).filePath(QStringLiteral("project.fmd")),
        QStringLiteral("Данные проекта (*.fmd)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_project.saveBinary(path, &error)) {
        warn(error);
        return;
    }
    log(QStringLiteral("[BINARY] экспорт выполнен: %1").arg(path));
}

void MainWindow::importBinaryFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт бинарного файла"), ProjectData::storageDirectory(),
        QStringLiteral("Данные проекта (*.fmd);;Все файлы (*)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_project.loadBinary(path, &error)) {
        warn(error);
        return;
    }
    refreshProjectList();
    log(QStringLiteral("[BINARY] импорт выполнен: %1 (элементов: %2)")
            .arg(path).arg(m_project.items.size()));
}

void MainWindow::onDirectoryChanged(const QString &path)
{
    log(QStringLiteral("[WATCH] каталог изменён извне: %1").arg(path));
    refreshMeta();
    // Наблюдение могло слететь после удаления/пересоздания каталога.
    if (!m_watcher->directories().contains(path) && QDir(path).exists())
        m_watcher->addPath(path);
}

void MainWindow::onProjectFileChanged(const QString &path)
{
    log(QStringLiteral("[WATCH] файл проекта изменён: %1").arg(path));
    // Атомарная замена файла снимает наблюдение — добавляем путь заново.
    if (QFile::exists(path) && !m_watcher->files().contains(path)) {
        if (m_watcher->addPath(path))
            qDebug().noquote()
                << QStringLiteral("[WATCH] наблюдение за файлом проекта восстановлено");
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_project.lastDirectory = currentDirectory();
    QString error;
    const QString path = ProjectData::defaultJsonPath();
    if (m_project.saveJson(path, &error))
        log(QStringLiteral("[PROJECT] автосохранение при закрытии: %1").arg(path));
    else
        log(QStringLiteral("[PROJECT] автосохранение не удалось: %1").arg(error));
    event->accept();
}
