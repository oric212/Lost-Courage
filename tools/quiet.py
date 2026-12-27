"""Test runs leave the computer to its user: the lowest priority and a quarter of the processors, also for what they start.

    import quiet; quiet.enter()                    in a tool, before it starts the game
    python tools/quiet.py <command> <arguments>    for a build
"""
import ctypes
import os
import subprocess
import sys


def enter():
    if os.name != "nt":
        os.nice(19)
        return
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.GetCurrentProcess.restype = ctypes.c_void_p
    kernel.SetPriorityClass.argtypes = ctypes.c_void_p, ctypes.c_uint32
    kernel.SetProcessAffinityMask.argtypes = ctypes.c_void_p, ctypes.c_size_t
    own = kernel.GetCurrentProcess()
    count = min(os.cpu_count() or 4, 64)
    used = max(4, count // 4)
    if not kernel.SetPriorityClass(own, 0x40) or not kernel.SetProcessAffinityMask(own, ((1 << used) - 1) << (count - used)):
        raise ctypes.WinError(ctypes.get_last_error())


if __name__ == "__main__":
    enter()
    sys.exit(subprocess.run(sys.argv[1:]).returncode)
