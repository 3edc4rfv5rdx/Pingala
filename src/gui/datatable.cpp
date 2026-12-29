#include "datatable.h"

#include <QHeaderView>
#include <QTableWidget>

#include <algorithm>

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

void matchHeaderFont(QTableWidget *table)
{
    table->horizontalHeader()->setFont(table->font());
}

void fitColumns(QTableWidget *table, const QList<double> &least)
{
    matchHeaderFont(table);
    table->resizeColumnsToContents();
    const int room = table->fontMetrics().height();
    const int digit = table->fontMetrics().horizontalAdvance(QLatin1Char('0'));
    for (int column = 0; column < table->columnCount(); ++column) {
        const int fitted = table->columnWidth(column);
        table->setColumnWidth(column, column < least.size()
                                          ? std::max(fitted, qRound(least.at(column) * digit))
                                          : fitted + room);
    }
}

} // namespace pingala
