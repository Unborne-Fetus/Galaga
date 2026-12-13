"""Embed the GitHub version in a Godot export without changing repository tags."""
import re
import sys
from pathlib import Path

PROJECT_VERSION = re.compile(r'^config/version="([^"]+)"$', re.M)
RELEASE_TAG = re.compile(r"v([0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?)")
COMMIT = re.compile(r"[0-9a-f]{40}")


def stamp(project: Path, ref: str, commit: str) -> str:
    source = project.read_text(encoding="utf-8")
    versions = PROJECT_VERSION.findall(source)
    if len(versions) != 1:
        raise ValueError("Expected exactly one Godot application version")
    if ref.startswith("refs/tags/"):
        match = RELEASE_TAG.fullmatch(ref.removeprefix("refs/tags/"))
        if not match:
            raise ValueError(f"Unexpected release tag: {ref}")
        version = match[1]
    else:
        if not COMMIT.fullmatch(commit):
            raise ValueError("Expected a full commit SHA")
        version = f"{versions[0]}+{commit[:8]}"
    project.write_text(PROJECT_VERSION.sub(lambda _: f'config/version="{version}"', source), encoding="utf-8")
    return version


if __name__ == "__main__":
    path, ref, commit = sys.argv[1:]
    print(f"Galaga build version: v{stamp(Path(path), ref, commit)}")
