"""Facts about the project and the CMake build steps the package scripts share.

This module only uses the standard library, so CI can read the version from it
before installing anything.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from collections.abc import Sequence

PROJECT = Path(__file__).resolve().parents[1]
COMPONENT = 'io.github.jedace07.Upskale'

# The QML the app compiles in, which the Qt deployment tools scan for imports
QML = PROJECT / 'src' / 'upskale' / 'ui' / 'qml'


def project_version() -> str:
    """Return the release version: CMake's project version and its pre-release suffix."""
    text = (PROJECT / 'CMakeLists.txt').read_text(encoding='utf-8')
    version = re.search(r'project\(Upskale\s+VERSION\s+([0-9.]+)', text)
    suffix = re.search(r'set\(UPSKALE_VERSION_SUFFIX\s+"([^"]*)"\)', text)
    if version is None or suffix is None:
        msg = 'CMakeLists.txt does not declare the project version and its suffix.'
        raise RuntimeError(msg)
    return version[1] + suffix[1]


def build_release(build: Path, install: Path, options: Sequence[str] = ()) -> None:
    """Configure, compile and install a release build into a staging folder.

    Ninja is used when it is on PATH, otherwise CMake's default generator, which is
    multi-config on Windows, so the configuration is named at every step.
    """
    generator = ['-G', 'Ninja'] if shutil.which('ninja') else []
    subprocess.run(
        [
            'cmake',
            '-S',
            str(PROJECT),
            '-B',
            str(build),
            *generator,
            '-DCMAKE_BUILD_TYPE=Release',
            *options,
        ],
        check=True,
    )
    subprocess.run(
        ['cmake', '--build', str(build), '--config', 'Release', '--parallel'], check=True
    )
    shutil.rmtree(install, ignore_errors=True)
    subprocess.run(
        ['cmake', '--install', str(build), '--config', 'Release', '--prefix', str(install)],
        check=True,
    )


def main() -> int:
    """Print the release version, which CI uses for the tag."""
    parser = argparse.ArgumentParser(description='Print the release version.')
    parser.parse_args()
    print(project_version())
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
