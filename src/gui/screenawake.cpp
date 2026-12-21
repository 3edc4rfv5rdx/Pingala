#include "screenawake.h"

namespace pingala {

void ScreenAwake::setOn(bool on)
{
    if (on == m_on)
        return;
    m_on = on;
    const QString error = keep(on) ? QString() : tr("the screen may blank");
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

} // namespace pingala
