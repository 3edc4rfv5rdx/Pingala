#include "screenawake.h"

#include <windows.h>

namespace pingala {

namespace {

// The system is told that the display is in use for as long as it is on.
class WindowsScreenAwake : public ScreenAwake
{
public:
    ~WindowsScreenAwake() override { keep(false); }

protected:
    bool keep(bool on) override
    {
        const EXECUTION_STATE state =
            on ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS;
        return SetThreadExecutionState(state) != 0;
    }
};

} // namespace

std::unique_ptr<ScreenAwake> ScreenAwake::create()
{
    return std::make_unique<WindowsScreenAwake>();
}

} // namespace pingala
