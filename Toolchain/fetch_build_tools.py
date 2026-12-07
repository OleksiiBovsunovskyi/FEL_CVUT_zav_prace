"""Downloads, verifies and extracts the archives of toolchain.json into .tools; uses the standard library only."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from typing import Any, Literal, NamedTuple, TypedDict, cast
import urllib.request

from toolchain import TOOLS_DIR

type ToolDirName = str
type ArchiveUrl = str

MANIFEST_PATH: Path = Path(__file__).resolve().parent / "toolchain.json"
DOWNLOADS_DIR: Path = TOOLS_DIR / "downloads"
STAMP_NAME: str = ".toolchain-stamp.json"
# Windows' bsdtar; reads zip, tar.gz and tar.zst.
SYSTEM_TAR: Path = Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "tar.exe"
# Package metadata at the root of every MSYS2 package.
MSYS2_METADATA: tuple[str, ...] = (".PKGINFO", ".BUILDINFO", ".MTREE", ".INSTALL")
DOWNLOAD_CHUNK_BYTES: int = 1 << 20


class Archive(TypedDict):
    name: str
    url: ArchiveUrl
    # "<hashlib algorithm>:<hex digest>"
    hash: str
    # Directory under .tools every archive of the same "into" is extracted to.
    into: ToolDirName
    # Leading path components dropped on extraction.
    strip: int


class Manifest(TypedDict):
    archives: list[Archive]


class ExpectedHash(NamedTuple):
    algorithm: Literal["sha256", "sha512"]
    hex_digest: str


class ToolchainError(Exception):
    pass


def load_manifest() -> Manifest:
    raw: Any = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    return cast(Manifest, raw)


def parse_hash(archive: Archive) -> ExpectedHash:
    algorithm, _, hex_digest = archive["hash"].partition(":")
    if algorithm not in ("sha256", "sha512") or not hex_digest:
        raise ToolchainError(f"{archive['name']}: hash must be sha256:<hex> or sha512:<hex>")
    return ExpectedHash(cast(Literal["sha256", "sha512"], algorithm), hex_digest.lower())


def download_path(archive: Archive) -> Path:
    return DOWNLOADS_DIR / archive["url"].rsplit("/", 1)[-1]


def file_digest(path: Path, algorithm: str) -> str:
    digest: hashlib._Hash = hashlib.new(algorithm)
    with open(path, "rb") as file:
        while chunk := file.read(DOWNLOAD_CHUNK_BYTES):
            digest.update(chunk)
    return digest.hexdigest()


def download_verified(archive: Archive) -> Path:
    """
    Downloads the archive into .tools/downloads unless a copy with the expected hash is already there.
    @return path of the verified archive
    """
    expected: ExpectedHash = parse_hash(archive)
    target: Path = download_path(archive)
    if target.is_file() and file_digest(target, expected.algorithm) == expected.hex_digest:
        return target

    DOWNLOADS_DIR.mkdir(parents=True, exist_ok=True)
    partial: Path = target.with_name(target.name + ".part")
    print(f"  downloading {archive['name']}: {archive['url']}", flush=True)
    with urllib.request.urlopen(archive["url"]) as response, open(partial, "wb") as file:
        shutil.copyfileobj(response, file, DOWNLOAD_CHUNK_BYTES)

    actual: str = file_digest(partial, expected.algorithm)
    if actual != expected.hex_digest:
        partial.unlink()
        raise ToolchainError(
            f"{archive['name']}: {expected.algorithm} mismatch\n  expected {expected.hex_digest}\n  got      {actual}"
        )
    partial.replace(target)
    return target


def extract(archive_file: Path, archive: Archive, destination: Path) -> None:
    command: list[str] = [str(SYSTEM_TAR), "-xf", str(archive_file), "-C", str(destination)]
    if archive["strip"] > 0:
        command += ["--strip-components", str(archive["strip"])]
    for name in MSYS2_METADATA:
        command += ["--exclude", name]
    result: subprocess.CompletedProcess[bytes] = subprocess.run(command, check=False)
    if result.returncode != 0:
        raise ToolchainError(f"{archive['name']}: extracting {archive_file} failed")


def group_by_tool_dir(manifest: Manifest) -> dict[ToolDirName, list[Archive]]:
    groups: dict[ToolDirName, list[Archive]] = {}
    for archive in manifest["archives"]:
        groups.setdefault(archive["into"], []).append(archive)
    return groups


def install_tool_dir(name: ToolDirName, archives: list[Archive]) -> None:
    """
    Recreates .tools/<name> from its archives when its stamp differs from the manifest entries.
    """
    tool_dir: Path = TOOLS_DIR / name
    stamp_path: Path = tool_dir / STAMP_NAME
    stamp: str = json.dumps(archives, sort_keys=True)
    if stamp_path.is_file() and stamp_path.read_text(encoding="utf-8") == stamp:
        return

    print(f"==> Installing {name} into {tool_dir}", flush=True)
    files: list[Path] = [download_verified(archive) for archive in archives]
    if tool_dir.exists():
        shutil.rmtree(tool_dir)
    tool_dir.mkdir(parents=True)
    for archive_file, archive in zip(files, archives, strict=True):
        extract(archive_file, archive, tool_dir)
    stamp_path.write_text(stamp, encoding="utf-8")


def remove_unlisted_downloads(manifest: Manifest) -> None:
    if not DOWNLOADS_DIR.is_dir():
        return
    listed: set[str] = {download_path(archive).name for archive in manifest["archives"]}
    for file in DOWNLOADS_DIR.iterdir():
        if file.name not in listed:
            file.unlink()


def main() -> int:
    if not SYSTEM_TAR.is_file():
        print(f"No {SYSTEM_TAR}; Windows 10 1803 or newer is required.", file=sys.stderr)
        return 1
    manifest: Manifest = load_manifest()
    try:
        for name, archives in group_by_tool_dir(manifest).items():
            install_tool_dir(name, archives)
    except (ToolchainError, OSError) as error:
        print(f"Toolchain setup failed: {error}", file=sys.stderr)
        return 1
    remove_unlisted_downloads(manifest)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
