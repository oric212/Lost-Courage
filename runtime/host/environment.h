#pragma once
#include <cstdlib>

// Sets a variable of this program's environment; null or empty removes it. False when the system refuses.
inline bool setVariable(const char* name,const char* value) {
#ifdef _WIN32
    return !_putenv_s(name,value?value:"");
#else
    return !(value && *value?setenv(name,value,1):unsetenv(name));
#endif
}
