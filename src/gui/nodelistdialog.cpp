#include "nodelistdialog.h"

#include "datatable.h"

#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace pingala {

namespace {

const QSize DEFAULT_SIZE(900, 600);

} // namespace

NodeListDialog::NodeListDialog(const QString &title, const QString &action,
                               const QStringList &headers, const QList<NodeRow> &rows,
                               bool searchable, QWidget *parent)
    : QDialog(parent)
    , m_table(newDataTable(headers))
{
    setWindowTitle(title);
    m_table->setRowCount(int(rows.size()));
    for (int row = 0; row < int(rows.size()); ++row) {
        const NodeRow &node = rows.at(row);
        for (int column = 0; column < int(node.cells.size()); ++column) {
            QTableWidgetItem *item = new QTableWidgetItem(node.cells.at(column));
            item->setData(Qt::UserRole, node.id);
            if (node.color.isValid())
                item->setForeground(node.color);
            m_table->setItem(row, column, item);
        }
    }

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    m_go = buttons->addButton(action, QDialogButtonBox::AcceptRole);
    m_go->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &QDialog::accept);
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            [this] { m_go->setEnabled(hasChoice()); });

    QVBoxLayout *layout = new QVBoxLayout(this);
    if (searchable) {
        QLineEdit *search = new QLineEdit;
        connect(search, &QLineEdit::textChanged, this, &NodeListDialog::filter);
        layout->addWidget(search);
        search->setFocus();
    }
    layout->addWidget(m_table, 1);
    layout->addWidget(buttons);
    resize(DEFAULT_SIZE);
    filter(QString());
}

int NodeListDialog::chosen() const
{
    return m_table->item(m_table->currentRow(), 0)->data(Qt::UserRole).toInt();
}

void NodeListDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    fitColumns(m_table);
}

void NodeListDialog::filter(const QString &text)
{
    int first = -1;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        bool found = text.isEmpty();
        for (int column = 0; column < m_table->columnCount() && !found; ++column) {
            const QTableWidgetItem *item = m_table->item(row, column);
            found = item && item->text().contains(text, Qt::CaseInsensitive);
        }
        m_table->setRowHidden(row, !found);
        if (found && first < 0)
            first = row;
    }
    if (first >= 0)
        m_table->selectRow(first);
    else
        m_table->clearSelection();
    m_go->setEnabled(hasChoice());
}

bool NodeListDialog::hasChoice() const
{
    const int row = m_table->currentRow();
    return row >= 0 && !m_table->isRowHidden(row) && !m_table->selectedItems().isEmpty();
}

} // namespace pingala
