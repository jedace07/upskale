# Third-party licenses

Upskale is licensed under the Mozilla Public License 2.0; its full text is
`Upskale.txt` here.

The Windows and macOS packages bundle the Qt libraries, copyright The Qt Company
Ltd. and other contributors, under the GNU Lesser General Public License version 3.
Its text and the GNU General Public License version 3, which it incorporates, are
in `Qt/`. Qt stays a set of separate shared libraries in the installed application,
so it can be replaced. The Flatpak uses Qt from the KDE runtime instead. Source and
licensing information:

- https://code.qt.io/cgit/qt/
- https://www.qt.io/licensing/open-source-lgpl-obligations

ncnn is copyright Tencent and its contributors, and is licensed under the BSD
3-Clause License; its text is in `ncnn/`. ncnn is linked statically, along with
glslang, copyright The Khronos Group Inc. and other contributors, whose licenses
are in `glslang/`. Sources:

- https://github.com/Tencent/ncnn
- https://github.com/KhronosGroup/glslang

The macOS package bundles two Vulkan drivers: MoltenVK (Apache License 2.0; text in
`MoltenVK/`), and KosmicKrisp from Mesa 3D (MIT License; notice in `KosmicKrisp/`)
for Apple silicon Macs running macOS 26 or newer.

The fallback icons compiled into the app come from KDE's Breeze icon theme,
copyright Uri Herrera and other contributors, and are licensed under the GNU Lesser
General Public License version 3 or later; its text is in `Qt/`.
`Breeze/COPYING-ICONS` is the theme's notice. Source:
https://invent.kde.org/frameworks/breeze-icons

The Qt license texts are from the SPDX license list v3.27.0:
https://github.com/spdx/license-list-data/tree/v3.27.0/text

The Real-ESRGAN model's BSD 3-Clause license is installed beside the model in
`models/`, and the Windows installer also shows it on its license page.
