#pragma once

namespace Upskale
{
// Whether this process runs inside the macOS App Sandbox, as the packaged app does
[[nodiscard]] bool usesMacosSandbox();
}
