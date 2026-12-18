"""Build a sandboxed, ad hoc signed Apple silicon app with CMake and macdeployqt."""

from __future__ import annotations

import argparse
import logging
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from icons import macos_icon
from project import COMPONENT, PROJECT, QML, build_release

logger = logging.getLogger(__name__)

MOLTENVK = 'libMoltenVK.dylib'
KOSMICKRISP = 'libvulkan_kosmickrisp.dylib'
ALLOWED_DYLIB_PREFIXES = ('/usr/lib/', '/System/', '@rpath/', '@loader_path/', '@executable_path/')
CODESIGN = ['/usr/bin/codesign', '--force', '--sign', '-']


def deploy_application(staging: Path) -> Path:
    """Build and install the bundle, then copy in the Qt it needs."""
    icon = macos_icon(staging / 'Upskale.icns')
    build_release(
        PROJECT / 'build' / 'macos-release',
        staging / 'install',
        [f'-DUPSKALE_MACOS_ICON={icon}', '-DCMAKE_OSX_ARCHITECTURES=arm64'],
    )
    bundle = staging / 'install' / 'Upskale.app'

    # The QML is compiled in, so macdeployqt scans its sources for imports, and the
    # worker is named so its Qt libraries are bundled and its paths rewritten too
    subprocess.run(
        [
            'macdeployqt',
            str(bundle),
            f'-qmldir={QML}',
            f'-executable={bundle / "Contents" / "MacOS" / "upskale-worker"}',
        ],
        check=True,
    )
    return bundle


def verify_driver(driver: Path) -> None:
    """Confirm a Vulkan driver links nothing outside the system and the bundle."""
    output = subprocess.check_output(['/usr/bin/otool', '-L', str(driver)], text=True)
    # The first line names the library itself, the rest are its dependencies
    for line in output.splitlines()[1:]:
        dependency = line.strip().split(' ', 1)[0]
        if dependency and not dependency.startswith(ALLOWED_DYLIB_PREFIXES):
            msg = f'{driver.name} links a non-system library: {dependency}'
            raise RuntimeError(msg)


def bundle_drivers(bundle: Path, sdk: Path) -> None:
    """Copy the Vulkan SDK's drivers and their notices into the bundle.

    macOS has no Vulkan loader, so the worker loads a driver itself: KosmicKrisp on
    macOS 26 and later when the SDK ships it, MoltenVK otherwise.
    """
    frameworks = bundle / 'Contents' / 'Frameworks'
    frameworks.mkdir(exist_ok=True)
    licenses = bundle / 'Contents' / 'Resources' / 'licenses'

    for library, notice, required in (
        (MOLTENVK, 'MoltenVK', True),
        (KOSMICKRISP, 'KosmicKrisp', False),
    ):
        source = sdk / 'lib' / library
        if not source.is_file():
            if required:
                msg = f'The Vulkan SDK has no {library}: {source}'
                raise RuntimeError(msg)
            logger.warning('The Vulkan SDK has no %s; the app will use MoltenVK only', library)
            continue

        verify_driver(source)
        target = frameworks / library
        # The SDK's libraries can be read-only, which would stop them being signed
        shutil.copyfile(source, target)
        target.chmod(0o755)
        shutil.copytree(
            PROJECT / 'packaging' / 'macos' / 'licenses' / notice,
            licenses / notice,
            dirs_exist_ok=True,
        )
        logger.info('Bundled %s from %s', library, source)


def sign_bundle(bundle: Path) -> Path:
    """Sign inside out: the drivers, the sandboxed worker, then the whole bundle."""
    contents = bundle / 'Contents'
    entitlements = PROJECT / 'packaging' / 'macos'

    for driver in (MOLTENVK, KOSMICKRISP):
        if (library := contents / 'Frameworks' / driver).is_file():
            subprocess.run([*CODESIGN, str(library)], check=True)

    worker = contents / 'MacOS' / 'upskale-worker'
    subprocess.run(
        [
            *CODESIGN,
            '--identifier',
            f'{COMPONENT}.worker',
            '--entitlements',
            str(entitlements / 'worker.entitlements'),
            str(worker),
        ],
        check=True,
    )
    subprocess.run(
        [*CODESIGN, '--entitlements', str(entitlements / 'app.entitlements'), str(bundle)],
        check=True,
    )
    subprocess.run(['/usr/bin/codesign', '--verify', '--deep', '--strict', str(bundle)], check=True)
    return contents / 'MacOS'


def check_bundle(bin_dir: Path) -> None:
    """Start the signed app in its sandbox, then run the worker on tiny jobs."""
    with TemporaryDirectory(prefix='upskale-sandbox-', dir=Path.home()) as directory:
        # A file the sandbox must keep the app from reading
        fixture = Path(directory) / 'private.txt'
        fixture.touch()
        subprocess.run(
            [str(bin_dir / 'Upskale')],
            check=True,
            timeout=60,
            env={
                **os.environ,
                'UPSKALE_STARTUP_CHECK': '1',
                'QT_QUICK_BACKEND': 'software',
                'UPSKALE_SANDBOX_CHECK_FILE': str(fixture),
            },
        )

    subprocess.run(
        [sys.executable, str(PROJECT / 'scripts' / 'smoke_test.py'), str(bin_dir), '--cpu'],
        check=True,
    )


def write_archive(bundle: Path, archive: Path) -> None:
    subprocess.run(
        ['/usr/bin/ditto', '-c', '-k', '--keepParent', str(bundle), str(archive)], check=True
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--vulkan-sdk',
        type=Path,
        default=os.environ.get('VULKAN_SDK'),
        help='LunarG Vulkan SDK folder holding lib/ (or set VULKAN_SDK)',
    )
    args = parser.parse_args()
    if sys.platform != 'darwin' or platform.machine() != 'arm64':
        parser.error('Use a native arm64 Python on an Apple silicon Mac.')
    if args.vulkan_sdk is None:
        parser.error('Install the Vulkan SDK and supply --vulkan-sdk or VULKAN_SDK.')
    if shutil.which('macdeployqt') is None:
        parser.error("macdeployqt was not found; put Qt's bin folder on PATH.")

    build = PROJECT / 'build'
    build.mkdir(exist_ok=True)
    dist = PROJECT / 'dist'
    dist.mkdir(exist_ok=True)
    filename = 'upskale-macos-arm64.zip'

    # Work in a scratch folder so a failed build never leaves an archive in dist
    with TemporaryDirectory(prefix='macos-', dir=build) as directory:
        staging = Path(directory)
        bundle = deploy_application(staging)
        bundle_drivers(bundle, args.vulkan_sdk)
        check_bundle(sign_bundle(bundle))
        archive = staging / filename
        write_archive(bundle, archive)
        archive.replace(dist / filename)
    logger.info('Created %s', dist / filename)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO)
    main()
