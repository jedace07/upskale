"""Render the app's SVG icon into the formats Windows and macOS packages need."""

from __future__ import annotations

import subprocess
from typing import TYPE_CHECKING

from PIL import Image
from PySide6.QtCore import Qt
from PySide6.QtGui import QImage, QPainter
from PySide6.QtSvg import QSvgRenderer

from project import COMPONENT, PROJECT

if TYPE_CHECKING:
    from pathlib import Path

SOURCE = PROJECT / 'flatpak' / f'{COMPONENT}.svg'

# Windows picks the closest of these for the taskbar, title bar and shortcuts
WINDOWS_SIZES = (16, 24, 32, 48, 64, 128, 256)

# Every standard macOS icon size, each also at twice the resolution
MACOS_SIZES = (16, 32, 128, 256, 512)


def render(size: int) -> QImage:
    """Draw the icon at one size on a transparent background."""
    renderer = QSvgRenderer(str(SOURCE))
    if not renderer.isValid():
        msg = f'Invalid application icon: {SOURCE}'
        raise RuntimeError(msg)

    image = QImage(size, size, QImage.Format.Format_RGBA8888)
    image.fill(Qt.GlobalColor.transparent)
    painter = QPainter(image)
    renderer.render(painter)
    painter.end()
    return image


def windows_icon(destination: Path) -> Path:
    """Write a multi-size .ico, rendered once and scaled down by Pillow."""
    largest = max(WINDOWS_SIZES)
    image = render(largest)
    Image.frombytes('RGBA', (largest, largest), bytes(image.bits())).save(
        destination, sizes=[(size, size) for size in WINDOWS_SIZES]
    )
    return destination


def macos_icon(destination: Path) -> Path:
    """Write an .icns from an iconset holding every standard size."""
    iconset = destination.with_suffix('.iconset')
    iconset.mkdir()
    for size in MACOS_SIZES:
        for scale, suffix in ((1, ''), (2, '@2x')):
            if not render(size * scale).save(str(iconset / f'icon_{size}x{size}{suffix}.png')):
                msg = 'Could not render the macOS application icon.'
                raise RuntimeError(msg)
    subprocess.run(
        ['/usr/bin/iconutil', '--convert', 'icns', '--output', str(destination), str(iconset)],
        check=True,
    )
    return destination
