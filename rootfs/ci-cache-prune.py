#!/usr/bin/env python3
"""Keep one GitHub Actions cache per package on the current git ref.

Package caches are keyed pkg-<name>-<sha256>. Older hashes for the same
package, and caches for packages that no longer exist, are deleted.
"""
from __future__ import annotations

import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

KEY_RE = re.compile(r"^pkg-(?P<name>.+)-(?P<hash>[0-9a-f]{64})$")


def api(method: str, url: str, token: str) -> tuple[int, object]:
    request = urllib.request.Request(
        url,
        method=method,
        headers={
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {token}",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    try:
        with urllib.request.urlopen(request) as response:
            body = response.read()
            payload = json.loads(body.decode()) if body else None
            return response.status, payload
    except urllib.error.HTTPError as error:
        detail = error.read().decode(errors="replace")
        raise SystemExit(f"{method} {url} failed: {error.code} {detail}") from error


def list_caches(repo: str, token: str, ref: str) -> list[dict]:
    caches: list[dict] = []
    page = 1
    while True:
        query = urllib.parse.urlencode({"per_page": 100, "page": page, "ref": ref})
        _, payload = api(
            "GET",
            f"https://api.github.com/repos/{repo}/actions/caches?{query}",
            token,
        )
        assert isinstance(payload, dict)
        batch = payload.get("actions_caches") or []
        caches.extend(batch)
        if len(batch) < 100:
            return caches
        page += 1


def main() -> None:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    repo = os.environ.get("GITHUB_REPOSITORY")
    ref = os.environ.get("GITHUB_REF")
    if not token or not repo or not ref:
        raise SystemExit("GITHUB_TOKEN, GITHUB_REPOSITORY and GITHUB_REF are required")

    hashes_path = os.environ.get("PACKAGE_HASHES")
    if hashes_path:
        hashes = json.loads(Path(hashes_path).read_text(encoding="utf-8"))
    else:
        raw = os.environ.get("PACKAGE_HASHES_JSON")
        if not raw:
            raise SystemExit("PACKAGE_HASHES or PACKAGE_HASHES_JSON is required")
        hashes = json.loads(raw)

    deleted = 0
    kept = 0
    for cache in list_caches(repo, token, ref):
        key = cache.get("key") or ""
        match = KEY_RE.match(key)
        if not match:
            continue
        name = match.group("name")
        digest = match.group("hash")
        if hashes.get(name) == digest:
            kept += 1
            continue
        cache_id = cache["id"]
        print(f"delete {key} id={cache_id}")
        api(
            "DELETE",
            f"https://api.github.com/repos/{repo}/actions/caches/{cache_id}",
            token,
        )
        deleted += 1
    print(f"kept {kept} current package caches, deleted {deleted} stale caches")


if __name__ == "__main__":
    main()
