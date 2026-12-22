#pragma once

#include "networkmap.h"

#include <QDialog>

class QCheckBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QTabWidget;
class QVBoxLayout;

namespace pingala {

// A dialog of named fields with OK and Cancel. With something wrong typed it
// says what and stays open.
class FormDialog : public QDialog
{
    Q_OBJECT

protected:
    explicit FormDialog(QWidget *parent = nullptr);

    // The rows from now on go to a tab of this title; to be called before
    // the first row, or never.
    void addPage(const QString &title);
    void addRow(const QString &label, QWidget *field);
    QLineEdit *addField(const QString &label, const QString &text);
    // The label, and a switch after it.
    QCheckBox *addSwitch(const QString &label, bool on);
    // A number typed in units of which 'scale' make one of the value kept.
    // The field left empty stands for the usual one, shown in it faintly; it
    // begins empty when the value is COMMON_LIMIT.
    QLineEdit *addNumber(const QString &label, int value, int usual, double scale = 1.0);

    // False when there is no number within the range, and the user has been
    // told; an empty field gives 'absent'.
    bool readNumber(QLineEdit *field, const Range &range, int absent, int &value,
                    double scale = 1.0);
    // Says what is wrong with the field; always false.
    bool refuse(QWidget *field, const QString &reason);

private:
    QVBoxLayout *m_layout;
    // Null while the dialog has no pages.
    QTabWidget *m_tabs = nullptr;
    // That of the rows added now; one for each page.
    QFormLayout *m_form;
    QList<QFormLayout *> m_forms;
    QLabel *m_hint;
};

} // namespace pingala
