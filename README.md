# Upskale

Upskale is a local image upscaler and resizer built with Qt Quick, C++ and [ncnn](https://github.com/Tencent/ncnn). It enlarges images up to 4× using Real-ESRGAN (`realesr-general-x4v3`) on your GPU via Vulkan, falling back to the CPU when no Vulkan GPU is available.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="flatpak/screenshots/dark.png">
  <source media="(prefers-color-scheme: light)" srcset="flatpak/screenshots/light.png">
  <img alt="Upskale comparing an image with its 4× upscale" src="flatpak/screenshots/light.png">
</picture>

## Features

- Scale anywhere from 10% to 400% (1× and below uses Lanczos directly, no GPU needed)
- Batch queue with drag-and-drop and a before/after comparison preview
- Reads static PNG, JPEG, WebP, TIFF, and BMP (keeping EXIF orientation and alpha) and saves PNG without overwriting existing files
- Native styling for KDE (Kirigami), Windows (Fluent), macOS, and other Linux desktops (Fusion)

## Install

Grab the Flatpak from [Releases](https://github.com/jedace07/upskale/releases). It includes the model.

```sh
flatpak install ./upskale-x86_64.flatpak
```

There are no Windows or macOS packages, but Upskale [builds from source](#run-from-source) on both.

## Run from source

Upskale builds with CMake against Qt 6.11. The first configure downloads ncnn and the 2.4 MB model.

### Linux

The simplest way to get the right Qt on Linux is the KDE SDK:

```sh
flatpak install org.kde.Sdk//6.11
flatpak run --share=network --filesystem="$PWD" --command=sh org.kde.Sdk//6.11 -c \
  "cmake -S . -B build/cpp -G Ninja && cmake --build build/cpp"
flatpak run --socket=wayland --socket=fallback-x11 --device=dri --filesystem="$PWD" \
  --command=build/cpp/bin/upskale org.kde.Sdk//6.11
```

### Windows

You need Visual Studio 2022 with the **Desktop development with C++** workload, which includes CMake and Ninja, and Qt 6.11 for MSVC 2022 64-bit with the **Qt Image Formats** module, which reads WebP and TIFF. The [Qt Online Installer](https://www.qt.io/download-qt-installer-oss) installs Qt.

In an **x64 Native Tools Command Prompt for VS 2022**, build Upskale, install it into `dist`, and copy in the Qt it needs. Change `C:\Qt\6.11.3` to where your Qt is:

```bat
set QT=C:\Qt\6.11.3\msvc2022_64
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%QT%
cmake --build build
cmake --install build --prefix dist
%QT%\bin\windeployqt --release --qmldir src\qml --svg --no-compiler-runtime dist\Upskale.exe dist\upskale-worker.exe
dist\Upskale.exe
```

`dist` then runs on its own, including on other PCs. The GPU drivers provide Vulkan, and without it Upskale runs on the CPU.

### macOS

You need macOS 14 or newer, Xcode or its Command Line Tools, CMake and Ninja (for example `brew install cmake ninja`), and Qt 6.11 for macOS with the **Qt Image Formats** module, from the [Qt Online Installer](https://www.qt.io/download-qt-installer-oss). Change `~/Qt/6.11.3` to where your Qt is:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$HOME/Qt/6.11.3/macos"
cmake --build build
open build/bin/Upskale.app
```

The app loads Qt from your Qt installation, so it only runs on this Mac. To copy Qt into the bundle so it runs elsewhere:

```sh
~/Qt/6.11.3/macos/bin/macdeployqt build/bin/Upskale.app -qmldir=src/qml \
  -executable=build/bin/Upskale.app/Contents/MacOS/upskale-worker
```

macOS has no Vulkan of its own, so Upskale runs on the CPU unless it finds a driver. To use the GPU, install the [LunarG Vulkan SDK](https://vulkan.lunarg.com/sdk/home#mac) with its system-global option, which puts the Vulkan loader and MoltenVK in `/usr/local/lib`. On Apple silicon with macOS 26 or newer, starting Upskale from a terminal with `VULKAN_SDK` set to the SDK's `macOS` folder uses the SDK's KosmicKrisp driver instead:

```sh
VULKAN_SDK="$HOME/VulkanSDK/1.4.363.1/macOS" build/bin/Upskale.app/Contents/MacOS/Upskale
```

## Development

The C++ code follows `.clang-format` and `.clang-tidy`. Pass `-DUPSKALE_WERROR=ON` to treat compiler warnings as errors.

Check a build with the smoke test, which starts each QML shell and runs the worker on tiny jobs:

```sh
flatpak run --filesystem="$PWD" --command=python3 org.kde.Sdk//6.11 \
  scripts/smoke_test.py build/cpp/bin --shell kirigami --shell fusion --cpu
```

The Python scripts in [`scripts/`](scripts/) check builds and refresh the bundled icons. They only use Python's standard library, and [uv](https://docs.astral.sh/uv/) provides the linters that check them:

```sh
uv run ruff check
uv run ruff format --check
uv run pyright
```

Build and install the Flatpak locally:

```sh
flatpak run org.flatpak.Builder --force-clean --repo=repo build-dir flatpak/io.github.jedace07.Upskale.yaml
flatpak build-bundle repo upskale-x86_64.flatpak io.github.jedace07.Upskale
flatpak install ./upskale-x86_64.flatpak
```

## License

[Mozilla Public License 2.0](LICENSE).

The `realesr-general-x4v3` model is under the [BSD 3-Clause License](src/licenses/Real-ESRGAN.txt). Screenshots use photos from KDE Plasma wallpapers (LGPL-3.0) by Ian Hex, Martin Klapetek, Maciej Wiklo, and Dmitri Popov.
