#pragma once

namespace Upskale
{
// Make Qt's native Linux file dialogs use xdg-desktop-portal, before the application exists
void configureFilePortal();
}
