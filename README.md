# Upskale

Upskale is a local image upscaler and resizer for Linux built with Kirigami, C++, and [ncnn](https://github.com/Tencent/ncnn). It enlarges images up to 4× using Real-ESRGAN (`realesr-general-x4v3`) on your GPU via Vulkan, falling back to the CPU when no Vulkan GPU is available.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="flatpak/screenshots/dark.png">
  <source media="(prefers-color-scheme: light)" srcset="flatpak/screenshots/light.png">
  <img alt="Upskale comparing an image with its 4× upscale" src="flatpak/screenshots/light.png">
</picture>

## Features

- Scale anywhere from 10% to 400% (1× and below uses Lanczos directly, no GPU needed)
- Batch queue with drag-and-drop and a before/after comparison preview
- Reads static PNG, JPEG, WebP, TIFF, and BMP (keeping EXIF orientation and alpha) and saves PNG without overwriting existing files
- Native KDE Kirigami interface

## Install

Grab the Flatpak from [Releases](https://github.com/jedace07/upskale/releases). It includes the model.

```sh
flatpak install ./upskale-x86_64.flatpak
```

## Run from source

Upskale builds with CMake against Qt 6.12 and Kirigami on Linux. The first configure downloads ncnn and the 2.4 MB model.

The simplest way to get the right Qt and Kirigami is the KDE SDK:

```sh
flatpak install org.kde.Sdk//6.12
flatpak run --share=network --filesystem="$PWD" --command=sh org.kde.Sdk//6.12 -c \
  "cmake -S . -B build/cpp -G Ninja && cmake --build build/cpp"
flatpak run --socket=wayland --socket=fallback-x11 --device=dri --filesystem="$PWD" \
  --command=build/cpp/bin/upskale org.kde.Sdk//6.12
```

## Development

The C++ code follows `.clang-format` and `.clang-tidy`. Pass `-DUPSKALE_WERROR=ON` to treat compiler warnings as errors.

Run the unit and smoke tests through CTest:

```sh
flatpak run --filesystem="$PWD" --command=sh org.kde.Sdk//6.12 -c \
  "ctest --test-dir build/cpp --output-on-failure"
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
