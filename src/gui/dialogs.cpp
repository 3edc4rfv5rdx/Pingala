#include "dialogs.h"

#include <QApplication>
#include <QDialog>
#include <QEventLoop>
#include <QInputDialog>
#include <QList>
#include <QPointer>

#include <utility>

namespace pingala {

namespace {

struct Running
{
    QDialog *dialog;
    // Hidden by putDialogsAside(), not by the user.
    bool hidden = false;
};

bool areAside = false;
// Those in execDialog(), the one over the others last.
QList<Running *> running;
// Those shown by show(), hidden now.
QList<QPointer<QDialog>> hiddenOthers;
// They wait for the dialogs to be put back.
QList<QEventLoop *> waiting;

// False when the program ends meanwhile.
bool waitUntilBack()
{
    while (areAside) {
        QEventLoop loop;
        waiting.append(&loop);
        const int code = loop.exec();
        waiting.removeOne(&loop);
        if (code != 0)
            return false;
    }
    return true;
}

} // namespace

int execDialog(QDialog &dialog)
{
    Running self{&dialog};
    running.append(&self);
    int result = QDialog::Rejected;
    while (waitUntilBack()) {
        self.hidden = false;
        result = dialog.exec();
        // What was typed is still in it.
        if (!self.hidden)
            break;
        result = QDialog::Rejected;
    }
    running.removeOne(&self);
    return result;
}

void putDialogsAside(bool aside)
{
    if (aside == areAside)
        return;
    areAside = aside;
    if (!aside) {
        for (const QPointer<QDialog> &dialog : std::as_const(hiddenOthers)) {
            if (dialog)
                dialog->show();
        }
        hiddenOthers.clear();
        for (QEventLoop *loop : std::as_const(waiting))
            loop->quit();
        return;
    }
    QList<QDialog *> run;
    for (Running *each : std::as_const(running)) {
        run.append(each->dialog);
        if (!each->dialog->isVisible())
            continue;
        each->hidden = true;
        each->dialog->hide();
    }
    const QWidgetList windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows) {
        QDialog *dialog = qobject_cast<QDialog *>(window);
        if (!dialog || !dialog->isVisible() || run.contains(dialog))
            continue;
        hiddenOthers.append(dialog);
        dialog->hide();
    }
}

QMessageBox::StandardButton warn(QWidget *parent, const QString &title, const QString &text,
                                 QMessageBox::StandardButtons buttons,
                                 QMessageBox::StandardButton usual)
{
    QMessageBox box(QMessageBox::Warning, title, text, buttons, parent);
    box.setDefaultButton(usual);
    return QMessageBox::StandardButton(execDialog(box));
}

QString askLine(QWidget *parent, const QString &title, const QString &label,
                const QString &text)
{
    QInputDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setTextValue(text);
    return execDialog(dialog) == QDialog::Accepted ? dialog.textValue().trimmed() : QString();
}

} // namespace pingala
