#pragma once

namespace pingala {

// Version of the program, "X.Y.Z" from build_number.txt.
const char *appVersion();
// "YYYY-MM-DD" from build_number.txt; empty when it has none.
const char *appBuildDate();

} // namespace pingala
