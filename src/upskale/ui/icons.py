"""Bundle a few Breeze icons for systems without a freedesktop icon theme."""

from __future__ import annotations

import sys
from pathlib import Path

from PySide6.QtCore import Qt
from PySide6.QtGui import QGuiApplication, QIcon

ICONS = Path(__file__).parent / 'icons'


def configure_icons() -> None:
    """Make every ``icon.name`` the QML uses resolve, matching the color scheme.

    Linux desktops keep their own icon theme and fall back to the bundled one.
    Windows and macOS use the bundled theme outright, so their icons never mix
    with the partial sets Qt maps onto their native icon fonts. Breeze colors its
    icons per theme, so this picks the dark or light copy once, at startup.
    """
    dark = QGuiApplication.styleHints().colorScheme() == Qt.ColorScheme.Dark
    theme = 'breeze-dark' if dark else 'breeze'

    QIcon.setThemeSearchPaths([*QIcon.themeSearchPaths(), str(ICONS)])
    if sys.platform in {'win32', 'darwin'}:
        QIcon.setThemeName(theme)
    else:
        QIcon.setFallbackThemeName(theme)
