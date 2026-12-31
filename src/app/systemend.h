#pragma once

#include <functional>

class QObject;

// Calls 'end', once, when the system asks the program to end: SIGTERM, SIGINT
// or SIGHUP. A second signal of the same kind kills as usual. Nothing on
// Windows.
void watchSystemEnd(QObject *context, std::function<void()> end);
