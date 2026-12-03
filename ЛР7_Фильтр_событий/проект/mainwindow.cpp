#include "mainwindow.h"

#include "digitfilter.h"
#include "hotkeyfilter.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextCursor>
#include <QTextStream>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
    log(QStringLiteral("[INIT] Готово. Поле «цифры» защищено фильтром; "
                       "хоткеи Ctrl+S/Ctrl+N/Ctrl+F работают при любом фокусе."));
}

MainWindow::~MainWindow()
{
    // Фильтр на qApp — глобальный ресурс: снимаем его явно, а не надеемся
    // на порядок разрушения объектов.
    if (m_hotkeyFilter)
        qApp->removeEventFilter(m_hotkeyFilter);
    qDebug().noquote() << QStringLiteral("[DESTROY] MainWindow");
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("EventFilter: валидация ввода + глобальные хоткеи"));
    resize(760, 620);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(14, 14, 14, 14);
    m_rootLayout->setSpacing(9);

    // ---- Два поля: защищённое и контрастное --------------------------
    auto *digitLabel = new QLabel(QStringLiteral("Защищённое поле — только цифры (eventFilter)"), this);
    m_rootLayout->addWidget(digitLabel);

    m_fieldRow = new QHBoxLayout();
    m_digitEdit = new QLineEdit(this);
    m_digitEdit->setObjectName(QStringLiteral("digitEdit"));
    m_digitEdit->setPlaceholderText(QStringLiteral("например, 12345"));
    m_plainEdit = new QLineEdit(this);
    m_plainEdit->setObjectName(QStringLiteral("plainEdit"));
    m_plainEdit->setPlaceholderText(QStringLiteral("обычное поле — без фильтра"));
    m_fieldRow->addWidget(m_digitEdit);
    m_fieldRow->addWidget(m_plainEdit);
    m_rootLayout->addLayout(m_fieldRow);

    // Фильтр цифр ставим на защищённое поле: фильтр уровня ПОЛУЧАТЕЛЯ.
    m_digitFilter = new DigitFilter(this);
    m_digitEdit->installEventFilter(m_digitFilter);

    // Фильтр хоткеев — на всё приложение: фильтр уровня ПРИЛОЖЕНИЯ.
    m_hotkeyFilter = new HotkeyFilter(this);
    qApp->installEventFilter(m_hotkeyFilter);
    connect(m_hotkeyFilter, &HotkeyFilter::findRequested, this, &MainWindow::onFind);

    // Ctrl+S / Ctrl+N — второй механизм глобальных хоткеев: QShortcut с
    // контекстом ApplicationShortcut. На разных сочетаниях с фильтром,
    // чтобы не получить двойное срабатывание одного действия.
    auto *scSave = new QShortcut(QKeySequence::Save, this);
    scSave->setObjectName(QStringLiteral("shortcutSave"));
    scSave->setContext(Qt::ApplicationShortcut);
    connect(scSave, &QShortcut::activated, this, &MainWindow::onSave);

    auto *scNew = new QShortcut(QKeySequence::New, this);
    scNew->setObjectName(QStringLiteral("shortcutNew"));
    scNew->setContext(Qt::ApplicationShortcut);
    connect(scNew, &QShortcut::activated, this, &MainWindow::onNew);

    // ---- Переключатель фильтра в рантайме ----------------------------
    m_filterCheck = new QCheckBox(QStringLiteral("Фильтр цифр включён"), this);
    m_filterCheck->setObjectName(QStringLiteral("filterCheck"));
    m_filterCheck->setChecked(true);
    connect(m_filterCheck, &QCheckBox::toggled, this, &MainWindow::toggleFilter);
    m_rootLayout->addWidget(m_filterCheck);

    // ---- Кнопки действий (дублируют хоткеи для мыши) ------------------
    m_btnRow = new QHBoxLayout();
    m_saveBtn = new QPushButton(QStringLiteral("Сохранить (Ctrl+S)"), this);
    m_saveBtn->setObjectName(QStringLiteral("saveButton"));
    m_newBtn = new QPushButton(QStringLiteral("Новый (Ctrl+N)"), this);
    m_newBtn->setObjectName(QStringLiteral("newButton"));
    m_findBtn = new QPushButton(QStringLiteral("Поиск (Ctrl+F)"), this);
    m_findBtn->setObjectName(QStringLiteral("findButton"));
    m_btnRow->addWidget(m_saveBtn);
    m_btnRow->addWidget(m_newBtn);
    m_btnRow->addWidget(m_findBtn);
    m_btnRow->addStretch();
    m_rootLayout->addLayout(m_btnRow);

    connect(m_saveBtn, &QPushButton::clicked, this, &MainWindow::onSave);
    connect(m_newBtn, &QPushButton::clicked, this, &MainWindow::onNew);
    connect(m_findBtn, &QPushButton::clicked, this, &MainWindow::onFind);

    // ---- Журнал и статус --------------------------------------------
    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_rootLayout->addWidget(m_log, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_rootLayout->addWidget(m_status);

    // Подписка на блокировки: счётчик + статус + журнал.
    connect(m_digitFilter, &DigitFilter::inputBlocked, this, [this](const QString &reason) {
        ++m_blockedCount;
        m_status->setText(QStringLiteral("Заблокировано: %1 (всего: %2)")
                              .arg(reason)
                              .arg(m_blockedCount));
        log(QStringLiteral("[BLOCK] %1").arg(reason));
    });
}

QString MainWindow::sessionPath() const
{
    // Не рядом с исполняемым файлом: каталог установки может быть только
    // для чтения, а на macOS приложение — вообще пакет.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("session.txt"));
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    qDebug().noquote() << line;
}

void MainWindow::toggleFilter(bool on)
{
    if (on) {
        m_digitEdit->installEventFilter(m_digitFilter);
        log(QStringLiteral("[FILTER] установлен на digitEdit"));
        m_status->setText(QStringLiteral("Фильтр включён: в защищённое поле проходят только цифры"));
    } else {
        m_digitEdit->removeEventFilter(m_digitFilter);
        log(QStringLiteral("[FILTER] снят с digitEdit — буквы снова проходят"));
        m_status->setText(QStringLiteral("Фильтр выключен: поле ведёт себя как обычное"));
    }
}

void MainWindow::onSave()
{
    const QString path = sessionPath();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        log(QStringLiteral("[SAVE] не удалось открыть «%1»: %2")
                .arg(path, file.errorString()));
        return;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "# session (ЛР7) " << QDateTime::currentDateTime().toString(Qt::ISODate) << '\n';
    out << "digits: " << m_digitEdit->text() << '\n';
    out << "plain: " << m_plainEdit->text() << '\n';
    out << "blocked: " << m_blockedCount << '\n';
    out << "--- log ---\n" << m_log->toPlainText() << '\n';
    out.flush();
    if (file.error() != QFile::NoError) {
        log(QStringLiteral("[SAVE] ошибка записи: %1").arg(file.errorString()));
        return;
    }
    log(QStringLiteral("[SAVE] сессия сохранена: %1 (Ctrl+S)").arg(path));
}

void MainWindow::onNew()
{
    m_digitEdit->clear();
    m_plainEdit->clear();
    m_log->clear();
    m_blockedCount = 0;
    m_status->clear();
    // Журнал очищен выше, поэтому [NEW] — первая строка новой сессии.
    log(QStringLiteral("[NEW] новая сессия (Ctrl+N)"));
}

void MainWindow::onFind()
{
    bool ok = false;
    const QString needle = QInputDialog::getText(this,
                                                 QStringLiteral("Поиск"),
                                                 QStringLiteral("Подстрока в журнале:"),
                                                 QLineEdit::Normal,
                                                 QString(),
                                                 &ok);
    if (!ok || needle.isEmpty()) {
        log(QStringLiteral("[FIND] поиск отменён"));
        return;
    }

    const QString hay = m_log->toPlainText();
    const int idx = hay.indexOf(needle);
    if (idx < 0) {
        log(QStringLiteral("[FIND] «%1» не найдено (Ctrl+F)").arg(needle));
        return;
    }
    QTextCursor cur = m_log->textCursor();
    cur.setPosition(idx);
    cur.setPosition(idx + needle.size(), QTextCursor::KeepAnchor);
    m_log->setTextCursor(cur);
    log(QStringLiteral("[FIND] «%1» найдено и выделено (Ctrl+F)").arg(needle));
}

bool MainWindow::event(QEvent *e)
{
    // event() — диспетчер СВОЕГО объекта. Работает после фильтров и до
    // конкретных обработчиков; отключить его извне нельзя (в отличие от
    // фильтра). Здесь просто наблюдаем за активацией окна.
    if (e->type() == QEvent::WindowActivate)
        qDebug().noquote() << QStringLiteral("[EVENT] окно активировано (event())");
    if (e->type() == QEvent::WindowDeactivate)
        qDebug().noquote() << QStringLiteral("[EVENT] окно деактивировано (event())");
    return QWidget::event(e);   // без этой строки сломается вся диспетчеризация
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    // Третья семантика: accept()/ignore() вместо возврата фильтра.
    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("Выход"),
        QStringLiteral("Сохранить сессию перед выходом?"),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);

    if (answer == QMessageBox::Cancel) {
        log(QStringLiteral("[CLOSE] отменено пользователем -> ignore()"));
        e->ignore();   // окно остаётся жить
        return;
    }
    if (answer == QMessageBox::Yes)
        onSave();
    log(QStringLiteral("[CLOSE] принято -> accept()"));
    e->accept();       // окно закрывается
}
