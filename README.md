# sinewave

Внутренний клиент для Garry's Mod x64: DLL с ImGui-меню, D3D9-оверлей, инжектор и набор паттернов.

## Структура

| Путь | Что это |
|------|---------|
| `client/` | Основная DLL (`sinewave.dll`): C++20, CMake, MinHook, ImGui, D3D9. |
| `client/src/features/` | Игровые модули: aimbot, triggerbot, ESP, chams, xray, HUD, minimap, camera, strafe, bhop, anti-screengrab. |
| `client/src/hooks/` | Хуки `CreateMove`, `OverrideView`, `SetViewAngles`, `RenderView`, WndProc, D3D9. |
| `client/src/sdk/` | Реверснутые интерфейсы GMod: сущности, netvars, trace, cvar, usercmd, view. |
| `client/src/sinewave/` | UI-фреймворк: окно/тема, страницы меню, виджеты, шрифты, arraylist, бинды, конфиги. |
| `client/src/core/` | Логирование, конфиг, паттерн-сканер, менеджер хуков. |
| `client/third_party/` | Вендорные зависимости (ImGui, MinHook, nlohmann/json, stb) — сабмодули/исходники. |
| `injector/` | Win32-инжектор (`sinewave_injector.exe`) со своим окном и проверками перед инъекцией. |
| `scanner/` | Python-сканер паттернов, каталог паттернов (`patterns.md`) и отчёты. |
| `examples/` | `sinewave-visual-demo.html` — автономный HTML-демо меню и визуальных модулей. |

## Сборка

Требования: Windows x64, MSVC (Visual Studio 2022/2026) + Windows SDK, CMake 3.21+.

```bat
cd client
build.bat
:: результат: client\build\bin\sinewave.dll

cd ..\injector
build.bat
:: результат: injector\build\bin\sinewave_injector.exe
```

Запуск: Garry's Mod x64 (`gmod_win64.exe`) → запустить инжектор → выбрать процесс и внедрить DLL. Подробности по модулям и внутренностям — в `client/README.md` и `injector/README.md`.

## Лицензия

MIT — см. [LICENSE](LICENSE).
