"""Stamp the matching compiled JavaScript and WASM with one cache identity."""
import hashlib
import json
from pathlib import Path
import sys


def stamp(folder: Path) -> str:
    digest = hashlib.sha256()
    for name in ("galaga.js", "galaga.wasm"):
        path = folder / name
        with path.open("rb") as stream:
            part = hashlib.file_digest(stream, "sha256").digest()
        digest.update(part)
    token = digest.hexdigest()
    (folder / "galaga-build.json").write_text(json.dumps({"build": token}) + "\n", encoding="ascii")
    return token


if __name__ == "__main__":
    print(stamp(Path(sys.argv[1])))
