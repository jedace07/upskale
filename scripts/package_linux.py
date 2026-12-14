"""Build the Linux release tarball for FlatPark.

The Flatpak manifest installs Upskale, its Python packages, MNN and the model in
their own tree, which this script packs as the release tarball. FlatPark's
registry package unpacks that tarball with extra-data, so it only runs on the
KDE runtime and PySide BaseApp the manifest builds against.
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import logging
import subprocess
import tarfile
from pathlib import Path

from upskale.version import application_version

PROJECT = Path(__file__).resolve().parents[1]
FLATPAK = PROJECT / 'flatpak'
COMPONENT = 'io.github.jedace07.Upskale'
MANIFEST = FLATPAK / f'{COMPONENT}.yaml'
BUILD = PROJECT / 'build' / 'flatpak-payload'
ARCHIVE = 'upskale-linux-x86_64.tar.gz'
# MNN's compile runs out of memory on 16 jobs, as the README's build also limits it
JOBS = 4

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
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    logger.info('Created %s for the v%s release', archive, version)
    logger.info('Size: %d bytes, SHA-256: %s', archive.stat().st_size, digest)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO, format='%(message)s')
    main()
