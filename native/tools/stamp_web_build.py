"""Stamp the matching compiled JavaScript and WASM with one cache identity."""
import hashlib
import json
import re
from pathlib import Path
import sys


def stamp(folder: Path, version: str) -> str:
    if not re.fullmatch(r"(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){2}", version):
        raise ValueError("Expected a numeric native project version")
    digest = hashlib.sha256()
    for name in ("galaga.js", "galaga.wasm"):
        path = folder / name
        with path.open("rb") as stream:
            part = hashlib.file_digest(stream, "sha256").digest()
        digest.update(part)
    token = digest.hexdigest()
    (folder / "galaga-build.json").write_text(json.dumps({"build": token, "version": version}) + "\n", encoding="ascii")
    return token


if __name__ == "__main__":
    print(stamp(Path(sys.argv[1]), sys.argv[2]))
