# Instructions

- Comments must always start with a capital and never end with a period.

## C++

Upskale is a Linux-only Kirigami app in `src/app`, `src/common`, and `src/worker`, with its QML in `src/qml` and tests in `tests`, built with CMake. Only the Flatpak is packaged, and the first configure downloads ncnn and the model.

- Target C++23 and Qt 6.11.
- Use only Qt's public API. Never include `private/` headers or link `Qt6::*Private` targets: the app runs on the KDE runtime's Qt, and private symbols break it on every runtime patch update. The build fails if a binary imports a `Qt_6_PRIVATE_API` symbol, and QML modules go through `upskale_public_qml()` so their compiled QML stays on the public ABI.
- Format with `.clang-format` (KDE's style) and follow `.clang-tidy`.
- Build with KDE's Qt strictness: `u"..."_s` and `"..."_L1` string literals, and `Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT` instead of Qt's keywords.
- Name classes and enums in `PascalCase`, functions and variables in `camelBack`, and private members with an `m_` prefix. Files are `snake_case.hpp` and `snake_case.cpp`, one per module of functionality.
- Put code in the `Upskale` namespace, and file-local code in an anonymous namespace.
- Log through a `QLoggingCategory` named `upskale.<module>`, never `qDebug()` or `printf`.
- Keep the `AppController` property, signal and method names the QML uses.
- Build and test inside the KDE SDK, for example:
  ```sh
  flatpak run --share=network --filesystem="$PWD" --command=sh org.kde.Sdk//6.11 -c "cmake -S . -B build/cpp -G Ninja -DUPSKALE_WERROR=ON && cmake --build build/cpp && ctest --test-dir build/cpp --output-on-failure"
  ```
