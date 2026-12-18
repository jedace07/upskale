"""Build Upskale with CMake and windeployqt, then an offline Qt IFW installer."""

from __future__ import annotations

import argparse
import os
import platform
import shutil
import subprocess
import sys
from datetime import UTC, datetime
from pathlib import Path
from tempfile import TemporaryDirectory

from icons import windows_icon
from project import COMPONENT, PROJECT, QML, build_release, project_version


def deploy_application(staging: Path) -> Path:
    """Build and install the app, then copy in the Qt it needs."""
    icon = windows_icon(staging / 'Upskale.ico')
    payload = staging / 'app'
    build_release(
        PROJECT / 'build' / 'windows-release', payload, [f'-DUPSKALE_WINDOWS_ICON={icon}']
    )

    # The QML is compiled in, so windeployqt scans its sources for imports. Nothing calls
    # QtSvg, but the bundled Breeze icons are SVGs that need it and its icon engine
    subprocess.run(
        [
            'windeployqt',
            '--release',
            '--qmldir',
            str(QML),
            '--svg',
            '--no-compiler-runtime',
            str(payload / 'Upskale.exe'),
            str(payload / 'upskale-worker.exe'),
        ],
        check=True,
    )

    # Shortcuts point at the icon beside the executable
    shutil.copy2(icon, payload / 'Upskale.ico')

    # Run the real executables once, so a missing Qt plugin or QML import fails the build
    subprocess.run(
        [sys.executable, str(PROJECT / 'scripts' / 'smoke_test.py'), str(payload), '--cpu'],
        check=True,
    )
    return payload


def _require_build_host(binarycreator: Path) -> None:
    """Verify that packaging runs on Windows x64 with Qt IFW available."""
    if (
        sys.platform != 'win32'
        or sys.maxsize <= 2**32
        or platform.machine().lower() not in {'amd64', 'x86_64'}
    ):
        msg = 'Windows packaging must run on a Windows x64 build host.'
        raise RuntimeError(msg)

    if not binarycreator.is_file():
        msg = f'Qt Installer Framework binarycreator was not found: {binarycreator}'
        raise RuntimeError(msg)

    if shutil.which('windeployqt') is None:
        msg = "windeployqt was not found; put Qt's bin folder on PATH."
        raise RuntimeError(msg)


def _lay_out_installer(staging: Path, payload: Path) -> Path:
    """Arrange the Qt IFW config and package folders around the payload."""
    layout = staging / 'installer'
    shutil.copytree(PROJECT / 'packaging' / 'windows', layout)
    component = layout / 'packages' / COMPONENT

    # Keep the application's Qt DLLs away from the Qt IFW maintenance tool
    (component / 'data').mkdir()
    shutil.move(str(payload), component / 'data' / 'app')

    # Shown by the installer itself, before anything is installed
    shutil.copy2(staging / 'Upskale.ico', layout / 'config' / 'Upskale.ico')
    shutil.copy2(PROJECT / 'LICENSE', component / 'meta' / 'LICENSE')
    shutil.copy2(
        PROJECT / 'src' / 'upskale' / 'licenses' / 'Real-ESRGAN.txt',
        component / 'meta' / 'Real-ESRGAN.txt',
    )

    for metadata_file in (layout / 'config' / 'config.xml', component / 'meta' / 'package.xml'):
        content = metadata_file.read_text(encoding='utf-8')
        content = content.replace('@VERSION@', project_version()).replace(
            '@RELEASE_DATE@', datetime.now(UTC).date().isoformat()
        )
        metadata_file.write_text(content, encoding='utf-8')

    return layout


def package_windows(*, binarycreator: Path) -> Path:
    """Create a per-user installer containing the app, its worker and the model."""
    _require_build_host(binarycreator)

    build = PROJECT / 'build'
    build.mkdir(exist_ok=True)
    dist = PROJECT / 'dist'
    dist.mkdir(exist_ok=True)
    installer = dist / 'upskale-windows-x86_64-setup.exe'

    # Work in a scratch folder so a failed build never leaves an installer in dist
    with TemporaryDirectory(prefix='windows-', dir=build) as temporary:
        staging = Path(temporary)
        payload = deploy_application(staging)
        layout = _lay_out_installer(staging, payload)

        output = staging / installer.name
        subprocess.run(
            [
                str(binarycreator.resolve()),
                '--offline-only',
                '--config',
                str(layout / 'config' / 'config.xml'),
                '--packages',
                str(layout / 'packages'),
                str(output),
            ],
            check=True,
        )
        if not output.is_file():
            msg = 'Qt Installer Framework did not produce the Windows installer.'
            raise RuntimeError(msg)

        shutil.move(str(output), installer)

    return installer


def main() -> int:
    """Build the installer using a Qt IFW binarycreator supplied by CI or the developer."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--binarycreator',
        type=Path,
        default=os.environ.get('QTIFW_BINARYCREATOR') or shutil.which('binarycreator'),
        help='Qt IFW binarycreator.exe path (or set QTIFW_BINARYCREATOR / PATH)',
    )
    arguments = parser.parse_args()

    if arguments.binarycreator is None:
        parser.error(
            'Install Qt Installer Framework and supply --binarycreator or QTIFW_BINARYCREATOR.'
        )

    print(package_windows(binarycreator=arguments.binarycreator))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
