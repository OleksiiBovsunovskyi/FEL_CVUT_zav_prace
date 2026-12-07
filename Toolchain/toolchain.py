"""Paths of the pinned build tools under .tools, and the environment the build and the app run in."""

from __future__ import annotations

import os
from pathlib import Path

REPO_ROOT: Path = Path(__file__).resolve().parent.parent
TOOLS_DIR: Path = REPO_ROOT / ".tools"
TOOLCHAIN_FILE: Path = Path(__file__).resolve().parent / "toolchain.cmake"
CLANG64_BIN: Path = TOOLS_DIR / "msys2" / "clang64" / "bin"
CMAKE_BIN: Path = TOOLS_DIR / "cmake" / "bin"
CMAKE_EXE: Path = CMAKE_BIN / "cmake.exe"
DOTNET_ROOT: Path = TOOLS_DIR / "dotnet"
DOTNET_EXE: Path = DOTNET_ROOT / "dotnet.exe"

# Variables pointing at tools installed on the machine; the pinned tools replace them.
MACHINE_TOOL_VARIABLES: tuple[str, ...] = ("VULKAN_SDK", "PYTHONHOME", "PYTHONPATH")


def toolchain_env() -> dict[str, str]:
    """
    Copy of the current environment with the pinned tools first on PATH and the .NET host set to .tools/dotnet.
    """
    env: dict[str, str] = os.environ.copy()
    for name in MACHINE_TOOL_VARIABLES:
        env.pop(name, None)
    tool_dirs: list[str] = [str(CLANG64_BIN), str(CMAKE_BIN), str(DOTNET_ROOT)]
    env["PATH"] = os.pathsep.join([*tool_dirs, env.get("PATH", "")])
    env["DOTNET_ROOT"] = str(DOTNET_ROOT)
    env["DOTNET_MULTILEVEL_LOOKUP"] = "0"
    env["DOTNET_CLI_TELEMETRY_OPTOUT"] = "1"
    env["DOTNET_NOLOGO"] = "1"
    return env
