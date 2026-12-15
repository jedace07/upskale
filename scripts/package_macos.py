"""Build a sandboxed, ad hoc signed Apple silicon app."""

from __future__ import annotations

import argparse
import logging
import os
import platform
import plistlib
import shutil
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from package_assets import COMPONENT, ENTRY_POINT, copy_dependency_licenses
from PySide6.QtCore import Qt
from PySide6.QtGui import QImage, QPainter
from PySide6.QtSvg import QSvgRenderer

from upskale.core.models import ensure_default_model
from upskale.paths import MACOS_WORKER
from upskale.version import application_version
from upskale.worker.engine import KOSMICKRISP_DYLIB

PROJECT = Path(__file__).resolve().parents[1]
ICON_SIZES = (16, 32, 128, 256, 512)
# Floor set by PySide6 6.12 wheels (macosx_14_0_universal2)
MIN_MACOS_VERSION = '14.0'
ALLOWED_DYLIB_PREFIXES = ('/usr/lib/', '/System/', '@rpath/', '@loader_path/', '@executable_path/')
logger = logging.getLogger(__name__)


def render_icon(destination: Path) -> None:
    renderer = QSvgRenderer(str(PROJECT / 'flatpak' / f'{COMPONENT}.svg'))
    if not renderer.isValid():
        msg = 'Could not render the macOS application icon.'
        raise RuntimeError(msg)

    # Nuitka only takes an icns icon as is, so build one from every standard size
    iconset = destination.with_suffix('.iconset')
    iconset.mkdir()
    for size in ICON_SIZES:
        for scale, suffix in ((1, ''), (2, '@2x')):
            pixels = QImage(size * scale, size * scale, QImage.Format.Format_RGBA8888)
            pixels.fill(Qt.GlobalColor.transparent)
            painter = QPainter(pixels)
            renderer.render(painter)
            painter.end()
            if not pixels.save(str(iconset / f'icon_{size}x{size}{suffix}.png')):
                msg = 'Could not render the macOS application icon.'
                raise RuntimeError(msg)
    subprocess.run(
        ['/usr/bin/iconutil', '--convert', 'icns', '--output', str(destination), str(iconset)],
        check=True,
    )


def resolve_kosmickrisp(requested: Path | None) -> Path | None:
    """Locate KosmicKrisp from CLI, environment, or the active Vulkan SDK."""
    if requested is not None:
        if not requested.is_file():
            msg = f'KosmicKrisp driver was not found: {requested}'
            raise RuntimeError(msg)
        return requested.resolve()

    if configured := os.environ.get('UPSKALE_KOSMICKRISP'):
        path = Path(configured)
        if not path.is_file():
            msg = f'UPSKALE_KOSMICKRISP does not point to a file: {path}'
            raise RuntimeError(msg)
        return path.resolve()

    if sdk := os.environ.get('VULKAN_SDK'):
        candidate = Path(sdk) / 'lib' / KOSMICKRISP_DYLIB
        if candidate.is_file():
            return candidate.resolve()

    return None


def verify_kosmickrisp(driver: Path) -> None:
    """Confirm the bundled KosmicKrisp driver has no absolute non-system dylib links."""
    output = subprocess.check_output(['/usr/bin/otool', '-L', str(driver)], text=True)
    # First line is the binary itself, remaining lines are its dynamic dependencies
    for line in output.splitlines()[1:]:
        dependency = line.strip().split(' ', 1)[0]
        if dependency and not dependency.startswith(ALLOWED_DYLIB_PREFIXES):
            msg = f'KosmicKrisp links a non-system library: {dependency}'
            raise RuntimeError(msg)


def compile_bundle(staging: Path, *, kosmickrisp: Path | None) -> Path:
    source = staging / 'upskale'
    shutil.copytree(
        PROJECT / 'src' / 'upskale', source, ignore=shutil.ignore_patterns('__pycache__')
    )
    (staging / 'Upskale.py').write_text(ENTRY_POINT, encoding='utf-8')
    icon = staging / 'Upskale.icns'
    render_icon(icon)
    notices = staging / 'notices'
    copy_dependency_licenses(notices)
    for library in ('Breeze', 'Qt'):
        source_license = PROJECT / 'packaging' / 'windows' / 'licenses' / library
        shutil.copytree(source_license, notices / library, dirs_exist_ok=True)
    if kosmickrisp is not None:
        shutil.copytree(
            PROJECT / 'packaging' / 'macos' / 'licenses' / 'KosmicKrisp',
            notices / 'KosmicKrisp',
            dirs_exist_ok=True,
        )
    shutil.copy2(PROJECT / 'LICENSE', notices / 'Upskale.txt')

    output = staging / 'frozen'
    version = application_version().split('-', 1)[0]
    subprocess.run(
        [
            sys.executable,
            '-m',
            'nuitka',
            '--mode=app',
            '--assume-yes-for-downloads',
            '--enable-plugin=pyside6',
            '--include-qt-plugins=sensible,qml',
            '--noinclude-dlls=*/qml/QtQuickEffectMaker/*',
            '--include-package=ncnn',
            '--include-distribution-metadata=upskale',
            '--include-data-dir=upskale/ui/qml=upskale/ui/qml',
            '--include-data-dir=upskale/ui/icons=upskale/ui/icons',
            '--include-data-dir=notices=notices',
            # The default executable name, Upskale, clashes with the upskale package folder
            # beside it on case-insensitive file systems
            '--output-filename=UpskaleApp',
            '--macos-app-name=Upskale',
            f'--macos-app-icon={icon}',
            f'--macos-app-version={version}',
            '--macos-sign-identity=-',
            f'--output-dir={output}',
            'Upskale.py',
        ],
        cwd=staging,
        check=True,
    )
    bundle = output / 'Upskale.app'
    # Place model data under Contents/Resources so codesign accepts it without symlinks
    ensure_default_model(directory=bundle / 'Contents' / 'Resources' / 'models')
    if kosmickrisp is not None:
        verify_kosmickrisp(kosmickrisp)
        frameworks = bundle / 'Contents' / 'Frameworks'
        frameworks.mkdir(parents=True, exist_ok=True)
        target = frameworks / KOSMICKRISP_DYLIB
        # Use copyfile + chmod so root-owned read-only SDK dylibs can be ad hoc signed
        shutil.copyfile(kosmickrisp, target)
        target.chmod(0o755)
    return bundle


def sign_bundle(bundle: Path) -> Path:
    contents = bundle / 'Contents'
    info_path = contents / 'Info.plist'
    with info_path.open('rb') as stream:
        info = plistlib.load(stream)
    executable = contents / 'MacOS' / str(info['CFBundleExecutable'])
    info['CFBundleIdentifier'] = COMPONENT
    info['CFBundleVersion'] = info['CFBundleShortVersionString']
    info['LSMinimumSystemVersion'] = MIN_MACOS_VERSION
    with info_path.open('wb') as stream:
        plistlib.dump(info, stream)

    worker = executable.with_name(MACOS_WORKER)
    shutil.copy2(executable, worker)
    entitlements = PROJECT / 'packaging' / 'macos'
    command = ['/usr/bin/codesign', '--force', '--sign', '-']

    # Sign the bundled KosmicKrisp driver before sealing the outer app bundle
    kosmickrisp = contents / 'Frameworks' / KOSMICKRISP_DYLIB
    if kosmickrisp.is_file():
        subprocess.run([*command, str(kosmickrisp)], check=True)

    subprocess.run(
        [
            *command,
            '--identifier',
            f'{COMPONENT}.worker',
            '--entitlements',
            str(entitlements / 'worker.entitlements'),
            str(worker),
        ],
        check=True,
    )
    subprocess.run(
        [*command, '--entitlements', str(entitlements / 'app.entitlements'), str(bundle)],
        check=True,
    )
    subprocess.run(['/usr/bin/codesign', '--verify', '--deep', '--strict', str(bundle)], check=True)
    return executable


def write_archive(bundle: Path, archive: Path) -> None:
    subprocess.run(
        ['/usr/bin/ditto', '-c', '-k', '--keepParent', str(bundle), str(archive)], check=True
    )


def check_bundle(executable: Path) -> None:
    with TemporaryDirectory(prefix='upskale-sandbox-', dir=Path.home()) as directory:
        fixture = Path(directory) / 'private.txt'
        fixture.touch()
        subprocess.run(
            [str(executable)],
            check=True,
            timeout=60,
            env={
                **os.environ,
                'UPSKALE_STARTUP_CHECK': '1',
                'QT_QPA_PLATFORM': 'offscreen',
                'QT_QUICK_BACKEND': 'software',
                'UPSKALE_SANDBOX_CHECK_FILE': str(fixture),
            },
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--kosmickrisp',
        type=Path,
        help=f'path to {KOSMICKRISP_DYLIB} to bundle for macOS 26+ (falls back to MoltenVK)',
    )
    args = parser.parse_args()
    if sys.platform != 'darwin' or platform.machine() != 'arm64':
        parser.error('Use a native arm64 Python on an Apple silicon Mac.')

    kosmickrisp = resolve_kosmickrisp(args.kosmickrisp)
    if kosmickrisp is not None:
        logger.info('Bundling KosmicKrisp driver from %s', kosmickrisp)
    else:
        logger.info('KosmicKrisp not supplied; bundle will use MoltenVK from the ncnn wheel')

    dist = PROJECT / 'dist'
    dist.mkdir(exist_ok=True)
    filename = 'upskale-macos-arm64.zip'
    with TemporaryDirectory(prefix='upskale-macos-', dir=dist) as directory:
        staging = Path(directory)
        bundle = compile_bundle(staging, kosmickrisp=kosmickrisp)
        check_bundle(sign_bundle(bundle))
        archive = staging / filename
        write_archive(bundle, archive)
        archive.replace(dist / filename)
    logger.info('Created %s', dist / filename)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO)
    main()
