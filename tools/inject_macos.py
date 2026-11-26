#!/usr/bin/env python3
"""Load a dylib into a same-user, attachable ARM64 Minecraft JVM.

Omit the PID to detect Minecraft/Prism clients. Use --list to inspect without
attaching, or --pid to select a JVM explicitly. Multiple matches require a choice.

Uses Apple's debugger rather than hand-written remote ARM64 thread state. Never
changes code signatures, entitlements, SIP, or the target's launch configuration.
"""
import argparse
from collections import namedtuple
import json
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys
import tempfile

MH_MAGIC_64 = 0xFEEDFACF
CPU_TYPE_ARM64 = 0x0100000C
MH_DYLIB = 6
DEFAULT_LIBRARY = Path(__file__).resolve().parents[1] / "build/libonyx.dylib"


CLIENT_MAINS = {
    "net.minecraft.client.main.Main",
    "org.prismlauncher.EntryPoint",
    "org.multimc.EntryPoint",
    "org.polymc.EntryPoint",
    "net.fabricmc.loader.impl.launch.knot.KnotClient",
    "net.fabricmc.loader.launch.knot.KnotClient",
    "org.quiltmc.loader.impl.launch.knot.KnotClient",
}
Candidate = namedtuple("Candidate", "pid main identity")


def find_jps():
    home = os.environ.get("JAVA_HOME")
    if home:
        candidate = Path(home) / "bin/jps"
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return str(candidate)
    candidate = shutil.which("jps")
    if candidate:
        return candidate
    try:
        home = subprocess.check_output(["/usr/libexec/java_home"], text=True, stderr=subprocess.DEVNULL).strip()
        candidate = Path(home) / "bin/jps"
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return str(candidate)
    except (OSError, subprocess.CalledProcessError):
        pass
    raise ValueError("jps not found; install a JDK/set JAVA_HOME, or specify --pid")


def parse_jps(output):
    matches = {}
    for line in output.splitlines():
        parts = line.split()
        if len(parts) != 2 or not parts[0].isascii() or not parts[0].isdigit():
            continue
        pid, main = int(parts[0]), parts[1]
        if pid > 1 and pid != os.getpid() and main in CLIENT_MAINS:
            matches[pid] = main
    return sorted(matches.items())


def process_identity(pid):


    output = subprocess.check_output(
        ["/bin/ps", "-ww", "-p", str(pid), "-o", "uid=,lstart=,comm="], text=True,
        stderr=subprocess.DEVNULL,
    ).strip()
    parts = output.split(maxsplit=6)
    if len(parts) != 7 or not parts[0].isdigit() or int(parts[0]) != os.getuid():
        raise ValueError("Target must be a running process owned by your current user; do not run with sudo")
    if Path(parts[6]).name != "java":
        raise ValueError("Target executable must be Java")
    return tuple(parts)


def discover_processes():


    output = subprocess.check_output([find_jps(), "-l"], text=True, stderr=subprocess.DEVNULL)
    candidates = []
    for pid, main in parse_jps(output):
        try:
            candidates.append(Candidate(pid, main, process_identity(pid)))
        except (ValueError, OSError, subprocess.CalledProcessError):
            continue
    return candidates


def show_candidates(candidates):
    for candidate in candidates:
        print(f"  PID {candidate.pid}: {candidate.main}")


def choose_process(candidates):
    if not candidates:
        raise ValueError("No Minecraft client JVM found. Start the game and reach its main menu, or use --pid for a custom launcher.")
    if len(candidates) == 1:
        return candidates[0]
    show_candidates(candidates)
    if not sys.stdin.isatty():
        raise ValueError("Multiple Minecraft clients found; rerun with --pid <pid>")
    try:
        selected = int(input("Choose a PID from the list (Ctrl-C to cancel): "))
    except (ValueError, EOFError, KeyboardInterrupt):
        raise ValueError("Process selection cancelled") from None
    for candidate in candidates:
        if candidate.pid == selected:
            return candidate
    raise ValueError("Selected PID was not in the detected list")


def resolve_arguments(paths, pid_option):


    if len(paths) > 2:
        raise ValueError("Use [pid] [library], or --pid <pid> [library]")
    pid = pid_option
    library = DEFAULT_LIBRARY
    if len(paths) == 2:
        if pid is not None:
            raise ValueError("Do not combine --pid with a positional PID")
        try:
            pid = int(paths[0])
        except ValueError:
            raise ValueError("The first argument must be a PID when two paths are supplied") from None
        library = paths[1]
    elif paths:
        if pid is None and paths[0].lstrip("-").isascii() and paths[0].lstrip("-").isdigit():
            pid = int(paths[0])
        else:
            library = paths[0]
    if pid is not None and (pid <= 1 or pid == os.getpid()):
        raise ValueError("Select the PID of your own JVM")
    return pid, library


def validate_library(path):
    path = Path(path).expanduser().resolve(strict=True)
    if not path.is_file():
        raise ValueError("Library must be a regular file")
    with path.open("rb") as handle:
        header = handle.read(16)
    if len(header) != 16:
        raise ValueError("Truncated Mach-O header")
    magic, cpu, _subtype, kind = struct.unpack("<IIII", header)
    if (magic, cpu, kind) != (MH_MAGIC_64, CPU_TYPE_ARM64, MH_DYLIB):
        raise ValueError("Expected a thin ARM64 Mach-O dylib; build with -DCMAKE_OSX_ARCHITECTURES=arm64")
    return path


def c_string(value):

    return '"' + ''.join('\\%03o' % b for b in os.fsencode(value)) + '"'


def debugger_script(pid, library, result_path):


    expression = '(void *)dlopen(' + c_string(library) + ', 2)'



    start_symbol = c_string("onyx_start")
    state_symbol = c_string("onyx_runtime_state")
    return f'''import json
import lldb

def run():
    result = {{"ok": False, "detached": False}}
    process = None
    try:
        debugger = lldb.debugger
        debugger.SetAsync(False)
        target = debugger.CreateTarget("")
        err = lldb.SBError()
        process = target.AttachToProcessWithID(debugger.GetListener(), {pid!r}, err)
        if err.Fail():
            raise RuntimeError("Attach failed: " + str(err))
        triple = target.GetTriple() or ""
        if not triple.startswith(("arm64", "aarch64")):
            raise RuntimeError("Target is not ARM64: " + triple)
        if target.FindFunctions("JNI_GetCreatedJavaVMs").GetSize() == 0:
            raise RuntimeError("Target does not expose JNI_GetCreatedJavaVMs")
        thread = process.GetSelectedThread()
        if not thread.IsValid() or thread.GetNumFrames() == 0:
            raise RuntimeError("No usable thread for dlopen")
        frame = thread.GetFrameAtIndex(0)
        options = lldb.SBExpressionOptions()
        options.SetLanguage(lldb.eLanguageTypeC_plus_plus)
        options.SetIgnoreBreakpoints(True)
        options.SetUnwindOnError(True)
        options.SetTimeoutInMicroSeconds(10000000)
        options.SetTryAllThreads(True)
        value = frame.EvaluateExpression({expression!r}, options)
        if value.GetError().Fail():
            raise RuntimeError("dlopen expression failed: " + str(value.GetError()))
        address = value.GetValueAsUnsigned(0)
        if address == 0:
            detail = frame.EvaluateExpression("(const char *)dlerror()", options)
            raise RuntimeError("dlopen returned NULL: " + (detail.GetSummary() or "no detail"))
        result["handle"] = hex(address)
        def symbol(name):
            found = frame.EvaluateExpression("(void *)dlsym((void *)" + str(address) + ", " + name + ")", options)
            if found.GetError().Fail():
                raise RuntimeError("dlsym expression failed: " + str(found.GetError()))
            return found.GetValueAsUnsigned(0)

        def runtime_state():
            entry = symbol({state_symbol!r})
            if entry == 0:
                return None
            read = frame.EvaluateExpression("((int (*)(void))" + str(entry) + ")()", options)
            return None if read.GetError().Fail() else read.GetValueAsSigned(-1)

        state = runtime_state()
        result["state"] = state
        if state is None or state == 0:
            entry = symbol({start_symbol!r})
            if entry == 0:
                raise RuntimeError("Loaded library does not export onyx_start")
            called = frame.EvaluateExpression("((void (*)(void))" + str(entry) + ")()", options)
            if called.GetError().Fail():
                after = runtime_state()
                result["state"] = after
                if after is None or after == 0:
                    raise RuntimeError("onyx_start call failed: " + str(called.GetError()))
                result["start_call_error"] = str(called.GetError())
            else:
                result["state"] = runtime_state()
            result["started"] = True
        result["ok"] = True
    except Exception as exc:
        result["error"] = str(exc)
    finally:
        if process is not None and process.IsValid() and process.GetState() not in (lldb.eStateDetached, lldb.eStateExited):
            err = process.Detach()
            result["detached"] = err.Success()
            if err.Fail():
                result["ok"] = False
                result["detach_error"] = str(err)
        with open({str(result_path)!r}, "w", encoding="utf-8") as output:
            json.dump(result, output)
run()
'''


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="*", metavar="[pid] [library]", help="Optional PID and/or dylib; defaults to autodetection and build/libonyx.dylib")
    parser.add_argument("--pid", type=int, help="Select a JVM explicitly (also supports custom launchers)")
    parser.add_argument("--list", action="store_true", help="List detected clients without attaching or loading a library")
    args = parser.parse_args(argv)
    if platform.system() != "Darwin" or platform.machine() != "arm64":
        parser.error("This injector requires native ARM64 macOS")
    try:
        pid, library_path = resolve_arguments(args.paths, args.pid)
        if args.list:
            candidates = discover_processes()
            show_candidates(candidates)
            if not candidates:
                print("No supported Minecraft client JVMs detected.")
            return 0
        library = validate_library(library_path)
        selected = None
        if pid is None:
            selected = choose_process(discover_processes())
            pid = selected.pid
            print(f"Detected {selected.main}, PID {pid}.")
        identity = process_identity(pid)
        if selected is not None and identity != selected.identity:
            raise ValueError("Selected process changed or exited; run discovery again")
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
    lldb = shutil.which("lldb")
    if not lldb:
        parser.error("lldb not found; install Apple's Command Line Tools (xcode-select --install)")
    print(f"Attaching to PID {pid}. The JVM pauses briefly; only use your own development instance.", flush=True)
    with tempfile.TemporaryDirectory(prefix="onyx-inject-") as directory:
        script = Path(directory) / "load.py"
        result_file = Path(directory) / "result.json"
        script.write_text(debugger_script(pid, str(library), result_file), encoding="utf-8")


        command = "script exec(compile(open(" + repr(str(script)) + ").read(), '<onyx-inject>', 'exec'))"
        completed = subprocess.run([lldb, "--no-lldbinit", "--batch", "-o", command])
        if not result_file.exists():
            print("LLDB did not produce a result. Check whether the target is still paused before continuing.", file=sys.stderr)
            return 1
        result = json.loads(result_file.read_text(encoding="utf-8"))
        if completed.returncode != 0 or not result.get("ok") or not result.get("detached"):
            print("Injection failed: " + json.dumps(result), file=sys.stderr)
            print("Check Developer Tools permission and the actual Java executable's signing restrictions. No protections were changed.", file=sys.stderr)
            return 1
        states = {0: "stopped", 1: "waiting for the JVM", 2: "attached", 3: "failed"}
        state = states.get(result.get("state"), "unknown")
        print("Library loaded; debugger detached. Handle: " + result["handle"] + ". Runtime is " + state + ".")
        if result.get("start_call_error"):
            print("onyx_start could not be called through the debugger, but the runtime is up: "
                  + result["start_call_error"])
        if result.get("state") == 3:
            print("The runtime reports a failure; check the [onyx] messages before continuing.", file=sys.stderr)
        print("Look for [onyx] JNI and Vulkan/menu initialization messages in the JVM log.")
        print("Re-injecting after .unload reuses this mapping; onyx_start is what restarts the worker.")
        return 0


if __name__ == "__main__":
    sys.exit(main())
