"""Per-user storage and runtime environment checks shared by the GUI and workers."""

from __future__ import annotations

import sys
from typing import TYPE_CHECKING

from platformdirs import user_data_path

if TYPE_CHECKING:
    from pathlib import Path

APP_DIRECTORY = 'upskale'
MACOS_WORKER = 'UpskaleWorker'


def is_compiled() -> bool:
    """Whether this module is running inside the Nuitka application."""
    return '__compiled__' in globals()


def uses_macos_sandbox() -> bool:
    """Whether the packaged macOS app needs App Sandbox file grants."""
    return sys.platform == 'darwin' and is_compiled()


def data_dir() -> Path:
    """Return persistent application data without depending on Qt."""
    return user_data_path(APP_DIRECTORY, appauthor=False)
