"""Check QML startup and the image worker, adding real inference on request."""

from __future__ import annotations

import argparse
import logging
import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image

from upskale.core.config import UpscaleRequest
from upskale.core.events import Complete, EngineReady, Saved, decode
from upskale.worker.engine import import_ncnn

logger = logging.getLogger(__name__)


def check_runtime() -> None:
    """Confirm ncnn loads and can construct a network offline without touching a GPU."""
    ncnn = import_ncnn()
    net = ncnn.Net()
    net.clear()


def check_worker(directory: Path, *, backend: str | None) -> None:
    """Run one tiny job: a plain resize without a backend, else an upscale on it."""
    source = directory / 'smoke.png'
    size = (16, 12)
    scale = 0.5 if backend is None else 2.0
    Image.new('RGB', size, (128, 128, 128)).save(source)
    request = UpscaleRequest(
        images=(source,),
        output_dir=directory / 'output',
        output_scale=scale,
        allow_gpu=backend == 'gpu',
    )
    result = subprocess.run(
        [sys.executable, '-m', 'upskale', '--worker', '--job'],
        input=request.model_dump_json(),
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    events = [event for line in result.stdout.splitlines() if (event := decode(line)) is not None]
    saved = [event for event in events if isinstance(event, Saved)]
    if result.returncode or len(saved) != 1 or events[-1] != Complete(succeeded=1, failed=0):
        msg = f'Worker smoke test failed:\n{result.stdout}\n{result.stderr}'
        raise RuntimeError(msg)

    # The batch must have stayed on the backend asked for, a GPU run may not fall back
    engines = [event for event in events if isinstance(event, EngineReady)]
    if backend is not None and [engine.gpu for engine in engines] != [backend == 'gpu']:
        msg = f'Expected one {backend} engine, got {engines}'
        raise RuntimeError(msg)
    with Image.open(saved[0].output) as output:
        if output.format != 'PNG' or output.size != tuple(round(edge * scale) for edge in size):
            msg = f'Unexpected image format or size: {output.format}, {output.size}'
            raise RuntimeError(msg)
        output.load()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpu', action='store_true', help='also run a real CPU inference tile')
    parser.add_argument('--gpu', action='store_true', help='also run a real GPU inference tile')
    args = parser.parse_args()
    check_runtime()
    # Check each non-Kirigami shell that can run on this host's Qt Quick styles
    shell_checks: list[tuple[str | None, str | None]] = (
        [('fusion', 'Fusion'), ('windows', 'FluentWinUI3'), ('macos', 'Fusion')]
        if sys.platform == 'linux'
        else [(None, None)]
    )
    for shell, style in shell_checks:
        env = {
            **os.environ,
            'UPSKALE_STARTUP_CHECK': '1',
            'QT_QPA_PLATFORM': 'offscreen',
            'QT_QUICK_BACKEND': 'software',
        }
        if shell is not None:
            env['UPSKALE_SHELL'] = shell
        if style is not None:
            env['QT_QUICK_CONTROLS_STYLE'] = style
        subprocess.run([sys.executable, '-m', 'upskale'], check=True, timeout=30, env=env)
    with TemporaryDirectory(prefix='upskale-smoke-') as directory:
        check_worker(Path(directory), backend=None)
        backends = [name for name, wanted in (('cpu', args.cpu), ('gpu', args.gpu)) if wanted]
        for backend in backends:
            check_worker(Path(directory), backend=backend)
    extra = f' (with {" and ".join(backends).upper()} inference)' if backends else ''
    logger.info('Smoke tests passed%s', extra)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO)
    main()
