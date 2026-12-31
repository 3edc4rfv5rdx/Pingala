#include "formdialog.h"

#include "jsonio.h"
#include "nodestate.h"
#include "theme.h"
#include "toggleswitch.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QVBoxLayout>

#include <cmath>
#include <utility>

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
    , m_layout(new QVBoxLayout(this))
    , m_form(new QFormLayout)
    , m_forms{m_form}
    , m_hint(new QLabel)
{
    m_layout->addLayout(m_form);
    QPalette hintPalette = m_hint->palette();
    hintPalette.setColor(QPalette::WindowText, stateStyle(NodeState::Down).color);
    m_hint->setPalette(hintPalette);
    m_hint->hide();
    m_layout->addWidget(m_hint);
    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_layout->addWidget(buttons);
}

void FormDialog::addPage(const QString &title)
{
    if (!m_tabs) {
        // The form without a page has no rows yet.
        m_layout->removeItem(m_form);
        delete m_form;
        m_forms.clear();
        m_tabs = new QTabWidget;
        m_layout->insertWidget(0, m_tabs);
    }
    QWidget *page = new QWidget;
    m_form = new QFormLayout(page);
    m_forms.append(m_form);
    m_tabs->addTab(page, title);
}

void FormDialog::addRow(const QString &label, QWidget *field)
{
    m_form->addRow(label, field);
    // Those of the time are inside of what is added.
    QList<QLineEdit *> edits = field->findChildren<QLineEdit *>();
    if (QLineEdit *edit = qobject_cast<QLineEdit *>(field))
        edits.append(edit);
    for (const QLineEdit *edit : std::as_const(edits))
        connect(edit, &QLineEdit::textChanged, this, [this, field] { checkField(field); });
}

QString FormDialog::problemOf(const QWidget *field) const
{
    Q_UNUSED(field);
    return QString();
}

void FormDialog::checkField(QWidget *field)
{
    markWrong(field, !problemOf(field).isEmpty());
}

void FormDialog::markWrong(QWidget *field, bool wrong)
{
    QPalette palette; // nothing of its own: that of the program
    if (wrong)
        palette.setColor(QPalette::Base, color::WRONG_FIELD);
    field->setPalette(palette);
}

QLineEdit *FormDialog::addField(const QString &label, const QString &text)
{
    QLineEdit *field = new QLineEdit(text);
    field->setMinimumWidth(FIELD_WIDTH);
    addRow(label, field);
    return field;
}

QCheckBox *FormDialog::addSwitch(const QString &label, bool on)
{
    ToggleSwitch *field = new ToggleSwitch;
    field->setChecked(on);
    field->setAccessibleName(label);
    addRow(label, field);
    return field;
}

QLineEdit *FormDialog::addNumber(const QString &label, int value, int usual, double scale)
{
    QLineEdit *field = makeNumber(value, usual, scale);
    field->setMinimumWidth(FIELD_WIDTH);
    addRow(label, field);
    return field;
}

QLineEdit *FormDialog::makeNumber(int value, int usual, double scale)
{
    QLineEdit *field =
        new QLineEdit(value == COMMON_LIMIT ? QString() : numberText(value, scale));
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

void FormDialog::clearRefusal(QWidget *field)
{
    m_hint->hide();
    markWrong(field, false);
}

QString FormDialog::wrongAddress()
{
    return tr("wrong address");
}

QString FormDialog::downAfterLabel()
{
    return tr("Down after misses");
}

QString FormDialog::lossLabel()
{
    return tr("Poor: loss, %");
}

QString FormDialog::slowLabel()
{
    return tr("Poor: RTT, ms");
}

bool FormDialog::refuse(QWidget *field, const QString &reason)
{
    const QLabel *label = nullptr;
    // A field that stands in a row of several makes the whole row red.
    QWidget *row = field;
    for (const QFormLayout *form : std::as_const(m_forms)) {
        QWidget *found = form->labelForField(field);
        if (!found && (found = form->labelForField(field->parentWidget())))
            row = field->parentWidget();
        if (found) {
            label = qobject_cast<QLabel *>(found);
            break;
        }
    }
    // The page of the field is shown.
    if (m_tabs) {
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (m_tabs->widget(i)->isAncestorOf(field))
                m_tabs->setCurrentIndex(i);
        }
    }
    m_hint->setText(withPlace(label ? label->text() : QString(), reason));
    m_hint->show();
    markWrong(row, true);
    field->setFocus();
    if (QLineEdit *edit = qobject_cast<QLineEdit *>(field))
        edit->selectAll();
    return false;
}

} // namespace pingala
