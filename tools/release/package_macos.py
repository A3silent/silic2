#!/usr/bin/env python3
"""Build and audit the local Apple silicon Crystal playtest bundle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import plistlib
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
GLFW = Path(os.environ.get("GLFW_PREFIX", "/opt/homebrew/opt/glfw"))
CRYSTAL = Path("res/maps/starry_crystal_arena.json")
ASCENSION = Path("res/gameplay/crystal_ascension.json")
EXECUTABLE = "Contents/MacOS/Silic2"
RESOURCES = "Contents/Resources"
# Common programs linked from the Crystal entry. The sky and crystal use
# shared vertex programs, and both creature vertex programs use one fragment.
PAIRED_SHADERS = ("bullet", "character", "character_imported", "character_overlay",
                  "crystal_creature", "enemy", "forest_map", "glow", "hud_batch",
                  "map", "particle", "particle_box", "pixel", "starry_crystal_particle")
SHARED_SHADERS = ("crystal_minion.vert", "environment_sky.vert",
                  "forest_crystal.frag", "forest_sky.frag")


def check(value, message):
    if not value:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build_inputs(static):
    # The local checkout can include edits newer than its Git base. Fingerprint
    # project sources and the library actually linked, without recording HOME.
    files = [ROOT / "Makefile.map", ROOT / "third_party/miniaudio/miniaudio.h",
             HERE / "package_macos.py", HERE / "icon.cpp"]
    for folder in ("include", "src"):
        files.extend(p for p in (ROOT / folder).rglob("*")
                     if p.is_file() and p.suffix in {".c", ".cpp", ".h", ".hpp", ".inl"} and
                     "preview" not in p.relative_to(ROOT).parts)
    hashes = {p.relative_to(ROOT).as_posix(): sha(p) for p in files}
    hashes["external/libglfw3.a"] = sha(static)
    return hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()


def write_json(path, obj):
    path.write_text(json.dumps(obj, sort_keys=True, indent=2, ensure_ascii=False) + "\n",
                    encoding="utf-8")


def run(*args, capture=False):
    result = subprocess.run(args, cwd=ROOT, check=True, text=True,
                            stdout=subprocess.PIPE if capture else None)
    return result.stdout


def strict_resource(root, relative):
    # Check every component even on case-insensitive APFS. Never ship symlinks,
    # source downloads, player logs or files outside the intended resource root.
    path = root
    name = Path(os.path.normpath(relative))
    check(not name.is_absolute() and ".." not in name.parts, f"invalid asset {relative}")
    for part in name.parts:
        check(part in os.listdir(path), f"missing or wrong case: {path / part}")
        path = path / part
        check(not path.is_symlink(), f"symlink in asset path: {path}")
    check(path.is_file() and path.stat().st_size, f"missing or empty file: {path}")
    return path.relative_to(root)


def map_files(value):
    if isinstance(value, dict):
        for child in value.values():
            yield from map_files(child)
    elif isinstance(value, list):
        for child in value:
            yield from map_files(child)
    elif isinstance(value, str) and value.lower().endswith((".obj", ".jpg", ".jpeg", ".png")):
        yield Path(value) if value.startswith("res/") else Path("res/maps") / value


def collect_assets(root, *, ascension=True, riftspine=True):
    """Include the Crystal map, its two rule sets and the offline audio manifest."""
    files = {Path("res/config/weapon_presentation.json"),
             Path("res/texture/forest_arena/crystal_slate_albedo.png"),
             Path("res/audio/manifest.json")}
    config = json.loads((root / "res/config/weapon_presentation.json").read_text())
    check(config.get("enabled") and config.get("source") == "procedural",
          "expected the procedural first-person asset")
    files.add(CRYSTAL)
    if ascension:
        rules = json.loads((root / strict_resource(root, ASCENSION)).read_text())
        check(rules["version"] == 1 and
              [w["id"] for w in rules["emitters"]] == ["needler", "scatter_cannon", "rail_lance"]
              and len({c["id"] for c in rules["cards"]}) == len(rules["cards"]) == 12,
              "incomplete Crystal Ascension rules")
        files.add(ASCENSION)
    dependencies = list(map_files(json.loads((root / CRYSTAL).read_text())))
    check(any("tripo/forest/crystal_spire/parts" in str(p) for p in dependencies),
          "Crystal is missing the approved spire")
    files.update(dependencies)
    shader_dir = Path("res/shaders")
    programs = PAIRED_SHADERS + (("ascension_shard",) if ascension else ())
    files.update(shader_dir / (shader + suffix) for shader in programs
                 for suffix in (".vert", ".frag"))
    files.update(shader_dir / name for name in SHARED_SHADERS)
    audio = json.loads((root / "res/audio/manifest.json").read_text())
    clips = {clip["file"] for clip in audio["clips"]}
    check(len(clips) == len(audio["clips"]), "duplicate audio asset in manifest")
    if ascension:
        check({"asc_pick.wav", "asc_spawner_core.wav", "asc_anchor_lock.wav",
               "asc_harrier_wing.wav", "asc_hatchling_tell.wav", "asc_needler.wav",
               "asc_scatter.wav", "asc_rail_pierce.wav", "asc_pickup.wav"} <= clips,
              "incomplete Ascension audio library")
        if riftspine:
            required = {"asc_rift_" + cue + ".wav" for cue in
                        ("tell", "breach", "launch", "low", "break", "dive")}
            check(required <= clips, "incomplete Riftspine audio library")
    for clip in audio["clips"]:
        relative = strict_resource(root, Path("res/audio") / clip["file"])
        check(sha(root / relative) == clip["sha256"], f"audio asset changed: {relative}")
        files.add(relative)
    names = sorted({strict_resource(root, path) for path in files})
    return {str(name): sha(root / name) for name in names}


def notices(dest):
    dest.mkdir()
    for src in sorted((HERE / "licenses").glob("*.txt")):
        shutil.copyfile(src, dest / src.name)
    shutil.copyfile(GLFW / "LICENSE.md", dest / "glfw.txt")
    shutil.copyfile(ROOT / "third_party/miniaudio/LICENSE", dest / "miniaudio.txt")
    shutil.copyfile(HERE / "credits.md", dest / "credits.md")
    for name, header, start, end in (
            ("KHR", "KHR/khrplatform.h", "** Copyright", "*/"),
            ("stb_image", "stb/stb_image.h", "This software is available under 2 licenses", "*/")):
        text = (ROOT / "include" / header).read_text()
        offset = text.index(start)
        (dest / (name + ".txt")).write_text(text[offset:text.index(end, offset)].strip() + "\n")


def verify(app):
    resources = app / RESOURCES
    exe = app / EXECUTABLE
    run("codesign", "--verify", "--deep", "--strict", app)
    deps = [entry.strip().split(" (")[0] for entry in
            run("otool", "-L", exe, capture=True).splitlines()[1:] if entry.strip()]
    check(deps and all(d.startswith(("/System/Library/", "/usr/lib/")) for d in deps),
          f"unexpected dependency in {deps}")
    check(run("lipo", "-archs", exe, capture=True).strip() == "arm64", "expected arm64")
    manifest = json.loads((resources / "build.json").read_text())
    # Before Ascension the original candidate shipped only the endless rules.
    # Keep those frozen local builds independently verifiable.
    check(collect_assets(resources, ascension="ascension" in manifest.get("modes", []),
                         riftspine="riftspine" in manifest.get("features", [])) ==
          manifest["assets"], "bundled asset digest mismatch")
    check(set(manifest["assets"]) == {str(p.relative_to(resources)) for p in
          (resources / "res").rglob("*") if p.is_file()}, "unexpected resource in bundle")
    info = plistlib.loads((app / "Contents/Info.plist").read_bytes())
    check(info["CFBundleExecutable"] == exe.name and
          (resources / info["CFBundleIconFile"]).is_file(), "invalid Info.plist")
    checksums = {str(p.relative_to(app)): sha(p) for p in sorted(app.rglob("*")) if p.is_file()}
    result = {"id": manifest["id"], "arm64": True, "binary_sha256": sha(exe),
              "asset_count": len(manifest["assets"]), "dependencies": deps,
              "bundle_sha256": hashlib.sha256(json.dumps(checksums, sort_keys=True).encode()).hexdigest()}
    if "build_inputs_sha256" in manifest:
        result["build_inputs_sha256"] = manifest["build_inputs_sha256"]
    return result


def build(revision, jobs):
    check(platform.system() == "Darwin", "requires macOS")
    check(0 < revision < 10000 and jobs > 0, "invalid local build number or jobs")
    label = f"Silic2-Crystal-RC{revision}-arm64"
    output = ROOT / "artifacts/releases" / label
    check(not output.exists(), f"{output} already exists. Choose a new revision.")
    assets = collect_assets(ROOT)
    output.parent.mkdir(parents=True, exist_ok=True)
    static = GLFW / "lib/libglfw3.a"
    check(static.is_file(), f"GLFW static library missing under {GLFW}")
    fingerprint = build_inputs(static)
    # A private object directory guarantees that no Debug or old SDK objects leak
    # into the package. Build paths remain relative even for a checkout with spaces.
    with tempfile.TemporaryDirectory(dir=output.parent, prefix="work-") as temp:
        stage = Path(temp)
        obj = (stage / "build").relative_to(ROOT)
        run("make", "-f", "Makefile.map", "BUILD=release", f"BUILD_DIR={obj}",
            f"APP_TARGET={obj}/Silic2", f"GLFW_LIB={static}", f"-j{jobs}", "all")
        app = stage / "Silic2 Crystal.app"
        exe = app / EXECUTABLE
        exe.parent.mkdir(parents=True)
        shutil.copyfile(stage / "build/Silic2", exe)
        exe.chmod(0o755)
        minimum = re.search(r"minos\s+([\d.]+)", run("vtool", "-show-build", exe, capture=True))
        check(minimum, "missing deployment target")
        info = dict(CFBundleDevelopmentRegion="en", CFBundleDisplayName="Silic2 Crystal",
                    CFBundleExecutable=exe.name, CFBundleName="Silic2 Crystal",
                    CFBundleIdentifier="local.silic2.crystal", CFBundleInfoDictionaryVersion="6.0",
                    CFBundleShortVersionString=f"0.1.{revision}", CFBundleVersion=str(revision),
                    CFBundleIconFile="Silic2.icns", CFBundlePackageType="APPL",
                    NSHighResolutionCapable=True, LSMinimumSystemVersion=minimum.group(1))
        (app / "Contents/Info.plist").write_bytes(plistlib.dumps(info))
        resources = app / RESOURCES
        for name in assets:
            (resources / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, resources / name)
        notices(resources / "Licenses")
        run("clang++", "-std=c++17", "-O2", HERE / "icon.cpp", "-lz", "-o", stage / "icon")
        run(stage / "icon", resources / info["CFBundleIconFile"])
        write_json(resources / "build.json", {"id": label, "assets": assets,
                   "modes": ["ascension", "endless"],
                   "features": ["riftspine", "pack_tactics"],
                   "build_inputs_sha256": fingerprint,
                   "source_base": run("git", "rev-parse", "HEAD", capture=True).strip()})
        run("codesign", "--force", "--sign", "-", "--timestamp=none", app)
        report = verify(app)
        check(build_inputs(static) == fingerprint and collect_assets(ROOT) == assets,
              "source or runtime asset changed during export")
        output.mkdir()
        app.rename(output / app.name)
        write_json(output / "verification.json", report)
        print(json.dumps(report, indent=2))
        print(output / app.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--revision", type=int, help="unique positive local build number")
    action.add_argument("--verify", type=Path, help="audit a previously exported .app")
    action.add_argument("--audit-assets", action="store_true", help="inspect the source tree only")
    parser.add_argument("-j", type=int, default=4)
    args = parser.parse_args()
    if args.verify:
        print(json.dumps(verify(args.verify.resolve()), indent=2))
    elif args.audit_assets:
        catalog = collect_assets(ROOT)
        print(len(catalog), "runtime files,", sum((ROOT / p).stat().st_size for p in catalog), "bytes")
    else:
        build(args.revision, args.j)
