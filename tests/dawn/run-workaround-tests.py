"""Run the driver workaround cases of dawn-workaround-tests on one or more Vulkan drivers.

Every case runs in a process of its own: once with the toggles of its workaround at their
default, once with them forced on and once with them forced off, with VK_DRIVER_FILES limiting
the Vulkan loader to one driver. One line per driver, case and mode goes to the standard output
(and to --output), so that the results of two versions of the port can be compared with diff.

Two runs are skipped instead of made:

- forcing a toggle that this version of Dawn does not know, which Dawn ignores, so that the run
  would be the default one again
- on a GPU (not on a CPU driver such as lavapipe), the run without the workaround when Dawn's own
  gate applies it on that driver, and both forced runs of a case whose default run crashed or timed
  out, because a driver crash can hang or reset a real GPU, which may also drive the display.
  --allow-gpu-crash makes those runs

See README.md.
"""

import argparse
import os
import pathlib
import re
import subprocess
import sys

TESTS_FOLDER = pathlib.Path(__file__).resolve().parent
BINARY_NAME = "dawn-workaround-tests.exe" if os.name == "nt" else "dawn-workaround-tests"
DEFAULT_BINARY = TESTS_FOLDER / "install" / "vcpkg-default-triplet" / "bin" / BINARY_NAME
# where Linux Vulkan drivers put their manifests (Mesa's and the injected NVIDIA one of a container among them)
ICD_FOLDERS = [
    pathlib.Path("/usr/share/vulkan/icd.d"),
    pathlib.Path("/usr/local/share/vulkan/icd.d"),
    pathlib.Path("/etc/vulkan/icd.d"),
    pathlib.Path.home() / ".local" / "share" / "vulkan" / "icd.d",
]
MODES = ["default", "on", "off"]

CASE_LINE = re.compile(r"^case: (?P<name>[^,]+), (?P<cve>[^,]+), toggles (?P<toggles>\S+), workaround (?P<workaround>on|off)$")
ADAPTER_LINE = re.compile(r"^adapter: .*, type (?P<type>\S+), f16 (?:yes|no)$")
RESULT_LINE = re.compile(r"^RESULT (?P<case>\S+) (?P<mode>\S+): (?P<result>.*)$")
TOGGLE_STATE = re.compile(r"(?P<toggle>[a-z0-9_]+)=(?P<state>on|off|known|unknown)")


def run(binary: pathlib.Path, arguments: list[str], icd: str | None, timeout: float) -> tuple[int | None, str]:
    """Run the binary with VK_DRIVER_FILES set to one driver; the return code is None on a timeout."""
    environment = dict(os.environ)
    if icd is not None:
        environment["VK_DRIVER_FILES"] = icd

    def noCoreDumps() -> None:
        # a host whose core_pattern pipes to systemd-coredump keeps every dump of an expected crash
        import resource  # POSIX only, so imported here

        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

    try:
        completed = subprocess.run(
            [str(binary), *arguments],
            env=environment,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=timeout,
            check=False,
            # this script starts no threads, which is what makes preexec_fn unsafe
            preexec_fn=noCoreDumps if os.name == "posix" else None,
        )
    except subprocess.TimeoutExpired as error:
        output = error.stdout if isinstance(error.stdout, str) else (error.stdout or b"").decode(errors="replace")
        return None, output
    return completed.returncode, completed.stdout + completed.stderr


def crashSummary(output: str) -> str | None:
    """`CRASH signal N in <library>` from the backtrace of the crash handler, or None without a crash."""
    lines = output.splitlines()
    for index, line in enumerate(lines):
        if line.startswith("CRASH signal"):
            # the first frame is the handler itself, then comes the signal trampoline of libc
            for frame in lines[index + 2 :]:
                library = pathlib.Path(frame.split("(")[0]).name
                if library and not library.startswith("libc.so"):
                    return f"{line} in {library}"
            return line
    return None


def outcome(returncode: int | None, output: str) -> str:
    """The part of a result line after `<driver> <case> <mode>: `."""
    crash = crashSummary(output)
    if crash is not None:
        return crash
    if returncode is None:
        return "TIMEOUT"
    for line in output.splitlines():
        match = RESULT_LINE.match(line)
        if match:
            return match["result"]
    lastLine = output.strip().splitlines()[-1] if output.strip() else "no output"
    return f"exit {returncode}, no result ({lastLine})"


def kindOf(result: str) -> str:
    """PASS, FAIL, ERROR, CRASH, TIMEOUT, SKIP or OTHER, for the summary."""
    for kind in ("CRASH", "TIMEOUT", "SKIP"):
        if result.startswith(kind):
            return kind
    verdict = result.split(" -> ", 1)[1].split()[0] if " -> " in result else "OTHER"
    return verdict if verdict in ("PASS", "FAIL", "ERROR", "SKIP") else "OTHER"


def listCases(binary: pathlib.Path, timeout: float) -> list[dict[str, str]]:
    returncode, output = run(binary, ["--list"], None, timeout)
    if returncode != 0:
        sys.exit(f"{binary} --list failed:\n{output}")
    return [match.groupdict() for line in output.splitlines() if (match := CASE_LINE.match(line))]


def listDrivers(binary: pathlib.Path, timeout: float) -> None:
    if os.name != "posix":
        print("Vulkan drivers are registered in the Windows registry, pass their *.json files with --driver")
        return
    for folder in ICD_FOLDERS:
        for icd in sorted(folder.glob("*.json")):
            _, output = run(binary, ["--adapters"], str(icd), timeout)
            adapters = [line for line in output.splitlines() if line.startswith("adapter:")]
            print(icd)
            for adapter in adapters or ["no adapter"]:
                print(f"    {adapter}")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Runs the driver workaround cases of dawn-workaround-tests, every case in every mode on every given driver",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="example: %(prog)s --driver lavapipe=/usr/share/vulkan/icd.d/lvp_icd.json --output results.txt",
    )
    parser.add_argument("--binary", type=pathlib.Path, default=DEFAULT_BINARY, help=f"dawn-workaround-tests to run (default: {DEFAULT_BINARY})")
    parser.add_argument(
        "--driver",
        action="append",
        default=[],
        metavar="NAME=ICD_JSON",
        help="a name for the results and the driver manifest for VK_DRIVER_FILES; can be given several times",
    )
    parser.add_argument("--list-drivers", action="store_true", help="list the Linux driver manifests and the adapter that each gives, then exit")
    parser.add_argument("--case", action="append", default=[], help="run only this case; can be given several times (default: all)")
    parser.add_argument("--output", type=pathlib.Path, help="also write the result lines to this file")
    parser.add_argument("--logs", type=pathlib.Path, help="write the full output of every run into this folder")
    parser.add_argument("--timeout", type=float, default=120.0, help="seconds per run (default: %(default)s)")
    parser.add_argument("--allow-gpu-crash", action="store_true", help="also make the runs on a GPU that may crash its driver")
    arguments = parser.parse_args()

    if not arguments.binary.is_file():
        sys.exit(f"there is no {arguments.binary}, build the project first or pass --binary")
    if arguments.list_drivers:
        listDrivers(arguments.binary, arguments.timeout)
        return 0
    if not arguments.driver:
        parser.error("no --driver given, see --list-drivers")

    drivers = []
    for driver in arguments.driver:
        name, separator, icd = driver.partition("=")
        if not separator or not name or not icd:
            parser.error(f"--driver {driver} is not NAME=ICD_JSON")
        drivers.append((name, icd))

    cases = listCases(arguments.binary, arguments.timeout)
    unknownCases = set(arguments.case) - {case["name"] for case in cases}
    if unknownCases:
        parser.error(f"no such cases: {', '.join(sorted(unknownCases))}")
    if arguments.case:
        cases = [case for case in cases if case["name"] in arguments.case]
    if arguments.logs:
        arguments.logs.mkdir(parents=True, exist_ok=True)

    lines: list[str] = []

    def report(line: str) -> None:
        print(line, flush=True)
        lines.append(line)

    for name, icd in drivers:
        _, output = run(arguments.binary, ["--adapters"], icd, arguments.timeout)
        adapters = [line for line in output.splitlines() if line.startswith("adapter:")]
        if len(adapters) != 1:
            print(f"{name} ({icd}) gives {len(adapters)} Vulkan adapters instead of one, skipped:\n{output}", file=sys.stderr)
            continue
        adapterType = match["type"] if (match := ADAPTER_LINE.match(adapters[0])) else "unknown"
        isGpu = adapterType != "cpu"
        report(f"# {name} {adapters[0]}")

        for case in cases:
            toggles = case["toggles"].split(",")
            workaround = case["workaround"]
            defaultState: str | None = None
            togglesKnown = True
            defaultCrashed = False
            for mode in MODES:
                skip = None
                if mode != "default":
                    if not togglesKnown:
                        skip = "SKIP (this version does not know the toggle, so the run would be the default one)"
                    elif isGpu and not arguments.allow_gpu_crash:
                        if defaultCrashed:
                            skip = "SKIP (the default run crashed or hung on this GPU; --allow-gpu-crash runs it)"
                        elif mode != workaround and defaultState == workaround:
                            skip = "SKIP (the gate applies the workaround on this GPU, so this may crash it; --allow-gpu-crash runs it)"
                if skip is not None:
                    report(f"{name} {case['name']} {mode}: {skip}")
                    continue

                returncode, output = run(arguments.binary, [case["name"], mode], icd, arguments.timeout)
                if arguments.logs:
                    (arguments.logs / f"{name}-{case['name']}-{mode}.txt").write_text(output, encoding="utf-8")
                result = outcome(returncode, output)
                report(f"{name} {case['name']} {mode}: {result}")

                if mode == "default":
                    defaultCrashed = result.startswith(("CRASH", "TIMEOUT"))
                    infoLine = next((line for line in output.splitlines() if line.startswith("toggle info:")), "")
                    knowledge = {match["toggle"]: match["state"] for match in TOGGLE_STATE.finditer(infoLine)}
                    togglesKnown = all(knowledge.get(toggle) == "known" for toggle in toggles)
                    states = {match["toggle"]: match["state"] for match in TOGGLE_STATE.finditer(result.split(" -> ")[0])}
                    if all(states.get(toggle) == "on" for toggle in toggles):
                        defaultState = "on"
                    elif all(states.get(toggle) == "off" for toggle in toggles):
                        defaultState = "off"

    if arguments.output:
        arguments.output.write_text("\n".join(lines) + "\n", encoding="utf-8")

    counts: dict[str, int] = {}
    for line in lines:
        if not line.startswith("#"):
            kind = kindOf(line.split(": ", 1)[1])
            counts[kind] = counts.get(kind, 0) + 1
    print(", ".join(f"{count} {kind}" for kind, count in sorted(counts.items())), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
