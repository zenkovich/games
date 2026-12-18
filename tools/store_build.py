#!/usr/bin/env python3
"""A build of the game for a store, ready to upload by hand.

    tools/store_build.py <store> [--config debug|production] [--bump] [--env stage|production] [--team ID]

Stores: appstore (iOS .ipa, or the .xcarchive when the export is not allowed), googleplay (.aab for production, an
.apk for a debug build), yandex and poki (the web build zipped with the store's adapter), web (the plain web build).
The version and the build number are GameInfo.json's; --bump adds one to the build number first. The configuration
and the store become the CMake options GAME_CONFIG / GAME_STORE (o2libs/Core/BuildMacros.h): a debug build has the
cheats and talks to the stage services, a production build is what players get.

The result is Bin/Store/<store>-<config>/<slug>-<version>-<number>-<config>.<ext> with a build.json beside it; the
portal's Builds tab takes both (Upload), and its Versions page offers them for download.
"""

import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STORES = {
    "appstore":   {"cmake": "AppStore",    "platform": "iOS"},
    "googleplay": {"cmake": "GooglePlay",  "platform": "Android"},
    "yandex":     {"cmake": "YandexGames", "platform": "WebAssembly", "adapter": "yandex.js"},
    "poki":       {"cmake": "Poki",        "platform": "WebAssembly", "adapter": "poki.js"},
    "web":        {"cmake": "None",        "platform": "WebAssembly"},
}


def run(cmd, cwd=ROOT, env=None, check=True):
    print("$", " ".join(str(c) for c in cmd), flush=True)
    res = subprocess.run([str(c) for c in cmd], cwd=str(cwd), env=env)
    if check and res.returncode != 0:
        sys.exit(f"store_build: failed ({res.returncode}): {cmd[0]}")
    return res.returncode


def git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=str(ROOT), text=True, stderr=subprocess.DEVNULL).strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        return ""


def read_info():
    return json.loads((ROOT / "GameInfo.json").read_text(encoding="utf-8"))


def bump_build(info):
    path = ROOT / "GameInfo.json"
    text = path.read_text(encoding="utf-8")
    number = int(info.get("build", 0)) + 1
    text, n = re.subn(r'("build"\s*:\s*)\d+', lambda m: m.group(1) + str(number), text, count=1)
    if n == 0:
        text = re.sub(r'\n}\s*$', f',\n  "build": {number}\n}}\n', text)
    path.write_text(text, encoding="utf-8")
    print(f"GameInfo.json: build {number}")
    return read_info()


def host_tools_dir():
    return ROOT / "Bin" / ("Mac" if sys.platform == "darwin" else "Linux" if sys.platform.startswith("linux") else "Windows")


def assets_builder_running():
    if sys.platform == "win32":
        return False
    out = subprocess.run(["pgrep", "-f", str(host_tools_dir() / "AssetsBuilder")], capture_output=True, text=True)
    return out.returncode == 0


def build_assets(platform):
    tools = host_tools_dir()
    builder = tools / ("AssetsBuilder.exe" if sys.platform == "win32" else "AssetsBuilder")
    if not builder.exists():
        preset = "mac" if sys.platform == "darwin" else "linux" if sys.platform.startswith("linux") else "windows"
        run(["cmake", "--build", "--preset", preset, "--target", "AssetsBuilder"])
    if assets_builder_running():
        sys.exit("store_build: an AssetsBuilder is running on this project, wait for it")
    target = ROOT / "BuiltAssets" / platform
    # The builder takes folders with the trailing slash: without it the asset paths get a leading one
    run([builder, "-platform", platform, "-source", f"{ROOT / 'Assets'}/", "-target", f"{target}/Data/",
         "-target-tree", target / "Data.json", "-compressor-config", ROOT / "o2" / "CompressToolsConfig.json"])


def cmake_defs(store, config, env, commit, date):
    return [f"-DGAME_STORE={STORES[store]['cmake']}", f"-DGAME_CONFIG={config.capitalize()}",
            f"-DGAME_ENVIRONMENT={env}", f"-DGAME_COMMIT={commit}", f"-DGAME_BUILD_DATE={date}"]


DEV_DEFS = ["-DGAME_STORE=None", "-DGAME_CONFIG=Debug", "-DGAME_ENVIRONMENT=", "-DGAME_COMMIT=", "-DGAME_BUILD_DATE="]


def build_web(store, config, env, commit, date, out_dir, name):
    build_assets("WebAssembly")
    run(["cmake", "--preset", "wasm", *cmake_defs(store, config, env, commit, date)])
    try:
        run(["cmake", "--build", "--preset", "wasm", "--target", "Game"])
        bin_dir = ROOT / "Bin" / "WebAssembly"
        files = {"index.html": bin_dir / "Game.html"}
        for ext in ("js", "wasm", "data"):
            files[f"Game.{ext}"] = bin_dir / f"Game.{ext}"
        page = files["index.html"].read_text(encoding="utf-8")
        adapter = STORES[store].get("adapter")
        if adapter:
            page = page.replace("</head>", '    <script src="o2store.js"></script>\n</head>', 1)

        if store == "web":
            target = out_dir / name
            if target.exists():
                shutil.rmtree(target)
            target.mkdir(parents=True)
            for dst, src in files.items():
                if dst != "index.html":
                    shutil.copy2(src, target / dst)
            (target / "index.html").write_text(page, encoding="utf-8")

        artifact = out_dir / f"{name}.zip"
        with zipfile.ZipFile(artifact, "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("index.html", page)
            for dst, src in files.items():
                if dst != "index.html":
                    z.write(src, dst)
            if adapter:
                z.write(ROOT / "Platforms" / "WebAssembly" / "stores" / adapter, "o2store.js")
        return artifact
    finally:
        run(["cmake", "--preset", "wasm", *DEV_DEFS], check=False)


def build_android(store, config, env, commit, date, out_dir, name):
    build_assets("Android")
    android = ROOT / "Platforms" / "Android"
    task = "bundleRelease" if config == "production" else "assembleRelease"
    props = [f"-PgameConfig={config.capitalize()}", f"-PgameStore={STORES[store]['cmake']}",
             f"-PgameEnvironment={env}", f"-PgameCommit={commit}", f"-PgameBuildDate={date}"]
    if config == "production" and not (android / "keystore.properties").exists():
        sys.exit("store_build: Platforms/Android/keystore.properties is missing - a Play build must not be signed "
                 "with the shared debug key (keystore.properties.example says how to make one)")
    gradlew = "gradlew.bat" if sys.platform == "win32" else "./gradlew"
    cmd = f". ./env.sh && {gradlew} {task} " + " ".join(f"'{p}'" for p in props)
    run(["bash", "-c", cmd], cwd=android)
    outputs = android / "app" / "build" / "outputs"
    src = outputs / "bundle" / "release" / "app-release.aab" if task == "bundleRelease" \
        else outputs / "apk" / "release" / "app-release.apk"
    artifact = out_dir / f"{name}{src.suffix}"
    shutil.copy2(src, artifact)
    return artifact


def build_ios(store, config, env, commit, date, out_dir, name, team):
    build_assets("iOS")
    defs = cmake_defs(store, config, env, commit, date) + ["-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0"]
    if team:
        defs.append(f"-DIOS_DEVELOPMENT_TEAM={team}")
    run(["cmake", "--preset", "ios", *defs])
    try:
        projects = sorted((ROOT / "build-ios").glob("*.xcodeproj"))
        if not projects:
            sys.exit("store_build: no Xcode project in build-ios")
        archive = out_dir / f"{name}.xcarchive"
        if archive.exists():
            shutil.rmtree(archive)
        run(["xcodebuild", "-project", projects[0], "-scheme", "Game", "-configuration", "Release",
             "-destination", "generic/platform=iOS", "-archivePath", archive, "-allowProvisioningUpdates", "archive"])

        options = out_dir / "ExportOptions.plist"
        method = "app-store-connect" if config == "production" else "debugging"
        team_line = f"<key>teamID</key><string>{team}</string>" if team else ""
        options.write_text(
            '<?xml version="1.0" encoding="UTF-8"?>\n'
            '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n'
            f'<plist version="1.0"><dict><key>method</key><string>{method}</string>'
            f'<key>signingStyle</key><string>automatic</string>{team_line}</dict></plist>\n', encoding="utf-8")
        export_dir = out_dir / f"{name}-export"
        code = run(["xcodebuild", "-exportArchive", "-archivePath", archive, "-exportOptionsPlist", options,
                    "-exportPath", export_dir, "-allowProvisioningUpdates"], check=False)
        ipas = sorted(export_dir.glob("*.ipa")) if code == 0 else []
        if not ipas:
            print("store_build: the export failed (an App Store export needs a paid Apple Developer team); "
                  "the archive is kept - Xcode's Organizer can distribute it", file=sys.stderr)
            zipped = out_dir / f"{name}.xcarchive.zip"
            run(["ditto", "-c", "-k", "--keepParent", archive, zipped])
            return zipped
        artifact = out_dir / f"{name}.ipa"
        shutil.move(str(ipas[0]), artifact)
        shutil.rmtree(export_dir, ignore_errors=True)
        return artifact
    finally:
        run(["cmake", "--preset", "ios", *DEV_DEFS], check=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("store", choices=sorted(STORES))
    parser.add_argument("--config", choices=["debug", "production"], default="production")
    parser.add_argument("--env", choices=["stage", "production"], default="",
                        help="the services; by default stage for debug, production for production")
    parser.add_argument("--bump", action="store_true", help="add one to GameInfo.json's build number first")
    parser.add_argument("--team", default=os.environ.get("IOS_DEVELOPMENT_TEAM", ""), help="Apple team id (appstore)")
    args = parser.parse_args()

    info = bump_build(read_info()) if args.bump else read_info()
    slug = info.get("slug") or "game"
    version = str(info.get("version") or "1.0.0")
    number = int(info.get("build") or 1)
    commit = git("rev-parse", "--short", "HEAD")
    if commit and git("status", "--porcelain", "--untracked-files=no"):
        commit += "-dirty"
    date = datetime.date.today().isoformat()

    out_dir = ROOT / "Bin" / "Store" / f"{args.store}-{args.config}"
    out_dir.mkdir(parents=True, exist_ok=True)
    name = f"{slug}-{version}-{number}-{args.config}"

    platform = STORES[args.store]["platform"]
    if platform == "WebAssembly":
        artifact = build_web(args.store, args.config, args.env, commit, date, out_dir, name)
    elif platform == "Android":
        artifact = build_android(args.store, args.config, args.env, commit, date, out_dir, name)
    else:
        artifact = build_ios(args.store, args.config, args.env, commit, date, out_dir, name, args.team)

    digest = hashlib.sha256(artifact.read_bytes()).hexdigest()
    meta = {"game": info.get("title", ""), "slug": slug, "version": version, "number": number,
            "config": args.config, "store": args.store,
            "environment": args.env or ("production" if args.config == "production" else "stage"),
            "commit": commit, "date": date, "file": artifact.name, "size": artifact.stat().st_size, "sha256": digest}
    (out_dir / "build.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    print(f"\n{artifact}\n{version} ({number}), {args.config}, {args.store}, {artifact.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
