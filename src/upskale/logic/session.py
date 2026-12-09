"""Queue, batch and setup state for one desktop session, independent of the UI."""

from __future__ import annotations

import math
import time
from pathlib import Path
from typing import TYPE_CHECKING

from PySide6.QtCore import QObject, QStandardPaths, Signal

from upskale.core.config import UpscaleRequest
from upskale.core.events import (
    Complete,
    EngineReady,
    Error,
    ImageError,
    ModelDownload,
    ModelReady,
    Progress,
    RuntimeReady,
    Saved,
    Started,
    Status,
    WorkerEvent,
)
from upskale.core.imaging import SUPPORTED_SUFFIXES
from upskale.core.macos_sandbox import share_job_paths
from upskale.logic.image_queue import EntryState, ImageQueue, QueueEntry
from upskale.paths import is_source_checkout, uses_macos_sandbox

if TYPE_CHECKING:
    from upskale.application import Upskale

# Limits on preferences, which mirror the choices the interface offers
TILE_SIZES = frozenset({32, 64, 128, 256, 512})
MIN_SCALE, MAX_SCALE = 0.1, 4.0
MAX_PADDING = 128

# Defaults for a first launch or for a stored value that is out of range
DEFAULT_TILE_SIZE = 128
DEFAULT_PADDING = 16

# Enough history to diagnose a failure without the log growing forever
MAX_LOG_LINES = 500


class Session(QObject):
    """Own the queue, preferences and worker lifecycle; notify the UI through signals.

    ``stateChanged`` covers busy, status and readiness, ``selectionChanged`` the
    selected image and its result, ``settingsChanged`` the user preferences and
    ``diagnosticsChanged`` the log.
    """

    stateChanged = Signal()
    settingsChanged = Signal()
    selectionChanged = Signal()
    diagnosticsChanged = Signal()

    def __init__(self, app: Upskale) -> None:
        super().__init__()
        self.app = app

        self.queue = ImageQueue(self)
        self.queue.changed.connect(self.stateChanged)

        app.worker.received.connect(self.handle_event)
        app.worker.diagnostic.connect(self.log)
        app.worker.finished.connect(self.handle_finished)

        # Setup and batch progress
        self.request: UpscaleRequest | None = None
        self.preparing = False
        self.model_ready = False
        self.runtime_ready = False

        # Where batches run; a GPU that crashes or fails is dropped until setup is retried
        self.backend = ''
        self.gpu = False

        # Queue row of each image in the running request, which may skip finished rows
        self._rows: tuple[int, ...] = ()
        self.progress = 0.0
        self.indeterminate = False
        self._start_time = 0.0

        # Tells a clean exit apart from a worker that died without saying why
        self._terminal_event = False

        # What the interface shows
        self.selected = -1
        self.has_error = False
        self.status = self.tr('Ready')
        self.logs: list[str] = []

        self._load_settings()

    def _load_settings(self) -> None:
        """Restore preferences, replacing anything out of range with its default."""
        settings = self.app.settings

        if uses_macos_sandbox():
            container_data = QStandardPaths.writableLocation(
                QStandardPaths.StandardLocation.AppLocalDataLocation
            )
            self._output = str(Path(container_data) / 'Upscaled')
        else:
            pictures = QStandardPaths.writableLocation(
                QStandardPaths.StandardLocation.PicturesLocation
            )
            self._output = settings.get('output', str(Path(pictures or Path.home()) / 'Upscaled'))

        tile = settings.get('tileSize', DEFAULT_TILE_SIZE)
        self._tile = tile if tile in TILE_SIZES else DEFAULT_TILE_SIZE

        padding = settings.get('padding', DEFAULT_PADDING)
        self._padding = padding if 0 <= padding <= MAX_PADDING else DEFAULT_PADDING

        scale = settings.get('outputScale', MAX_SCALE)
        self._output_scale = scale if MIN_SCALE <= scale <= MAX_SCALE else MAX_SCALE

    def save_settings(self) -> None:
        """Persist the user's preferences."""
        settings = self.app.settings
        if not uses_macos_sandbox():
            settings.set('output', self._output)
        settings.set('tileSize', self._tile)
        settings.set('padding', self._padding)
        settings.set('outputScale', self._output_scale)

    # Derived state

    @property
    def busy(self) -> bool:
        """Whether a worker is running, for setup or a batch."""
        return self.app.worker.running

    @property
    def can_edit(self) -> bool:
        """Whether the queue and preferences may change; setup does not lock them."""
        return not self.busy or self.preparing

    @property
    def can_start(self) -> bool:
        """Whether a batch can start; resizing at or below 1x needs no model or GPU."""
        return (
            not self.busy
            and self.queue.count > 0
            and bool(self._output.strip())
            and (self._output_scale <= 1 or (self.model_ready and self.runtime_ready))
        )

    @property
    def selected_entry(self) -> QueueEntry | None:
        """The queue entry shown in the comparison view, if any."""
        return self.queue.entries[self.selected] if self.selected >= 0 else None

    @property
    def output_path(self) -> Path:
        """The output folder as an absolute path."""
        return Path(self._output).expanduser().resolve()

    # Preferences, which ignore invalid values and changes while a batch runs

    @property
    def output_directory(self) -> str:
        """The output folder exactly as the user entered it."""
        return self._output

    @output_directory.setter
    def output_directory(self, value: str) -> None:
        if self.can_edit and value != self._output:
            self._output = value
            self.settingsChanged.emit()
            self.stateChanged.emit()

    @property
    def output_scale(self) -> float:
        """Requested output size relative to the source, from 0.1x to 4x."""
        return self._output_scale

    @output_scale.setter
    def output_scale(self, value: float) -> None:
        valid = math.isfinite(value) and MIN_SCALE <= value <= MAX_SCALE
        if self.can_edit and valid and value != self._output_scale:
            self._output_scale = value
            self.settingsChanged.emit()
            self.stateChanged.emit()

    @property
    def tile_size(self) -> int:
        """Inference tile edge in pixels."""
        return self._tile

    @tile_size.setter
    def tile_size(self, value: int) -> None:
        if self.can_edit and value in TILE_SIZES:
            self._tile = value
            self.settingsChanged.emit()

    @property
    def padding(self) -> int:
        """Overlap around each tile, which hides seams."""
        return self._padding

    @padding.setter
    def padding(self, value: int) -> None:
        if self.can_edit and 0 <= value <= MAX_PADDING:
            self._padding = value
            self.settingsChanged.emit()

    # Queue

    def select(self, row: int) -> None:
        """Select an image for before/after comparison, or -1 for none."""
        if -1 <= row < self.queue.count and row != self.selected:
            self.selected = row
            self.selectionChanged.emit()

    def add_paths(self, paths: list[Path]) -> None:
        """Expand folders non-recursively and append supported images."""
        if not self.can_edit:
            return

        try:
            candidates = [
                child.expanduser().resolve()
                for path in paths
                for child in (sorted(path.iterdir()) if path.is_dir() else [path])
            ]
            images = [
                path
                for path in candidates
                if path.is_file() and path.suffix.lower() in SUPPORTED_SUFFIXES
            ]
        except OSError as exc:
            self.report_error(self.tr('Could not add images: {error}').format(error=exc))
            return

        # A drop the app cannot read would otherwise do nothing at all
        if paths and not images:
            self.report_error(self.tr('No supported images were found.'))
            return

        self.queue.append(images)

        # Show the first image straight away so the comparison view is not empty
        if self.selected < 0 and self.queue.count:
            self.select(0)

        self.status = (
            self.tr('1 image ready')
            if self.queue.count == 1
            else self.tr('{count} images ready').format(count=self.queue.count)
        )
        self.has_error = False
        self.stateChanged.emit()

    def remove_selected(self) -> None:
        """Remove the selected image without deleting its files."""
        if not self.can_edit or self.selected < 0:
            return

        # Deselect first so nothing reads the row while it is being removed
        row = self.selected
        self.selected = -1
        self.queue.remove(row)

        # Move to the next image, or the new last one if the last was removed
        self.select(min(row, self.queue.count - 1))
        self.selectionChanged.emit()

    def clear_queue(self) -> None:
        """Clear the queue without deleting source or output files."""
        if self.can_edit:
            self.selected = -1
            self.queue.clear()
            self.selectionChanged.emit()

    # Worker runs

    def prepare(self, *, cpu: bool = False) -> None:
        """Install the default model and probe the backend in the worker, the GPU unless told."""
        if self.busy:
            return

        self.preparing = True
        self.runtime_ready = False
        self._terminal_event = False
        self.has_error = False
        self.status = self.tr('Setting up…')

        self.app.worker.start('prepare-cpu' if cpu else 'prepare')
        self.stateChanged.emit()

    def start_batch(self) -> None:
        """Snapshot the queue and preferences, then start the worker on them."""
        if self.can_start:
            self._start_job(tuple(range(self.queue.count)))

    def _start_job(self, rows: tuple[int, ...]) -> None:
        """Start the worker on these queue rows with the current preferences."""
        # Resolving the output folder or validating the request can still fail here
        try:
            images = tuple(self.queue.entries[row].path for row in rows)
            output = self.output_path
            bookmarks = share_job_paths(images, output) if uses_macos_sandbox() else ()
            request = UpscaleRequest(
                images=images,
                output_dir=output,
                output_scale=self._output_scale,
                tile_size=self._tile,
                padding=self._padding,
                allow_gpu=self.gpu,
                sandbox_bookmarks=bookmarks,
            )
        except (OSError, ValueError) as exc:
            self.report_error(str(exc))
            return

        self.request = request
        self._rows = rows
        self.preparing = False
        self._terminal_event = False
        self.has_error = False

        for row in rows:
            self.queue.update_entry(row, state=EntryState.QUEUED)
        self.selectionChanged.emit()

        # Indeterminate until the first tile reports, loading the model takes a moment
        self.progress = 0.0
        self.indeterminate = True
        self.status = (
            self.tr('Resizing images…')
            if request.output_scale <= 1
            else self.tr('Loading the model…')
        )
        self._start_time = time.monotonic()

        self.app.worker.start('job', request)
        self.stateChanged.emit()

    def cancel(self) -> None:
        """Stop the native worker immediately."""
        self.app.worker.cancel()

    def handle_event(self, event: WorkerEvent) -> None:
        """Apply one event reported by the worker."""
        match event:
            case ModelDownload(done=done, total=total):
                self.progress = done / total
                self.indeterminate = False
                self.status = self.tr('Downloading the enhancement model…')

            case ModelReady():
                self.model_ready = True

            case RuntimeReady(backend=backend, gpu=gpu, runtime_path=runtime_path):
                self._apply_runtime(backend, gpu, runtime_path)

            case EngineReady(backend=backend, gpu=gpu):
                self._apply_engine(backend, gpu)

            case Status(message=message):
                self.status = message

            case Started(index=index, source=source):
                self.queue.update_entry(self._rows[index], state=EntryState.PROCESSING)
                self.status = self.tr('Processing {name}…').format(name=source.name)

            case Progress(index=index, done=done, total=total) if self.request:
                self._show_progress(index, done, total, len(self.request.images))

            case Saved(index=index, output=output, output_scale=output_scale):
                self.queue.update_entry(
                    self._rows[index],
                    state=EntryState.DONE,
                    output=output,
                    output_scale=output_scale,
                )
                self.log(f'Saved: {output}')
                self.selectionChanged.emit()

            case ImageError(index=index, message=message):
                self.queue.update_entry(self._rows[index], state=EntryState.FAILED, error=message)
                self.log(message)

            case Error(message=message):
                self._terminal_event = True
                self._set_error(message)
                if self.preparing:
                    self.runtime_ready = False

            case Complete(succeeded=succeeded, failed=failed):
                self._terminal_event = True
                self.progress = 1.0
                self.indeterminate = False
                self.has_error = failed > 0
                self.status = self.tr('Finished · {saved} saved · {failed} failed').format(
                    saved=succeeded, failed=failed
                )

            case Progress():
                # Progress without a batch belongs to a run that already finished
                pass

        self.stateChanged.emit()

    def _apply_runtime(self, backend: str, gpu: bool, runtime_path: str | None) -> None:
        """Record the probed backend, which ends a setup run; the CPU always works."""
        self._terminal_event = True
        self.runtime_ready = True
        self.backend = backend
        self.gpu = gpu
        self.status = self.tr('Ready')

        if gpu:
            self.log(f'GPU runtime: ready, using {backend}')
        else:
            self.log('GPU runtime: unavailable, upscaling runs on the CPU')
            if is_source_checkout():
                self.log('For a GPU runtime, run: uv run python scripts/build_mnn.py')

        if runtime_path:
            self.log(f'MNN runtime: {runtime_path}')

    def _apply_engine(self, backend: str, gpu: bool) -> None:
        """Record the backend a batch runs on, dropping a GPU it had to leave."""
        if self.gpu and not gpu:
            self.log(f'{self.backend} failed during the batch, continuing on the CPU')
        self.backend = backend
        self.gpu = gpu

    def handle_finished(self, code: int, cancelled: bool, crashed: bool) -> None:
        """Settle the queue and clean up after the worker exits."""
        self.indeterminate = False

        # Native code that crashed or hung on the GPU gets the same run again on the CPU
        if crashed and self._recover_on_cpu():
            return

        if cancelled:
            self.status = (
                self.tr('Setup cancelled')
                if self.preparing
                else self.tr('Cancelled. Finished images were saved.')
            )
        elif not self._terminal_event:
            self._set_error(self.tr('The worker stopped unexpectedly. See diagnostics.'))
            self.log(f'Worker exit code: {code}')

        if self.request:
            self._settle_batch(self.request, cancelled=cancelled)

        self.request = None
        self.preparing = False
        self.selectionChanged.emit()
        self.stateChanged.emit()

    def _recover_on_cpu(self) -> bool:
        """Restart a setup or batch that the GPU brought down, and report whether it did."""
        if self.preparing:
            # Only the GPU probe runs native code once the model is in place
            if not self.model_ready or self.app.worker.mode != 'prepare':
                return False

            self._drop_gpu()
            self.preparing = False
            self.prepare(cpu=True)
            return True

        request = self.request
        if request is None or not request.allow_gpu or request.output_scale <= 1:
            return False

        # Finished images keep their results, the rest run again from the start
        unfinished = tuple(
            row
            for row in self._rows
            if self.queue.entries[row].state in {EntryState.QUEUED, EntryState.PROCESSING}
        )
        if not unfinished:
            return False

        self._drop_gpu()
        self._settle_batch(request, cancelled=False)
        self.request = None
        self._start_job(unfinished)
        return self.request is not None

    def _drop_gpu(self) -> None:
        """Stop using the GPU until setup is retried."""
        self.log(f'{self.backend or "The GPU"} crashed or stopped responding, using the CPU')
        self.gpu = False
        self.backend = 'CPU'

    def _settle_batch(self, request: UpscaleRequest, *, cancelled: bool) -> None:
        """Mark images the worker never finished and remove its scratch file."""
        unfinished = EntryState.CANCELLED if cancelled else EntryState.NOT_COMPLETED
        for row, entry in enumerate(self.queue.entries):
            if entry.state in {EntryState.QUEUED, EntryState.PROCESSING}:
                self.queue.update_entry(row, state=unfinished)

        # A killed worker cannot clean up after itself
        try:
            request.staging_path.unlink(missing_ok=True)
        except OSError as exc:
            self.log(f'Could not remove scratch output: {exc}')

    # Messages

    def report_error(self, message: str) -> None:
        """Show an error in the status bar and the diagnostics log."""
        self._set_error(message)
        self.stateChanged.emit()

    def log(self, message: str) -> None:
        """Append text to the diagnostics log, keeping the most recent lines."""
        self.logs.extend(message.rstrip().splitlines())
        del self.logs[:-MAX_LOG_LINES]
        self.diagnosticsChanged.emit()

    def _set_error(self, message: str) -> None:
        self.status = message
        self.has_error = True
        self.log(message)

    def _show_progress(self, index: int, done: int, total: int, images: int) -> None:
        """Turn tile progress into overall progress and a time estimate."""
        self.indeterminate = False
        self.progress = (index + done / total) / images

        # Assume the rest of the batch runs at the average speed so far
        elapsed = time.monotonic() - self._start_time
        remaining = elapsed * (1 - self.progress) / self.progress

        self.status = self.tr(
            'Image {current} of {total} · about {seconds} seconds remaining'
        ).format(current=index + 1, total=images, seconds=max(1, round(remaining)))
