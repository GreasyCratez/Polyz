#!/usr/bin/env python3
"""Builds Polyz from this folder with the MPC Plugin SDK's own tools.

    python tools/build_all.py

Order: native build (writes build/params.json) -> touch-screen skin (tools/make_skin.py, needs Pillow and NumPy) ->
native + 32-bit ARM + 64-bit ARM build and validation -> host simulator test -> OSC page slot test -> preset report
check. The result is build/GreasyCratez - VST - Polyz/.

The SDK is the folder two levels up (<sdk>/plugins/<this>), or set MPC_SDK=/path/to/mpc-plugin-builder-sdk.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(ROOT, "..", ".."))
EXE = ".exe" if os.name == "nt" else ""
NATIVE = os.path.join(ROOT, "build", "native",
                      "polyz." + ("dll" if os.name == "nt" else "dylib" if sys.platform == "darwin" else "so"))


def run(*argv):
    print("> " + " ".join(argv), flush=True)
    r = subprocess.run(argv, cwd=ROOT)
    if r.returncode:
        sys.exit("build_all.py: failed (exit %d): %s" % (r.returncode, " ".join(argv)))


def main():
    build = os.path.join(SDK, "tools", "build.py")
    run(sys.executable, build, ROOT, "--target", "native")
    run(sys.executable, "-B", os.path.join("tools", "make_skin.py"))
    logo = os.path.join(SDK, "plugins", "GreasyCratez-Handbook", "tools", "logo_check.py")
    if os.path.isfile(logo):
        run(sys.executable, "-B", logo, ROOT)
    run(sys.executable, build, ROOT)
    run(os.path.join(SDK, ".sdk-tools", "host_sim" + EXE), NATIVE, "test", "--seconds", "4",
        "--notes", "48,55,60,63,67", "--wav", os.path.join(ROOT, "build", "test.wav"))
    run(sys.executable, "-B", os.path.join("tools", "test_osc_slots.py"), NATIVE)
    report = os.path.join(SDK, ".sdk-tools", "preset_report_check" + EXE)
    if os.path.isfile(report):
        run(report, NATIVE)
    else:
        print("preset_report_check is not available here: run it before a release.")
    print("\nPolyz build and tests complete.")


if __name__ == "__main__":
    main()
