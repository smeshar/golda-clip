# Контекст проекта Clipper

## Стек и сборка
- **Тип проекта:** аудиоплагин **VST3**
- **Фреймворк и система сборки:** **JUCE + CMake**
- **Корень проекта:** `d:\VSCodeProjects\Clipper`
- **Подключение JUCE:** планируется через CMake (например, `FetchContent` или git submodule), чтобы не требовать отдельного ручного скачивания Steinberg VST3 SDK.

## Установленные инструменты на компьютере
- **CMake:** `4.1.2` (доступен в `PATH`)
- **Git:** `2.51.2.windows.1` (доступен в `PATH`)
- **Компилятор для сборки VST3 (MSVC):** Visual Studio Build Tools 2022 — `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` (компонент `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` установлен).
  - `cl` и `msbuild` не добавлены в глобальный `PATH`, поэтому для сборки нужно использовать генератор CMake `"Visual Studio 17 2022"` или запускать команды из Developer PowerShell / `vcvars64.bat`.
- **Windows SDK:** `C:\Program Files (x86)\Windows Kits\10\Include`
- **Дополнительно в системе (не использовать для основной сборки VST3):**
  - `ninja`: `C:\mingw64\bin\ninja.exe`
  - MinGW-w64 `g++`: `15.2.0`
