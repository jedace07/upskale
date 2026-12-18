"""Choose the window shell around the shared views and the Qt Quick Controls style."""

from __future__ import annotations

import logging
import os
import sys
from enum import StrEnum
from pathlib import Path

from PySide6.QtCore import QLibraryInfo
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuickControls2 import QQuickStyle

logger = logging.getLogger(__name__)

# Overrides detection, for trying a shell outside the environment it targets
SHELL_VARIABLE = 'UPSKALE_SHELL'


class Shell(StrEnum):
    """A top-level window tailored to one platform's Qt Quick Controls style."""

    KIRIGAMI = 'kirigami'
    FUSION = 'fusion'
    WINDOWS = 'windows'
    MACOS = 'macos'

    @property
    def filename(self) -> str:
        """Name of the shell's QML file in ``qml/shells``."""
        return _SHELL_FILES[self]


_SHELL_FILES = {
    Shell.KIRIGAMI: 'KirigamiShell.qml',
    Shell.FUSION: 'Fusion.qml',
    Shell.WINDOWS: 'Windows.qml',
    Shell.MACOS: 'MacOS.qml',
}


def kirigami_available() -> bool:
    """Report whether Kirigami was built for the Qt this process runs on.

    Only the running Qt's own QML directory counts. A Kirigami found through
    ``QML_IMPORT_PATH`` may belong to another Qt, and loading it next to the
    PySide6 wheel's Qt crashes the process.
    """
    imports = Path(QLibraryInfo.path(QLibraryInfo.LibraryPath.QmlImportsPath))
    return (imports / 'org' / 'kde' / 'kirigami' / 'qmldir').is_file()


def choose_shell() -> Shell:
    """Pick the shell from the environment override or from the running platform."""
    requested = os.environ.get(SHELL_VARIABLE, '')
    if requested:
        try:
            shell = Shell(requested)
        except ValueError:
            logger.warning('Ignoring unknown %s value %r', SHELL_VARIABLE, requested)
        else:
            return shell

    if kirigami_available():
        return Shell.KIRIGAMI
    if sys.platform == 'win32':
        return Shell.WINDOWS
    if sys.platform == 'darwin':
        return Shell.MACOS
    return Shell.FUSION


def configure_style() -> None:
    """Select the platform's native Qt Quick Controls style before any QML loads.

    A style given through ``QT_QUICK_CONTROLS_STYLE`` wins. Each platform names
    its Qt Quick style explicitly so packaged apps fail startup checks instead
    of quietly falling back to the Basic style.
    """
    if os.environ.get('QT_QUICK_CONTROLS_STYLE'):
        return

    if kirigami_available():
        style = 'org.kde.desktop'
    elif sys.platform == 'win32':
        style = 'FluentWinUI3'
    elif sys.platform == 'darwin':
        style = 'macOS'
    else:
        style = 'Fusion'

    QQuickStyle.setStyle(style)


def uses_kde_style() -> bool:
    """Whether controls are drawn by KDE's desktop style, which follows the desktop's fonts."""
    return QQuickStyle.name() == 'org.kde.desktop'


def uses_fusion_style() -> bool:
    """Whether controls are drawn by Qt's Fusion style on non-KDE Linux desktops."""
    return QQuickStyle.name() == 'Fusion'


def create_application(arguments: list[str]) -> QGuiApplication:
    """Create the Qt application the selected style needs.

    KDE's desktop style draws its controls with a widget style such as Breeze,
    which only a QApplication provides; without one it falls back to Fusion.
    Every other style needs only a QGuiApplication.
    """
    if uses_kde_style():
        # Imported here, so the Windows and macOS packages never need QtWidgets
        from PySide6.QtWidgets import QApplication

        return QApplication(arguments)

    return QGuiApplication(arguments)
