"""Builds the native app DLL and Avalonia AppHost."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import subprocess
import sys
from typing import Literal, Sequence

from toolchain import CMAKE_EXE, DOTNET_EXE, REPO_ROOT, TOOLCHAIN_FILE, toolchain_env

type BuildConfig = Literal["Debug", "Release"]
type TargetName = str

APPHOST_PROJECT: Path = REPO_ROOT / "BC" / "Avalonia" / "AppHost" / "AppHost.csproj"
APPHOST_TFM: str = "net10.0"
CMAKE_CACHE_NAME: str = "CMakeCache.txt"
DEFAULT_DEBUG_BUILD_DIR: str = "cmake-build-mingw"
DEFAULT_RELEASE_BUILD_DIR: str = "cmake-build-release"
DEFAULT_NATIVE_TARGET: TargetName = "app"


@dataclass(frozen=True)
class BuildOptions:
    config: BuildConfig
    build_dir: Path
    native_target: TargetName
    build_native: bool
    build_avalonia: bool


def resolve_build_dir(config: BuildConfig, override: str | None) -> Path:
    default_dir_name: str = (
        DEFAULT_RELEASE_BUILD_DIR if config == "Release" else DEFAULT_DEBUG_BUILD_DIR
    )
    build_dir_name: str = override if override is not None else default_dir_name
    build_dir: Path = Path(build_dir_name)
    if not build_dir.is_absolute():
        build_dir = REPO_ROOT / build_dir
    return build_dir


def apphost_exe_path(config: BuildConfig) -> Path:
    return APPHOST_PROJECT.parent / "bin" / config / APPHOST_TFM / "AppHost.exe"


def parse_args(argv: Sequence[str]) -> BuildOptions:
    parser: argparse.ArgumentParser = argparse.ArgumentParser(
        description="Build native app.dll and Avalonia AppHost."
    )
    parser.add_argument(
        "--release",
        action="store_true",
        help="Build Release configuration into cmake-build-release.",
    )
    parser.add_argument(
        "--build-dir",
        type=str,
        default=None,
        help="CMake build directory relative to the repo root.",
    )
    parser.add_argument(
        "--target",
        type=str,
        default=DEFAULT_NATIVE_TARGET,
        help=f"CMake target to build (default: {DEFAULT_NATIVE_TARGET}).",
    )
    parser.add_argument(
        "--no-native",
        action="store_true",
        help="Skip the CMake native build step.",
    )
    parser.add_argument(
        "--no-avalonia",
        action="store_true",
        help="Skip the dotnet build step.",
    )

    ns: argparse.Namespace = parser.parse_args(argv)
    config: BuildConfig = "Release" if ns.release else "Debug"

    return BuildOptions(
        config=config,
        build_dir=resolve_build_dir(config, ns.build_dir),
        native_target=str(ns.target),
        build_native=not bool(ns.no_native),
        build_avalonia=not bool(ns.no_avalonia),
    )


def run_step(
    label: str,
    command: Sequence[str],
) -> None:
    """
    Runs the command in the repository root with the pinned tools; exits with its code when it fails.
    """
    print(f"==> {label}", flush=True)
    result: subprocess.CompletedProcess[bytes] = subprocess.run(
        command,
        cwd=REPO_ROOT,
        env=toolchain_env(),
        check=False,
    )
    if result.returncode != 0:
        raise SystemExit(result.returncode)


def cached_toolchain_file(build_dir: Path) -> Path | None:
    """
    @return CMAKE_TOOLCHAIN_FILE of the build directory's CMake cache, None when it has none
    """
    prefix: str = "CMAKE_TOOLCHAIN_FILE:"
    for line in (build_dir / CMAKE_CACHE_NAME).read_text(encoding="utf-8").splitlines():
        if line.startswith(prefix):
            return Path(line.partition("=")[2]).resolve()
    return None


def configure_native(build_dir: Path, config: BuildConfig) -> None:
    """
    Configures the build directory with Toolchain/toolchain.cmake when it has no CMake cache or no build.ninja.
    Exits when the existing cache was configured with another toolchain,
    and when the directory has files but no CMake cache.
    """
    if (build_dir / CMAKE_CACHE_NAME).is_file():
        if cached_toolchain_file(build_dir) != TOOLCHAIN_FILE:
            raise SystemExit(
                f"{build_dir} was configured without {TOOLCHAIN_FILE}; delete it with clean_build.cmd --full"
            )
        if (build_dir / "build.ninja").is_file():
            return
    elif build_dir.is_dir() and any(build_dir.iterdir()):
        raise SystemExit(
            f"{build_dir} has files but no {CMAKE_CACHE_NAME}; delete it with clean_build.cmd --full"
        )
    run_step(
        f"Native CMake configure ({config})",
        [
            str(CMAKE_EXE), "-S", str(REPO_ROOT), "-B", str(build_dir), "-G", "Ninja",
            f"-DCMAKE_BUILD_TYPE={config}",
            f"-DCMAKE_TOOLCHAIN_FILE={TOOLCHAIN_FILE.as_posix()}",
        ],
    )


def build_native(build_dir: Path, config: BuildConfig, target: TargetName) -> None:
    """
    Configures the build directory if needed, then builds the CMake target.
    """
    configure_native(build_dir, config)
    run_step(
        f"Native CMake build ({build_dir.name}, target={target})",
        [str(CMAKE_EXE), "--build", str(build_dir), "--target", target],
    )


def build_avalonia(config: BuildConfig) -> None:
    run_step(
        f"Avalonia build ({config})",
        [str(DOTNET_EXE), "build", str(APPHOST_PROJECT), "-c", config],
    )


def main(argv: Sequence[str]) -> int:
    options: BuildOptions = parse_args(argv)
    if options.build_native:
        build_native(options.build_dir, options.config, options.native_target)
    if options.build_avalonia:
        build_avalonia(options.config)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
