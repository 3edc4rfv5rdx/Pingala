#include "theme.h"

#include <QPainter>
#include <QProxyStyle>
#include <QStyleOption>
#include <qdrawutil.h>

namespace pingala {

namespace color {
const QColor BACKGROUND(13, 17, 23);
const QColor TEXT(255, 255, 255);
const QColor AREA(70, 110, 230);
const QColor GRID(60, 74, 102);
const QColor SELECTION(255, 90, 230);
const QColor QUESTION(255, 235, 0);
const QColor ROUND_THE_CLOCK(0, 180, 150); // sea green
const QColor ADDRESS(200, 160, 255);       // lilac
const QColor NO_NETWORK_FRAME(120, 40, 170);
const QColor FALL_FLASH(110, 0, 0);
const QColor RISE_FLASH(0, 90, 40);
const QColor NO_NETWORK_FLASH(75, 0, 115);
const QColor WARNING_FLASH(110, 95, 0);
const QColor FALL_FRAME(255, 45, 35);
const QColor WRONG_FIELD(130, 0, 0);
} // namespace color

namespace {

const QColor UP_COLOR(48, 209, 88);
const QColor DEGRADED_COLOR(255, 149, 0);
const QColor DOWN_COLOR = color::FALL_FRAME;
const QColor UNREACHABLE_COLOR(90, 200, 250);
const QColor UNCHECKED_COLOR(255, 255, 255);

const QColor WINDOW_COLOR(30, 36, 46);
const QColor BUTTON_COLOR(48, 56, 70);
const QColor HIGHLIGHT_COLOR(40, 100, 220);
const QColor DISABLED_TEXT_COLOR(150, 160, 175);

class ProgramStyle : public QProxyStyle
{
public:
    ProgramStyle()
        : QProxyStyle(QStringLiteral("Fusion"))
    {
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option,
                    const QWidget *widget) const override
    {
        if (metric == PM_MenuPanelWidth)
            return POPUP_BORDER_PIXELS;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override
    {
        if (element == PE_FrameMenu)
            qDrawPlainRect(painter, option->rect, color::TEXT, POPUP_BORDER_PIXELS);
        else
            QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

} // namespace

QPen linePen(const QColor &color, double pixels)
{
    QPen pen(color, pixels, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    pen.setCosmetic(true); // width in pixels, not in map units
    return pen;
}

StateStyle stateStyle(NodeState state, bool maintenance, bool noAlarm)
{
    StateStyle style;
    switch (state) {
    case NodeState::Unknown:
        style.color = UNCHECKED_COLOR;
        style.questionMark = true;
        break;
    case NodeState::NotChecked:
        style.color = UNCHECKED_COLOR;
        break;
    case NodeState::Up:
        style.color = UP_COLOR;
        break;
    case NodeState::Degraded:
        style.color = DEGRADED_COLOR;
        style.linePixels = THICK_LINE_PIXELS;
        break;
    case NodeState::Down:
        style.color = DOWN_COLOR;
        style.filled = true;
        break;
    case NodeState::LikelyDown:
        style.color = DOWN_COLOR;
        style.filled = true;
        style.questionMark = true;
        break;
    case NodeState::Unreachable:
        style.color = UNREACHABLE_COLOR;
        break;
    }
    if (maintenance)
        style.filled = false;
    if (noAlarm) {
        if (state == NodeState::Down || state == NodeState::LikelyDown) {
            style.color = color::QUESTION;
            style.filled = false;
        } else if (state == NodeState::Up || state == NodeState::Degraded) {
            style.color = UNREACHABLE_COLOR;
        }
    }
    return style;
}

QPalette darkPalette()
{
    QPalette palette(BUTTON_COLOR, WINDOW_COLOR);
    palette.setColor(QPalette::WindowText, color::TEXT);
    palette.setColor(QPalette::Text, color::TEXT);
    palette.setColor(QPalette::ButtonText, color::TEXT);
    palette.setColor(QPalette::Base, color::BACKGROUND);
    palette.setColor(QPalette::AlternateBase, WINDOW_COLOR);
    palette.setColor(QPalette::ToolTipBase, WINDOW_COLOR);
    palette.setColor(QPalette::ToolTipText, color::TEXT);
    palette.setColor(QPalette::Highlight, HIGHLIGHT_COLOR);
    palette.setColor(QPalette::HighlightedText, color::TEXT);
    for (QPalette::ColorRole role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(QPalette::Disabled, role, DISABLED_TEXT_COLOR);
    }
    return palette;
}

QStyle *createStyle()
{
    return new ProgramStyle;
}

} // namespace pingala
