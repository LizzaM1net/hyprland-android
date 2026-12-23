#!/usr/bin/env python3
"""Group packages/<name>/PKGBUILD into build layers from local depends.

GitHub Actions cannot emit a variable-length job chain, so this script
fills a fixed number of layer slots. Empty slots stay unused.
"""
from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

MAX_LAYERS = int(os.environ.get("MAX_LAYERS", "8"))
DEP_KEYS = (
    "depends",
    "makedepends",
    "depends_aarch64",
    "makedepends_aarch64",
)
PROVIDE_KEYS = ("provides", "provides_aarch64")
ASSIGN_RE = re.compile(
    r"^(?P<key>pkgname|pkgbase|"
    + "|".join(DEP_KEYS + PROVIDE_KEYS)
    + r")(?P<append>\+)?=(?P<value>.*)$"
)


def strip_comment(line: str) -> str:
    out = []
    quote = None
    i = 0
    while i < len(line):
        ch = line[i]
        if quote:
            out.append(ch)
            if ch == quote and not (quote == '"' and i > 0 and line[i - 1] == "\\"):
                quote = None
            i += 1
            continue
        if ch in ("'", '"'):
            quote = ch
            out.append(ch)
            i += 1
            continue
        if ch == "#":
            break
        out.append(ch)
        i += 1
    return "".join(out).rstrip()


def unquote(token: str) -> str:
    if len(token) >= 2 and token[0] == token[-1] and token[0] in ("'", '"'):
        return token[1:-1]
    return token


def split_tokens(blob: str) -> list[str]:
    tokens = []
    buf = []
    quote = None
    for ch in blob:
        if quote:
            buf.append(ch)
            if ch == quote:
                quote = None
            continue
        if ch in ("'", '"'):
            quote = ch
            buf.append(ch)
            continue
        if ch.isspace():
            if buf:
                tokens.append(unquote("".join(buf)))
                buf = []
            continue
        buf.append(ch)
    if buf:
        tokens.append(unquote("".join(buf)))
    return [t for t in tokens if t]


def dep_name(spec: str) -> str:
    name = spec.split(":", 1)[0]
    for sep in ("<", ">", "="):
        name = name.split(sep, 1)[0]
    return name.strip()


def expand(token: str, names: dict[str, str]) -> str:
    def repl(match: re.Match[str]) -> str:
        key = match.group(1) or match.group(2)
        return names.get(key, match.group(0))

    return re.sub(r"\$\{([A-Za-z_][A-Za-z0-9_]*)\}|\$([A-Za-z_][A-Za-z0-9_]*)", repl, token)


def parse_pkgbuild(path: Path) -> dict[str, list[str]]:
    text = path.read_text(encoding="utf-8")
    lines = [strip_comment(line) for line in text.splitlines()]
    values: dict[str, list[str]] = {key: [] for key in ("pkgname", "pkgbase", *DEP_KEYS, *PROVIDE_KEYS)}
    i = 0
    depth = 0
    while i < len(lines):
        line = lines[i].strip()
        # package_*() functions rewrite depends for the split package.
        # Layering uses the top-level metadata only.
        if depth == 0:
            match = ASSIGN_RE.match(line)
        else:
            match = None
        depth += line.count("{") - line.count("}")
        if depth < 0:
            depth = 0
        if not match:
            i += 1
            continue
        key = match.group("key")
        raw = match.group("value").strip()
        if raw.startswith("("):
            blob = raw[1:]
            while ")" not in blob and i + 1 < len(lines):
                i += 1
                blob += " " + lines[i].strip()
            if ")" not in blob:
                raise SystemExit(f"{path}: unclosed {key}=(")
            blob = blob[: blob.index(")")]
            tokens = split_tokens(blob)
        else:
            tokens = split_tokens(raw) if raw else []
        if match.group("append"):
            values[key].extend(tokens)
        else:
            values[key] = tokens
        i += 1
    return values


def load_packages(root: Path) -> tuple[dict[str, dict], dict[str, str]]:
    packages: dict[str, dict] = {}
    owner: dict[str, str] = {}
    for pkgbuild in sorted(root.glob("packages/*/PKGBUILD")):
        directory = pkgbuild.parent.name
        parsed = parse_pkgbuild(pkgbuild)
        pkgnames = parsed["pkgname"] or [directory]
        pkgbase = (parsed["pkgbase"] or pkgnames[:1] or [directory])[0]
        names = {"pkgname": pkgnames[0], "pkgbase": pkgbase}
        provides = [expand(tok, names) for key in PROVIDE_KEYS for tok in parsed[key]]
        deps = [dep_name(expand(tok, names)) for key in DEP_KEYS for tok in parsed[key]]
        packages[directory] = {
            "pkgnames": pkgnames,
            "provides": provides,
            "deps": deps,
        }
        for alias in [directory, *pkgnames, *provides]:
            if alias:
                owner[alias] = directory
    if not packages:
        raise SystemExit("no packages/*/PKGBUILD found")
    skip = {name for name in os.environ.get("SKIP_PACKAGES", "").split() if name}
    if skip:
        changed = True
        while changed:
            changed = False
            for directory, meta in list(packages.items()):
                if directory in skip:
                    continue
                if any(owner.get(dep) in skip for dep in meta["deps"]):
                    skip.add(directory)
                    changed = True
        for directory in skip:
            packages.pop(directory, None)
        owner = {alias: directory for alias, directory in owner.items() if directory in packages}
        if not packages:
            raise SystemExit("SKIP_PACKAGES removed every package")
    return packages, owner


def local_deps(directory: str, packages: dict[str, dict], owner: dict[str, str]) -> set[str]:
    found = set()
    for dep in packages[directory]["deps"]:
        target = owner.get(dep)
        if target and target != directory:
            found.add(target)
    return found


def layers_for(packages: dict[str, dict], owner: dict[str, str]) -> list[list[str]]:
    remaining = set(packages)
    resolved: set[str] = set()
    layers: list[list[str]] = []
    graph = {name: local_deps(name, packages, owner) for name in packages}
    while remaining:
        ready = sorted(name for name in remaining if graph[name] <= resolved)
        if not ready:
            cycle = ", ".join(sorted(remaining))
            raise SystemExit(f"dependency cycle among local packages: {cycle}")
        layers.append(ready)
        resolved.update(ready)
        remaining.difference_update(ready)
    if len(layers) > MAX_LAYERS:
        raise SystemExit(
            f"{len(layers)} layers needed, but the workflow only declares {MAX_LAYERS}"
        )
    return layers


def emit(layers: list[list[str]]) -> None:
    slots = layers + [[] for _ in range(MAX_LAYERS - len(layers))]
    outputs = {
        "layer_count": str(len(layers)),
        "max_layers": str(MAX_LAYERS),
    }
    prior = False
    for index, packages in enumerate(slots):
        outputs[f"layer{index}"] = json.dumps(packages, separators=(",", ":"))
        outputs[f"prior{index}"] = "true" if prior else "false"
        prior = prior or bool(packages)
    github_output = os.environ.get("GITHUB_OUTPUT")
    if github_output:
        with open(github_output, "a", encoding="utf-8") as fh:
            for key, value in outputs.items():
                fh.write(f"{key}={value}\n")
    print(json.dumps({"layers": layers, **outputs}, indent=2))


def main() -> None:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
    packages, owner = load_packages(root)
    emit(layers_for(packages, owner))


if __name__ == "__main__":
    main()
