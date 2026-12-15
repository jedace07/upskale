"""Isolated native inference process reporting typed events on stdout.

ncnn logs device details to stderr and a faulty GPU driver can crash native code.
Keeping it outside Qt's process preserves UI responsiveness and allows immediate cancel.
"""

from __future__ import annotations

import logging
import sys
import warnings
from functools import partial
from typing import TYPE_CHECKING

from PIL import Image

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
    encode,
)
from upskale.core.imaging import load_image, save_output, upscale_image
from upskale.core.macos_sandbox import check_sandbox_write_denied, resolve_bookmarks
from upskale.core.models import DEFAULT_MODEL, ensure_default_model
from upskale.paths import uses_macos_sandbox
from upskale.worker.engine import (
    CPU,
    InferenceError,
    NcnnRunner,
    import_ncnn,
    open_runner,
    select_backend,
)

if TYPE_CHECKING:
    from collections.abc import Sequence

    from upskale.core.models import ModelPaths

logger = logging.getLogger(__name__)

USAGE = (
    'Expected --prepare, --prepare-cpu, --check-bundle, or --job with the request JSON on stdin.'
)


def emit(event: WorkerEvent) -> None:
    """Write one event, starting a fresh line in case native code left one unfinished."""
    print('\n' + encode(event), flush=True)


def run_batch(request: UpscaleRequest) -> int:
    """Process a batch sequentially and report individual failures honestly."""
    request.output_dir.mkdir(parents=True, exist_ok=True)

    # Downscaling and plain resizing never need the model, so only load it to enlarge
    model: ModelPaths | None = None
    runner: NcnnRunner | None = None
    try:
        if request.output_scale > 1:
            model = prepare_model()
            emit(Status(message='Preparing enhancement…'))
            runner = open_runner(model, DEFAULT_MODEL.scale, allow_gpu=request.allow_gpu)
            _announce(runner)

        failed = 0
        for index, path in enumerate(request.images):
            emit(Started(index=index, source=path))

            # One bad image must not stop the batch, so it is reported and skipped
            try:
                image = load_image(path)
                result, runner = _upscale(image, runner, model, request, index)
                destination = save_output(
                    result, path, request.output_dir, request.output_scale, request.staging_path
                )
            except Exception as exc:
                logger.exception('Failed to upscale %s', path)
                failed += 1
                emit(ImageError(index=index, message=str(exc)))
            else:
                emit(
                    Saved(
                        index=index,
                        source=path,
                        output=destination,
                        output_scale=request.output_scale,
                    )
                )

        emit(Complete(succeeded=len(request.images) - failed, failed=failed))
        return 1 if failed else 0
    finally:
        if runner is not None:
            runner.close()


def _upscale(
    image: Image.Image,
    runner: NcnnRunner | None,
    model: ModelPaths | None,
    request: UpscaleRequest,
    index: int,
) -> tuple[Image.Image, NcnnRunner | None]:
    """Resize one image, moving to the CPU if the GPU fails, and return the runner to keep."""
    resize = partial(
        upscale_image,
        scale=DEFAULT_MODEL.scale,
        output_scale=request.output_scale,
        tile_size=request.tile_size,
        padding=request.padding,
        progress=partial(_tile_progress, index),
    )

    try:
        result = resize(image, runner)
    except InferenceError:
        if runner is None or model is None or not runner.backend.gpu:
            raise

        # A GPU that fails mid-batch stays out of it, this image and the rest use the CPU
        logger.exception('%s failed, finishing the batch on the CPU', runner.backend.name)
        runner.close()
        runner = NcnnRunner(model, DEFAULT_MODEL.scale, CPU)
        _announce(runner)
        result = resize(image, runner)

    return result, runner


def _announce(runner: NcnnRunner) -> None:
    """Tell the desktop app which backend the batch now runs on."""
    emit(EngineReady(backend=runner.backend.name, gpu=runner.backend.gpu))


def prepare_model() -> ModelPaths:
    """Install or verify the default model, reporting download progress."""
    paths = ensure_default_model(
        progress=lambda done, total: emit(ModelDownload(done=done, total=total))
    )
    emit(ModelReady())

    return paths


def probe_runtime(*, allow_gpu: bool = True) -> None:
    """Load ncnn and report the backend batches will start on, Vulkan if a GPU initializes."""
    ncnn = import_ncnn()
    backend = select_backend(ncnn, allow_gpu=allow_gpu)
    emit(RuntimeReady(backend=backend.name, gpu=backend.gpu, runtime_path=ncnn.__file__))


def _tile_progress(index: int, done: int, total: int) -> None:
    emit(Progress(index=index, done=done, total=total))


def run(arguments: Sequence[str]) -> int:
    """Run one worker mode and return the process exit code."""
    match list(arguments):
        case ['--prepare']:
            prepare_model()
            probe_runtime()
            return 0

        # Setup again after the GPU crashed or hung, without touching it
        case ['--prepare-cpu']:
            prepare_model()
            probe_runtime(allow_gpu=False)
            return 0

        case ['--check-bundle'] if uses_macos_sandbox():
            check_sandbox_write_denied()
            ensure_default_model()
            import_ncnn()
            emit(ModelReady())
            return 0

        # The request arrives on stdin, which has no length limit unlike argv
        case ['--job']:
            request = UpscaleRequest.model_validate_json(sys.stdin.buffer.read())
            if uses_macos_sandbox():
                with resolve_bookmarks(request.sandbox_bookmarks):
                    return run_batch(request)
            return run_batch(request)

        case _:
            raise ValueError(USAGE)


def main() -> int:
    """Run the mode named on the command line, reporting any failure as an event."""
    # Logs go to stderr so stdout carries only events and any unexpected native output
    logging.basicConfig(level=logging.INFO, stream=sys.stderr)

    # Refuse decompression bombs outright instead of only warning about them
    warnings.simplefilter('error', Image.DecompressionBombWarning)

    # This is the process boundary, so the desktop app must hear of every failure
    try:
        return run(sys.argv[1:])
    except Exception as exc:
        logger.exception('Worker failed')
        emit(Error(message=str(exc)))
        return 1
