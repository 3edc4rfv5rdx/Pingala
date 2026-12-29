#pragma once

#include <QList>
#include <QStringList>

class QTableWidget;

namespace pingala {

// An empty table to read, not to edit; one line of it can be selected.
QTableWidget *newDataTable(const QStringList &headers);
// Left to itself a header may keep a smaller font than its table.
void matchHeaderFont(QTableWidget *table);
// Each column as wide as its texts, and some room beside them. With 'least',
// a column it names is as wide as that, in digits of the font of the table,
// or as its texts when those are wider, with no room added.
void fitColumns(QTableWidget *table, const QList<double> &least = {});

} // namespace pingala
