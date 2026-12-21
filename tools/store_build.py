#!/usr/bin/env python3
"""A build of the game for a store, ready to upload; content patches over it.

    tools/store_build.py <store> [--config debug|production] [--bump] [--env stage|production] [--team ID]
                         [--upload | --keep-packs]
    tools/store_build.py <store> --patch [--commit Y] [--hot] [--note TEXT] [--base ID]
    tools/store_build.py --self-test

Stores: appstore (iOS .ipa, or the .xcarchive when the export is not allowed), googleplay (.aab for production, an
.apk for a debug build), yandex and poki (the web build zipped with the store's adapter), web (the plain web build).
The version and the build number are GameInfo.json's; --bump adds one to the build number first. The configuration
and the store become the CMake options GAME_CONFIG / GAME_STORE (o2libs/Core/BuildMacros.h): a debug build has the
cheats and talks to the stage services, a production build is what players get.

The result is Bin/Store/<store>-<config>/<slug>-<version>-<number>-<config>.<ext> with a build.json beside it, and
<name>.content/: the content the package was made with (o2libs/Modules/Packs/PROTOCOL.md) - index.json and one
archive per pack of BuiltAssets/<Platform>/Packs.json, written by the AssetsBuilder (-content). The packs' files are
left out of the package: games download them from the CDN; --keep-packs leaves them in (a local install). An Android APK
is deflated again by zopfli and signed again with Gradle's key; iOS and Android builds need GameInfo.json's bundleId.
--upload sends the package to the portal (a build of the Builds tab, offered on the Versions page) and its content
onto the live-ops stage.

--patch bakes the assets, takes the newest base of this store and version on stage (or --base), and publishes there
the files that differ from it: cold (games apply it at their next start) or --hot (before they go on loading). The
base was baked at the commit X of its build, the patch is the checkout's commit Y; --commit Y refuses to go on unless
the checkout is at Y with no uncommitted change under Assets/.
Production gets it by a release on the portal's Content tab.

The portal: O2_PORTAL_URL (https://o2editor.zenkovich.space by default) and O2_PORTAL_TOKEN - a machine token from
the Content tab - or --portal / --token.
"""

import argparse
import contextlib
import datetime
import hashlib
import http.server
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import urllib.error
import urllib.parse
import urllib.request
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STORES = {
    "appstore":   {"cmake": "AppStore",    "platform": "iOS",         "portal": "appstore"},
    "googleplay": {"cmake": "GooglePlay",  "platform": "Android",     "portal": "googleplay"},
    "yandex":     {"cmake": "YandexGames", "platform": "WebAssembly", "portal": "yandex", "adapter": "yandex.js"},
    "poki":       {"cmake": "Poki",        "platform": "WebAssembly", "portal": "poki", "adapter": "poki.js"},
    "web":        {"cmake": "None",        "platform": "WebAssembly", "portal": "none"},
}
PORTAL_URL = "https://o2editor.zenkovich.space"
SKIP = (".DS_Store", "Thumbs.db")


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


_builder_built = False


def assets_builder():
    """the host's AssetsBuilder, built first: a stale one bakes with the old converters"""
    global _builder_built
    builder = host_tools_dir() / ("AssetsBuilder.exe" if sys.platform == "win32" else "AssetsBuilder")
    if not _builder_built:
        preset = "mac" if sys.platform == "darwin" else "linux" if sys.platform.startswith("linux") else "windows"
        if not (ROOT / "build" / "CMakeCache.txt").exists():
            run(["cmake", "--preset", preset])
        run(["cmake", "--build", "--preset", preset, "--target", "AssetsBuilder"])
        _builder_built = True
    return builder


def build_assets(platform):
    builder = assets_builder()
    if assets_builder_running():
        sys.exit("store_build: an AssetsBuilder is running on this project, wait for it")
    target = ROOT / "BuiltAssets" / platform
    # The builder takes folders with the trailing slash: without it the asset paths get a leading one
    run([builder, "-platform", platform, "-source", f"{ROOT / 'Assets'}/", "-target", f"{target}/Data/",
         "-target-tree", target / "Data.json", "-compressor-config", ROOT / "o2" / "CompressToolsConfig.json"])
    if platform == "Android":
        # Gradle packs BuiltAssets/Android as it is: the engine's own assets go beside the game's
        shutil.rmtree(target / "FrameworkData", ignore_errors=True)
        shutil.copytree(ROOT / "o2" / "Framework" / "Assets", target / "FrameworkData", ignore=shutil.ignore_patterns(*SKIP))


def cmake_defs(store, config, env, commit, date):
    return [f"-DGAME_STORE={STORES[store]['cmake']}", f"-DGAME_CONFIG={config.capitalize()}",
            f"-DGAME_ENVIRONMENT={env}", f"-DGAME_COMMIT={commit}", f"-DGAME_BUILD_DATE={date}"]


DEV_DEFS = ["-DGAME_STORE=None", "-DGAME_CONFIG=Debug", "-DGAME_ENVIRONMENT=", "-DGAME_COMMIT=", "-DGAME_BUILD_DATE="]


# ---------------------------------------------------------------- content packs (o2libs/Modules/Packs/PROTOCOL.md)
# The AssetsBuilder writes them (-content, -patch: o2/Framework/Sources/o2/Assets/AssetsContent.h), as it does for the portal

def sha256(data):
    return hashlib.sha256(data).hexdigest()


def content_tool(*args):
    """the AssetsBuilder in a content mode; a ValueError with what it says when it fails"""
    res = subprocess.run([str(assets_builder()), *(str(a) for a in args)], cwd=str(ROOT), capture_output=True, text=True)
    if res.returncode != 0:
        said = (res.stderr.strip() or res.stdout.strip()).removeprefix("AssetsBuilder: ")
        raise ValueError(said or f"the AssetsBuilder failed ({res.returncode})")
    return res.stdout


def package_content(root, out, platform):
    """<out>/index.json and one base archive per pack, from the complete platform root"""
    if out.exists():
        shutil.rmtree(out)
    content_tool("-content", root, "-out", out, "-platform", platform)
    return json.loads((out / "index.json").read_text(encoding="utf-8"))


def packed_files(index):
    return sorted(f for p in index["packs"].values() for f in p["files"])


def make_patch(base_files, root, out):
    """the plan of `root` against the base's files (unit -> path -> [size, sha256], PROTOCOL.md §7), and one archive in
    `out` per unit it touches: unit -> {id, size, hash, files, removed}"""
    with tempfile.TemporaryDirectory() as tmp:
        base, result = Path(tmp) / "base.json", Path(tmp) / "result.json"
        base.write_text(json.dumps(base_files, ensure_ascii=False), encoding="utf-8")
        content_tool("-patch", root, "-base", base, "-out", out, "-result", result)
        done = json.loads(result.read_text(encoding="utf-8"))
    return done["plan"], done["parts"]


# A package is made of the platform root without the packs' files: a copy of it (hard links where it can) takes the
# root's place while the package is built, and the complete one is put back after - also by the next run, when this
# one was killed half way (the marker beside them says so)
def _mirror(src, dst, leave_out):
    for dirpath, dirnames, filenames in os.walk(src):
        rel_dir = os.path.relpath(dirpath, src)
        rel_dir = "" if rel_dir == "." else rel_dir.replace(os.sep, "/")
        (dst / rel_dir).mkdir(parents=True, exist_ok=True)
        for name in list(dirnames):
            if os.path.islink(os.path.join(dirpath, name)):
                dirnames.remove(name)
                os.symlink(os.readlink(os.path.join(dirpath, name)), dst / rel_dir / name)
        for name in filenames:
            rel = f"{rel_dir}/{name}" if rel_dir else name
            if rel in leave_out:
                continue
            s, d = Path(dirpath) / name, dst / rel
            if s.is_symlink():
                os.symlink(os.readlink(s), d)
            elif rel.startswith("Data/"):
                try:
                    os.link(s, d)
                except OSError:
                    shutil.copy2(s, d)
            else:
                shutil.copy2(s, d)


def staged_copy(src, dst, leave_out):
    if dst.exists():
        shutil.rmtree(dst)
    _mirror(src, dst, set(leave_out))
    # a newer Data.json relinks the web game (LINK_DEPENDS): its .data is made of this copy
    os.utime(dst / "Data.json")


def restore_complete(built, platform):
    root, complete, staging, marker = (built / platform, built / f"{platform}.complete", built / f"{platform}.staging",
                                       built / f".{platform}.staged")
    if not marker.exists():
        return False
    if complete.exists():
        if root.exists():
            shutil.rmtree(root)
        os.rename(complete, root)
        if (root / "Data.json").exists():
            os.utime(root / "Data.json")
    if staging.exists():
        shutil.rmtree(staging)
    marker.unlink()
    return True


@contextlib.contextmanager
def without_packs(built, platform, leave_out):
    if not leave_out:
        yield built / platform
        return
    root, complete, staging, marker = (built / platform, built / f"{platform}.complete", built / f"{platform}.staging",
                                       built / f".{platform}.staged")
    staged_copy(root, staging, leave_out)
    marker.write_text("BuiltAssets/%s.complete is the complete content; tools/store_build.py puts it back\n" % platform)
    os.rename(root, complete)
    os.rename(staging, root)
    try:
        yield root
    finally:
        restore_complete(built, platform)


def make_content(platform, out_dir, name):
    """the content of the package being made: <name>.content/ (index.json, the packs' archives), and its index"""
    root = ROOT / "BuiltAssets" / platform
    try:
        index = package_content(root, out_dir / f"{name}.content", platform)
    except (OSError, ValueError) as e:
        sys.exit(f"store_build: the content packs: {e}")
    packed = packed_files(index)
    sizes = sum(p["size"] for p in index["packs"].values())
    if packed:
        print(f"content: base {index['base']}, {len(index['packs'])} pack(s) - {len(packed)} files, "
              f"{sizes / 1048576:.1f} MB - go to the CDN, not into the package")
    else:
        print(f"content: base {index['base']}, no packs (no Packs.json): everything is in the package")
    return index


# ---------------------------------------------------------------- the packages

def build_web(store, config, env, commit, date, out_dir, name, packed):
    run(["cmake", "--preset", "wasm", *cmake_defs(store, config, env, commit, date)])
    try:
        with without_packs(ROOT / "BuiltAssets", "WebAssembly", packed):
            run(["cmake", "--build", "--preset", "wasm", "--target", "Game"])
        bin_dir = ROOT / "Bin" / "WebAssembly"
        files = {"index.html": bin_dir / "Game.html"}
        for ext in ("js", "wasm", "data"):
            files[f"Game.{ext}"] = bin_dir / f"Game.{ext}"
        if packed:
            loader = files["Game.js"].read_text(encoding="utf-8", errors="replace")
            inside = [f for f in packed if f'"/{f}"' in loader]
            if inside:
                sys.exit(f"store_build: Game.data still has the packs' files ({inside[0]}, ...)")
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


def build_android(store, config, env, commit, date, out_dir, name, packed):
    android = ROOT / "Platforms" / "Android"
    task = "bundleRelease" if config == "production" else "assembleRelease"
    props = [f"-PgameConfig={config.capitalize()}", f"-PgameStore={STORES[store]['cmake']}",
             f"-PgameEnvironment={env}", f"-PgameCommit={commit}", f"-PgameBuildDate={date}"]
    if config == "production" and not (android / "keystore.properties").exists():
        sys.exit("store_build: Platforms/Android/keystore.properties is missing - a Play build must not be signed "
                 "with the shared debug key (keystore.properties.example says how to make one)")
    # the engine's sources are globbed: a newer CMakeLists.txt makes Gradle's native build configure again and see new files
    os.utime(ROOT / "CMakeLists.txt")
    staged = None
    if packed:
        staged = ROOT / "Bin" / "Store" / ".android-assets"
        staged_copy(ROOT / "BuiltAssets" / "Android", staged, packed)
        props.append(f"-PbuiltAssets={staged}")
    try:
        gradlew = "gradlew.bat" if sys.platform == "win32" else "./gradlew"
        cmd = f". ./env.sh && {gradlew} {task} " + " ".join(f"'{p}'" for p in props)
        run(["bash", "-c", cmd], cwd=android)
    finally:
        if staged:
            shutil.rmtree(staged, ignore_errors=True)
    outputs = android / "app" / "build" / "outputs"
    src = outputs / "bundle" / "release" / "app-release.aab" if task == "bundleRelease" \
        else outputs / "apk" / "release" / "app-release.apk"
    if packed:
        with zipfile.ZipFile(src) as z:
            names = set(z.namelist())
        inside = [f for f in packed if f"assets/{f}" in names or f"base/assets/{f}" in names]
        if inside:
            sys.exit(f"store_build: the package still has the packs' files ({inside[0]}, ...)")
    artifact = out_dir / f"{name}{src.suffix}"
    if src.suffix == ".apk":
        recompress_apk(android, src, artifact)
    else:
        shutil.copy2(src, artifact)
    return artifact


def recompress_apk(android, src, artifact):
    """the APK deflated again by zopfli (zipalign -z) and signed again with the key Gradle signed it with"""
    sdk = Path(os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT") or Path.home() / "Library/Android/sdk")
    tools = sorted((sdk / "build-tools").glob("*/zipalign"), key=lambda t: [int(x) if x.isdigit() else 0 for x in t.parent.name.split(".")])
    if not tools:
        print("store_build: no zipalign in the Android SDK's build-tools - the APK is as Gradle made it", file=sys.stderr)
        shutil.copy2(src, artifact)
        return
    bin_dir = tools[-1].parent
    run([bin_dir / "zipalign", "-f", "-z", "4", src, artifact])
    props, env = android / "keystore.properties", dict(os.environ)
    store, alias, env["O2_STORE_PASS"], env["O2_KEY_PASS"] = android / "debug.keystore", "androiddebugkey", "android", "android"
    if props.exists():
        values = dict(line.split("=", 1) for line in props.read_text(encoding="utf-8").splitlines() if "=" in line and not line.startswith("#"))
        store = (android / "app" / values["storeFile"].strip()).resolve()
        alias, env["O2_STORE_PASS"], env["O2_KEY_PASS"] = values["keyAlias"].strip(), values["storePassword"].strip(), values["keyPassword"].strip()
    run([bin_dir / "apksigner", "sign", "--ks", store, "--ks-key-alias", alias, "--ks-pass", "env:O2_STORE_PASS",
         "--key-pass", "env:O2_KEY_PASS", "--v1-signing-enabled", "false", "--v4-signing-enabled", "false", artifact], env=env)
    run([bin_dir / "apksigner", "verify", "--min-sdk-version", "24", artifact])


def build_ios(store, config, env, commit, date, out_dir, name, team, packed):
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
        if packed:
            # the assets are copied over the bundle of the last build: the packs' files of that one would stay in it
            for app in (ROOT / "build-ios").glob("**/Game.app"):
                shutil.rmtree(app, ignore_errors=True)
        with without_packs(ROOT / "BuiltAssets", "iOS", packed):
            run(["xcodebuild", "-project", projects[0], "-scheme", "Game", "-configuration", "Release",
                 "-destination", "generic/platform=iOS", "-archivePath", archive, "-allowProvisioningUpdates", "archive"])
        for app in (archive / "Products" / "Applications").glob("*.app"):
            inside = [f for f in packed if (app / f).exists()]
            if inside:
                sys.exit(f"store_build: the app still has the packs' files ({inside[0]}, ...)")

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


# ---------------------------------------------------------------- the portal (/api/machine/...)

class PortalError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


class Portal:
    def __init__(self, url, token):
        self.url = url.rstrip("/")
        self.token = token

    def call(self, method, route, body=None, data=None, length=None):
        headers = {"Authorization": f"Bearer {self.token}"}
        if body is not None:
            data = json.dumps(body, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
            headers["Content-Type"] = "application/json"
        elif data is not None:
            headers["Content-Type"] = "application/octet-stream"
            headers["Content-Length"] = str(len(data) if length is None else length)
        req = urllib.request.Request(f"{self.url}/api/machine/{route}", data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(req, timeout=900) as res:
                raw = res.read()
        except urllib.error.HTTPError as e:
            try:
                message = json.loads(e.read().decode("utf-8")).get("error") or e.reason
            except (ValueError, AttributeError):
                message = e.reason
            raise PortalError(e.code, str(message))
        except (urllib.error.URLError, OSError) as e:
            raise PortalError(0, f"the portal does not answer: {getattr(e, 'reason', e)}")
        return json.loads(raw.decode("utf-8")) if raw else {}


def portal_of(args):
    token = args.token or os.environ.get("O2_PORTAL_TOKEN", "")
    if not token:
        sys.exit("store_build: no machine token - make one on the portal's Content tab and put it in O2_PORTAL_TOKEN")
    return Portal(args.portal or os.environ.get("O2_PORTAL_URL", "") or PORTAL_URL, token)


def push_archives(portal, folder, ids):
    """the archives of `ids` the stage lacks, from `folder`; bytes sent"""
    if not ids:
        return 0
    sent = 0
    for aid in portal.call("POST", "content/archives/missing", {"ids": ids}).get("missing", []):
        data = (folder / f"{aid}.o2pack").read_bytes()
        portal.call("PUT", f"content/archives/{aid}", data=data)
        sent += len(data)
    return sent


def upload(portal, artifact, meta, content_dir, index):
    q = urllib.parse.urlencode({"store": STORES[meta["store"]]["portal"], "config": meta["config"], "name": artifact.name,
                                "version": meta["version"], "number": meta["number"], "commit": meta["commit"]})
    size = artifact.stat().st_size
    print(f"uploading {artifact.name} ({size / 1048576:.1f} MB) to {portal.url}", flush=True)
    with open(artifact, "rb") as f:
        n = portal.call("POST", f"builds/upload?{q}", data=f, length=size)["n"]
    print(f"build #{n} on the portal")
    if index is None:
        return n
    try:
        sent = push_archives(portal, content_dir, [p["id"] for p in index["packs"].values()])
        portal.call("POST", "content/bases", {"n": n, "store": STORES[meta["store"]]["portal"], "version": meta["version"],
                                              "number": meta["number"], "commit": meta["commit"], "subject": meta.get("subject", ""),
                                              "index": index})
    except PortalError as e:
        if e.status in (409, 503):
            print(f"store_build: the content is not on stage: {e} (the Content tab registers it later: Register)", file=sys.stderr)
            return n
        raise
    print(f"base {index['base']} on stage, {len(index['packs'])} pack(s), {sent / 1048576:.1f} MB sent")
    return n


def publish_patch(portal, root, store, version, base, hot, note, commit, subject, out):
    """the files of `root` that differ from the base on stage, published there as its next patch; None: nothing differs"""
    pstore = STORES[store]["portal"]
    if not base:
        bases = portal.call("GET", f"content/bases?store={pstore}&version={urllib.parse.quote(version)}")["bases"]
        if not bases:
            raise PortalError(404, f"stage has no base of {store} {version}: a package uploaded with --upload brings one")
        base = bases[0]["base"]
    d = portal.call("GET", f"content/bases/{pstore}/{urllib.parse.quote(version)}/{base}")
    plan, parts = make_patch(d["files"], root, out)
    if not plan:
        print(f"nothing differs from base {base}: no patch")
        return None
    for unit, part in parts.items():
        print(f"  {unit}: {part['files']} file(s), {part['removed']} removed, {part['size'] / 1024:.0f} KB")
    push_archives(portal, out, [p["id"] for p in parts.values()])
    res = portal.call("POST", "content/patches", {"store": pstore, "version": version, "base": base, "commit": commit,
                                                  "subject": subject, "hot": hot, "note": note,
                                                  "parts": {u: {"id": p["id"]} for u, p in parts.items()}, "changed": plan})
    return {"base": base, "seq": res.get("current"), "hotSeq": res.get("hotSeq"), "parts": parts}


# ---------------------------------------------------------------- self-test

def self_test():
    """the AssetsBuilder's content and patches, the staged copy and the portal calls, on a temporary folder and a fake
    portal (the format's own rules: o2's AssetsContent tests)"""

    def put(root, files):
        for p, v in files.items():
            (root / p).parent.mkdir(parents=True, exist_ok=True)
            (root / p).write_bytes(v.encode("utf-8") if isinstance(v, str) else v)

    def tree(root):
        return {str(f.relative_to(root)): sha256(f.read_bytes()) for f in sorted(root.rglob("*")) if f.is_file()}

    def read_archive(data):
        assert data[:4] == b"O2PK" and struct.unpack("<I", data[4:8])[0] == 1, "not an .o2pack"
        h = struct.unpack("<I", data[8:12])[0]
        header, at = json.loads(data[12:12 + h].decode("utf-8")), 12 + h
        blob = lambda f: data[at + f["at"]:at + f["at"] + f["stored"]]
        return header, {f["path"]: zlib.decompress(blob(f)) if f["z"] else blob(f) for f in header["files"]}

    levels = "Data/Levels/Part02/Levels.json"
    packs = json.dumps({"format": 1, "packs": {"levels_02": {"title": " Levels 14-21 ", "deps": ["meta_only", "nope", "levels_02"],
                                                             "delivery": "background", "files": [levels]},
                                               "meta_only": {"title": "Nothing in it", "files": []}}})
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        built = tmp / "BuiltAssets"
        root = built / "Android"
        put(root, {"Data.json": '{"tree":1}', "Packs.json": packs, "Data/Main.scn": "scene", levels: "levels" * 40,
                   "Data/UI/a.png": os.urandom(64), "Data/.DS_Store": "junk", "FrameworkData/f.txt": "fw", "FrameworkData.json": "{}"})

        put(tmp / "out", {"stale.o2pack": "old"})
        index = package_content(root, tmp / "out", "Android")
        assert index["base"] == "f5051b9de15d44d6" and index["platform"] == "Android"
        assert list(index["files"]) == ["Data.json", levels, "Data/Main.scn", "Data/UI/a.png", "Packs.json"], index["files"]
        assert index["files"]["Data/Main.scn"] == [5, sha256(b"scene")]
        lv = index["packs"]["levels_02"]
        data = (tmp / "out" / f"{lv['id']}.o2pack").read_bytes()
        assert lv["id"] == sha256(data)[:32] and lv["size"] == len(data) and lv["files"] == [levels]
        assert list(index["packs"]) == ["levels_02"] and lv["title"] == "Levels 14-21" and lv["delivery"] == "background" and "deps" not in lv
        assert sorted(f.name for f in (tmp / "out").iterdir()) == sorted(["index.json", f"{lv['id']}.o2pack"])
        header, files = read_archive(data)
        assert header["unit"] == "levels_02" and header["kind"] == "base" and header["files"][0]["z"] is True
        assert files[levels] == b"levels" * 40
        put(root, {"Packs.json": json.dumps({"format": 1, "packs": {"x": {"files": ["Data/nope"]}}})})
        try:
            package_content(root, tmp / "out2", "Android")
            raise AssertionError("a pack of a file not built")
        except ValueError as e:
            assert "not built" in str(e), e
        put(root, {"Packs.json": packs})

        # the package's copy: no pack files, the rest linked or copied, put back after - and after a killed run
        before = tree(root)
        with without_packs(built, "Android", packed_files(index)) as staged:
            assert not (staged / levels).exists() and (staged / "Data/Main.scn").exists() and (staged / "FrameworkData/f.txt").exists()
            assert (built / "Android.complete" / levels).exists()
            assert os.stat(staged / "Data/Main.scn").st_ino == os.stat(built / "Android.complete" / "Data/Main.scn").st_ino
        assert not (built / "Android.complete").exists() and not (built / ".Android.staged").exists()
        assert tree(root) == before
        try:
            with without_packs(built, "Android", packed_files(index)):
                raise KeyboardInterrupt
        except KeyboardInterrupt:
            pass
        assert tree(root) == before
        staged_copy(root, built / "Android.staging", packed_files(index))
        (built / ".Android.staged").write_text("x")
        os.rename(root, built / "Android.complete")
        os.rename(built / "Android.staging", root)
        assert restore_complete(built, "Android") and tree(root) == before and not restore_complete(built, "Android")

        # the portal, faked: what --upload and --patch send
        seen, stage = [], {"archives": {}, "bases": {}, "patches": []}

        class Fake(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def answer(self, status, body):
                raw = json.dumps(body).encode()
                self.send_response(status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(raw)))
                self.end_headers()
                self.wfile.write(raw)

            def handle_any(self):
                url = urllib.parse.urlparse(self.path)
                if self.headers["Authorization"] != "Bearer o2m_test":
                    return self.answer(401, {"error": "a machine token is needed"})
                route, q = url.path[len("/api/machine/"):], urllib.parse.parse_qs(url.query)
                body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
                seen.append(f"{self.command} {route}")
                if route == "builds/upload":
                    assert body == b"PK-aab" and q["store"] == ["googleplay"] and q["number"] == ["7"]
                    return self.answer(200, {"n": 5})
                if route == "content/archives/missing":
                    return self.answer(200, {"missing": [i for i in json.loads(body)["ids"] if i not in stage["archives"]]})
                if route.startswith("content/archives/"):
                    aid = route.rsplit("/", 1)[1]
                    if sha256(body)[:32] != aid:
                        return self.answer(400, {"error": "not its SHA-256"})
                    stage["archives"][aid] = body
                    return self.answer(200, {})
                if route == "content/bases" and self.command == "POST":
                    b = json.loads(body)
                    assert b["n"] == 5 and all(p["id"] in stage["archives"] for p in b["index"]["packs"].values())
                    stage["bases"][b["index"]["base"]] = b["index"]
                    return self.answer(200, {})
                if route == "content/bases":
                    return self.answer(200, {"bases": [{"base": k} for k in stage["bases"]]})
                if route.startswith("content/bases/"):
                    ix = stage["bases"][route.rsplit("/", 1)[1]]
                    units = {f: k for k, v in ix["packs"].items() for f in v["files"]}
                    files = {}
                    for p, entry in ix["files"].items():
                        files.setdefault(units.get(p, "build"), {})[p] = entry
                    return self.answer(200, {"files": files})
                if route == "content/patches":
                    b = json.loads(body)
                    assert all(p["id"] in stage["archives"] for p in b["parts"].values())
                    stage["patches"].append(b)
                    return self.answer(200, {"current": len(stage["patches"]), "hotSeq": 1 if b["hot"] else 0})
                return self.answer(404, {"error": "not found"})

            do_GET = do_POST = do_PUT = handle_any

        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Fake)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            portal = Portal(f"http://127.0.0.1:{server.server_address[1]}/", "o2m_test")
            artifact = tmp / "castle-1.2.0-7-production.aab"
            artifact.write_bytes(b"PK-aab")
            meta = {"store": "googleplay", "config": "production", "version": "1.2.0", "number": 7, "commit": "abc1234"}
            assert upload(portal, artifact, meta, tmp / "out", index) == 5
            assert seen == ["POST builds/upload", "POST content/archives/missing", f"PUT content/archives/{lv['id']}", "POST content/bases"], seen

            put(root, {levels: "levels v2", "Data/UI/b.png": "new"})
            (root / "Data/UI/a.png").unlink()
            done = publish_patch(portal, root, "googleplay", "1.2.0", "", True, "Level 31 fix", "abc1234", "Fix", tmp / "patch")
            assert done["base"] == index["base"] and done["seq"] == 1 and done["hotSeq"] == 1
            sent = stage["patches"][0]
            assert [(f["change"], f["path"]) for f in sent["changed"]] == [
                ("kept", "Data.json"), ("changed", levels), ("added", "Data/UI/b.png"), ("removed", "Data/UI/a.png")], sent["changed"]
            header, files = read_archive(stage["archives"][sent["parts"]["build"]["id"]])
            assert header["kind"] == "patch" and header["removed"] == ["Data/UI/a.png"] and files["Data/UI/b.png"] == b"new"
            assert read_archive(stage["archives"][sent["parts"]["levels_02"]["id"]])[1][levels] == b"levels v2"
            try:
                Portal(portal.url, "o2m_wrong").call("GET", "whoami")
                raise AssertionError("a wrong token")
            except PortalError:
                pass
        finally:
            server.shutdown()
            server.server_close()
    print("store_build: self-test passed")


# ---------------------------------------------------------------- main

def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("store", nargs="?", choices=sorted(STORES))
    parser.add_argument("--config", choices=["debug", "production"], default="production")
    parser.add_argument("--env", choices=["stage", "production"], default="",
                        help="the services; by default stage for debug, production for production")
    parser.add_argument("--bump", action="store_true", help="add one to GameInfo.json's build number first")
    parser.add_argument("--team", default=os.environ.get("IOS_DEVELOPMENT_TEAM", ""), help="Apple team id (appstore)")
    parser.add_argument("--upload", action="store_true", help="send the package and its content to the portal")
    parser.add_argument("--keep-packs", action="store_true",
                        help="leave the packs' files in the package (a local install: nothing to download, nothing uploaded)")
    parser.add_argument("--patch", action="store_true", help="publish the assets as they are now as a patch on stage")
    parser.add_argument("--hot", action="store_true", help="with --patch: games apply it before they go on loading")
    parser.add_argument("--note", default="", help="with --patch: what it fixes")
    parser.add_argument("--base", default="", help="with --patch: the base to patch (the newest of the store and version by default)")
    parser.add_argument("--commit", default="", help="with --patch: the commit Y the patch is made of (the checkout must be at it)")
    parser.add_argument("--portal", default="", help=f"the portal (O2_PORTAL_URL, {PORTAL_URL} by default)")
    parser.add_argument("--token", default="", help="a machine token of the portal's Content tab (O2_PORTAL_TOKEN)")
    parser.add_argument("--self-test", action="store_true", help="check the packaging and the portal calls, and stop")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.store:
        parser.error("the store is needed")
    if args.base and not re.match(r"^[0-9a-f]{16}$", args.base):
        parser.error("--base: 16 hex digits")
    if args.keep_packs and (args.upload or args.patch):
        parser.error("--keep-packs is for a local install: not with --upload or --patch")

    platform = STORES[args.store]["platform"]
    if restore_complete(ROOT / "BuiltAssets", platform):
        print(f"BuiltAssets/{platform}: the complete content of an interrupted run is back")
    portal = portal_of(args) if args.upload or args.patch else None
    info = bump_build(read_info()) if args.bump and not args.patch else read_info()
    slug = info.get("slug") or "game"
    if platform in ("iOS", "Android") and not info.get("bundleId"):
        sys.exit("store_build: GameInfo.json has no bundleId - a store build needs the game's own id, not the template's "
                 "com.o2.template")
    version = str(info.get("version") or "1.0.0")
    number = int(info.get("build") or 1)
    commit = git("rev-parse", "--short", "HEAD")
    if commit and git("status", "--porcelain", "--untracked-files=no"):
        commit += "-dirty"
    subject = git("log", "-1", "--format=%s")
    date = datetime.date.today().isoformat()
    if args.commit:
        want = git("rev-parse", "--verify", "--quiet", args.commit + "^{commit}")
        if not want:
            sys.exit(f"store_build: --commit {args.commit}: no such commit")
        if want != git("rev-parse", "HEAD") or git("status", "--porcelain", "--", "Assets"):
            sys.exit(f"store_build: the checkout is not at {args.commit} with a clean Assets/: "
                     f"git switch --detach {args.commit} (or commit the changes) and run again")

    build_assets(platform)
    if args.patch:
        out = ROOT / "Bin" / "Store" / f"{args.store}-patches" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
        try:
            done = publish_patch(portal, ROOT / "BuiltAssets" / platform, args.store, version, args.base, args.hot, args.note,
                                 commit, subject, out)
        except (PortalError, OSError, ValueError) as e:
            sys.exit(f"store_build: the patch: {e}")
        if done:
            hot = "hot" if args.hot else "hot for games below patch %s" % done["hotSeq"] if done.get("hotSeq") else "cold"
            print(f"\npatch {done['seq']} of base {done['base']} ({args.store} {version}) on stage, {hot}; "
                  "the portal's Content tab releases it to production")
        return

    out_dir = ROOT / "Bin" / "Store" / f"{args.store}-{args.config}"
    out_dir.mkdir(parents=True, exist_ok=True)
    name = f"{slug}-{version}-{number}-{args.config}"
    index = make_content(platform, out_dir, name)
    packed = [] if args.keep_packs else packed_files(index)
    if args.keep_packs and packed_files(index):
        print("content: --keep-packs - the packs' files stay in the package")

    if platform == "WebAssembly":
        artifact = build_web(args.store, args.config, args.env, commit, date, out_dir, name, packed)
    elif platform == "Android":
        artifact = build_android(args.store, args.config, args.env, commit, date, out_dir, name, packed)
    else:
        artifact = build_ios(args.store, args.config, args.env, commit, date, out_dir, name, args.team, packed)

    digest = hashlib.sha256(artifact.read_bytes()).hexdigest()
    meta = {"game": info.get("title", ""), "slug": slug, "version": version, "number": number,
            "config": args.config, "store": args.store,
            "environment": args.env or ("production" if args.config == "production" else "stage"),
            "commit": commit, "date": date, "file": artifact.name, "size": artifact.stat().st_size, "sha256": digest,
            "content": {"base": index["base"], "folder": f"{name}.content",
                        "packs": {k: p["size"] for k, p in index["packs"].items()}}}
    (out_dir / "build.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    print(f"\n{artifact}\n{version} ({number}), {args.config}, {args.store}, {artifact.stat().st_size // 1024} KB")
    if portal:
        try:
            upload(portal, artifact, dict(meta, subject=subject), out_dir / f"{name}.content", index)
        except (PortalError, OSError) as e:
            sys.exit(f"store_build: the upload: {e}")


if __name__ == "__main__":
    main()
