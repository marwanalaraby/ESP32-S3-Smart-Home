#!/usr/bin/env python3
"""Compile and run the actual E2 state logic on the host without Arduino.

Uses an existing MSVC, GNU, or Clang C++ compiler. MSVC environment activation
is confined to child processes; no tools are installed or global settings changed.
All generated files stay in the ignored .pio/host-tests directory.
"""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys


class Compiler:
    def __init__(self, path, environment=None):
        self.path = str(path)
        self.is_msvc = Path(path).name.lower() in ("cl", "cl.exe")
        self.environment = environment


def command_text(arguments):
    """Display arguments using the platform's quoting; execution uses a list."""
    if os.name == "nt":
        return subprocess.list2cmdline([str(item) for item in arguments])
    return shlex.join(str(item) for item in arguments)


def activate_msvc(vcvars_path):
    """Read vcvars64's environment into memory without printing its contents."""
    if not vcvars_path.is_file():
        raise RuntimeError("MSVC activation script was not found: " + str(vcvars_path))
    # Windows file names cannot contain quotes. Reject shell expansion/control
    # characters as an extra guard around the single permitted batch activation.
    if any(character in str(vcvars_path) for character in '\r\n"%&|<>^!'):
        raise RuntimeError("MSVC activation path contains unsupported shell characters.")
    child_environment = os.environ.copy()
    variable = "E2_HOST_TEST_VCVARS64"
    child_environment[variable] = str(vcvars_path)
    # This fixed command contains no dynamically assembled shell text. The
    # nested /u invocation makes `set` return Unicode environment values.
    activation = 'call "%E2_HOST_TEST_VCVARS64%" >nul && cmd /d /u /c set'
    result = subprocess.run(
        activation,
        shell=True,
        env=child_environment,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if result.returncode:
        # stdout contains environment values on success and must never be logged.
        raise RuntimeError(
            "MSVC environment activation failed with exit code "
            + str(result.returncode)
            + ". Run from an x64 Native Tools Command Prompt or repair the existing installation."
        )
    environment = {}
    for line in result.stdout.decode("utf-16le").splitlines():
        if "=" in line and not line.startswith("="):
            name, value = line.split("=", 1)
            environment[name] = value
    environment.pop(variable, None)
    if not environment.get("INCLUDE") or not environment.get("LIB"):
        raise RuntimeError("MSVC activation did not provide the required INCLUDE and LIB paths.")
    return environment


def find_visual_studio():
    vswhere = shutil.which("vswhere")
    if not vswhere:
        vswhere = str(
            Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
            / "Microsoft Visual Studio"
            / "Installer"
            / "vswhere.exe"
        )
    if not Path(vswhere).is_file():
        return None
    query = [
        vswhere,
        "-latest",
        "-products",
        "*",
        "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        "-property",
        "installationPath",
        "-utf8",
    ]
    result = subprocess.run(
        query, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False
    )
    if result.returncode:
        raise RuntimeError("vswhere could not inspect the existing Visual Studio installation.")
    installation = result.stdout.decode("utf-8-sig").strip()
    if not installation:
        return None
    return Path(installation) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"


def resolve_requested_compiler(requested):
    executable = shutil.which(requested)
    if not executable:
        candidate = Path(requested).expanduser()
        if not candidate.is_file():
            raise RuntimeError("Requested compiler was not found: " + requested)
        executable = str(candidate.resolve())
    compiler = Compiler(executable)
    if compiler.is_msvc and os.name == "nt":
        if os.environ.get("INCLUDE") and os.environ.get("LIB"):
            return compiler
        # An explicit cl.exe path should use its own installation's environment.
        activation = None
        for parent in Path(executable).parents:
            if parent.name.lower() == "vc":
                activation = parent / "Auxiliary" / "Build" / "vcvars64.bat"
                break
        activation = activation or find_visual_studio()
        if activation is None:
            raise RuntimeError("Run cl.exe from an x64 Native Tools Command Prompt.")
        compiler.environment = activate_msvc(activation)
    return compiler


def find_compiler(requested=None):
    if requested:
        return resolve_requested_compiler(requested)
    if os.name == "nt":
        activated = shutil.which("cl")
        if activated and os.environ.get("INCLUDE") and os.environ.get("LIB"):
            return Compiler(activated)
    for name in ("g++", "clang++"):
        candidate = shutil.which(name)
        if candidate:
            return Compiler(candidate)
    if os.name == "nt":
        activation = find_visual_studio()
        if activation is not None:
            environment = activate_msvc(activation)
            executable = shutil.which("cl", path=environment.get("Path", environment.get("PATH")))
            if executable:
                return Compiler(executable, environment)
            raise RuntimeError("MSVC activation succeeded but cl.exe was not found.")
    raise RuntimeError(
        "No host C++ compiler found. Use an existing g++/clang++ on PATH, "
        "an x64 Native Tools Command Prompt, or --compiler PATH. "
        "The ESP32 cross compiler cannot run Windows/Linux/macOS host tests."
    )


def print_version(compiler):
    arguments = [compiler.path, "/Bv" if compiler.is_msvc else "--version"]
    print("Version command: " + command_text(arguments), flush=True)
    result = subprocess.run(
        arguments,
        env=compiler.environment,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        check=False,
    )
    lines = result.stdout.strip().splitlines()
    print(lines[0] if lines else "Compiler did not report a version.", flush=True)
    # cl /Bv reports its version, then D8003/exit 2 because no source is supplied.
    if result.returncode and not (compiler.is_msvc and result.returncode == 2):
        return result.returncode
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", help="Existing cl.exe, g++, or clang++ executable")
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    feature = root / "src" / "features" / "e2_hallway"
    sources = [feature / "e2_logic.cpp", root / "tests" / "test_e2_logic.cpp"]
    for source in sources:
        if not source.is_file():
            print("Host test source is missing: " + str(source), file=sys.stderr)
            return 2
    try:
        compiler = find_compiler(arguments.compiler)
        version_result = print_version(compiler)
        if version_result:
            return version_result
        output = root / ".pio" / "host-tests"
        output.mkdir(parents=True, exist_ok=True)
        executable = output / ("test_e2_logic.exe" if os.name == "nt" else "test_e2_logic")
        includes = [root / "include", feature]
        if compiler.is_msvc:
            command = [
                compiler.path,
                "/nologo",
                "/std:c++14",
                "/EHsc",
                "/permissive-",
                "/W4",
                "/WX",
            ]
            command += ["/I" + str(path) for path in includes]
            command += [str(path) for path in sources]
            command += ["/Fe" + str(executable)]
        else:
            command = [
                compiler.path,
                "-std=c++11",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-pedantic",
            ]
            command += ["-I" + str(path) for path in includes]
            command += [str(path) for path in sources]
            command += ["-o", str(executable)]
        print("Build directory: " + str(output), flush=True)
        print("Compile command: " + command_text(command), flush=True)
        compiled = subprocess.run(
            command, cwd=output, env=compiler.environment, check=False
        )
        if compiled.returncode:
            return compiled.returncode
        print("Test command: " + command_text([str(executable)]), flush=True)
        print("Running named E2 state logic cases:", flush=True)
        tested = subprocess.run(
            [str(executable)], cwd=output, env=compiler.environment, check=False
        )
        return tested.returncode
    except (OSError, RuntimeError, UnicodeError) as error:
        print("Host test runner: " + str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
