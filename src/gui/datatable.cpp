#include "datatable.h"

#include <QHeaderView>
#include <QTableWidget>

namespace pingala {

QTableWidget *newDataTable(const QStringList &headers)
{
    QTableWidget *table = new QTableWidget(0, int(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection(true);
    return table;
}

void fitColumns(QTableWidget *table)
{
    table->resizeColumnsToContents();
    const int room = 2 * table->fontMetrics().height();
    for (int column = 0; column < table->columnCount(); ++column)
        table->setColumnWidth(column, table->columnWidth(column) + room);
}

} // namespace pingala
