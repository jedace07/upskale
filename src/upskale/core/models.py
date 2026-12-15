"""Install the pinned default enhancement model automatically and verify its bytes."""

from __future__ import annotations

import hashlib
import os
import sys
from dataclasses import dataclass
from importlib.resources import files
from pathlib import Path
from tempfile import NamedTemporaryFile
from typing import IO, TYPE_CHECKING
from urllib.error import URLError
from urllib.request import Request, urlopen

from upskale.paths import data_dir, is_compiled
from upskale.version import application_version

if TYPE_CHECKING:
    from collections.abc import Callable


@dataclass(frozen=True)
class ModelFile:
    """Immutable provenance and integrity metadata for one downloadable model file."""

    suffix: str
    url: str
    sha256: str
    size: int


@dataclass(frozen=True)
class ModelArtifact:
    """Immutable provenance and integrity metadata for a downloadable ncnn model."""

    name: str
    param: ModelFile
    weights: ModelFile
    scale: int

    @property
    def digest(self) -> str:
        """Short version tag derived from the weights digest."""
        return self.weights.sha256[:12]

    @property
    def param_filename(self) -> str:
        """Cache filename for the graph file, versioned by digest."""
        return f'{self.name}-{self.digest}{self.param.suffix}'

    @property
    def weights_filename(self) -> str:
        """Cache filename for the weights file, versioned by digest."""
        return f'{self.name}-{self.digest}{self.weights.suffix}'

    @property
    def license_filename(self) -> str:
        """Filename for the model's license text beside the cached files."""
        return f'{self.name}-{self.digest}.license.txt'

    @property
    def total_size(self) -> int:
        """Combined byte size of both files for download progress."""
        return self.param.size + self.weights.size


@dataclass(frozen=True)
class ModelPaths:
    """Verified local paths to an ncnn model's param and weights files."""

    param: Path
    weights: Path


_MODEL_BASE_URL = (
    'https://raw.githubusercontent.com/upscayl/custom-models/'
    '500e6a0e8d60b1bf89c685391ef464f3b909b786/models'
)

DEFAULT_MODEL = ModelArtifact(
    name='realesr-general-x4v3',
    param=ModelFile(
        suffix='.param',
        url=f'{_MODEL_BASE_URL}/RealESRGAN_General_x4_v3.param',
        sha256='22174924330297357434ad21ed0af7f4b820008d2a502b492754d130d4142714',
        size=5_019,
    ),
    weights=ModelFile(
        suffix='.bin',
        url=f'{_MODEL_BASE_URL}/RealESRGAN_General_x4_v3.bin',
        sha256='85ee266b632a765a725425ba6a5620c088c8aa2939a03063b2d83b3462724cc1',
        size=2_435_272,
    ),
    scale=4,
)

# Download in small chunks so progress updates stay smooth
DOWNLOAD_CHUNK = 64 * 1024

# Hash cached files in larger chunks, there is no progress to report
HASH_CHUNK = 1024 * 1024


class ModelInstallError(RuntimeError):
    """The default model could not be downloaded or verified."""


def ensure_default_model(
    *,
    directory: Path | None = None,
    progress: Callable[[int, int], None] | None = None,
) -> ModelPaths:
    """Return a verified model, downloading once into persistent user storage.

    Downloads use a unique scratch file, pinned HTTPS URLs, exact byte limits,
    and SHA-256 validation before publication. A verified cached model works
    offline. Concurrent instances may download twice but only publish valid bytes.
    """
    artifact = DEFAULT_MODEL

    # Packaged builds ship the model and never download one
    if (bundled := _bundled_directory(directory)) is not None:
        return _bundled_model(bundled, artifact)

    directory = directory if directory is not None else data_dir() / 'models'
    paths = ModelPaths(
        param=directory / artifact.param_filename,
        weights=directory / artifact.weights_filename,
    )
    entries = ((artifact.param, paths.param), (artifact.weights, paths.weights))

    # Every cached file is re-hashed on reuse, so a damaged copy is replaced
    try:
        directory.mkdir(parents=True, exist_ok=True)
        missing = [
            (spec, target)
            for spec, target in entries
            if not (target.is_file() and _valid_file(target, spec))
        ]
        if missing:
            _install_files(missing, directory / artifact.license_filename, progress)
    except (OSError, URLError) as exc:
        msg = f'Could not install the enhancement model: {exc}. Check your connection and retry.'
        raise ModelInstallError(msg) from exc
    return paths


def _bundled_directory(directory: Path | None) -> Path | None:
    """Where a packaged build ships the model, unless the caller chose a directory."""
    if directory is not None:
        return None

    # The Flatpak sets this, the standalone builds keep models next to the executable
    if configured := os.environ.get('UPSKALE_MODEL_DIR'):
        return Path(configured)
    return Path(sys.executable).parent / 'models' if is_compiled() else None


def _bundled_model(directory: Path, artifact: ModelArtifact) -> ModelPaths:
    """Return the shipped model, which must never be replaced by a download."""
    paths = ModelPaths(
        param=directory / artifact.param_filename,
        weights=directory / artifact.weights_filename,
    )

    try:
        valid = (
            paths.param.is_file()
            and _valid_file(paths.param, artifact.param)
            and paths.weights.is_file()
            and _valid_file(paths.weights, artifact.weights)
        )
    except OSError as exc:
        msg = 'Could not read the bundled enhancement model.'
        raise ModelInstallError(msg) from exc

    if not valid:
        msg = 'The bundled enhancement model is damaged. Reinstall Upskale.'
        raise ModelInstallError(msg)
    return paths


def _install_files(
    missing: list[tuple[ModelFile, Path]],
    license_destination: Path,
    progress: Callable[[int, int], None] | None,
) -> None:
    """Download every missing model file with combined progress and write the license."""
    total = sum(spec.size for spec, _ in missing)
    offset = 0
    if progress:
        progress(0, total)

    for spec, destination in missing:
        base = offset

        def report(done: int, _size: int, *, start: int = base) -> None:
            if progress is not None:
                progress(start + done, total)

        _download_file(spec, destination, report if progress is not None else None)
        offset += spec.size

    # The model's license travels with it
    license_file = files('upskale') / 'licenses' / 'Real-ESRGAN.txt'
    license_text = license_file.read_text(encoding='utf-8')
    license_destination.write_text(license_text, encoding='utf-8')


def _download_file(
    spec: ModelFile, destination: Path, progress: Callable[[int, int], None] | None
) -> None:
    """Fetch one file into a scratch file beside the destination and publish once verified.

    The scratch file is removed on every exit; after a successful rename it is
    already gone, which NamedTemporaryFile tolerates.
    """
    with NamedTemporaryFile(
        dir=destination.parent, prefix='.model-', suffix='.part', delete_on_close=False
    ) as stream:
        _receive(spec, stream, progress)
        stream.close()

        # Renaming within one directory is atomic, so the file appears complete or not at all
        Path(stream.name).replace(destination)


def _receive(
    spec: ModelFile, stream: IO[bytes], progress: Callable[[int, int], None] | None
) -> None:
    """Stream the pinned URL into ``stream``, enforcing HTTPS, the exact size and digest."""
    if not spec.url.startswith('https://'):
        msg = f'Refusing to download the model over a non-HTTPS URL: {spec.url}'
        raise ModelInstallError(msg)

    request = Request(spec.url, headers={'User-Agent': f'Upskale/{application_version()}'})  # ruff: ignore[suspicious-url-open-usage] - checked above
    digest = hashlib.sha256()
    count = 0

    with urlopen(request, timeout=30) as response:  # ruff: ignore[suspicious-url-open-usage] - checked above
        # A redirect could otherwise quietly downgrade the connection
        if response.geturl().split(':', 1)[0] != 'https':
            msg = 'The model download was redirected to a non-HTTPS URL.'
            raise ModelInstallError(msg)

        # Stop as soon as the size is exceeded instead of filling the disk
        while chunk := response.read(DOWNLOAD_CHUNK):
            count += len(chunk)
            if count > spec.size:
                msg = 'The model download exceeded its expected size.'
                raise ModelInstallError(msg)

            digest.update(chunk)
            stream.write(chunk)
            if progress:
                progress(count, spec.size)

    if count != spec.size or digest.hexdigest() != spec.sha256:
        msg = 'The model download failed its integrity check. Please retry.'
        raise ModelInstallError(msg)


def _valid_file(path: Path, spec: ModelFile) -> bool:
    """Check a file's size, then its digest, against the expected model file."""
    # The size check is free and catches most partial or wrong files
    if path.stat().st_size != spec.size:
        return False

    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(HASH_CHUNK), b''):
            digest.update(chunk)

    return digest.hexdigest() == spec.sha256
