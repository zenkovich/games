[![Windows](https://github.com/o2-engine/o2-Template/actions/workflows/windows-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/windows-cmake.yml)
[![Linux](https://github.com/o2-engine/o2-Template/actions/workflows/linux-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/linux-cmake.yml)
[![macOS](https://github.com/o2-engine/o2-Template/actions/workflows/mac-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/mac-cmake.yml)
[![iOS](https://github.com/o2-engine/o2-Template/actions/workflows/ios-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/ios-cmake.yml)
[![WebAssembly](https://github.com/o2-engine/o2-Template/actions/workflows/wasm-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/wasm-cmake.yml)
[![Android](https://github.com/o2-engine/o2-Template/actions/workflows/android-cmake.yml/badge.svg?branch=main)](https://github.com/o2-engine/o2-Template/actions/workflows/android-cmake.yml)

# o2-Template

Minimal project template for the [o2 engine](https://github.com/zenkovich/o2). Fork or copy it to
start a new game: the engine is wired in as a submodule, CMake builds the game, the editor and the
tests, and the sample scene shows a deferred 3D layer with a 2D overlay on top.

## Getting started

```sh
git clone --recursive https://github.com/o2-engine/o2-Template.git
cd o2-Template

# Configure + build (presets: mac / windows / linux, *-release variants)
cmake --preset mac
cmake --build --preset mac -j 8

# Run
Bin/Mac/Editor   # the o2 editor with the project opened
Bin/Mac/Game     # the game itself (loads Assets/Main.scn)
```

If you cloned without `--recursive`, run `git submodule update --init --recursive`.

`GenerateProject.command` / `GenerateProject.bat` open a small GUI wrapper around the same CMake
presets for generating Xcode / Visual Studio / CLion projects.

## Tests

```sh
ctest --test-dir build --output-on-failure -C Debug --parallel 4
```

Targets: `o2UtilTests`, `o2SystemTests`, `o2RenderTests`, `o2EditorTests`, `o2EditorUITests`
(engine), `GameTests` (headless game tests), `GameUITests` (rendered: real window, screenshots).
Run a single binary with `ctest -R '^GameTests/'`.

## Project layout

- `Assets/` — raw assets: `Main.scn` (sample scene: 3D primitives, lights, perspective camera with
  the deferred pipeline + 2D sprites and a label), sprites, `debugFont.ttf`, `Fox.glb` (glTF sample
  model used by tests; from [glTF-Sample-Models](https://github.com/KhronosGroup/glTF-Sample-Models),
  CC-BY 4.0 by PixelMannen). Built by `AssetsBuilder` into `BuiltAssets/<Platform>/`.
- `Sources/Game/` — game code (`GameLib`): `GameApplication`, sample `RotatorComponent`,
  `GameLib.cpp` reflection aggregator (maintained by the o2 CodeTool).
- `Sources/Editor/` — editor-side extensions (`EditorLib`): custom property viewers etc.
- `Sources/GameTests/`, `Sources/GameUITests/` — game test suites (Google Test).
- `Platforms/` — per-platform entry points: Windows/Linux/Mac (`Windows/`), `iOS/`, `Android/`
  (Gradle project), `WebAssembly/` (shell page + dev server).
- `o2/` — the engine submodule.

## Platforms

Desktop (Windows, Linux, macOS) builds the game, the editor and the tests. Cross targets build the
game only and use pre-built host assets: `cmake --preset ios` / `ios-sim`, `wasm` (needs emsdk;
serve with `Platforms/WebAssembly/serve.py`), Android via the Gradle project in
`Platforms/Android/`.

### Build types: debug and production, stores

What a build is comes from `GameInfo.json` (`version`, `build` - the build number every store package needs a new
one of) and three CMake options, turned into macros by `o2libs/Core/BuildMacros.h`:

| Option | Values | Macros |
|---|---|---|
| `GAME_CONFIG` | `Debug` (default): cheats, logs, the stage services · `Production`: what players get | `GAME_CONFIG_DEBUG`, `GAME_CONFIG_PRODUCTION` |
| `GAME_STORE` | `None` (default), `AppStore` (iOS), `GooglePlay` (Android), `YandexGames`, `Poki` (web) | `GAME_STORE_NONE`, `_APPSTORE`, `_GOOGLEPLAY`, `_YANDEX`, `_POKI` |
| `GAME_ENVIRONMENT` | empty (by the configuration), `stage`, `production` | `GAME_ENVIRONMENT` |

`GAME_VERSION`, `GAME_BUILD_NUMBER`, `GAME_COMMIT` and `GAME_BUILD_DATE` are in a generated `GameBuildVersion.h`, so a new
build number recompiles only the sources that include `o2libs/o2libs.h`. At run time the same is in `o2Build`
(`o2Build.GetDisplayVersion()` - "1.2.0 (37) · debug · stage", `IsDebug()`, `GetStore()`, `GetEnvironment()`) and, for
scripts, `o2libs.Build`. Code for testers only: `#if GAME_CONFIG_DEBUG` or `GAME_DEBUG_ONLY(...)`.

The live-ops services (remote configs, A/B tests, saves) have a stage and a production, each with its own address and
key in `Assets/LiveOps.json` (the portal's Live-ops tab → Connect): a debug build talks to the stage, a production build
to the production; a debug build may switch with `o2Build.SetEnvironmentOverride("production")` from its next start.

A package for a store:

```sh
python3 tools/store_build.py googleplay              # .aab, production, signed with Platforms/Android/keystore.properties
python3 tools/store_build.py appstore --team TEAMID  # .ipa (.xcarchive.zip when the team cannot export for the App Store)
python3 tools/store_build.py yandex                  # .zip for Yandex Games, with its SDK's adapter
python3 tools/store_build.py poki --config debug     # a debug build for the Poki QA tool
python3 tools/store_build.py googleplay --bump       # GameInfo.json build + 1 first
```

The result is `Bin/Store/<store>-<config>/<slug>-<version>-<number>-<config>.<ext>` with a `build.json` beside it.
On the o2 portal the Builds tab builds the web stores' packages itself and takes the iOS and Android ones (Upload); the
Versions tab offers each store's newest package for download. A web store's page loads its SDK through an adapter,
`Platforms/WebAssembly/stores/<store>.js`, which gives the game `globalThis.o2Store`: `o2StoreSdk.LoadingFinished()`
(the template calls it once the game draws), `GameplayStarted()` and `GameplayStopped()` reach the store from C++ and
from scripts (`o2libs.Store`).

Purchases for real money are `o2libs.Purchases` ([README](o2libs/Modules/Purchases/README.md): what to set up in the
consoles, how to try it). The products are the bank's packs and the offers - `Assets/Config/Bank.json`,
`Assets/Config/Offers.json` or their remote configs, `product` or `id` of each; `Assets/Purchases.json` turns the ids into
the stores' ones. The cheats page "Покупки" lists them with the store's answer: what is on sale and what is missing.

### Web editor

The editor itself also builds for the browser: `cmake --preset wasm-editor` +
`cmake --build --preset wasm-editor` produces `Bin/WebAssembly/Editor.html` next to the page shell
copied from `Platforms/WebAssembly/shell/` (assets browser, changes dialog, AI agent). Editor and
game assets have to be pre-built by host tools first (`AssetsBuilder -platform WebAssembly`).

Unlike `serve.py`, the page expects a session server: it streams the project tree into MEMFS on
start and mirrors every write back, so each browser tab edits its own copy of the project.

## Making it yours

1. Rename the `Game` target in `CMakeLists.txt` and `CMakePresets.json` (iOS/WASM/Android build
   presets reference it by name), the bundle id `com.o2.template` and the Android package.
2. Replace `Assets/Main.scn` with your scenes; the boot scene is loaded in
   `Sources/Game/GameApplication.cpp`.
3. Add game components next to `RotatorComponent` — the CodeTool picks them up and registers the
   reflection automatically during the build.
