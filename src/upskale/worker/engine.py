"""Model execution on the GPU or the CPU, kept independent of Qt and image file handling."""

from __future__ import annotations

import logging
import os
import sys
from dataclasses import dataclass
from importlib import import_module
from typing import TYPE_CHECKING, Any

import numpy as np

from upskale.paths import is_compiled
from upskale.worker.runtime import activate_local_runtime

if TYPE_CHECKING:
    from upskale.core.imaging import FloatImage

logger = logging.getLogger(__name__)

# MNN's session mode that keeps the chosen backend primary instead of falling back to CPU
BACKEND_PRIMARY_MODE = 8

# For GPU backends MNN reads numThread as tuning flags, this one is its wide tuning
GPU_TUNING_WIDE = 4


class InferenceError(RuntimeError):
    """Model execution or backend initialization failed."""


@dataclass(frozen=True)
class Backend:
    """An MNN forward type the runner can execute the model on."""

    name: str
    forward_type: int
    gpu: bool


CPU = Backend('CPU', 0, gpu=False)
METAL = Backend('Metal', 1, gpu=True)
OPENCL = Backend('OpenCL', 3, gpu=True)


def import_mnn() -> Any:
    """Load the optional native runtime with an actionable installation error."""
    try:
        activate_local_runtime()
        return import_module('MNN')
    except ImportError as exc:
        raise InferenceError(_import_error_message(exc)) from exc


def _import_error_message(exc: ImportError) -> str:
    """Explain how to get a working runtime on this kind of install."""
    if is_compiled():
        return (
            'The bundled MNN runtime could not be loaded. Reinstall Upskale. '
            f'Native loader error: {exc}'
        )

    return (
        "MNN could not be loaded. Run 'uv run python scripts/build_mnn.py' "
        'to build the runtime. '
        f'Native loader error: {exc}'
    )


def gpu_backend() -> Backend:
    """Select Metal on macOS and OpenCL elsewhere, without a user setting."""
    return METAL if sys.platform == 'darwin' else OPENCL


def gpu_available(mnn: Any) -> bool:
    """Probe runtime creation, including driver availability.

    MNN.nn does not expose a capability query. The legacy Interpreter static
    method is used only for this check; inference uses the maintained nn API.
    """
    runtime, supported = mnn.Interpreter.createRuntime(({'backend': gpu_backend().forward_type},))
    available = bool(supported[0])

    # Release the probe runtime right away, it holds a GPU context
    del runtime

    return available


def select_backend(mnn: Any, *, allow_gpu: bool = True) -> Backend:
    """Prefer the platform's GPU backend and fall back to the CPU when it cannot start."""
    if allow_gpu and gpu_available(mnn):
        return gpu_backend()
    return CPU


def open_runner(model_path: str, scale: int, *, allow_gpu: bool = True) -> MnnRunner:
    """Load the model on the best backend that works, ending on the CPU."""
    mnn = import_mnn()
    backend = select_backend(mnn, allow_gpu=allow_gpu)

    # The probe can pass while the model still fails to load on a broken driver
    if backend.gpu:
        try:
            return MnnRunner(model_path, scale, backend)
        except InferenceError:
            logger.exception('%s could not load the model, using the CPU', backend.name)

    return MnnRunner(model_path, scale, CPU)


class MnnRunner:
    """Run a dynamic NCHW RGB model with MNN's Module/RuntimeManager API."""

    def __init__(self, model_path: str, scale: int, backend: Backend) -> None:
        self.backend = backend
        import_mnn()
        self._expr = import_module('MNN.expr')
        self._scale = scale

        # The CPU uses every core this process may run on, a GPU takes tuning flags instead
        threads = GPU_TUNING_WIDE if backend.gpu else os.process_cpu_count() or 1
        nn = import_module('MNN.nn')

        # MNN's default precision: FP32 on x86 CPUs, FP16 where a GPU supports it
        self._runtime = nn.create_runtime_manager(
            ({'backend': backend.forward_type, 'numThread': threads},)
        )
        if backend.gpu:
            self._runtime.set_mode(BACKEND_PRIMARY_MODE)

        # Empty name lists let MNN discover the model's single input and output
        self._module = nn.load_module_from_file(
            model_path, [], [], runtime_manager=self._runtime, shape_mutable=True
        )
        if self._module is None:
            msg = f'{backend.name} could not load the model.'
            raise InferenceError(msg)
        self._input_format = self._validate_model(model_path)

    def _validate_model(self, model_path: str) -> Any:
        """Check the model takes one float RGB batch, and return its input format."""
        info = self._module.get_info()
        graph = self._expr.load_as_dict(model_path)
        inputs, _ = self._expr.get_inputs_and_outputs(graph)

        input_names, output_names = info['inputNames'], info['outputNames']
        if len(input_names) != 1 or len(output_names) != 1 or len(inputs) != 1:
            msg = 'The model must have exactly one image input and output.'
            raise InferenceError(msg)

        if input_names[0] not in inputs or output_names[0] not in graph:
            msg = 'The model input and output tensors were not found in the model.'
            raise InferenceError(msg)

        source = inputs[input_names[0]]
        if len(source.shape) != 4 or source.shape[1] != 3:
            msg = 'The model must accept a batch of three-channel RGB images.'
            raise InferenceError(msg)

        if source.dtype != self._expr.float:
            msg = 'The model must accept float32 pixels normalized to 0–1.'
            raise InferenceError(msg)

        return source.data_format

    def infer(self, pixels: FloatImage) -> FloatImage:
        """Execute one tile and validate its spatial scale and pixel values."""
        expr = self._expr

        # Add the batch axis and move channels first
        data = np.ascontiguousarray(pixels.transpose(2, 0, 1)[None])
        value = expr.const(data, list(data.shape), expr.NCHW, expr.float)
        value = expr.convert(value, self._input_format)

        # A failing backend surfaces as an arbitrary error or a missing output
        try:
            output = self._module.forward(value)
            result = np.asarray(expr.convert(output, expr.NHWC).read(), dtype=np.float32)
        except Exception as exc:
            msg = f'{self.backend.name} could not run the model: {exc}'
            raise InferenceError(msg) from exc

        # A wrong scale shows up here as a shape mismatch, not as garbage pixels
        height, width = pixels.shape[:2]
        expected = (1, height * self._scale, width * self._scale, 3)
        if result.shape != expected:
            msg = f'Model returned {result.shape}; expected {expected}.'
            raise InferenceError(msg)

        if not np.isfinite(result).all():
            msg = f'Model returned non-finite pixels on {self.backend.name}.'
            raise InferenceError(msg)

        return np.clip(result[0], 0, 1)
