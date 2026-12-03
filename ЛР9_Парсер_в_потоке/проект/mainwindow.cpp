#include "mainwindow.h"

#include "fileparser.h"

#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrentRun>

namespace {
QString threadTag()
{
    return QStringLiteral("0x%1")
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
    setupThread();
    setBusy(false);
    log(QStringLiteral("[GUI] GUI-поток: %1. Рабочий поток создан отдельно.")
            .arg(threadTag()));
}

MainWindow::~MainWindow()
{
    shutdownThread();
    qDebug().noquote() << QStringLiteral("[GUI] MainWindow уничтожено");
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Парсер файла в отдельном потоке — QThread + moveToThread"));
    resize(800, 700);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(12, 12, 12, 12);
    m_rootLayout->setSpacing(8);

    m_pathRow = new QHBoxLayout();
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setObjectName(QStringLiteral("pathEdit"));
    m_pathEdit->setPlaceholderText(QStringLiteral("Путь к текстовому файлу (> 10 МБ)"));
    m_browseBtn = new QPushButton(QStringLiteral("Обзор…"), this);
    m_browseBtn->setObjectName(QStringLiteral("browseButton"));
    m_genBtn = new QPushButton(QStringLiteral("Создать тестовый файл (~13 МБ)"), this);
    m_genBtn->setObjectName(QStringLiteral("generateButton"));
    m_pathRow->addWidget(m_pathEdit, 1);
    m_pathRow->addWidget(m_browseBtn);
    m_pathRow->addWidget(m_genBtn);
    m_rootLayout->addLayout(m_pathRow);

    m_btnRow = new QHBoxLayout();
    m_startBtn = new QPushButton(QStringLiteral("Старт"), this);
    m_startBtn->setObjectName(QStringLiteral("startButton"));
    m_cancelBtn = new QPushButton(QStringLiteral("Отмена"), this);
    m_cancelBtn->setObjectName(QStringLiteral("cancelButton"));
    m_snapshotBtn = new QPushButton(QStringLiteral("Снимок топ-слов (QMutex)"), this);
    m_snapshotBtn->setObjectName(QStringLiteral("snapshotButton"));
    m_btnRow->addWidget(m_startBtn);
    m_btnRow->addWidget(m_cancelBtn);
    m_btnRow->addWidget(m_snapshotBtn);
    m_btnRow->addStretch();
    m_rootLayout->addLayout(m_btnRow);

    m_progress = new QProgressBar(this);
    m_progress->setObjectName(QStringLiteral("progressBar"));
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_rootLayout->addWidget(m_progress);

    m_probeEdit = new QLineEdit(this);
    m_probeEdit->setObjectName(QStringLiteral("probeEdit"));
    m_probeEdit->setPlaceholderText(
        QStringLiteral("Печатайте здесь во время парсинга — интерфейс не замерзает"));
    m_rootLayout->addWidget(m_probeEdit);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_rootLayout->addWidget(m_status);

    m_result = new QPlainTextEdit(this);
    m_result->setObjectName(QStringLiteral("resultView"));
    m_result->setReadOnly(true);
    m_result->setPlaceholderText(QStringLiteral("Топ слов появится здесь"));
    m_rootLayout->addWidget(m_result, 1);

    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_rootLayout->addWidget(m_log, 1);

    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::browseFile);
    connect(m_genBtn, &QPushButton::clicked, this, &MainWindow::generateSample);
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::startTask);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::cancelTask);
    connect(m_snapshotBtn, &QPushButton::clicked, this, &MainWindow::showSnapshot);
}

void MainWindow::setupThread()
{
    m_thread = new QThread(this);        // управляющий объект живёт в GUI-потоке
    m_parser = new FileParser();         // БЕЗ родителя: иначе moveToThread запрещён
    m_parser->moveToThread(m_thread);    // переносим привязку в рабочий поток

    // Удаление worker'а — по завершению потока (канонический паттерн).
    connect(m_thread, &QThread::finished, m_parser.data(), &QObject::deleteLater);

    // Запуск задачи: сигнал GUI -> слот worker'а (потоки разные => Queued).
    connect(this, &MainWindow::startParsing, m_parser.data(), &FileParser::parse);

    // Обратные сигналы: ЯВНЫЙ Qt::QueuedConnection (требование задания).
    connect(m_parser.data(), &FileParser::progressChanged,
            this, &MainWindow::onProgress, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::finished,
            this, &MainWindow::onFinished, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::errorOccurred,
            this, &MainWindow::onError, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::cancelled,
            this, &MainWindow::onCancelled, Qt::QueuedConnection);

    m_thread->start();   // у рабочего потока появляется свой цикл событий
    qDebug().noquote() << QStringLiteral("[GUI] рабочий поток запущен: %1").arg(threadTag());
}

void MainWindow::shutdownThread()
{
    if (!m_thread)
        return;
    if (m_thread->isRunning()) {
        log(QStringLiteral("[SHUTDOWN] cancel -> quit -> wait"));
        if (!m_parser.isNull())
            m_parser->cancel();          // потокобезопасный прямой вызов
        m_thread->quit();                // просим цикл событий завершиться
        if (!m_thread->wait(5000)) {     // ждём РЕАЛЬНОГО завершения
            qWarning().noquote()
                << QStringLiteral("[SHUTDOWN] wait истёк, применяем terminate (крайняя мера)");
            m_thread->terminate();
            m_thread->wait();
        }
    }
    m_thread = nullptr;   // сам объект удалится как ребёнок this
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    shutdownThread();     // закрываем окно безопасно даже во время работы
    event->accept();
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    qDebug().noquote() << line;
}

void MainWindow::setBusy(bool busy)
{
    m_running = busy;
    m_startBtn->setEnabled(!busy);
    m_browseBtn->setEnabled(!busy);
    m_genBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
    m_snapshotBtn->setEnabled(busy);   // снимок интересен именно во время работы
}

void MainWindow::showTop(const QList<QPair<QString, int>> &top, const QString &title)
{
    QString text = title + QLatin1Char('\n');
    for (const auto &p : top)
        text += QStringLiteral("%1 — %2\n").arg(p.first).arg(p.second);
    m_result->setPlainText(text);
}

void MainWindow::browseFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Выберите текстовый файл"), QString(),
        QStringLiteral("Текст/логи (*.txt *.log *.csv);;Все файлы (*)"));
    if (!path.isEmpty())
        m_pathEdit->setText(path);
}

void MainWindow::generateSample()
{
    // ТРЕТИЙ ПОДХОД: QtConcurrent::run — быстрая задача в пуле потоков.
    // Лямбда работает в чужом потоке, поэтому GUI не трогает вообще.
    const QString path =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("sample_big.txt"));
    m_pathEdit->setText(path);
    m_genBtn->setEnabled(false);
    log(QStringLiteral("[GEN] генерация файла через QtConcurrent::run…"));

    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        log(watcher->result());          // результат забираем в GUI-потоке
        watcher->deleteLater();
        m_genBtn->setEnabled(!m_running);
    });
    watcher->setFuture(QtConcurrent::run([path]() -> QString {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            return QStringLiteral("[GEN] ошибка: %1").arg(f.errorString());
        QTextStream out(&f);
        static const char *words[] = {"alpha", "beta", "gamma", "delta",
                                      "omega", "sigma", "kappa", "lambda"};
        for (int i = 0; i < 300000; ++i) {
            out << i << ' ' << words[i % 8] << ' ' << words[(i * 7) % 8] << ' '
                << words[(i * 3) % 8] << " log line sample text\n";
        }
        out.flush();
        return QStringLiteral("[GEN] готово: %1 (%2 МБ)")
            .arg(path)
            .arg(QString::number(f.size() / 1024.0 / 1024.0, 'f', 1));
    }));
}

void MainWindow::startTask()
{
    if (m_running || m_parser.isNull())
        return;
    const QString path = m_pathEdit->text().trimmed();
    if (path.isEmpty()) {
        log(QStringLiteral("[GUI] укажите файл или создайте тестовый"));
        return;
    }
    setBusy(true);
    m_progress->setValue(0);
    m_result->clear();
    log(QStringLiteral("[GUI] старт задачи сигналом (queued в рабочий поток)"));
    emit startParsing(path);    // НЕ вызываем m_parser->parse() напрямую
}

void MainWindow::cancelTask()
{
    if (m_parser.isNull())
        return;
    // Прямой потокобезопасный вызов: queued-сигнал не дошёл бы — цикл
    // рабочего потока занят длинным parse().
    m_parser->cancel();
    log(QStringLiteral("[GUI] запрошена отмена"));
}

void MainWindow::showSnapshot()
{
    if (m_parser.isNull())
        return;
    // Легальный кросс-поточный вызов: метод защищён мьютексом и не трогает GUI.
    showTop(m_parser->topWords(10),
            QStringLiteral("Снимок во время парсинга (QMutex, топ-10):"));
    log(QStringLiteral("[GUI] снимок словаря получен под мьютексом"));
}

void MainWindow::onProgress(int percent)
{
    // Этот слот выполняется в GUI-потоке — здесь можно трогать виджеты.
    m_progress->setValue(percent);
    m_status->setText(QStringLiteral("Парсинг: %1%").arg(percent));
    if (percent % 10 == 0)
        qDebug().noquote() << QStringLiteral("[GUI] progress %1 в потоке %2")
                                  .arg(percent).arg(threadTag());
}

void MainWindow::onFinished(int totalWords, int uniqueWords, qint64 elapsedMs)
{
    setBusy(false);
    m_progress->setValue(100);
    if (!m_parser.isNull())
        showTop(m_parser->topWords(20), QStringLiteral("Итог (топ-20):"));
    const QString msg = QStringLiteral("Готово: слов %1, уникальных %2, время %3 мс")
                            .arg(totalWords).arg(uniqueWords).arg(elapsedMs);
    m_status->setText(msg);
    log(QStringLiteral("[GUI] %1").arg(msg));
}

void MainWindow::onError(const QString &message)
{
    setBusy(false);
    m_progress->setValue(0);
    m_status->setText(QStringLiteral("Ошибка: %1").arg(message));
    log(QStringLiteral("[GUI] ошибка: %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка файла"), message);
}

void MainWindow::onCancelled()
{
    setBusy(false);
    m_status->setText(QStringLiteral("Отменено пользователем"));
    log(QStringLiteral("[GUI] задача отменена, интерфейс свободен"));
}
