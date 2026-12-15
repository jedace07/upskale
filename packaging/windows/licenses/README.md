# Third-party licenses

Upskale's application source is licensed under the Mozilla Public License 2.0;
its full text is installed as `LICENSE` in the application directory.

The bundled Qt libraries, PySide6 and shiboken6 are copyright The Qt Company Ltd.
and other contributors, and are distributed under the GNU Lesser General Public
License version 3. Its text and the GNU General Public License version 3, which
it incorporates, are included in `Qt/`. Qt and PySide6 remain separate shared
libraries in the installed application. Source and licensing information:

- https://code.qt.io/cgit/qt/
- https://code.qt.io/cgit/pyside/pyside-setup.git/
- https://www.qt.io/licensing/open-source-lgpl-obligations

ncnn is copyright Tencent and its contributors, and is licensed under the BSD
3-Clause License. Its license text and package metadata are collected from the
installed `ncnn` wheel into `ncnn/`. Source: https://github.com/Tencent/ncnn

On macOS, the `ncnn` wheel includes MoltenVK (Apache License 2.0) as a fallback
Vulkan driver, and packaged macOS builds also bundle KosmicKrisp from Mesa 3D
(MIT License; notice included in `KosmicKrisp/`) for Apple silicon Macs running
macOS 26 or newer.

The fallback icons in `upskale/ui/icons/` come from KDE's Breeze icon theme,
copyright Uri Herrera and other contributors, and are licensed under the GNU
Lesser General Public License version 3 or later; its text is in `Qt/`.
`Breeze/COPYING-ICONS` is the theme's notice, which also sits beside the icons.
Source: https://invent.kde.org/frameworks/breeze-icons

The Qt license texts are from the SPDX license list v3.27.0:
https://github.com/spdx/license-list-data/tree/v3.27.0/text

The Real-ESRGAN model's BSD 3-Clause license is installed beside the model in
`models/` and is also shown on the installer's license page. Other dependencies'
license and notice files are collected from their installed distributions into
the corresponding directories here. `METADATA` files preserve the distributions'
version, author, license and source information where provided.
