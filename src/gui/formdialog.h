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
    // Said of an address that is none.
    static QString wrongAddress();
    // The names of the limits, the common ones and those of a node.
    static QString downAfterLabel();
    static QString lossLabel();
    static QString slowLabel();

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
    // The field of such a number alone, to be put into a row of several.
    static QLineEdit *makeNumber(int value, int usual, double scale = 1.0);

    // False when there is no number within the range, and the user has been
    // told; an empty field gives 'absent'.
    bool readNumber(QLineEdit *field, const Range &range, int absent, int &value,
                    double scale = 1.0);
    // Says what is wrong with the field, which is red until it is changed;
    // always false.
    bool refuse(QWidget *field, const QString &reason);
    // Takes back what refuse() has said of the field.
    void clearRefusal(QWidget *field);
    // What is wrong with the text of the field while it is typed, for it to be
    // red at once; empty when nothing is, or it is only looked at on OK.
    virtual QString problemOf(const QWidget *field) const;
    // Makes the field red or usual as problemOf() says.
    void checkField(QWidget *field);

private:
    static void markWrong(QWidget *field, bool wrong);

    QVBoxLayout *m_layout;
    // Null while the dialog has no pages.
    QTabWidget *m_tabs = nullptr;
    // That of the rows added now; one for each page.
    QFormLayout *m_form;
    QList<QFormLayout *> m_forms;
    QLabel *m_hint;
};

} // namespace pingala
