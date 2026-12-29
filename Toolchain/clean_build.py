"""Deletes build outputs and baked assets, so the next build_app.py run rebuilds and rebakes everything."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import shutil
import stat
import sys
from typing import Callable, Sequence

from build_app import (
    APPHOST_NO_EDITOR_PROJECT,
    APPHOST_PROJECT,
    CMAKE_CACHE_NAME,
    BuildConfig,
    build_native,
    resolve_build_dir,
    run_step,
)
from toolchain import DOTNET_EXE, REPO_ROOT

# Baked .pmma directories, relative to the build directory: bake output, and its copy next to app.dll.
BAKED_ASSET_DIRS: tuple[Path, ...] = (Path("BC") / "App" / "Assets", Path("bin") / "Assets")


@dataclass(frozen=True)
class CleanOptions:
    config: BuildConfig
    build_dir: Path
    full: bool
    clean_avalonia: bool


def parse_args(argv: Sequence[str]) -> CleanOptions:
    parser: argparse.ArgumentParser = argparse.ArgumentParser(
        description="Delete native build outputs, baked assets and the outputs of both Avalonia hosts."
    )
    parser.add_argument(
        "--release",
        action="store_true",
        help="Clean the Release configuration in cmake-build-release.",
    )
    parser.add_argument(
        "--build-dir",
        type=str,
        default=None,
        help="CMake build directory relative to the repo root.",
    )
    parser.add_argument(
        "--full",
        action="store_true",
        help="Delete the whole build directory, including the CMake cache and fetched dependencies.",
    )
    parser.add_argument(
        "--no-avalonia",
        action="store_true",
        help="Skip the dotnet clean step.",
    )

    ns: argparse.Namespace = parser.parse_args(argv)
    config: BuildConfig = "Release" if ns.release else "Debug"

    return CleanOptions(
        config=config,
        build_dir=resolve_build_dir(config, ns.build_dir),
        full=bool(ns.full),
        clean_avalonia=not bool(ns.no_avalonia),
    )


def remove_read_only(function: Callable[[str], object], path: str, error: BaseException) -> None:
    """
    shutil.rmtree error handler: clears the read-only attribute and repeats the failed removal.
    @note Git marks the object files of FetchContent clones read-only.
    """
    if not isinstance(error, PermissionError):
        raise error
    os.chmod(path, stat.S_IWRITE)
    function(path)


def remove_directory(directory: Path) -> None:
    if not directory.exists():
        return
    print(f"==> Deleting {directory}", flush=True)
    shutil.rmtree(directory, onexc=remove_read_only)


def delete_build_dir(build_dir: Path) -> None:
    if build_dir == REPO_ROOT or REPO_ROOT not in build_dir.parents:
        raise SystemExit(f"Refusing to delete {build_dir}: not a directory inside {REPO_ROOT}")
    remove_directory(build_dir)


def clean_native(build_dir: Path, config: BuildConfig) -> None:
    """
    Runs the CMake clean target, deletes the baked assets and marks the CMake cache as changed.
    Bake rules are chosen when CMake configures; a newer CMake cache makes the next build reconfigure.
    """
    cache: Path = build_dir / CMAKE_CACHE_NAME
    if not cache.exists():
        print(f"==> No CMake cache in {build_dir}, nothing to clean", flush=True)
        return
    build_native(build_dir, config, "clean")
    for relative in BAKED_ASSET_DIRS:
        remove_directory(build_dir / relative)
    cache.touch()


def clean_avalonia(config: BuildConfig) -> None:
    for project in (APPHOST_PROJECT, APPHOST_NO_EDITOR_PROJECT):
        run_step(
            f"Avalonia clean ({project.stem}, {config})",
            [str(DOTNET_EXE), "clean", str(project), "-c", config],
        )


def main(argv: Sequence[str]) -> int:
    options: CleanOptions = parse_args(argv)
    if options.full:
        delete_build_dir(options.build_dir)
    else:
        clean_native(options.build_dir, options.config)
    if options.clean_avalonia:
        clean_avalonia(options.config)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
