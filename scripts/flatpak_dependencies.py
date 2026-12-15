"""Write the Flatpak's pinned Python wheel sources from uv.lock and PyPI.

The runtime packages follow uv.lock for the Python version in .python-version,
which matches the KDE runtime. PySide6 and shiboken6 come from the PySide
BaseApp instead, built against the runtime's Qt, and uv follows the uv_build
version in pyproject.toml.
"""

from __future__ import annotations

import ast
import json
import logging
import operator
import re
import subprocess
import tomllib
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING, Any
from urllib.request import urlopen

if TYPE_CHECKING:
    from collections.abc import Callable

PROJECT = Path(__file__).resolve().parents[1]
FLATPAK = PROJECT / 'flatpak'
ARCHES = ('x86_64', 'aarch64')

# Upskale's own tree, which the Linux release tarball packs as is
PAYLOAD = '/app/upskale'

# Provided by io.qt.PySide.BaseApp, built against the runtime's Qt
BASEAPP_PACKAGES = re.compile(r'^(pyside6(-.+)?|shiboken6)$')

logger = logging.getLogger(__name__)


@dataclass(frozen=True)
class Wheel:
    """One pinned wheel download, limited to a single architecture when native."""

    url: str
    sha256: str
    arch: str | None = None


def python_version() -> tuple[str, str]:
    """Return the major and minor Python version the project and runtime use."""
    major, minor = (PROJECT / '.python-version').read_text(encoding='utf-8').strip().split('.')[:2]
    return major, minor


def python_tag() -> str:
    """Return the CPython tag of the Python version the project and runtime use."""
    major, minor = python_version()
    return f'cp{major}{minor}'


def _linux_marker_env() -> dict[str, str]:
    """Build the PEP 508 environment variables for the Linux Flatpak target."""
    major, minor = python_version()
    version = f'{major}.{minor}'
    return {
        'os_name': 'posix',
        'sys_platform': 'linux',
        'platform_system': 'Linux',
        'implementation_name': 'cpython',
        'python_version': version,
        'python_full_version': f'{version}.0',
    }


_STRING_OPS: dict[type[ast.cmpop], Callable[[str, str], bool]] = {
    ast.Eq: operator.eq,
    ast.NotEq: operator.ne,
    ast.In: lambda left, right: left in right,
    ast.NotIn: lambda left, right: left not in right,
}

_VERSION_OPS: dict[type[ast.cmpop], Callable[[tuple[int, ...], tuple[int, ...]], bool]] = {
    ast.Lt: operator.lt,
    ast.LtE: operator.le,
    ast.Gt: operator.gt,
    ast.GtE: operator.ge,
}


def _eval_marker(node: ast.expr, env: dict[str, str]) -> bool:
    """Evaluate a PEP 508 marker expression AST against a target environment."""
    if isinstance(node, ast.BoolOp):
        values = (_eval_marker(child, env) for child in node.values)
        return all(values) if isinstance(node.op, ast.And) else any(values)

    if isinstance(node, ast.Compare) and len(node.ops) == 1 and len(node.comparators) == 1:
        left = _marker_value(node.left, env)
        right = _marker_value(node.comparators[0], env)
        op_type = type(node.ops[0])
        if string_op := _STRING_OPS.get(op_type):
            return string_op(left, right)
        if version_op := _VERSION_OPS.get(op_type):
            return version_op(_version_tuple(left), _version_tuple(right))

    msg = f'Unsupported dependency marker expression: {ast.dump(node)}'
    raise ValueError(msg)


def _marker_value(node: ast.expr, env: dict[str, str]) -> str:
    if isinstance(node, ast.Name) and node.id in env:
        return env[node.id]
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return node.value
    msg = f'Unsupported marker operand: {ast.dump(node)}'
    raise ValueError(msg)


def _version_tuple(text: str) -> tuple[int, ...]:
    return tuple(int(part) for part in text.split('.'))


def _applies_to_linux(marker: str, env: dict[str, str]) -> bool:
    """Return whether a PEP 508 marker evaluates to True on the Linux Flatpak target."""
    cleaned = marker.strip()
    if not cleaned:
        return True
    tree = ast.parse(cleaned, mode='eval')
    return _eval_marker(tree.body, env)


def uv_version() -> str:
    """Return the minimum uv_build version pyproject.toml requires."""
    project = tomllib.loads((PROJECT / 'pyproject.toml').read_text(encoding='utf-8'))
    for requirement in project['build-system']['requires']:
        if found := re.match(r'uv[_-]build>=([\d.]+)', requirement):
            return found[1]
    msg = 'pyproject.toml does not set a minimum uv_build version.'
    raise ValueError(msg)


def runtime_packages() -> dict[str, str]:
    """Return the locked runtime dependencies that the BaseApp does not provide."""
    exported = subprocess.run(
        [
            'uv',
            'export',
            '--frozen',
            '--no-dev',
            '--no-emit-project',
            '--no-hashes',
            '--no-header',
            '--no-annotate',
        ],
        cwd=PROJECT,
        check=True,
        capture_output=True,
        text=True,
    ).stdout

    env = _linux_marker_env()
    packages: dict[str, str] = {}
    for line in exported.splitlines():
        spec, _, marker = line.partition(';')
        if not _applies_to_linux(marker, env):
            continue
        name, version = spec.strip().split('==')
        if not BASEAPP_PACKAGES.match(name):
            packages[name] = version
    return packages


def select_wheels(name: str, candidates: list[tuple[str, str]], tag: str) -> list[Wheel]:
    """Pick one pure wheel, or one glibc wheel for this Python per architecture."""
    for url, sha256 in candidates:
        if url.endswith('-none-any.whl'):
            return [Wheel(url, sha256)]

    wheels: list[Wheel] = []
    for arch in ARCHES:
        native = sorted(
            (url, sha256)
            for url, sha256 in candidates
            if '-manylinux' in url
            and url.endswith(f'_{arch}.whl')
            and (f'-{tag}-{tag}-' in url or '-abi3-' in url or '-py3-none-' in url)
        )
        if not native:
            msg = f'No {tag} manylinux {arch} wheel for {name}.'
            raise ValueError(msg)
        url, sha256 = native[0]
        wheels.append(Wheel(url, sha256, arch))
    return wheels


def locked_wheels(packages: dict[str, str], tag: str) -> dict[str, list[Wheel]]:
    """Find each locked package's wheels in uv.lock."""
    lock = tomllib.loads((PROJECT / 'uv.lock').read_text(encoding='utf-8'))
    found: dict[str, list[Wheel]] = {}
    for package in lock['package']:
        name, version = package['name'], package['version']
        if packages.get(name) != version:
            continue
        candidates = [
            (wheel['url'], wheel['hash'].removeprefix('sha256:'))
            for wheel in package.get('wheels', [])
        ]
        found[name] = select_wheels(name, candidates, tag)
    return found


def pypi_wheels(name: str, version: str, tag: str) -> list[Wheel]:
    """Look up a pinned release's wheels on PyPI."""
    url = f'https://pypi.org/pypi/{name}/{version}/json'
    with urlopen(url, timeout=30) as response:
        release: dict[str, Any] = json.load(response)
    candidates = [
        (file['url'], file['digests']['sha256'])
        for file in release['urls']
        if file['packagetype'] == 'bdist_wheel'
    ]
    return select_wheels(name, candidates, tag)


def sources(wheels: list[Wheel], dest_filename: str | None = None) -> list[str]:
    """Render wheels as flatpak-builder file sources."""
    lines: list[str] = []
    for wheel in wheels:
        lines += ['  - type: file', f'    url: {wheel.url}', f'    sha256: {wheel.sha256}']
        if dest_filename:
            lines.append(f'    dest-filename: {dest_filename}')
        if wheel.arch:
            lines.append(f'    only-arches: [{wheel.arch}]')
    return lines


def write_dependencies(tag: str, uv: str) -> None:
    """Write the module that installs the runtime packages and uv-build."""
    packages = runtime_packages()
    wheels = locked_wheels(packages, tag)
    missing = packages.keys() - wheels.keys()
    if missing:
        msg = f'uv.lock has no wheels for {", ".join(sorted(missing))}.'
        raise ValueError(msg)

    tools = {'uv-build': uv}
    for name, version in tools.items():
        wheels[name] = pypi_wheels(name, version, tag)

    def pins(group: dict[str, str]) -> str:
        return ' '.join(f'{name}=={version}' for name, version in group.items())

    lines = [
        '# Generated by scripts/flatpak_dependencies.py from uv.lock, do not edit.',
        f'# {tag} wheels for the KDE runtime; PySide6 comes from io.qt.PySide.BaseApp.',
        f'# Runtime packages join the release payload in {PAYLOAD}, build tools stay in /app.',
        'name: python-dependencies',
        'buildsystem: simple',
        'build-commands:',
        '  - >-',
        f'    uv pip install --python=/usr/bin/python3 --prefix={PAYLOAD} --offline --no-index',
        f'    --no-deps --find-links=. {pins(packages)}',
        '  - >-',
        '    uv pip install --python=/usr/bin/python3 --prefix=/app --offline --no-index --no-deps',
        f'    --find-links=. {pins(tools)}',
        'sources:',
    ]
    for name in wheels:
        lines += sources(wheels[name])
    (FLATPAK / 'python-dependencies.yaml').write_text('\n'.join(lines) + '\n', encoding='utf-8')


def write_uv(tag: str, version: str) -> None:
    """Write the module that bootstraps the standalone uv executable."""
    lines = [
        '# Generated by scripts/flatpak_dependencies.py, do not edit.',
        '# Bootstrap the standalone uv executable without installing through pip.',
        'name: uv',
        'buildsystem: simple',
        'build-commands:',
        '  - python3 -m zipfile -e uv.whl uv-bootstrap',
        f'  - install -Dm755 uv-bootstrap/uv-{version}.data/scripts/uv /app/bin/uv',
        'cleanup:',
        "  - '*'",
        'sources:',
        *sources(pypi_wheels('uv', version, tag), dest_filename='uv.whl'),
    ]
    (FLATPAK / 'uv.yaml').write_text('\n'.join(lines) + '\n', encoding='utf-8')


def main() -> int:
    logging.basicConfig(level=logging.INFO, format='%(message)s')
    tag, uv = python_tag(), uv_version()
    write_dependencies(tag, uv)
    write_uv(tag, uv)
    logger.info('Wrote %s wheel sources and uv %s', tag, uv)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
