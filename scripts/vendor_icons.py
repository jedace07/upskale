"""Copy the Breeze icons the interface uses into the bundled fallback icon themes.

Windows and macOS have no freedesktop icon theme, so the app ships these few
icons itself. Add a name to ``ICONS`` and rerun this whenever the QML starts
using a new ``icon.name``.
"""

from __future__ import annotations

import argparse
import logging
import shutil
from pathlib import Path

logger = logging.getLogger(__name__)

PROJECT = Path(__file__).resolve().parents[1]
DESTINATION = PROJECT / 'src' / 'upskale' / 'ui' / 'icons'
LICENSES = PROJECT / 'packaging' / 'windows' / 'licenses' / 'Breeze'

# Every icon.name the QML uses by Breeze context, all monochrome
ICONS = {
    'actions/22': (
        'configure',
        'dialog-close',
        'document-import',
        'document-open-folder',
        'edit-clear-all',
        'edit-delete',
        'folder-add',
        'help-about',
        'list-add',
        'media-playback-start',
        'process-stop',
        'view-refresh',
    ),
    'places/22': ('folder-open',),
}

# Breeze recolors through a stylesheet only KDE applies, so each scheme needs its own copy
THEMES = {'breeze': 'Breeze', 'breeze-dark': 'Breeze Dark'}

INDEX = """[Icon Theme]
Name={name}
Comment=Icons from the Breeze theme bundled with Upskale
Directories={directories}
"""

DIRECTORY = """
[{context}]
Size=22
MinSize=8
MaxSize=512
Context={kind}
Type=Scalable
"""


def vendor(source: Path, license_file: Path) -> None:
    """Replace the bundled themes with fresh copies from an installed Breeze theme."""
    shutil.rmtree(DESTINATION, ignore_errors=True)

    for theme, name in THEMES.items():
        index = INDEX.format(name=name, directories=','.join(ICONS))

        for context, icons in ICONS.items():
            folder = DESTINATION / theme / context
            folder.mkdir(parents=True)
            index += DIRECTORY.format(context=context, kind=context.split('/')[0].capitalize())

            # Breeze aliases some names with symlinks, so copy the files they point to
            for icon in icons:
                origin = (source / theme / context / f'{icon}.svg').resolve(strict=True)
                shutil.copyfile(origin, folder / f'{icon}.svg')

        (DESTINATION / theme / 'index.theme').write_text(index, encoding='utf-8')

    # Breeze asks for its notice beside the icons, the packages also list it with the others
    shutil.copyfile(license_file, DESTINATION / 'COPYING-ICONS')
    LICENSES.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(license_file, LICENSES / 'COPYING-ICONS')
    count = sum(len(icons) for icons in ICONS.values())
    logger.info('Copied %d icons per theme into %s', count, DESTINATION)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--source',
        type=Path,
        default=Path('/usr/share/icons'),
        help='directory containing the breeze and breeze-dark themes',
    )
    parser.add_argument(
        '--license',
        type=Path,
        default=Path('/usr/share/licenses/breeze-icon-theme/COPYING-ICONS'),
        help="the Breeze icon theme's COPYING-ICONS file",
    )
    args = parser.parse_args()
    vendor(args.source, args.license)


if __name__ == '__main__':
    logging.basicConfig(level=logging.INFO)
    main()
