"""Build the Linux release tarball for FlatPark.

The Flatpak manifest builds ncnn and Upskale into the app's tree, whose binaries,
model and data this script packs as the release tarball. FlatPark's registry
package unpacks that tarball with extra-data, so it only runs on the KDE runtime
the manifest builds against. The worker finds the model relative to itself, so the
tree works wherever it is unpacked.

The KDE Platform and SDK the manifest names must already be installed.
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import logging
import subprocess
import tarfile
from typing import TYPE_CHECKING

from project import COMPONENT, PROJECT, project_version

if TYPE_CHECKING:
    from pathlib import Path

MANIFEST = PROJECT / 'flatpak' / f'{COMPONENT}.yaml'
BUILD = PROJECT / 'build' / 'flatpak-payload'
ARCHIVE = 'upskale-linux-x86_64.tar.gz'

# The parts of the app's tree the tarball carries
CONTENTS = ('bin', 'share')

# Limit parallel jobs in flatpak-builder to keep memory usage predictable
JOBS = 4

logger = logging.getLogger(__name__)


def build_tree() -> Path:
    """Build the manifest without exporting or installing it."""
    subprocess.run(
        [
            'flatpak',
            'run',
            'org.flatpak.Builder',
            '--force-clean',
            f'--jobs={JOBS}',
            str(BUILD),
            str(MANIFEST),
        ],
        cwd=PROJECT,
        check=True,
    )
    return BUILD / 'files'


def normalize(member: tarfile.TarInfo) -> tarfile.TarInfo:
    """Drop build-specific ownership and times."""
    member.uid = member.gid = 0
    member.uname = member.gname = ''
    member.mtime = 0
    return member


def write_archive(tree: Path, archive: Path, top: str) -> None:
    """Pack the tree's contents under one top-level directory, in a reproducible order."""
    with (
        gzip.GzipFile(archive, 'wb', compresslevel=9, mtime=0) as compressed,
        tarfile.open(fileobj=compressed, mode='w') as output,
    ):
        output.add(tree, arcname=top, recursive=False, filter=normalize)
        for part in CONTENTS:
            root = tree / part
            for path in [root, *sorted(root.rglob('*'))]:
                output.add(
                    path,
                    arcname=f'{top}/{path.relative_to(tree)}',
                    recursive=False,
                    filter=normalize,
                )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--skip-build',
        action='store_true',
        help=f'Pack the tree already built in {BUILD.relative_to(PROJECT)}',
    )
    arguments = parser.parse_args()

    tree = BUILD / 'files' if arguments.skip_build else build_tree()
    if not all((tree / 'bin' / name).is_file() for name in ('upskale', 'upskale-worker')):
        parser.error(f'{tree} does not hold an Upskale build.')

    version = project_version()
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
