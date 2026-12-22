#pragma once

#include <QStringList>

class QTableWidget;

namespace pingala {

// An empty table to read, not to edit; one line of it can be selected.
QTableWidget *newDataTable(const QStringList &headers);

} // namespace pingala
