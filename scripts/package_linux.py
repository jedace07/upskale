"""Build the Linux release tarball and pin it in FlatPark's package.

The Flatpak manifest installs Upskale, its Python packages, MNN and the model in
their own tree, which this script packs as the release tarball. FlatPark's
package in flatpak/flatpark/ unpacks that tarball with extra-data, so it only
runs on the KDE runtime and PySide BaseApp the manifest builds against.
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import logging
import re
import shutil
import subprocess
import tarfile
from pathlib import Path

from upskale.version import application_version

PROJECT = Path(__file__).resolve().parents[1]
FLATPAK = PROJECT / 'flatpak'
FLATPARK = FLATPAK / 'flatpark'
COMPONENT = 'io.github.jedace07.Upskale'
MANIFEST = FLATPAK / f'{COMPONENT}.yaml'
PACKAGE_MANIFEST = FLATPARK / f'{COMPONENT}.yml'
BUILD = PROJECT / 'build' / 'flatpak-payload'
ARCHIVE = 'upskale-linux-x86_64.tar.gz'
RELEASES = 'https://github.com/jedace07/upskale/releases/download'
# MNN's compile runs out of memory on 16 jobs, as the README's build also limits it
JOBS = 4

# Shared with the source manifest, so FlatPark's package directory gets copies
SHARED_FILES = (
    'upskale.sh',
    f'{COMPONENT}.desktop',
    f'{COMPONENT}.metainfo.xml',
    f'{COMPONENT}.svg',
)
MANAGED_BLOCK = re.compile(
    r'(?P<indent>[ ]*)# BEGIN MANAGED EXTRA-DATA\n.*?# END MANAGED EXTRA-DATA\n', re.DOTALL
)

logger = logging.getLogger(__name__)


def build_tree() -> Path:
    """Build the source manifest without exporting or installing it."""
    subprocess.run(
        [
            'flatpak',
            'run',
            'org.flatpak.Builder',
            '--system',
            '--install-deps-from=flathub',
            '--force-clean',
            f'--jobs={JOBS}',
            str(BUILD),
            str(MANIFEST),
        ],
        cwd=PROJECT,
        check=True,
    )
    return BUILD / 'files' / 'upskale'


def normalize(member: tarfile.TarInfo) -> tarfile.TarInfo | None:
    """Drop build leftovers and build-specific ownership and times."""
    # Bytecode caches and the lock file uv leaves in the prefix are build leftovers
    parts = Path(member.name).parts
    if '__pycache__' in parts or parts[1:] == ('.lock',):
        return None
    member.uid = member.gid = 0
    member.uname = member.gname = ''
    member.mtime = 0
    return member


def write_archive(tree: Path, archive: Path, top: str) -> None:
    """Pack the tree under one top-level directory, in a reproducible order."""
    with (
        gzip.GzipFile(archive, 'wb', compresslevel=9, mtime=0) as compressed,
        tarfile.open(fileobj=compressed, mode='w') as output,
    ):
        output.add(tree, arcname=top, recursive=False, filter=normalize)
        for path in sorted(tree.rglob('*')):
            output.add(
                path, arcname=f'{top}/{path.relative_to(tree)}', recursive=False, filter=normalize
            )


def pin_package(url: str, archive: Path) -> None:
    """Point FlatPark's manifest at the release tarball, as its updater would."""
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    manifest = PACKAGE_MANIFEST.read_text(encoding='utf-8')
    found = MANAGED_BLOCK.search(manifest)
    if found is None:
        msg = f'{PACKAGE_MANIFEST.name} has no managed extra-data block.'
        raise ValueError(msg)

    indent = found['indent']
    lines = [
        '# BEGIN MANAGED EXTRA-DATA',
        '- type: extra-data',
        '  filename: upskale.tar.gz',
        '  only-arches:',
        '    - x86_64',
        f'  url: {url}',
        f"  sha256: '{digest}'",
        f'  size: {archive.stat().st_size}',
        '# END MANAGED EXTRA-DATA',
    ]
    block = ''.join(f'{indent}{line}\n' for line in lines)
    PACKAGE_MANIFEST.write_text(
        manifest[: found.start()] + block + manifest[found.end() :], encoding='utf-8'
    )


def assemble_package(destination: Path) -> None:
    """Gather FlatPark's package directory, ready to copy into its registry."""
    shutil.rmtree(destination, ignore_errors=True)
    shutil.copytree(FLATPARK, destination)
    for name in SHARED_FILES:
        shutil.copy2(FLATPAK / name, destination / name)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--skip-build',
        action='store_true',
        help=f'Pack the tree already built in {BUILD.relative_to(PROJECT)}',
    )
    arguments = parser.parse_args()

    tree = BUILD / 'files' / 'upskale' if arguments.skip_build else build_tree()
    if not (tree / 'lib' / 'python3.13' / 'site-packages' / 'upskale').is_dir():
        parser.error(f'{tree} does not hold an Upskale build.')

    version = application_version()
    dist = PROJECT / 'dist'
    dist.mkdir(exist_ok=True)
    archive = dist / ARCHIVE
    write_archive(tree, archive, f'upskale-{version}')
    pin_package(f'{RELEASES}/v{version}/{ARCHIVE}', archive)
    package = dist / 'flatpark' / COMPONENT
    assemble_package(package)
    logger.info('Created %s for the v%s release', archive, version)
    logger.info('Pinned it in %s and gathered FlatPark files in %s', PACKAGE_MANIFEST, package)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO, format='%(message)s')
    main()
