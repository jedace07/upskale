# Upskale

A PySide6 / Qt Quick desktop image upscaler using MNN with OpenCL and Metal backends. The app
installs its default **Real-ESRGAN General 4×** enhancement model automatically.
There is no model file picker or manual model configuration.

Downloads for the current version are on the
[releases page](https://github.com/jedace07/upskale/releases).

The runtime automatically selects Metal on macOS and OpenCL on Linux and Windows,
and falls back to the CPU when the GPU backend cannot start or fails; backend
selection is internal. The macOS package targets Apple silicon.

## Run

Python 3.13 is selected by `.python-version`, matching the KDE Flatpak runtime
the app is moving to. Python 3.14 still works; Python 3.15 support is deferred
until MNN publishes a compatible wheel. Use
[uv](https://docs.astral.sh/uv/) to manage the environment. The runtime build
helper supports Linux, Windows x64 with MSVC, and Apple silicon Macs with Xcode.

For Windows, download and run `upskale-windows-x86_64-setup.exe`. The installer
installs Upskale for the current user under `%LOCALAPPDATA%\Programs\Upskale`,
creates Start menu and desktop shortcuts, and registers an uninstaller in Windows
Settings. Launch **Upskale** from the Start menu. The app includes its dependencies,
the OpenCL runtime and the enhancement model; Python is not required.
A GPU driver with OpenCL makes upscaling faster, but is not required. The installer displays the full
**Mozilla Public License 2.0** and installs its text alongside the application.

```bash
uv sync
uv run upskale
```

On first launch, the app downloads and verifies the 4.9 MB default model. It
shows download progress and caches the model for offline use. Add images,
choose the output size and folder, and upscale. GPU acceleration is automatic.
Without a usable GPU, upscaling runs on the CPU, and the status bar says so.
Use **Retry setup** in **Diagnostics** to retry model installation and check the runtime again.

On a fresh development machine, build the GPU runtime once:

```bash
uv run python scripts/build_mnn.py
uv run upskale
```

The build needs `git`, `cmake`, `ninja`, a C++ compiler and internet access. It
uses uv-managed Python development headers and a separate build environment.
Compilation can take several minutes; `--jobs 4` limits parallel compilation.
Ninja is found on `PATH` as `ninja` or `ninja-build`; pass `--ninja PATH` to use
a different one. Neither root privileges nor system-wide library modifications
are required.

On Windows, install Visual Studio 2022 Build Tools with **Desktop development
with C++** and a Windows SDK, plus uv, Git, CMake and Ninja. Open the **x64 Native
Tools Command Prompt for VS 2022**, change to the repository directory, then run:

```bat
uv sync
uv run python scripts/build_mnn.py --jobs 4
uv run upskale
```

Use x64 Python 3.13 and the x64 toolchain. The helper builds OpenCL support
into a static MNN runtime and installs the Python extension for the app; the
standard MNN wheel is not a substitute for this GPU build. Install current GPU
drivers providing OpenCL. A separate OpenCL SDK is not
required. Qt uses its native Windows file dialogs.

The runtime is installed in the user's application data directory, separately
from `.venv`. Normal `uv sync` does not remove it. The app prefers this runtime
on subsequent worker launches, including after retrying setup from Diagnostics.
Rebuilding checks that the new runtime imports before switching to it, then
removes runtimes from earlier builds.
Changing Python minor versions requires rebuilding for that Python ABI.

## Default model

The app uses `realesr-general-x4v3`, a compact general-purpose Real-ESRGAN model
by Xintao Wang, converted to MNN in
[Lucchetto/Real-ESRGAN-models](https://github.com/Lucchetto/Real-ESRGAN-models/tree/mnn).
The download is pinned to conversion commit
`095c5d0cf5ae6bd23e7d6b046cac5f63e8b4ecc8`:

- Size: 4,865,320 bytes.
- SHA-256: `4a8999e30500cd550cc807b53a6af8153390aa39bdc61b2fe53b20c2141dc442`.
- Native enlargement: 4× width and height.
- RGB, float32, 0–1 pixel values, with MNN's packed input tensor layout.

Downloads use a scratch file and are published only after verifying the exact
size and SHA-256. Every reuse checks the cached file's integrity. Corrupt files
are downloaded again; valid files work offline. No images are uploaded. The
[Real-ESRGAN license](src/upskale/licenses/Real-ESRGAN.txt) is included
and copied alongside the downloaded model.

On Linux, persistent files normally live under
`~/.local/share/upskale/`: `models/` for weights and `runtimes/` for
per-Python native packages. XDG application-data overrides are respected.
On Windows the same data lives under `%LOCALAPPDATA%\upskale\`.

## Interface and native file selection

The interface uses Qt Quick Controls in each platform's native style and follows
the system's light or dark color scheme. It has a thumbnail queue and an
asynchronous before/after preview. Narrow windows move settings into a drawer, and
advanced tile controls are loaded on demand. Ctrl+O opens the image chooser.
Arrow keys navigate the queue, and Delete removes the selected queue entry without
deleting its files.

The style is `org.kde.desktop` where Kirigami is installed alongside the running
Qt, as in the Flatpak, `FluentWinUI3` on Windows and `macOS` on macOS. Other
Linux systems get Qt's default, Fusion. `QT_QUICK_CONTROLS_STYLE` overrides the
choice. Icons come from the desktop's icon theme by name. Windows and macOS have
none, so the app bundles the few Breeze icons it uses, in light and dark
variants, and Linux falls back to them for names its theme lacks.

On Linux, the app selects Qt's `xdgdesktopportal` platform theme before creating
`QGuiApplication`. QML `FileDialog` and `FolderDialog` use the native
`org.freedesktop.portal.FileChooser` API for image selection, folder import, and
output-folder selection. Qt handles the asynchronous response and the transient
window parent, including Wayland. This selects the portal for this process only.

Qt includes the portal plugin, both in the PySide6 wheel and in the KDE Flatpak
runtime; the desktop needs a running
`xdg-desktop-portal` service and an appropriate backend, such as
`xdg-desktop-portal-kde` or `xdg-desktop-portal-gnome`. When native dialogs are
unavailable Qt can use its QML fallback; a missing plugin is logged.

The `upskale` package, in `src/upskale`, is split by responsibility:

- `core/` holds pure logic shared by both processes, with no Qt: the request
  model, image tiling, model download, and the typed worker events.
- `worker/` is the inference process: MNN loading and the batch runner.
- `logic/` is the desktop process's state, using QtCore only: the `Session`
  (queue, preferences, batch and setup lifecycle), the image list model, typed
  settings, and the `WorkerHost` that runs and talks to the worker.
- `ui/` is everything Qt Quick touches: the `AppController` view model, the
  preview image provider, and the QML sources.

`application.py` holds `Upskale`, which owns the settings, worker host, session
and interface, and passes itself to each part. The session never calls into the
interface; it emits signals that the view model forwards to QML.

Native inference runs in a separate child process, so a crashing GPU driver
cannot take the app down and a batch can be cancelled even inside a native call.
When the GPU backend fails, the work moves to the CPU, and the GPU stays unused
until **Retry setup**. Setup probes the GPU and reports the CPU when it cannot
start. A batch whose GPU fails to load the model, or returns broken pixels,
continues on the CPU in the same worker. When native code crashes or the probe
hangs, the desktop app repeats setup without the GPU, or reruns the unfinished
images of the batch on the CPU.
The desktop app sends the batch request as JSON on the worker's stdin, and the
worker reports one JSON event per line on stdout. MNN prints its own logs to
the same stream, so event lines carry a prefix and all other output goes to the
diagnostics panel. Both sides share the pydantic models in `core/events.py`.

In `ui/qml/`, the `Upskale.Views` module in `Upskale/Views/` holds the views
every window shares: the comparison, queue, status, diagnostics, drop area and
file pickers, plus the plain shell's workspace and settings. They use plain Qt
Quick Controls and `palette`, never Kirigami, and take spacing and status colors
from the `Tokens` singleton. `AppActions` defines every command once, with its
text, icon and enabled state, and `ScaleChoices` holds the size and tiling
choices every settings layout offers.

A shell in `ui/qml/shells/` builds the window around those views, and
`ui/shell.py` chooses it at startup. `Kirigami.qml` is a Kirigami
`ApplicationWindow` laid out like other KDE apps, with its own views in
`shells/kde/`: panes edge to edge with separators instead of boxes, the image
on the view background, a `PlaceholderMessage` before any image is added, and
settings as a `FormLayout` beside the content or, in narrow windows, in an
overlay drawer. Page actions sit in the toolbar, diagnostics in its overflow
menu and in a Kirigami dialog. KDE's style draws controls with a widget style
such as Breeze, so this shell runs in a `QApplication`. It binds
`Tokens` to `Kirigami.Units` and `Kirigami.Theme`, and maps the window palette
onto the Kirigami color scheme. It is chosen only when Kirigami was built for the
Qt the process runs on, as in the Flatpak; Kirigami found through
`QML_IMPORT_PATH` next to the PySide6 wheel's Qt would crash. Everywhere else,
`Plain.qml` is a Qt Quick Controls `ApplicationWindow` with toolbars and drawers.
`UPSKALE_SHELL=plain` or `kirigami` overrides detection.

## Features and limits

- Batch file/folder import, drag and drop, and original/result comparison.
- Output size presets from 0.25× to 4×, plus custom 10–400% sizing in 1% steps.
  The default remains 4×. Scales above 1× use the 4× enhancement model followed
  by Lanczos resizing to the chosen dimensions. At 1× or below, images are
  resized directly without enhancement, model installation, or a GPU.
  Dimensions round to the nearest pixel, with a minimum of one pixel per side.
- Padded tile inference, configurable tile size/padding, progress and cancellation.
- GPU inference with automatic CPU fallback. Inference on a 16-thread desktop CPU
  is about 8× slower than on an RTX 3080, though saving large PNGs narrows the
  gap for whole batches.
- A separate native inference process, preserving Qt responsiveness.
- Static PNG, JPEG, WebP, TIFF and BMP input; 8-bit RGB/RGBA PNG output.
- EXIF orientation and alpha preservation. Alpha uses Lanczos interpolation.
- Filenames reflect the chosen scale, such as `photo_1.5x.png` or `photo_0.5x.png`.
  Existing files are preserved: `photo_4x.png`, `photo_4x_1.png`, etc.

Folder import is non-recursive. Animated/multipage images are rejected. Outputs
are published atomically with exclusive hard links; on file systems without them,
such as FAT32 and exFAT, they are copied to a new file instead, which still never
overwrites an existing one. Completed outputs survive cancellation; the
current output scratch file is removed. Force-killing the entire application can
leave hidden scratch files. An interrupted model download is never treated as an
installed model, but can leave an unused `.model-*.part` file.

Tiling bounds GPU intermediate memory; the complete images still occupy host
RAM. Smaller tiles help with GPU memory pressure. Padding reduces seams but is
not a guarantee of full-frame equivalence. Previews are limited to 2048 pixels
per side. RGB color profiles are retained without explicit color conversion;
non-RGB input profiles are dropped after Pillow's RGB conversion. HDR, video
and scales above 4× are not supported.

## Flatpak

The YAML manifest is `flatpak/io.github.jedace07.Upskale.yaml`. It uses the
KDE 6.11 runtime with Python 3.13 and takes PySide6 from the
`io.qt.PySide.BaseApp` base app, which is built against the runtime's Qt, so
the app and the KDE frameworks share one Qt. The runtime branch therefore sets
the Flatpak's Qt, PySide6 and Python versions; `uv.lock` sets them everywhere
else. The build drops the base app's unused WebEngine and development files,
builds the pinned MNN runtime with OpenCL, and bundles the verified enhancement
model. The other Python dependencies are downloaded from the pinned sources in
`flatpak/python-dependencies.yaml`. Upskale, those dependencies, MNN and the
model install in their own `/app/upskale` tree, which `flatpak/upskale.sh`
starts through `PYTHONPATH`. That tree is the Linux release tarball FlatPark's
package uses, as described under [FlatPark](#flatpark).

`flatpak/python-dependencies.yaml` and `flatpak/uv.yaml` are generated. After
changing `uv.lock`, `.python-version` or the `uv_build` requirement, regenerate
them with:

```bash
uv run python scripts/flatpak_dependencies.py
```
The build bootstraps a pinned uv executable from `flatpak/uv.yaml` and uses
`uv pip install` to install into `/app`; compilation and installation run offline.

Use the Flatpak-packaged builder. From the repository root, install it from
Flathub, then build and install. The builder installs the required runtime
and SDK system-wide:

```bash
flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.flatpak.Builder
flatpak run org.flatpak.Builder --system --install-deps-from=flathub --force-clean --jobs=4 \
  --repo=flatpak-repo --install flatpak-build flatpak/io.github.jedace07.Upskale.yaml
flatpak run io.github.jedace07.Upskale
```

All build dependencies and the resulting app use the system installation.
Omit `--install` to build and export locally without installing the app. The
manifest includes Python 3.13 wheels for x86_64 and aarch64. To export a
single-file bundle after building:

```bash
flatpak build-bundle --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo \
  flatpak-repo upskale-x86_64.flatpak io.github.jedace07.Upskale
```

`flatpak/io.github.jedace07.Upskale.metainfo.xml` holds the AppStream metadata
shown by software centers. Add a `<release>` entry to it for each version bump.
Its screenshots, in `flatpak/screenshots/`, show real 4× results of photos from
KDE's Plasma wallpapers, licensed under the LGPL-3.0: Evening Glow by Ian Hex,
Fallen Leaf by Martin Klapetek, By the Water by Maciej Wiklo and Colorful Cups
by Dmitri Popov. Check the metadata with Flathub's linter:

```bash
flatpak run --command=flatpak-builder-lint org.flatpak.Builder appstream flatpak/io.github.jedace07.Upskale.metainfo.xml
```

The repository lint expects icons and screenshots mirrored the way Flathub's
builders store them, so lint a separate build made with the screenshot options.
That build points software centers at Flathub's media server, where Upskale's
files do not exist yet, so never install or bundle it:

```bash
flatpak run org.flatpak.Builder --system --install-deps-from=flathub --force-clean --jobs=4 \
  --mirror-screenshots-url=https://dl.flathub.org/media/ --compose-url-policy=full \
  --repo=flatpak-lint-repo flatpak-lint-build flatpak/io.github.jedace07.Upskale.yaml
flatpak run --command=flatpak-builder-lint org.flatpak.Builder repo flatpak-lint-repo
```

The app has read and write access to the home folder and to external drives
under `/media`, `/run/media` and `/mnt`, because files dragged in from a file
manager arrive as plain paths the sandbox must be able to open. Other locations
can still be chosen through the file chooser portal, and opening the output
folder also uses a portal.

Inside the sandbox, Qt replaces a drop's paths with the file transfer portal's
key whenever its own portal request fails, as it does for drags from Dolphin.
`ui/file_transfer.py` then retrieves the files from the portal during the drop,
before the drag source ends the transfer. Other permissions are limited to GPU rendering and compute,
Wayland, fallback X11, and shared IPC for X11. The sandbox has no network, audio, unrestricted device,
or unrestricted D-Bus permissions. The bundled model makes offline startup
and processing possible without a host Python environment or a user-built MNN
runtime. Host GPU drivers must still be available through Flatpak's graphics
extensions; OpenCL availability depends on the driver's support in the sandbox.
NVIDIA's extension includes its OpenCL driver. AMD and Intel GPUs get only Mesa's
rusticl, which Mesa leaves disabled for their drivers, so they upscale on the
CPU.

### FlatPark

Upskale targets [FlatPark](https://flatpark.org/) rather than Flathub.
FlatPark builds nothing from source: its package downloads a release asset at
install time as Flatpak extra-data. `flatpak/flatpark/` holds that package:
its manifest, `flatpark.yml`, the `apply_extra.sh` that unpacks the tarball to
`/app/extra/upskale`, and the `resolve-update.sh` that FlatPark's updater runs
to find new releases. It shares the wrapper, desktop entry, metadata and icon
with the source manifest.

For each stable release, build the tarball and pin it in the package:

```bash
uv run python scripts/package_linux.py
```

The script builds the source manifest into `build/flatpak-payload` without
installing it, packs `/app/upskale` as `dist/upskale-linux-x86_64.tar.gz`, pins
its release URL, checksum and size in the package manifest, and gathers the
whole package in `dist/flatpark/io.github.jedace07.Upskale/`. Attach the tarball
to the GitHub release unchanged, because the pin covers its exact bytes. Copy
the gathered directory to `registry/` in a FlatPark fork for the first
submission; after that, FlatPark's updater finds new releases on its own. The
tarball only runs on the KDE runtime branch and PySide base app the manifests
name, and only on x86_64. `resolve-update.sh` needs `curl` and `jq`.

## Versioning and releases

The version in `pyproject.toml` is the only place the version is set. Use
`uv version` to change it in `pyproject.toml` and `uv.lock`:

```bash
# Stable patch: 1.0.0 -> 1.0.1
uv version --bump patch

# First alpha of the next minor: 1.0.0 -> 1.1.0a1
uv version --bump minor --bump alpha

# Subsequent alpha: 1.1.0a1 -> 1.1.0a2
uv version --bump alpha

# Promote a prerelease: 1.1.0a2 -> 1.1.0
uv version --bump stable
```

Add a matching `<release>` entry to the top of
`flatpak/io.github.jedace07.Upskale.metainfo.xml`, writing prereleases as
`1.1.0~alpha.1` so software centers order them before `1.1.0`. Commit and push
the bump, then run **Build draft release** from the Actions tab.
It builds all three packages and creates a draft GitHub release for that commit with
generated release notes. Review the draft and publish it, which creates the tag.
Release tags spell prereleases out, so `1.1.0a1` becomes `v1.1.0-alpha.1` and is
marked as a GitHub prerelease, while `1.1.0` becomes `v1.1.0` and is a stable
release. The workflow refuses to run for a version that already has a release.

## Automated builds

Build artifacts:

- `upskale-x86_64.flatpak` for Linux.
- `upskale-windows-x86_64-setup.exe` for Windows, an offline Qt Installer Framework
  installer containing the standalone application, dependencies, the OpenCL
  runtime, the enhancement model and license texts.
- `upskale-macos-arm64.zip` for Apple silicon, a sandboxed, ad hoc signed
  `Upskale.app` with the Metal runtime and the enhancement model.

All builds must succeed before **Build draft release** creates the draft
release. Run **Build packages** manually from the Actions tab to download build
artifacts without creating a release. Ordinary pushes and pull requests do not
run a workflow, except Dependabot's.

The workflow runs a CPU-only smoke check on Linux and validates the Windows
installation. It does not install the `dev` dependency group or run lint checks. The Windows
job builds MNN with MSVC, compiles the application with `pyside6-deploy` (Nuitka in
standalone mode), checks that the compiled application can load its workspace
without downloading a model, then wraps it with Qt Installer Framework's `binarycreator`.
Before uploading the installer, it installs the package on Windows, checks the GUI's MNN worker
handshake, verifies that cancelling from the Start menu uninstall shortcut preserves
the application, then uninstalls through Windows Settings and checks that
the installation directory, shortcut and Windows Settings entry are gone.
The application starts without a console window and uses its own executable for
isolated GPU workers. It reads the bundled model from its installation directory
and keeps user preferences and cached data in the existing per-user locations.
The installer includes Start menu, desktop and uninstall shortcuts, with a
maintenance tool also available through Windows Settings. The application and
its Qt runtime live in the `app/` subdirectory, separate from the maintenance
tool. Setup skips component and Start menu folder selection; uninstall opens
the removal wizard and requires confirmation.

If the uninstall window for an older Upskale release flashes and closes in
Windows Settings, open `UpskaleMaintenanceTool.exe` in its installation folder
(by default `%LOCALAPPDATA%\Programs\Upskale`) and finish the wizard there.

To build the installer locally on Windows, use the x64 Native Tools Command Prompt
and install the build tools and Qt Installer Framework:

```bat
uv sync --group windows-build
powershell -NoProfile -File scripts\install_qt_ifw.ps1 -Destination C:\Qt\IFW-4.11
uv run --group windows-build python scripts/build_mnn.py --jobs 4
uv run --group windows-build python scripts/package_windows.py --binarycreator C:\Qt\IFW-4.11\bin\binarycreator.exe
```

You can instead put `binarycreator.exe` on `PATH` or set `QTIFW_BINARYCREATOR` to
its full path. The resulting installer is `dist/upskale-windows-x86_64-setup.exe`.
Packaging derives the installer and executable versions from the same Python
package metadata used by the app's version label. The app's MPL 2.0 license is
shown on the license page and installed as `LICENSE`; the model and dependencies
retain their separate license and notice files. Uninstalling removes installed
application files and shortcuts while preserving per-user preferences and data.

Install a downloaded Flatpak with:

```bash
flatpak install ./upskale-x86_64.flatpak
```

On macOS, unzip `upskale-macos-arm64.zip` and move `Upskale.app` to
Applications. The app is ad hoc signed rather than notarized by Apple, so
Gatekeeper blocks the first launch. Open it once, then choose **Open Anyway** in
**System Settings → Privacy & Security**. Alternatively, clear the download
quarantine from a terminal:

```bash
xattr -dr com.apple.quarantine /Applications/Upskale.app
```

## macOS build

On an Apple silicon Mac, install Xcode, uv, Git, CMake, and Ninja. Use a native
arm64 Python, not a Rosetta shell. Build the Metal runtime and package the app:

```bash
uv sync --locked --no-dev --group macos-build
uv run --locked --no-dev --group macos-build python scripts/build_mnn.py --jobs 3
uv run --locked --no-dev --group macos-build python scripts/package_macos.py
```

The script creates `dist/upskale-macos-arm64.zip` with `Upskale.app`,
the Metal runtime, and a verified model. The app and its worker use App Sandbox.
The app has no network entitlement and gives the worker temporary access to the
selected images and output folder for each batch. The output defaults to a folder
inside the app container. To save elsewhere, use **Choose folder** and select the
folder again after relaunching the app.

CI checks the signatures, QML startup, packaged worker imports, model integrity,
and that neither process can write to an unselected file. On a real Mac, use the
native pickers to select an image and an output folder outside the app container.
Run a 0.5× resize to test access, then a 2× upscale to test Metal. Confirm the
results are saved to the chosen folder and can be previewed in the app.

## Development

```bash
uv sync --extra mnn
uv run ruff check
uv run ruff format --check
uv run pyright
uv run pyside6-project build
uv run pyside6-qmllint -I . -I "$PWD/src/upskale/ui/qml" $(find "$PWD/src/upskale/ui/qml" -name '*.qml' ! -name Kirigami.qml)
flatpak run --command=qmllint --filesystem=home org.kde.Sdk//6.11 -I "$PWD" -I "$PWD/src/upskale/ui/qml" "$PWD/src/upskale/ui/qml/shells/Kirigami.qml"
uv build
```

`uv run python scripts/smoke_test.py` checks software-rendered QML startup and
a worker resize without a GPU. With the native MNN runtime, `--cpu` runs one real
inference tile on the CPU and `--gpu` one on the GPU, failing if it fell back.
Hosted CI does not require OpenCL or Metal inference.

Pyright runs in strict mode over `src` and `scripts`. PySide6's bundled
type stubs miss a few things, such as typed `Property` descriptors, so
`typings/PySide6` holds patched copies that pyright reads first. Each patch is
marked with a `# Patched:` comment. A stub there replaces the whole module, and
the stubs import each other, so the folder holds every module the project imports
plus everything those modules import in turn. After a PySide6 upgrade, copy the
new stubs over these and reapply the marked patches. Read/write Qt properties use
the explicit form,
`outputScale = Property(float, _get, _set, notify=...)`, since strict pyright
treats the `@x.setter` pattern as a redeclaration.

The controller registers itself as the `Upskale` QML module at runtime.
`pyside6-project build` writes matching `qmldir` and `.qmltypes` files to the
ignored `Upskale/` folder, so qmllint and the QML language server know its
properties, signals and slots. Rebuild after changing anything the controller
exposes to QML, then lint. The second import path finds `Upskale.Views`. The
PySide6 wheel has no Kirigami, so the Kirigami shell is linted with the KDE SDK's
qmllint, which also warns about `isTypeOpaque` when the generated types come from
a newer Qt than the SDK's; those warnings are harmless. Pass the
same two `-I` paths to `pyside6-qmlls` for the same view in an editor. qmllint
gets absolute paths because with relative ones it fails to match `Tokens.qml` to
its `qmldir` entry and wrongly warns that the singleton is undeclared.
After using a new `icon.name`, add it to `scripts/vendor_icons.py` and run that
script on a system with the Breeze icon theme installed. Format with
`uv run pyside6-qmlformat -i -W 100 $(find src/upskale/ui/qml -name '*.qml')`.

Dependabot opens weekly updates for Python packages and GitHub Actions. Minor
and patch Python updates arrive as one grouped pull request, which **Merge
Dependabot updates** lints, type checks and smoke tests, then squash merges
when everything passes. Major Python updates and Actions updates stay open for
review. `flatpak/python-dependencies.yaml` pins its wheels separately, so
regenerate it with `scripts/flatpak_dependencies.py` to bring new versions to
the Flatpak.

Availability is reported by MNN; inference checks
also validate output pixels so a successful probe alone is not treated as proof.

## License

Upskale's source code is licensed under the [Mozilla Public License 2.0](LICENSE).
This Source Code Form is subject to the terms of the Mozilla Public License,
v. 2.0. If a copy of the MPL was not distributed with this file, you can obtain
one at https://mozilla.org/MPL/2.0/.

Source code is available at https://github.com/jedace07/upskale; each release's
tag identifies its corresponding source. Bundled third-party dependencies and
the enhancement model retain their own licenses. The model's
[Real-ESRGAN license](src/upskale/licenses/Real-ESRGAN.txt) is included separately.
