"""The desktop application: owns the session and the interface and wires them together."""

from __future__ import annotations

import logging
import os
import sys
from pathlib import Path

from PySide6.QtCore import QSettings, QTimer
from PySide6.QtGui import QGuiApplication, QIcon, QWindow

from upskale.core.events import Error, ModelReady, WorkerEvent
from upskale.core.macos_sandbox import check_sandbox_write_denied
from upskale.logic.session import Session
from upskale.logic.settings import Settings
from upskale.logic.worker_host import WorkerHost
from upskale.paths import is_compiled, uses_macos_sandbox
from upskale.ui.dialogs import configure_file_portal
from upskale.ui.icons import configure_icons
from upskale.ui.shell import (
    Shell,
    choose_shell,
    configure_style,
    create_application,
    uses_fusion_style,
)
from upskale.ui.view import Ui
from upskale.version import application_version

# Some desktops default to fonts too small for the dense queue layout
MIN_FONT_SIZE = 12
logger = logging.getLogger(__name__)


class Upskale:
    """Hold every long-lived part of the desktop process.

    Parts receive this object so they can reach each other. The session never
    touches ``ui``: it reports changes through signals the interface connects to.
    Constructors may only use parts built before them.
    """

    def __init__(
        self,
        *,
        settings: QSettings | None = None,
        shell: Shell = Shell.FUSION,
        start_setup: bool = True,
    ) -> None:
        # Order matters, each part may use the ones above it
        self.settings = Settings(settings)
        self.worker = WorkerHost()
        self.session = Session(self)
        self.ui = Ui(self, shell)

        # Start setup once the event loop runs, so the window appears first
        if start_setup:
            QTimer.singleShot(0, self.session.prepare)

    def shutdown(self) -> None:
        """Reap the worker and persist preferences; safe to call more than once."""
        self.worker.shutdown()
        self.session.save_settings()


def _check_packaged_worker(qt: QGuiApplication, worker: WorkerHost) -> int:
    """Start the signed helper and load its bundled runtime without probing a GPU."""
    check_sandbox_write_denied()
    ready = False

    def receive(event: WorkerEvent) -> None:
        nonlocal ready
        if isinstance(event, ModelReady):
            ready = True
        elif isinstance(event, Error):
            logger.error('%s', event.message)

    def finish(code: int, cancelled: bool, _crashed: bool) -> None:
        qt.exit(0 if ready and not cancelled and code == 0 else 1)

    worker.received.connect(receive)
    worker.diagnostic.connect(logger.error)
    worker.finished.connect(finish)
    QTimer.singleShot(0, lambda: worker.start('check-bundle'))
    QTimer.singleShot(30_000, lambda: qt.exit(1))
    result = qt.exec()
    worker.shutdown()
    return result


def run() -> int:
    """Launch the native-styled Qt Quick shell with portal file dialogs on Linux."""
    sandboxed = uses_macos_sandbox()
    if sandboxed:
        os.environ['QV4_FORCE_INTERPRETER'] = '1'

    # The portal theme and the style must be configured before the QGuiApplication exists
    configure_file_portal()
    configure_style()
    shell = choose_shell()

    qt = create_application(sys.argv)
    qt.setOrganizationName('Upskale')
    qt.setApplicationName('Upskale')
    qt.setApplicationDisplayName('Upskale')
    qt.setApplicationVersion(application_version())

    # Windows ships its icon next to the executable
    if is_compiled() and not sandboxed:
        qt.setWindowIcon(QIcon(str(Path(sys.executable).with_name('Upskale.ico'))))

    # Native styles keep their platform typography; Fusion gets a readable floor on Linux
    if uses_fusion_style():
        font = qt.font()
        font.setPointSizeF(max(MIN_FONT_SIZE, font.pointSizeF()))
        qt.setFont(font)
    configure_icons()

    # Packaging checks that QML loads without starting model setup
    startup_check = os.environ.get('UPSKALE_STARTUP_CHECK') == '1'
    app = Upskale(shell=shell, start_setup=not startup_check)
    engine = app.ui.load()

    # No root object means the QML failed to load, the errors are already logged
    if not engine.rootObjects():
        app.shutdown()
        return 1

    if startup_check:
        qt.setQuitOnLastWindowClosed(False)
        for window in engine.rootObjects():
            if isinstance(window, QWindow):
                window.close()
        return _check_packaged_worker(qt, app.worker) if sandboxed else 0

    qt.aboutToQuit.connect(app.shutdown)
    return qt.exec()
