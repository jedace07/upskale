# Instructions

- Comments must always start with a capital and never end with a period.

## Scripts

The Python scripts in `scripts`, which check builds and refresh the bundled icons. They use only Python's standard library, and `uv run ruff` and `uv run pyright` lint them. Only the Flatpak is packaged; CI compiles Windows and macOS to keep their code building, without packaging them.

- Prefer single quotes, but docstrings are still double quotes.
- Strictly typed. Follow pyright and ruff rules.
- Use logging instead of prints.

## C++

The app in `src/app`, `src/common`, `src/views` and `src/worker`, with its QML in `src/qml` and icons in `src/icons`, built with CMake. The first configure downloads ncnn and the model.

- Target C++23 and Qt 6.11.
- Use only Qt's public API. Never include `private/` headers or link `Qt6::*Private` targets: on Linux the app runs on the KDE runtime's Qt, and private symbols break it on every runtime patch update. The Linux build fails if a binary imports a `Qt_6_PRIVATE_API` symbol, and QML modules go through `upskale_public_qml()` so their compiled QML stays on the public ABI.
- Format with `.clang-format` (KDE's style) and follow `.clang-tidy`.
- Build with KDE's Qt strictness: `u"..."_s` and `"..."_L1` string literals, and `Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT` instead of Qt's keywords.
- Name classes and enums in `PascalCase`, functions and variables in `camelBack`, and private members with an `m_` prefix. Files are `snake_case.hpp` and `snake_case.cpp`, one per module of functionality.
- Put code in the `Upskale` namespace, and file-local code in an anonymous namespace.
- Log through a `QLoggingCategory` named `upskale.<module>`, never `qDebug()` or `printf`.
- Keep the `AppController` property, signal and method names the QML uses.
- Build and run inside the KDE SDK, for example:
  ```sh
  flatpak run --share=network --filesystem="$PWD" --command=sh org.kde.Sdk//6.11 -c "cmake -S . -B build/cpp -G Ninja && cmake --build build/cpp"
  ```
