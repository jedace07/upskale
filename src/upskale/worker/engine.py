"""Model execution on Vulkan or the CPU through ncnn, independent of Qt and image files."""

from __future__ import annotations

import logging
import os
import platform
import sys
from dataclasses import dataclass
from importlib import import_module
from pathlib import Path
from typing import TYPE_CHECKING, Any, Self

import numpy as np

from upskale.paths import is_compiled

if TYPE_CHECKING:
    from types import TracebackType

    from upskale.core.imaging import FloatImage
    from upskale.core.models import ModelPaths

logger = logging.getLogger(__name__)

# Values returned by ncnn GpuInfo::type(); software Vulkan is slower than native CPU SIMD
GPU_TYPE_DISCRETE = 0
GPU_TYPE_INTEGRATED = 1
GPU_TYPE_VIRTUAL = 2
GPU_TYPE_CPU = 3

# KosmicKrisp uses Metal 4, which Apple introduced in macOS 26 on Apple silicon
MACOS_KOSMICKRISP_MIN_VERSION = 26
KOSMICKRISP_DYLIB = 'libvulkan_kosmickrisp.dylib'


class InferenceError(RuntimeError):
    """Model execution or backend initialization failed."""


@dataclass(frozen=True)
class Backend:
    """An ncnn execution target, either a hardware Vulkan GPU or the CPU."""

    name: str
    gpu: bool
    device_index: int | None = None


CPU = Backend('CPU', gpu=False)


def import_ncnn() -> Any:
    """Load the ncnn native module with an actionable installation error."""
    try:
        return import_module('ncnn')
    except ImportError as exc:
        raise InferenceError(_import_error_message(exc)) from exc


def _import_error_message(exc: ImportError) -> str:
    """Explain how to restore a working ncnn runtime for this kind of install."""
    if is_compiled():
        return (
            'The bundled ncnn runtime could not be loaded. Reinstall Upskale. '
            f'Native loader error: {exc}'
        )

    return (
        "ncnn could not be loaded. Run 'uv sync' to install the runtime. "
        f'Native loader error: {exc}'
    )


def _macos_major_version() -> int | None:
    """Return the macOS major version number, or None on other platforms."""
    if sys.platform != 'darwin':
        return None
    release = platform.mac_ver()[0]
    try:
        return int(release.split('.', 1)[0])
    except ValueError:
        return None


def _kosmickrisp_driver() -> Path | None:
    """Locate a bundled or installed KosmicKrisp ICD on Apple silicon macOS 26+."""
    if sys.platform != 'darwin' or platform.machine() != 'arm64':
        return None

    # Respect explicit Vulkan driver overrides from the environment
    if any(
        os.environ.get(var) for var in ('NCNN_VULKAN_DRIVER', 'VK_ICD_FILENAMES', 'VK_DRIVER_FILES')
    ):
        return None

    major = _macos_major_version()
    if major is None or major < MACOS_KOSMICKRISP_MIN_VERSION:
        return None

    candidates: list[Path] = []
    if is_compiled():
        # Bundled in Upskale.app/Contents/Frameworks beside MacOS/UpskaleWorker
        candidates.append(
            Path(sys.executable).resolve().parent.parent / 'Frameworks' / KOSMICKRISP_DYLIB
        )
    else:
        if sdk := os.environ.get('VULKAN_SDK'):
            candidates.append(Path(sdk) / 'lib' / KOSMICKRISP_DYLIB)
        candidates.extend(
            (
                Path('/opt/homebrew/lib') / KOSMICKRISP_DYLIB,
                Path('/usr/local/lib') / KOSMICKRISP_DYLIB,
            )
        )

    for candidate in candidates:
        if candidate.is_file():
            return candidate
    return None


def _pick_gpu_device(ncnn: Any) -> tuple[int, str] | None:
    """Select the preferred hardware Vulkan GPU, ignoring CPU software drivers."""
    count = int(ncnn.get_gpu_count())
    if count <= 0:
        return None

    default_index = int(ncnn.get_default_gpu_index())
    if 0 <= default_index < count:
        info = ncnn.get_gpu_info(default_index)
        if int(info.type()) != GPU_TYPE_CPU:
            return default_index, str(info.device_name()).strip()

    # Fall back to the highest-priority hardware device if the default is a CPU driver
    for preferred in (GPU_TYPE_DISCRETE, GPU_TYPE_INTEGRATED, GPU_TYPE_VIRTUAL):
        for index in range(count):
            info = ncnn.get_gpu_info(index)
            if int(info.type()) == preferred:
                return index, str(info.device_name()).strip()

    return None


def _init_gpu_backend(ncnn: Any) -> Backend:
    """Create a Vulkan instance when a hardware GPU is available.

    Invariant: a Vulkan instance remains open if and only if the returned
    backend has ``gpu=True``.
    """
    if kosmickrisp := _kosmickrisp_driver():
        logger.info('Trying KosmicKrisp Vulkan driver: %s', kosmickrisp)
        if int(ncnn.create_gpu_instance(str(kosmickrisp))) == 0:
            device = _pick_gpu_device(ncnn)
            if device is not None:
                return _vulkan_backend(*device)
            ncnn.destroy_gpu_instance()
        logger.info('KosmicKrisp unavailable, falling back to default Vulkan driver')

    if int(ncnn.create_gpu_instance()) != 0:
        return CPU

    device = _pick_gpu_device(ncnn)
    if device is None:
        ncnn.destroy_gpu_instance()
        return CPU

    return _vulkan_backend(*device)


def _vulkan_backend(device_index: int, device_name: str) -> Backend:
    """Build a displayable Vulkan backend descriptor for one physical GPU."""
    label = f'Vulkan ({device_name})' if device_name else 'Vulkan'
    return Backend(label, gpu=True, device_index=device_index)


def select_backend(ncnn: Any, *, allow_gpu: bool = True) -> Backend:
    """Probe Vulkan GPU availability and release the GPU context right away."""
    if not allow_gpu:
        return CPU

    backend = _init_gpu_backend(ncnn)
    if backend.gpu:
        # Release the probe context immediately so nothing holds a GPU handle
        ncnn.destroy_gpu_instance()
    return backend


def open_runner(model: ModelPaths, scale: int, *, allow_gpu: bool = True) -> NcnnRunner:
    """Load the model on Vulkan when a hardware GPU works, ending on the CPU."""
    ncnn = import_ncnn()
    if allow_gpu:
        backend = _init_gpu_backend(ncnn)
        if backend.gpu:
            try:
                return NcnnRunner(model, scale, backend, owns_gpu_instance=True)
            except InferenceError:
                logger.exception('%s could not load the model, using the CPU', backend.name)
                ncnn.destroy_gpu_instance()

    return NcnnRunner(model, scale, CPU)


class NcnnRunner:
    """Run a dynamic CHW RGB model through ncnn on Vulkan or the CPU."""

    def __init__(
        self,
        model: ModelPaths,
        scale: int,
        backend: Backend,
        *,
        owns_gpu_instance: bool = False,
    ) -> None:
        self.backend = backend
        self._ncnn = import_ncnn()
        self._scale = scale
        self._owns_gpu_instance = owns_gpu_instance
        self._closed = False

        net = self._ncnn.Net()
        net.opt.use_vulkan_compute = backend.gpu
        net.opt.num_threads = os.process_cpu_count() or 1
        if backend.gpu and backend.device_index is not None:
            net.set_vulkan_device(backend.device_index)

        if int(net.load_param(str(model.param))) != 0:
            net.clear()
            msg = f'{backend.name} could not load the model graph.'
            raise InferenceError(msg)

        if int(net.load_model(str(model.weights))) != 0:
            net.clear()
            msg = f'{backend.name} could not load the model weights.'
            raise InferenceError(msg)

        self._net = net
        self._input_name, self._output_name = self._validate_model()

    def _validate_model(self) -> tuple[str, str]:
        """Check that the loaded graph has exactly one input and one output blob."""
        input_names = list(self._net.input_names())
        output_names = list(self._net.output_names())
        if len(input_names) != 1 or len(output_names) != 1:
            self._net.clear()
            msg = 'The model must have exactly one image input and output.'
            raise InferenceError(msg)

        return str(input_names[0]), str(output_names[0])

    def _extract(self, mat_in: Any) -> FloatImage:
        """Run one forward pass and copy the output tensor out of ncnn."""
        with self._net.create_extractor() as extractor:
            if int(extractor.input(self._input_name, mat_in)) != 0:
                msg = f'{self.backend.name} rejected the input tile.'
                raise InferenceError(msg)
            code, mat_out = extractor.extract(self._output_name)
            if int(code) != 0:
                msg = f'{self.backend.name} failed to extract the output tile.'
                raise InferenceError(msg)
            return np.array(mat_out, dtype=np.float32, copy=True)

    def infer(self, pixels: FloatImage) -> FloatImage:
        """Execute one tile and validate its spatial scale and pixel values."""
        if self._closed:
            msg = 'Inference runner has already been closed.'
            raise InferenceError(msg)

        # Move channels first into a contiguous float32 CHW array in [0, 1]
        data = np.ascontiguousarray(pixels.transpose(2, 0, 1))
        mat_in = self._ncnn.Mat(data)

        try:
            raw = self._extract(mat_in)
        except InferenceError:
            raise
        except Exception as exc:
            msg = f'{self.backend.name} could not run the model: {exc}'
            raise InferenceError(msg) from exc

        # A wrong scale shows up here as a shape mismatch, not as garbage pixels
        height, width = pixels.shape[:2]
        expected = (3, height * self._scale, width * self._scale)
        if raw.shape != expected:
            msg = f'Model returned {raw.shape}; expected {expected}.'
            raise InferenceError(msg)

        result = raw.transpose(1, 2, 0)
        if not np.isfinite(result).all():
            msg = f'Model returned non-finite pixels on {self.backend.name}.'
            raise InferenceError(msg)

        return np.clip(result, 0, 1)

    def close(self) -> None:
        """Release the network before destroying the owned Vulkan instance."""
        if self._closed:
            return
        self._closed = True
        self._net.clear()
        if self._owns_gpu_instance:
            self._ncnn.destroy_gpu_instance()

    def __enter__(self) -> Self:
        return self

    def __exit__(
        self,
        _exc_type: type[BaseException] | None,
        _exc: BaseException | None,
        _traceback: TracebackType | None,
    ) -> None:
        self.close()
