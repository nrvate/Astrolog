#!/usr/bin/env python3
"""A built Astrolog computes, from its default chain and from Prometheia alone.

    python3 tools/ci-verify-computes.py <binary> <ephemeris directory>

Casts 15 June 1990 and reads the Chiron line back, twice. Chiron because it
reads 0Ari00 with no ephemeris, where the Sun still looks right from built in
formulas. Twice because the default chain is Ephemeris Prometheia and then the
Swiss Ephemeris: with Prometheia unable to open its files -- or compiled to
nothing -- the Swiss files answer Chiron and the chart looks the same, so only
"-bE prometheia" says that the default source works at all.

The chart goes to a file with -os: the Qt build prints none on any platform,
and a Windows program has no standard output to print to. In Python because
the Windows runner, the macOS script and tools/ci-selftest.sh all run it, and
because subprocess waits for a windowed .exe where PowerShell's "&" does not.
Pass an ABSOLUTE ephemeris directory unless it sits beside the binary: -Yi is
relative to the executable.
"""
import os
import subprocess
import sys
import tempfile

CHART = ("-qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X -YQ 0").split()
WANT = "16Can03"


def ask(binary, ephem, source, out):
    """The Chiron line, or None, and everything the program said."""
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    env.pop("DISPLAY", None)
    cmd = [binary] + source + ["-Yi1", ephem] + CHART + ["-os", out]
    try:
        p = subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=120)
        said = p.stdout.decode("latin-1")
    except subprocess.TimeoutExpired:
        return None, "still running after 120 seconds"
    except OSError as e:
        return None, str(e)
    try:
        with open(out, encoding="latin-1") as f:
            chart = f.read()
    except OSError:
        return None, said + "\n(no chart file was written)"
    for line in chart.splitlines():
        if line.startswith("Chir"):
            return line, said
    return None, said + "\n" + "\n".join(chart.splitlines()[:8])


def main(argv):
    if len(argv) != 3:
        print("usage: ci-verify-computes.py <binary> <ephemeris directory>")
        return 2
    binary, ephem = os.path.abspath(argv[1]), argv[2]
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        for name, source in (("the default chain", []),
                             ("Prometheia alone", ["-bE", "prometheia"])):
            line, said = ask(binary, ephem, source,
                             os.path.join(tmp, "chart%d.txt" % len(source)))
            if line is not None and WANT in line:
                print("   %-18s %s" % (name, line.rstrip()))
                continue
            bad = 1
            print("   FAILED, %s: %s" % (name, line or "no Chiron line"))
            print("   expected Chiron at %s; the program said:" % WANT)
            for ln in said.splitlines()[:10]:
                print("     " + ln)
    return bad


if __name__ == "__main__":
    sys.exit(main(sys.argv))
