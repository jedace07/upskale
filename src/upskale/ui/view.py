"""Load the Qt Quick interface for a running application."""

from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING

from PySide6.QtCore import QUrl
from PySide6.QtQml import QQmlApplicationEngine

from upskale.logic.image_queue import PREVIEW_PROVIDER
from upskale.ui.controller import AppController
from upskale.ui.preview import PreviewProvider

if TYPE_CHECKING:
    from upskale.application import Upskale
    from upskale.ui.shell import Shell

QML = Path(__file__).parent / 'qml'


class Ui:
    """Own the QML view model and create engines that display it in the chosen shell."""

    def __init__(self, app: Upskale, shell: Shell) -> None:
        self.app = app
        self.shell = shell
        self.controller = AppController(app)

    def load(self) -> QQmlApplicationEngine:
        """Load the shell's window around the shared views with the typed view model."""
        engine = QQmlApplicationEngine()

        # The engine owns the controller so QML never outlives its view model
        self.controller.setParent(engine)

        engine.addImportPath(str(QML))
        engine.addImageProvider(PREVIEW_PROVIDER, PreviewProvider())
        engine.setInitialProperties({'controller': self.controller})
        engine.load(QUrl.fromLocalFile(str(QML / 'shells' / self.shell.filename)))

        return engine
