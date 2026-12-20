#pragma once

#include "networkmap.h"

#include <QDialog>

class QFormLayout;
class QLabel;
class QLineEdit;

namespace netmon {

// A dialog of named fields with OK and Cancel. With something wrong typed it
// says what and stays open.
class FormDialog : public QDialog
{
    Q_OBJECT

protected:
    explicit FormDialog(QWidget *parent = nullptr);

    void addRow(const QString &label, QWidget *field);
    QLineEdit *addField(const QString &label, const QString &text);
    // A number typed in units of which 'scale' make one of the value kept.
    // The field left empty stands for the usual one, shown in it faintly; it
    // begins empty when the value is COMMON_LIMIT.
    QLineEdit *addNumber(const QString &label, int value, int usual, double scale = 1.0);

    // False when there is no number within the range, and the user has been
    // told; an empty field gives 'absent'.
    bool readNumber(QLineEdit *field, const Range &range, int absent, int &value,
                    double scale = 1.0);
    // Says what is wrong with the field; always false.
    bool refuse(QLineEdit *field, const QString &reason);

private:
    QFormLayout *m_form;
    QLabel *m_hint;
};

} // namespace netmon
