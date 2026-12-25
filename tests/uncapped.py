"""Run a test at the scheduling priority a game started by the user has.

macOS caps every thread of a background session (a LaunchAgent, an agent's shell) at priority 20, below
ordinary programs, so no sound thread gets its time and timing measured there says nothing about the runner.
`run(main)` calls MAIN when its process has the ordinary ceiling; otherwise it starts the same command as an
interactive launchd job, prints that job's output and returns its exit code.
"""
import ctypes, os, pathlib, plistlib, signal, struct, subprocess, sys, tempfile, time

ORDINARY = 63  # the ceiling of an app's threads
THREAD_EXTENDED_INFO, WORDS = 5, 28


def ceiling():
    """The highest priority this thread may reach."""
    libc = ctypes.CDLL(None)
    info, count = ctypes.create_string_buffer(WORDS * 4), ctypes.c_uint32(WORDS)
    if libc.thread_info(libc.mach_thread_self(), THREAD_EXTENDED_INFO, info, ctypes.byref(count)):
        raise OSError("thread_info failed")
    return struct.unpack_from("<QQ8i", info)[-1]


def job_state(label):
    """(running, wait status) of the job, or None if launchd doesn't have it."""
    r = subprocess.run(["launchctl", "list", label], capture_output=True, text=True)
    if r.returncode:
        return None
    status = next((int(line.split("=")[1].strip(" ;")) for line in r.stdout.splitlines() if "LastExitStatus" in line), 0)
    return '"PID"' in r.stdout, status


def run(main):
    if ceiling() >= ORDINARY or {"-h", "--help"} & set(sys.argv[1:]):
        return main()
    if os.environ.get("RUNNERMAC_UNCAPPED"):
        sys.exit(f"the launchd job is capped at priority {ceiling()} too")
    label, domain = f"local.runnermac.test-{os.getpid()}", f"gui/{os.getuid()}"
    print(f"this session is capped at priority {ceiling()}, running as the launchd job {label}", flush=True)
    with tempfile.TemporaryDirectory() as folder:
        log, plist = pathlib.Path(folder, "log"), pathlib.Path(folder, "job.plist")
        log.touch()
        plist.write_bytes(plistlib.dumps({
            "Label": label, "ProgramArguments": [sys.executable, "-I", "-B", os.path.abspath(sys.argv[0]), *sys.argv[1:]],
            "EnvironmentVariables": dict(os.environ, RUNNERMAC_UNCAPPED="1"), "WorkingDirectory": os.getcwd(),
            "ProcessType": "Interactive", "RunAtLoad": True, "ExitTimeOut": 60, "AbandonProcessGroup": True,
            "StandardOutPath": str(log), "StandardErrorPath": str(log)}))
        subprocess.run(["launchctl", "bootstrap", domain, plist], check=True)
        for number in (signal.SIGINT, signal.SIGTERM):
            signal.signal(number, lambda n, _: subprocess.run(["launchctl", "kill", str(n), f"{domain}/{label}"]))
        try:
            with open(log, errors="replace") as lines:
                while True:
                    state = job_state(label)  # before the read, so the last output is not missed
                    print(lines.read(), end="", flush=True)
                    if not state or not state[0]:
                        break
                    time.sleep(0.5)
        finally:
            subprocess.run(["launchctl", "bootout", f"{domain}/{label}"], capture_output=True)
    return os.waitstatus_to_exitcode(state[1]) if state else 1
