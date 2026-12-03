#include "objecttreedialog.h"

#include <QAbstractButton>
#include <QLabel>
#include <QLineEdit>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

// Диалог не хранит данные: он один раз обходит QObject::children() и
// строит QTreeWidget. Это наглядный дамп дерева владения из ЛР2.
ObjectTreeDialog::ObjectTreeDialog(QObject *rootObject, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("objectTreeDialog"));
    setWindowTitle(QStringLiteral("Дерево объектов QObject"));
    resize(760, 680);

    auto *layout = new QVBoxLayout(this);

    auto *hint = new QLabel(
        QStringLiteral("<b>Дерево объектов QObject</b><br>"
                       "Родитель владеет детьми: при удалении окна все потомки "
                       "удалятся автоматически. Кнопки «→» и «×» — тоже дети карточек."),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("objectTree"));
    m_tree->setColumnCount(3);
    m_tree->setHeaderLabels({QStringLiteral("Объект"), QStringLiteral("Класс"),
                             QStringLiteral("Детей")});
    m_tree->setAlternatingRowColors(true);
    m_tree->setRootIsDecorated(true);
    m_tree->setColumnWidth(0, 320);
    m_tree->setColumnWidth(1, 230);
    m_tree->setColumnWidth(2, 70);
    layout->addWidget(m_tree, 1);

    if (rootObject) {
        auto *rootItem = new QTreeWidgetItem(m_tree);
        rootItem->setText(0, rootObject->objectName().isEmpty()
                                 ? QStringLiteral("Главное окно")
                                 : rootObject->objectName());
        rootItem->setText(1, QString::fromLatin1(rootObject->metaObject()->className()));
        rootItem->setText(2, QString::number(rootObject->children().size()));
        appendObject(rootItem, rootObject);
        rootItem->setExpanded(true);
    }

    m_tree->expandAll();
}

// Рекурсивный обход: каждый ребёнок становится узлом дерева, а его дети —
// подузлами. Так видно, что карточки, layout'ы и кнопки — потомки окна.
void ObjectTreeDialog::appendObject(QTreeWidgetItem *parentItem, QObject *object)
{
    const auto children = object->children();
    for (QObject *child : children) {
        auto *item = new QTreeWidgetItem(parentItem);

        QString title = child->objectName();
        if (title.isEmpty()) {
            if (auto *label = qobject_cast<QLabel *>(child))
                title = label->text();
            else if (auto *button = qobject_cast<QAbstractButton *>(child))
                title = button->text();
            else if (auto *lineEdit = qobject_cast<QLineEdit *>(child))
                title = lineEdit->placeholderText();
        }
        if (title.isEmpty())
            title = QStringLiteral("(без имени)");
        if (title.size() > 48)
            title = title.left(45) + QStringLiteral("…");

        item->setText(0, title);
        item->setText(1, QString::fromLatin1(child->metaObject()->className()));
        item->setText(2, QString::number(child->children().size()));
        item->setExpanded(true);

        appendObject(item, child);
    }
}
