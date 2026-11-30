#include <QCoreApplication>
#include <QDateTime>
#include <QMetaMethod>
#include <QMetaObject>
#include <QMetaProperty>
#include <QRegularExpression>
#include <QStringList>
#include <QTextStream>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

#include "financemanager.h"
#include "format.h"

namespace {

void printHelp(QTextStream &out)
{
    out << QStringLiteral(
               "Доступные команды:\n"
               "  budget <сумма>              — задать бюджет (через QMetaObject::invokeMethod)\n"
               "  add <категория> <сумма> [примечание] — добавить расход\n"
               "  remove <id>                 — удалить расход по id\n"
               "  archive <id> <0|1>          — отправить в архив / вернуть из архива\n"
               "  list                        — список операций\n"
               "  report                      — финансовый отчёт\n"
               "  meta                        — показать метаинформацию класса\n"
               "  reset                       — сбросить всё (бюджет 10000)\n"
               "  help                        — эта справка\n"
               "  quit                        — выход\n");
}

void printMeta(QTextStream &out, const FinanceManager &manager)
{
    const QMetaObject *meta = manager.metaObject();
    out << QStringLiteral("\n=== МЕТАИНФОРМАЦИЯ Qt ===\n");
    out << QStringLiteral("Класс: %1\n").arg(QString::fromLatin1(meta->className()));

    out << QStringLiteral("Свойства (Q_PROPERTY):\n");
    for (int i = 0; i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        out << QStringLiteral("  %1 : %2%3\n")
                   .arg(QString::fromLatin1(property.name()),
                        QString::fromLatin1(property.typeName()),
                        property.hasNotifySignal()
                            ? QStringLiteral("  (NOTIFY %1)")
                                  .arg(QString::fromLatin1(
                                      property.notifySignal().methodSignature()))
                            : QString());
    }

    out << QStringLiteral("Сигналы и слоты класса:\n");
    for (int i = 0; i < meta->methodCount(); ++i) {
        const QMetaMethod method = meta->method(i);
        if (method.enclosingMetaObject() != meta)
            continue;
        const char *kind = nullptr;
        switch (method.methodType()) {
        case QMetaMethod::Signal:
            kind = "signal";
            break;
        case QMetaMethod::Slot:
            kind = "slot  ";
            break;
        case QMetaMethod::Method:
            kind = "method";
            break;
        default:
            continue;
        }
        out << QStringLiteral("  %1 %2\n")
                   .arg(QString::fromLatin1(kind),
                        QString::fromLatin1(method.methodSignature()));
    }
    out << QStringLiteral("MOC зарегистрировал класс — сигналы и слоты работают.\n");
}

} // namespace

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("FinanceTracker"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0 (этап 1)"));

    QTextStream in(stdin);
    QTextStream out(stdout);

    FinanceManager manager;

    QObject::connect(&manager, &FinanceManager::budgetChanged, &manager,
                     [&out](double budget) {
                         out << QStringLiteral("[СИГНАЛ] budgetChanged → %1\n")
                                    .arg(formatMoney(budget));
                         out.flush();
                     });
    QObject::connect(&manager, &FinanceManager::expenseAdded, &manager,
                     [&out](const QString &category, double amount, double remaining) {
                         out << QStringLiteral("[СИГНАЛ] expenseAdded: %1 на %2, остаток %3\n")
                                    .arg(category, formatMoney(amount), formatMoney(remaining));
                         out.flush();
                     });
    QObject::connect(&manager, &FinanceManager::expenseRemoved, &manager,
                     [&out](int id) {
                         out << QStringLiteral("[СИГНАЛ] expenseRemoved: id=%1\n").arg(id);
                         out.flush();
                     });
    QObject::connect(&manager, &FinanceManager::expenseArchived, &manager,
                     [&out](int id, bool archived) {
                         out << QStringLiteral("[СИГНАЛ] expenseArchived: id=%1, архив=%2\n")
                                    .arg(id)
                                    .arg(archived ? QStringLiteral("да") : QStringLiteral("нет"));
                         out.flush();
                     });
    QObject::connect(&manager, &FinanceManager::errorOccurred, &manager,
                     [&out](const QString &message) {
                         out << QStringLiteral("[ОШИБКА] %1\n").arg(message);
                         out.flush();
                     });
    QObject::connect(&manager, &FinanceManager::reportReady, &manager,
                     [&out](const QString &text) {
                         out << text << QLatin1Char('\n');
                         out.flush();
                     });

    out << QStringLiteral("=====================================================\n");
    out << QStringLiteral(" FinanceTracker — этап 1 (ЛР1: QObject, сигналы и слоты)\n");
    out << QStringLiteral(" Класс FinanceManager: %1\n")
               .arg(QString::fromLatin1(manager.metaObject()->className()));
    out << QStringLiteral(" Стартовый бюджет: %1\n").arg(formatMoney(manager.budget()));
    out << QStringLiteral(" Введите help для списка команд.\n");
    out << QStringLiteral("=====================================================\n");
    out.flush();

    bool running = true;
    while (running) {
        out << QStringLiteral("> ");
        out.flush();

        const QString line = in.readLine();
        if (line.isNull())
            break;

        out << line << QLatin1Char('\n');
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
            continue;

        const QStringList parts = trimmed.split(QRegularExpression(QStringLiteral("\\s+")),
                                                Qt::SkipEmptyParts);
        const QString command = parts.value(0).toLower();

        if (command == QStringLiteral("quit") || command == QStringLiteral("exit")) {
            running = false;
        } else if (command == QStringLiteral("help")) {
            printHelp(out);
        } else if (command == QStringLiteral("budget")) {
            bool ok = false;
            const double value = parts.value(1).toDouble(&ok);
            if (!ok) {
                out << QStringLiteral("[ОШИБКА] Формат: budget <число>\n");
            } else {
                QMetaObject::invokeMethod(&manager, "setBudget", Q_ARG(double, value));
            }
        } else if (command == QStringLiteral("add")) {
            if (parts.size() < 3) {
                out << QStringLiteral("[ОШИБКА] Формат: add <категория> <сумма> [примечание]\n");
            } else {
                bool ok = false;
                const double amount = parts.value(2).toDouble(&ok);
                if (!ok) {
                    out << QStringLiteral("[ОШИБКА] Сумма должна быть числом.\n");
                } else {
                    const QString note = parts.mid(3).join(QLatin1Char(' '));
                    manager.addExpense(parts.value(1), amount, note);
                }
            }
        } else if (command == QStringLiteral("remove")) {
            bool ok = false;
            const int id = parts.value(1).toInt(&ok);
            if (!ok)
                out << QStringLiteral("[ОШИБКА] Формат: remove <id>\n");
            else
                manager.removeExpense(id);
        } else if (command == QStringLiteral("archive")) {
            bool okId = false;
            bool okFlag = false;
            const int id = parts.value(1).toInt(&okId);
            const int flag = parts.value(2).toInt(&okFlag);
            if (!okId || !okFlag || (flag != 0 && flag != 1))
                out << QStringLiteral("[ОШИБКА] Формат: archive <id> <0|1>\n");
            else
                manager.setArchived(id, flag == 1);
        } else if (command == QStringLiteral("list")) {
            if (manager.count() == 0) {
                out << QStringLiteral("(расходов пока нет)\n");
            } else {
                for (const Expense &expense : manager.expenses()) {
                    out << QStringLiteral("  #%1  %2  %3  %4%5\n")
                               .arg(expense.id)
                               .arg(formatDateTime(expense.dateTime))
                               .arg(expense.category)
                               .arg(formatMoney(expense.amount))
                               .arg(expense.archived ? QStringLiteral("  [архив]")
                                                     : QString());
                }
            }
        } else if (command == QStringLiteral("report")) {
            manager.requestReport();
        } else if (command == QStringLiteral("meta")) {
            printMeta(out, manager);
        } else if (command == QStringLiteral("reset")) {
            QMetaObject::invokeMethod(&manager, "reset");
        } else {
            out << QStringLiteral("[ОШИБКА] Неизвестная команда: %1 (help — справка)\n")
                       .arg(command);
        }
        out.flush();
    }

    out << QStringLiteral("До свидания! Итоговый остаток: %1\n")
               .arg(formatMoney(manager.remaining()));
    out.flush();
    return 0;
}
