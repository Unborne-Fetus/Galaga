"""Reject Linux packages that require a glibc newer than Ubuntu 24.04."""
import re
import subprocess
import sys

def main():
    if len(sys.argv)!=2:
        raise SystemExit("Usage: check_linux_abi.py path/to/galaga")
    versions=subprocess.check_output(["readelf","--dyn-syms","--wide",sys.argv[1]],text=True)
    required={tuple(map(int, x.split("."))) for x in re.findall(r"@GLIBC_(\d+(?:\.\d+)+)\b",versions)}
    if not required:
        raise SystemExit("No glibc symbols found: expected a dynamically linked Linux player")
    maximum=max(required)
    label=".".join(map(str,maximum))
    if maximum>(2,39):
        raise SystemExit(f"Linux player needs glibc {label}, newer than the 2.39 package baseline")
    print(f"Linux ABI verified: glibc {label} required (baseline 2.39)")

if __name__=="__main__":
    main()
