"""Runs the built Avalonia AppHost against the built native app.dll."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import subprocess
import sys
from typing import Sequence

from build_app import (
    BuildConfig,
    apphost_exe_path,
    resolve_build_dir,
)
from toolchain import REPO_ROOT, toolchain_env


@dataclass(frozen=True)
class RunOptions:
    config: BuildConfig
    build_dir: Path


def parse_args(argv: Sequence[str]) -> RunOptions:
    parser: argparse.ArgumentParser = argparse.ArgumentParser(
        description="Run the built Avalonia AppHost."
    )
    parser.add_argument(
        "--release",
        action="store_true",
        help="Run Release AppHost against cmake-build-release/bin.",
    )
    parser.add_argument(
        "--build-dir",
        type=str,
        default=None,
        help="CMake build directory relative to the repo root.",
    )

    ns: argparse.Namespace = parser.parse_args(argv)
    config: BuildConfig = "Release" if ns.release else "Debug"
    return RunOptions(
        config=config,
        build_dir=resolve_build_dir(config, ns.build_dir),
    )


def main(argv: Sequence[str]) -> int:
    options: RunOptions = parse_args(argv)
    exe_path: Path = apphost_exe_path(options.config)
    data_root: Path = options.build_dir / "bin"
    native_dll: Path = data_root / "app.dll"

    if not exe_path.is_file():
        print(f"AppHost executable not found: {exe_path} (run build_app.cmd first)", file=sys.stderr)
        return 1
    if not native_dll.is_file():
        print(f"Native DLL not found: {native_dll} (run build_app.cmd first)", file=sys.stderr)
        return 1

    log_path: Path = options.build_dir / "apphost.log"
    print(f"AppHost output is also written to {log_path}", flush=True)
    process: subprocess.Popen[bytes] = subprocess.Popen(
        [str(exe_path), str(data_root)],
        cwd=REPO_ROOT,
        env=toolchain_env(),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    assert process.stdout is not None
    with open(log_path, "wb") as log:
        for line in process.stdout:
            log.write(line)
            log.flush()
            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()
    return process.wait()


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
