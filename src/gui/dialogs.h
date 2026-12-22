#pragma once

#include <QMessageBox>
#include <QString>

class QDialog;
class QWidget;

namespace pingala {

// The dialogs of the program are run by these and never by exec() alone: the
// screensaver hides them, which would end them as given up.

// Like dialog.exec(). While the dialogs are put aside it is not on the screen;
// then it comes back as it was left.
int execDialog(QDialog &dialog);
// Takes all the dialogs off the screen, or puts them back.
void putDialogsAside(bool aside);

// Like QMessageBox::warning().
QMessageBox::StandardButton warn(QWidget *parent, const QString &title, const QString &text,
                                 QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                                 QMessageBox::StandardButton usual = QMessageBox::NoButton);
// The line typed, without the spaces round it; empty when it was given up.
QString askLine(QWidget *parent, const QString &title, const QString &label,
                const QString &text);

} // namespace pingala
