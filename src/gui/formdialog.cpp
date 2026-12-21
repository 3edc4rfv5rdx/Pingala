#include "formdialog.h"

#include "jsonio.h"
#include "nodestate.h"
#include "theme.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

#include <cmath>

namespace pingala {

namespace {

const int FIELD_WIDTH = 360;

QString numberText(int value, double scale)
{
    return QString::number(value / scale);
}

} // namespace

FormDialog::FormDialog(QWidget *parent)
    : QDialog(parent)
    , m_form(new QFormLayout)
    , m_hint(new QLabel)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(m_form);
    QPalette hintPalette = m_hint->palette();
    hintPalette.setColor(QPalette::WindowText, stateStyle(NodeState::Down).color);
    m_hint->setPalette(hintPalette);
    m_hint->hide();
    layout->addWidget(m_hint);
    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void FormDialog::addRow(const QString &label, QWidget *field)
{
    m_form->addRow(label, field);
}

QLineEdit *FormDialog::addField(const QString &label, const QString &text)
{
    QLineEdit *field = new QLineEdit(text);
    field->setMinimumWidth(FIELD_WIDTH);
    addRow(label, field);
    return field;
}

QLineEdit *FormDialog::addNumber(const QString &label, int value, int usual, double scale)
{
    QLineEdit *field =
        addField(label, value == COMMON_LIMIT ? QString() : numberText(value, scale));
    field->setPlaceholderText(numberText(usual, scale));
    return field;
}

bool FormDialog::readNumber(QLineEdit *field, const Range &range, int absent, int &value,
                            double scale)
{
    QString text = field->text().trimmed();
    if (text.isEmpty()) {
        value = absent;
        return true;
    }
    text.replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    const double number = std::round(text.toDouble(&ok) * scale);
    // The range is checked before any conversion to int.
    if (!ok || !(number >= range.least && number <= range.most)) {
        return refuse(field, numberText(range.least, scale) + QStringLiteral(" - ")
                                 + numberText(range.most, scale));
    }
    value = int(number);
    return true;
}

bool FormDialog::refuse(QWidget *field, const QString &reason)
{
    const QLabel *label = qobject_cast<QLabel *>(m_form->labelForField(field));
    m_hint->setText(withPlace(label ? label->text() : QString(), reason));
    m_hint->show();
    field->setFocus();
    if (QLineEdit *edit = qobject_cast<QLineEdit *>(field))
        edit->selectAll();
    return false;
}

} // namespace pingala
