#ifndef OBJECTTREEDIALOG_H
#define OBJECTTREEDIALOG_H

#include <QDialog>

class QTreeWidget;
class QTreeWidgetItem;

// Наглядный дамп дерева QObject: кто чей родитель и сколько у объекта детей.
// Собственных сигналов/слотов нет, поэтому Q_OBJECT не требуется (как у
// делегата в ЛР5 и холста до появления сигнала в ЛР6).
class ObjectTreeDialog : public QDialog
{
public:
    explicit ObjectTreeDialog(QObject *rootObject, QWidget *parent = nullptr);

private:
    void appendObject(QTreeWidgetItem *parentItem, QObject *object);

    QTreeWidget *m_tree = nullptr;
};

#endif // OBJECTTREEDIALOG_H
