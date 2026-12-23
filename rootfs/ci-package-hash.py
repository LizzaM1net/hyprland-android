#!/usr/bin/env python3
"""Hash each local package together with the packages it depends on.

A cache key changes when the package tree, a local dependency, the CI
build helper, or the alarm-rootfs image digest changes.
"""
from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import sys
from pathlib import Path

SKIP_DIR_NAMES = {".git", "src", "pkg", "__pycache__"}
SKIP_SUFFIXES = (".pkg.tar", ".pkg.tar.zst", ".pkg.tar.xz", ".pkg.tar.gz")


def load_discover(root: Path):
    path = root / "rootfs" / "ci-discover-layers.py"
    spec = importlib.util.spec_from_file_location("ci_discover_layers", path)
    if spec is None or spec.loader is None:
        raise SystemExit(f"cannot load {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def iter_files(path: Path) -> list[Path]:
    if path.is_file() or path.is_symlink():
        return [path]
    files: list[Path] = []
    for child in sorted(path.rglob("*")):
        if any(part in SKIP_DIR_NAMES for part in child.relative_to(path).parts):
            continue
        if child.is_symlink() or child.is_file():
            if child.name.endswith(SKIP_SUFFIXES):
                continue
            files.append(child)
    return files


def hash_path(hasher: hashlib._Hash, root: Path, path: Path) -> None:
    rel = path.relative_to(root).as_posix()
    hasher.update(rel.encode())
    hasher.update(b"\0")
    if path.is_symlink():
        hasher.update(b"symlink\0")
        hasher.update(os.readlink(path).encode())
        hasher.update(b"\0")
        return
    mode = b"x" if path.stat().st_mode & 0o111 else b"-"
    hasher.update(mode)
    hasher.update(b"\0")
    hasher.update(path.read_bytes())
    hasher.update(b"\0")


def hash_inputs(root: Path, paths: list[Path]) -> str:
    hasher = hashlib.sha256()
    for path in paths:
        if not path.exists() and not path.is_symlink():
            raise SystemExit(f"missing hash input: {path}")
        for file in iter_files(path):
            hash_path(hasher, root, file)
    return hasher.hexdigest()


def package_hashes(root: Path, image_digest: str) -> dict[str, str]:
    discover = load_discover(root)
    packages, owner = discover.load_packages(root)
    shared = [
        root / "rootfs" / "ci-build-package.sh",
        root / "rootfs" / "ci-package-hash.py",
        root / ".github" / "actions" / "build-package" / "action.yml",
    ]
    shared_hash = hash_inputs(root, shared)
    own: dict[str, str] = {}
    for name in packages:
        paths = [root / "packages" / name]
        if name == "ws-egl":
            paths.append(root / "ws-egl")
        own[name] = hash_inputs(root, paths)

    resolved: dict[str, str] = {}

    def full_hash(name: str) -> str:
        if name in resolved:
            return resolved[name]
        hasher = hashlib.sha256()
        hasher.update(image_digest.encode())
        hasher.update(b"\0")
        hasher.update(shared_hash.encode())
        hasher.update(b"\0")
        hasher.update(own[name].encode())
        for dep in sorted(discover.local_deps(name, packages, owner)):
            hasher.update(b"\0")
            hasher.update(dep.encode())
            hasher.update(b"\0")
            hasher.update(full_hash(dep).encode())
        resolved[name] = hasher.hexdigest()
        return resolved[name]

    return {name: full_hash(name) for name in sorted(packages)}


def main() -> None:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
    image_digest = os.environ.get("ALARM_ROOTFS_DIGEST", "").strip()
    if not image_digest:
        raise SystemExit("ALARM_ROOTFS_DIGEST is required")
    hashes = package_hashes(root, image_digest)
    payload = json.dumps(hashes, separators=(",", ":"), sort_keys=True)
    github_output = os.environ.get("GITHUB_OUTPUT")
    if github_output:
        with open(github_output, "a", encoding="utf-8") as fh:
            fh.write(f"hashes={payload}\n")
    print(json.dumps(hashes, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
