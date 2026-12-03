#include "reportsdialog.h"

#include <QAction>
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

#include "projectstorage.h"

ReportsDialog::ReportsDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("reportsDialog"));
    setWindowTitle(QStringLiteral("Файлы отчётов"));
    resize(900, 560);
    setupUi();

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        setStatus(QStringLiteral("[WATCH] каталог изменён извне: %1").arg(path));
        qDebug().noquote() << QStringLiteral("[WATCH] reports: %1").arg(path);
        refreshMeta();
        if (!m_watcher->directories().contains(path) && QDir(path).exists())
            m_watcher->addPath(path);
    });
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        setStatus(QStringLiteral("[WATCH] файл изменён извне: %1").arg(path));
        qDebug().noquote() << QStringLiteral("[WATCH] report file: %1").arg(path);
    });

    const QString root = ProjectStorage::reportsDirectory();
    const QModelIndex rootIndex = m_model->setRootPath(root);
    m_tree->setRootIndex(rootIndex);
    m_tree->setCurrentIndex(rootIndex);
    refreshMeta();

    qDebug().noquote() << QStringLiteral("[REPORTS] каталог отчётов: %1").arg(root);
}

void ReportsDialog::setupUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 10);
    rootLayout->setSpacing(8);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setObjectName(QStringLiteral("reportsPath"));
    m_pathLabel->setWordWrap(true);
    rootLayout->addWidget(m_pathLabel);

    auto *splitter = new QSplitter(Qt::Horizontal, this);

    m_model = new QFileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_model->setReadOnly(false);

    m_tree = new QTreeView(splitter);
    m_tree->setObjectName(QStringLiteral("reportsTree"));
    m_tree->setModel(m_model);
    m_tree->hideColumn(1);
    m_tree->hideColumn(2);
    m_tree->hideColumn(3);
    m_tree->header()->setStretchLastSection(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    splitter->addWidget(m_tree);

    auto *right = new QWidget(splitter);
    right->setMinimumWidth(320);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(6);

    rightLayout->addWidget(new QLabel(QStringLiteral("Метаданные / просмотр"), right));
    m_meta = new QPlainTextEdit(right);
    m_meta->setObjectName(QStringLiteral("reportsMeta"));
    m_meta->setReadOnly(true);
    rightLayout->addWidget(m_meta, 1);

    auto *grid = new QGridLayout();
    auto *previewButton = new QPushButton(QStringLiteral("Просмотр"), right);
    previewButton->setObjectName(QStringLiteral("reportsPreviewButton"));
    auto *mkdirButton = new QPushButton(QStringLiteral("Создать папку"), right);
    mkdirButton->setObjectName(QStringLiteral("reportsMkdirButton"));
    auto *refreshButton = new QPushButton(QStringLiteral("Обновить"), right);
    auto *closeButton = new QPushButton(QStringLiteral("Закрыть"), right);
    grid->addWidget(previewButton, 0, 0);
    grid->addWidget(mkdirButton, 0, 1);
    grid->addWidget(refreshButton, 1, 0);
    grid->addWidget(closeButton, 1, 1);
    rightLayout->addLayout(grid);

    splitter->addWidget(right);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({540, 330});
    rootLayout->addWidget(splitter, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("reportsStatus"));
    m_status->setWordWrap(true);
    rootLayout->addWidget(m_status);

    connect(m_tree, &QTreeView::customContextMenuRequested, this, [this](const QPoint &pos) {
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
    });
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &, const QModelIndex &) { refreshMeta(); });
    connect(previewButton, &QPushButton::clicked, this, &ReportsDialog::previewSelected);
    connect(mkdirButton, &QPushButton::clicked, this, &ReportsDialog::makeDirectory);
    connect(refreshButton, &QPushButton::clicked, this, &ReportsDialog::refreshMeta);
    connect(closeButton, &QPushButton::clicked, this, &ReportsDialog::hide);
}

QString ReportsDialog::currentPath() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid())
        return m_model->rootPath();
    return m_model->filePath(index);
}

void ReportsDialog::watchDirectory(const QString &path)
{
    if (path == m_watchedDir)
        return;
    if (!m_watchedDir.isEmpty())
        m_watcher->removePath(m_watchedDir);
    m_watchedDir.clear();
    if (!path.isEmpty() && QDir(path).exists() && m_watcher->addPath(path))
        m_watchedDir = path;
}

void ReportsDialog::refreshMeta()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;

    const QFileInfo info(path);
    QString text;
    text += QStringLiteral("Имя: %1\n").arg(info.fileName().isEmpty() ? info.absoluteFilePath()
                                                                      : info.fileName());
    text += QStringLiteral("Путь: %1\n").arg(info.absoluteFilePath());
    text += QStringLiteral("Тип: %1\n")
                .arg(info.isDir() ? QStringLiteral("каталог")
                                  : info.isSymLink() ? QStringLiteral("ссылка")
                                                     : QStringLiteral("файл"));
    text += QStringLiteral("Размер: %1\n").arg(QLocale().formattedDataSize(info.size()));
    text += QStringLiteral("Изменён: %1\n").arg(info.lastModified().toString(Qt::ISODate));
    text += QStringLiteral("Создан: %1\n").arg(info.birthTime().toString(Qt::ISODate));
    text += QStringLiteral("Права: чтение %1, запись %2\n")
                .arg(info.isReadable() ? QStringLiteral("да") : QStringLiteral("нет"),
                     info.isWritable() ? QStringLiteral("да") : QStringLiteral("нет"));
    if (info.isDir()) {
        text += QStringLiteral("Элементов внутри: %1\n")
                    .arg(QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).count());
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

void ReportsDialog::previewSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.isFile()) {
        setStatus(QStringLiteral("Выберите текстовый файл."), true);
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStatus(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()), true);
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
    setStatus(QStringLiteral("Прочитано строк: %1").arg(lines));
    qDebug() << "[REPORTS] preview" << path << "lines" << lines;
}

void ReportsDialog::makeDirectory()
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
        setStatus(QStringLiteral("Каталог уже существует: %1").arg(name), true);
        return;
    }
    if (!dir.mkpath(name)) {
        setStatus(QStringLiteral("Не удалось создать каталог (права или путь)."), true);
        return;
    }
    setStatus(QStringLiteral("[MKDIR] создан каталог: %1/%2").arg(base, name));
    qDebug() << "[REPORTS] mkdir" << base << name;
}

void ReportsDialog::copySelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        setStatus(QStringLiteral("Файл не найден: %1").arg(source), true);
        return;
    }
    if (info.isDir()) {
        setStatus(QStringLiteral("Копирование каталогов не поддерживается."), true);
        return;
    }

    const QString target = QFileDialog::getSaveFileName(
        this, QStringLiteral("Куда скопировать"),
        QDir(ProjectStorage::reportsDirectory()).filePath(info.fileName()));
    if (target.isEmpty())
        return;

    const QStorageInfo storage(QFileInfo(target).absolutePath());
    if (storage.isValid() && storage.bytesAvailable() < info.size()) {
        setStatus(QStringLiteral("На диске назначения недостаточно места."), true);
        return;
    }
    if (QFile::exists(target)) {
        if (QMessageBox::question(this, QStringLiteral("Перезапись"),
                                  QStringLiteral("Файл существует. Перезаписать?"))
            != QMessageBox::Yes)
            return;
        if (!QFile::remove(target)) {
            setStatus(QStringLiteral("Не удалось удалить файл назначения."), true);
            return;
        }
    }
    if (!QFile::copy(source, target)) {
        setStatus(QStringLiteral("Копирование не удалось (права, место или путь)."), true);
        return;
    }
    setStatus(QStringLiteral("[COPY] %1 -> %2").arg(source, target));
    qDebug() << "[REPORTS] copy" << source << target;
}

void ReportsDialog::renameSelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        setStatus(QStringLiteral("Объект не найден: %1").arg(source), true);
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Переименование"),
                                               QStringLiteral("Новое имя:"),
                                               QLineEdit::Normal, info.fileName(), &ok);
    if (!ok || name.isEmpty() || name == info.fileName())
        return;

    const QString target = info.absolutePath() + QLatin1Char('/') + name;
    if (QFile::exists(target)) {
        setStatus(QStringLiteral("Имя занято: %1").arg(target), true);
        return;
    }
    if (!QFile::rename(source, target)) {
        setStatus(QStringLiteral("Переименование не удалось (права или файл занят)."), true);
        return;
    }
    setStatus(QStringLiteral("[RENAME] %1 -> %2").arg(source, target));
    qDebug() << "[REPORTS] rename" << source << target;
}

void ReportsDialog::deleteSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists()) {
        setStatus(QStringLiteral("Объект не найден: %1").arg(path), true);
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
        ok = dir.removeRecursively();
    } else {
        QFile file(path);
        ok = file.remove();
    }
    if (!ok) {
        setStatus(QStringLiteral("Удаление не удалось (права или файл занят)."), true);
        return;
    }
    setStatus(QStringLiteral("[DELETE] удалено: %1").arg(path));
    qDebug() << "[REPORTS] delete" << path;
    refreshMeta();
}

void ReportsDialog::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color: #c0392b; font-weight: 600;")
                                  : QString());
}
