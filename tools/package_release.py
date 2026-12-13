"""Package only the expected Godot desktop export files."""
import hashlib
import stat
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


def package(source: Path, dest: Path, guide: Path) -> None:
    dest.mkdir(parents=True, exist_ok=True)
    sums = []
    for platform, executable, magic in (
        ("Windows", "Galaga.exe", b"MZ"),
        ("Linux", "Galaga.x86_64", b"\x7fELF"),
    ):
        directory = source / platform.lower()
        binary = directory / executable
        pack = directory / "Galaga.pck"
        for artifact, signature in ((binary, magic), (pack, b"GDPC")):
            if not artifact.is_file() or artifact.stat().st_size < 1024:
                raise ValueError(f"Missing or incomplete export: {artifact.name}")
            with artifact.open("rb") as stream:
                if stream.read(len(signature)) != signature:
                    raise ValueError(f"Bad export signature: {artifact.name}")
        if platform == "Linux":
            binary.chmod(binary.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        name = f"Galaga-{platform}-x86_64.zip"
        target = dest / name
        with ZipFile(target, "w", ZIP_DEFLATED) as bundle:
            bundle.write(binary, executable)
            bundle.write(pack, "Galaga.pck")
            bundle.write(guide, "README.txt")
        with target.open("rb") as stream:
            sums.append(f"{hashlib.file_digest(stream, 'sha256').hexdigest()}  {name}\n")
    (dest / "SHA256SUMS.txt").write_text("".join(sums), encoding="ascii")


if __name__ == "__main__":
    package(*(Path(value) for value in sys.argv[1:]))
