#!/usr/bin/env python3
"""Compile and run actual E2, M2 and M6 production components without Arduino.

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


def run_suite(compiler, name, sources, includes, output):
    print("\n=== " + name.upper() + " host tests ===", flush=True)
    shared = root_shared = Path(__file__).resolve().parents[1] / "src" / "hardware"
    if any(p.name in ("m2_outputs.cpp", "m6_motor.cpp") for p in sources):
        sources = list(sources) + [shared / "output_drivers.cpp"]
    if any(p.name=="m6_curtains.cpp" for p in sources):
        sources += [root_shared / "async_bh1750.cpp", Path(__file__).resolve().parents[1] / "tests/adapter_stubs/production_transports.cpp"]
    for source in sources:
        if not source.is_file():
            print("Host test source is missing: " + str(source), file=sys.stderr)
            return 2
    output.mkdir(parents=True, exist_ok=True)
    executable = output / ("test_" + name + "_logic" + (".exe" if os.name == "nt" else ""))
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
    print("Running named " + name.upper() + " state logic cases:", flush=True)
    tested = subprocess.run(
        [str(executable)], cwd=output, env=compiler.environment, check=False
    )
    return tested.returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", help="Existing cl.exe, g++, or clang++ executable")
    parser.add_argument("--environment", default="waveshare_nano_m",
                        choices=("waveshare_nano_m", "waveshare_n8r8"),
                        help="Environment containing the already pinned ArduinoJson dependency")
    parser.add_argument(
        "--suite", choices=("e2", "m2", "m6", "m6_inputs", "m6_motor",
                            "m6_bh1750", "m6_logic", "net_policy", "network_commands", "network_status", "civil_time", "configuration", "scheduler", "service_api", "service_core", "service_json", "nano_pins", "hardware_adapters", "production_drivers", "async_i2c", "safety_resources", "all"), default="all",
        help="Select a suite or all M6 suites; default runs every suite even if one fails",
    )
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    e2_feature = root / "src" / "features" / "e2_hallway"
    m2_feature = root / "src" / "features" / "m2_lighting"
    m6_feature = root / "src" / "features" / "m6_curtains"
    network = root / "src" / "network"
    json_include = root / ".pio" / "libdeps" / arguments.environment / "ArduinoJson" / "src"
    output = root / ".pio" / "host-tests"
    suites = [
        (
            "e2",
            [e2_feature / "e2_logic.cpp", root / "tests" / "test_e2_logic.cpp"],
            [root / "include", e2_feature],
        ),
        (
            "m2",
            [
                m2_feature / "m2_logic.cpp",
                m2_feature / "m2_outputs.cpp",
                e2_feature / "e2_logic.cpp",
                root / "tests" / "test_m2_logic.cpp",
            ],
            [root / "include", m2_feature, e2_feature],
        ),
        (
            "m6_inputs",
            [m6_feature / "m6_inputs.cpp", root / "tests" / "test_m6_inputs.cpp"],
            [root / "include", m6_feature],
        ),
        (
            "m6_motor",
            [m6_feature / "m6_motor.cpp", root / "tests" / "test_m6_motor.cpp"],
            [root / "include", m6_feature],
        ),
        (
            "m6_bh1750",
            [
                m6_feature / "m6_inputs.cpp",
                m6_feature / "m6_bh1750.cpp",
                root / "tests" / "test_m6_bh1750.cpp",
            ],
            [root / "include", m6_feature],
        ),
        (
            "m6_logic",
            [
                m6_feature / "m6_inputs.cpp",
                m6_feature / "m6_motor.cpp",
                m6_feature / "m6_logic.cpp",
                e2_feature / "e2_logic.cpp",
                m2_feature / "m2_logic.cpp",
                m2_feature / "m2_outputs.cpp",
                root / "tests" / "test_m6_logic.cpp",
            ],
            [root / "include", m6_feature, e2_feature, m2_feature],
        ),
    ]
    for name in ("net_policy", "network_commands", "network_status"):
        sources = [network / "net_policy.cpp"] if name == "net_policy" else [
            network / "commands.cpp", network / "flat_json.cpp", e2_feature / "e2_logic.cpp",
            m2_feature / "m2_logic.cpp", m6_feature / "m6_logic.cpp"]
        if name == "network_status":
            sources += [network / "status_json.cpp", m2_feature / "m2_outputs.cpp", m6_feature / "m6_motor.cpp"]
        sources += [root / "tests" / ("test_" + name + ".cpp")]
        suites.append((name, sources, [root / "include", network, e2_feature, m2_feature, m6_feature, json_include]))
    service = root / "src" / "services"
    for name in ("civil_time", "configuration", "scheduler"):
        sources = [service / "time" / "civil_time.cpp"]
        if name != "civil_time":
            sources += [service / "configuration" / "configuration.cpp", service / "scheduling" / "scheduler.cpp", m2_feature / "m2_logic.cpp"]
        if name == "configuration":
            sources += [service / "configuration" / "journal.cpp"]
        if name == "scheduler":
            sources += [m6_feature / "m6_logic.cpp"]
        sources += [root / "tests" / ("test_" + name + ".cpp")]
        suites.append((name, sources, [service / "time", service / "configuration", service / "scheduling", json_include]))
    for name in ("service_api", "service_core", "service_json"):
        sources = [service / "time" / "civil_time.cpp", service / "configuration" / "configuration.cpp",
                   service / "configuration" / "mutations.cpp", network / "flat_json.cpp", m2_feature / "m2_logic.cpp"]
        if name != "service_api":
            sources += [service / "service_core.cpp", service / "scheduling" / "scheduler.cpp",
                        e2_feature / "e2_logic.cpp", m6_feature / "m6_logic.cpp", network / "commands.cpp"]
        if name == "service_json":
            sources += [service / "service_json.cpp", network / "status_json.cpp",
                        m2_feature / "m2_outputs.cpp", m6_feature / "m6_motor.cpp"]
        sources += [root / "tests" / ("test_" + name + ".cpp")]
        suites.append((name, sources, [root / "include", service, service / "time", service / "configuration", json_include]))
    suites.append(("nano_pins", [root / "tests" / "test_nano_pins.cpp"], [root / "include"]))
    suites.append(("hardware_adapters", [
        e2_feature / "e2_hallway.cpp", e2_feature / "e2_logic.cpp",
        m2_feature / "m2_lighting.cpp", m2_feature / "m2_logic.cpp", m2_feature / "m2_outputs.cpp",
        m6_feature / "m6_curtains.cpp", m6_feature / "m6_inputs.cpp", m6_feature / "m6_bh1750.cpp",
        m6_feature / "m6_logic.cpp", m6_feature / "m6_motor.cpp", root / "tests" / "test_hardware_adapters.cpp"],
        [root / "tests" / "adapter_stubs", root / "include"]))
    hardware = root / "src" / "hardware"
    suites += [
        ("production_drivers", [hardware / "output_drivers.cpp",root / "tests/test_production_drivers.cpp"],[root / "include"]),
        ("async_i2c", [hardware / "async_bh1750.cpp",m6_feature / "m6_bh1750.cpp",m6_feature / "m6_inputs.cpp",m6_feature / "m6_logic.cpp",root / "tests/test_async_i2c.cpp"],[root / "include"]),
        ("safety_resources", [m6_feature / "m6_logic.cpp",root / "tests/test_safety_resources.cpp"],[root / "include"]),
    ]
    if arguments.suite in ("all", "configuration", "network_commands", "network_status", "service_api", "service_core", "service_json") and not (json_include / "ArduinoJson.h").is_file():
        print("Install the pinned JSON dependency first: python -m platformio pkg install -e " + arguments.environment, file=sys.stderr)
        return 2
    try:
        compiler = find_compiler(arguments.compiler)
        version_result = print_version(compiler)
        if version_result:
            return version_result
    except (OSError, RuntimeError, UnicodeError) as error:
        print("Host test runner: " + str(error), file=sys.stderr)
        return 2
    results = []
    for name, sources, includes in suites:
        if arguments.suite not in ("all", name) and not (
            arguments.suite == "m6" and name.startswith("m6_")
        ):
            continue
        try:
            code = run_suite(compiler, name, sources, includes, output / name)
        except (OSError, RuntimeError, UnicodeError) as error:
            print(name.upper() + " host runner: " + str(error), file=sys.stderr)
            code = 2
        results.append((name, code))
    summary = "; ".join(name.upper() + " exit " + str(code) for name, code in results)
    print("\nHost suite results: " + summary, flush=True)
    for _, code in results:
        if code:
            return code
    print("All selected host suites passed.", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
