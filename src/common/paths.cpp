#include "common/paths.hpp"

#include <QtEnvironmentVariables>

namespace Upskale
{
bool usesMacosSandbox()
{
#ifdef Q_OS_MACOS
    // macOS sets this in every sandboxed process, and development builds run without one
    return qEnvironmentVariableIsSet("APP_SANDBOX_CONTAINER_ID");
#else
    return false;
#endif
}
}
