# Upskale

Upskale is a local image upscaler and resizer built with PySide6 and [ncnn](https://github.com/Tencent/ncnn). It enlarges images up to 4× using Real-ESRGAN (`realesr-general-x4v3`) on your GPU via Vulkan, falling back to the CPU when no Vulkan GPU is available.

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

Grab a build from [Releases](https://github.com/jedace07/upskale/releases). Packaged builds include the runtime and model, so Python isn't needed.

### Linux (Flatpak)

```sh
flatpak install ./upskale-x86_64.flatpak
```

### Windows

Run `upskale-windows-x86_64-setup.exe`.

### macOS (Apple silicon, macOS 14+)

Unzip `upskale-macos-arm64.zip` and move `Upskale.app` to Applications. The build is ad-hoc signed rather than notarized, so on first launch either allow it in **System Settings → Privacy & Security** or run:

```sh
xattr -dr com.apple.quarantine /Applications/Upskale.app
```

## Run from source

Needs Python 3.13 or 3.14 and [uv](https://docs.astral.sh/uv/):

```sh
uv sync
uv run upskale
```

On first launch, Upskale downloads and caches the 2.4 MB model automatically.

## Development

```sh
uv run ruff check
uv run ruff format --check
uv run pyright
uv run python scripts/smoke_test.py
```

Build and install the Flatpak locally:

```sh
flatpak run org.flatpak.Builder --force-clean --repo=repo build-dir flatpak/io.github.jedace07.Upskale.yaml
flatpak build-bundle repo upskale-x86_64.flatpak io.github.jedace07.Upskale
flatpak install ./upskale-x86_64.flatpak
```

Packaging scripts for Windows, macOS, and Linux tarballs live in [`scripts/`](scripts/).

## License

[Mozilla Public License 2.0](LICENSE).

The `realesr-general-x4v3` model is under the [BSD 3-Clause License](src/upskale/licenses/Real-ESRGAN.txt). Screenshots use photos from KDE Plasma wallpapers (LGPL-3.0) by Ian Hex, Martin Klapetek, Maciej Wiklo, and Dmitri Popov.
