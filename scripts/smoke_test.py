"""Check a built Upskale: QML startup in each shell, then the worker on tiny jobs.

Only the standard library is used, so this runs inside the Flatpak and beside the
Windows and macOS packages alike.
"""

from __future__ import annotations

import argparse
import json
import logging
import os
import struct
import subprocess
import sys
import zlib
from pathlib import Path
from tempfile import TemporaryDirectory
from typing import Any

logger = logging.getLogger(__name__)

EVENT_PREFIX = '@upskale@'

# One decoded line of the worker's protocol
type Event = dict[str, Any]

# A 16 by 12 test image, whose output size shows the requested scale was applied
SOURCE_SIZE = (16, 12)


def executables(directory: Path) -> tuple[Path, Path]:
    """Return the app and worker in a folder of installed binaries."""
    if sys.platform == 'win32':
        return directory / 'Upskale.exe', directory / 'upskale-worker.exe'
    if sys.platform == 'darwin':
        return directory / 'Upskale', directory / 'upskale-worker'
    return directory / 'upskale', directory / 'upskale-worker'


def png_chunk(kind: bytes, data: bytes) -> bytes:
    checksum = zlib.crc32(kind + data)
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', checksum)


def write_png(path: Path, size: tuple[int, int]) -> None:
    """Write a gray RGB PNG without needing an imaging library."""
    width, height = size
    rows = b''.join(b'\0' + b'\x80' * (width * 3) for _ in range(height))
    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)
    path.write_bytes(
        b'\x89PNG\r\n\x1a\n'
        + png_chunk(b'IHDR', header)
        + png_chunk(b'IDAT', zlib.compress(rows))
        + png_chunk(b'IEND', b'')
    )


def png_size(path: Path) -> tuple[int, int]:
    """Read a PNG's size from its header."""
    data = path.read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n' or data[12:16] != b'IHDR':
        msg = f'{path} is not a PNG.'
        raise RuntimeError(msg)
    width, height = struct.unpack('>II', data[16:24])
    return width, height


def run_worker(worker: Path, mode: str, request: dict[str, object] | None = None) -> list[Event]:
    """Run the worker in one mode and return its events, failing on a nonzero exit."""
    result = subprocess.run(
        [str(worker), f'--{mode}'],
        input=json.dumps(request) if request is not None else '',
        capture_output=True,
        text=True,
        timeout=300,
        check=False,
    )
    events: list[Event] = [
        json.loads(line.removeprefix(EVENT_PREFIX))
        for line in result.stdout.splitlines()
        if line.startswith(EVENT_PREFIX)
    ]
    if result.returncode:
        msg = f'The worker failed in --{mode}:\n{result.stdout}\n{result.stderr}'
        raise RuntimeError(msg)
    return events


def check_startup(app: Path, shells: list[str]) -> None:
    """Load the QML in each shell without starting setup."""
    for shell in shells:
        env = {**os.environ, 'UPSKALE_STARTUP_CHECK': '1', 'QT_QUICK_BACKEND': 'software'}
        # Linux CI has no display, while the Windows and macOS packages only ship their
        # native platform plugin, which is worth checking anyway
        if sys.platform == 'linux':
            env['QT_QPA_PLATFORM'] = 'offscreen'
        if shell:
            env['UPSKALE_SHELL'] = shell
        subprocess.run([str(app)], check=True, timeout=60, env=env)
        logger.info('QML loads in the %s shell', shell or 'default')


def check_setup(worker: Path) -> None:
    """Verify the bundled model and probe the CPU backend."""
    events = run_worker(worker, 'prepare-cpu')
    kinds = [event['event'] for event in events]
    if kinds != ['model_ready', 'runtime_ready'] or events[-1]['gpu']:
        msg = f'Unexpected setup events: {events}'
        raise RuntimeError(msg)
    logger.info('The model checks out and %s', events[-1].get('runtime_path'))


def check_job(worker: Path, directory: Path, backend: str | None) -> None:
    """Run one tiny job: a plain resize without a backend, else an upscale on it."""
    source = directory / 'smoke.png'
    write_png(source, SOURCE_SIZE)
    scale = 0.5 if backend is None else 2.0
    events = run_worker(
        worker,
        'job',
        {
            'images': [str(source)],
            'output_dir': str(directory / f'output-{backend or "resize"}'),
            'output_scale': scale,
            'allow_gpu': backend == 'gpu',
        },
    )

    saved = [event for event in events if event['event'] == 'saved']
    if len(saved) != 1 or events[-1] != {'event': 'complete', 'succeeded': 1, 'failed': 0}:
        msg = f'Unexpected job events: {events}'
        raise RuntimeError(msg)

    # The batch must stay on the backend asked for, so a GPU run may not fall back
    engines = [event['gpu'] for event in events if event['event'] == 'engine_ready']
    if backend is not None and engines != [backend == 'gpu']:
        msg = f'Expected one {backend} engine, got {engines}'
        raise RuntimeError(msg)

    expected = tuple(round(edge * scale) for edge in SOURCE_SIZE)
    if png_size(Path(saved[0]['output'])) != expected:
        msg = f'Expected a {expected} PNG from {saved[0]["output"]}'
        raise RuntimeError(msg)
    logger.info('A %gx job ran on %s', scale, backend or 'no backend')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bin_dir', type=Path, help='folder holding the app and the worker')
    parser.add_argument(
        '--shell',
        action='append',
        dest='shells',
        help='shell to load, repeatable; the platform default when none is given',
    )
    parser.add_argument('--cpu', action='store_true', help='also upscale on the CPU')
    parser.add_argument('--gpu', action='store_true', help='also upscale on the GPU')
    args = parser.parse_args()

    app, worker = executables(args.bin_dir)
    check_startup(app, args.shells or [''])
    check_setup(worker)
    with TemporaryDirectory(prefix='upskale-smoke-') as directory:
        check_job(worker, Path(directory), None)
        for backend, wanted in (('cpu', args.cpu), ('gpu', args.gpu)):
            if wanted:
                check_job(worker, Path(directory), backend)
    logger.info('Smoke tests passed')


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO, format='%(message)s')
    main()
