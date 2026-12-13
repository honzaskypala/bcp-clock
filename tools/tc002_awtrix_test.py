#!/usr/bin/env python3
# Tests the AWTRIX NG app (devices/tc002/awtrix/bcp.ax) on a running AWTRIX NG: its behaviour, and its
# countdown texts and frames against the native code
# (c) 2025 Honza Skýpala
# WTFPL license applies
"""Usage: tc002_awtrix_test.py <AWTRIX address> [--oracle PATH]

The app's code runs in the Berry VM of that AWTRIX NG (a clock, or the program running on a computer)
with its API calls renamed to test doubles; a temporary script "BCPTest" is uploaded and removed again.
The reference program is built with: cmake --build .pio/tc002/host --target awtrix_oracle
"""

import argparse
import json
import random
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP = ROOT / "devices/tc002/awtrix/bcp.ax"
TESTS = ROOT / "devices/tc002/test/awtrix"
SCRIPT = "BCPTest"
NOW = 1765000000

RUNNING, PAUSED, READY, WAITING = 0, 1, 2, 3       # TimerPhase
COLORS = [0xFFFFFF, 0xFFFF00, 0xFF0000, 0x008000, 0xFF00FF, 0x000000]  # CountdownColor

# The calls of the script API the test doubles replace
RENAMED = [
    (r"(?<![\w.])(epoch_ms|now_ms)\(", r"t_\1("),
    (r"(?<![\w.])(store|http|sound|sensor|rotation)\.", r"t_\1."),
    (r"(?<![\w.])(rect_fill|pixel|text_width|text_ink_width|scroll_text|text|clear|font|width|height)\(", r"t_\1("),
]


def app_source():
    """The app without its settings header and the final return, calls renamed to the test doubles."""
    lines = [line for line in APP.read_text(encoding="utf-8").splitlines() if not line.startswith("# @")]
    source = "\n".join(lines)
    if not source.rstrip().endswith("return BcpClock()"):
        raise SystemExit(f"{APP.name} is expected to end with 'return BcpClock()'")
    source = source.rstrip().removesuffix("return BcpClock()")
    source = re.sub(r"(?m)^import \w+\n", "", source)    # imported before the test doubles
    for pattern, replacement in RENAMED:
        source = re.sub(pattern, replacement, source)
    return source


# ---- Cases compared with the native code ----

def format_cases():
    cases = []
    for length in (600, 3600, 3601, 5400, 35999, 36000, 43200):
        for remaining in (-40000, -36000, -35999, -3600, -3599, -601, -1, 0, 1, 59, 60, 599, 600, 601, 3599,
                          3600, 3601, length - 1, length, length + 1, length + 3599, 36000, 40000):
            start = 1 if remaining % 7 else 0
            cases.append((remaining, length, 0, 600, 60, 0, start, 0))
    for remaining in (-5, 0, 100, 4000):
        for paused, ready, blink in ((1, 0, 0), (1, 0, 1), (0, 1, 0), (0, 1, 1)):
            cases.append((remaining, 3600, paused, 600, 0, blink, 1, ready))
    return cases


def draw_case(mode, timers, yellow=600, red=0, rounds=(0, 0), active=-1, now=NOW):
    return {"mode": mode, "timers": timers, "yellow": yellow, "red": red, "round": rounds[0],
            "rounds": rounds[1], "active": active, "now": now}


def timer(phase, remaining, length):
    return (phase, NOW + remaining if phase == RUNNING else 0, remaining, length)


def draw_cases():
    cases = []
    # BCP rounds: every digit, all formats, over time, paused (both blink phases)
    for length in (3000, 3600, 5400, 43200):
        for i, remaining in enumerate((-40000, -35999, -3599, -61, 0, 59, 600, 1234, 2345, 3599, 3600, 3601,
                                       5678, 7890, 36000, 40000)):
            cases.append(draw_case(0, [timer(RUNNING, remaining, length)], rounds=(2, 5) if i % 2 else (0, 0)))
        for now in (NOW, NOW + 1):
            cases.append(draw_case(0, [timer(PAUSED, 1234, length)], rounds=(1, 3), now=now))
    # round indicator
    for total in list(range(1, 28)) + [30, 40, 49, 50, 51, 52, 53, 60]:
        for current in sorted({1, (total + 1) // 2, total}):
            cases.append(draw_case(0, [timer(RUNNING, 754, 3600)], rounds=(current, total)))
    # offline countdown
    for length in (600, 3600, 5400, 43200):
        cases.append(draw_case(1, [timer(READY, length, length)]))
        for remaining in (-100, 0, 299, length - 1):
            cases.append(draw_case(1, [timer(RUNNING, remaining, length)], red=60))
            cases.append(draw_case(1, [timer(PAUSED, remaining, length)], now=NOW + 1))
    # chess clock: thresholds here are the halved ones, the bar beside texts of every width
    for length in (600, 1800, 3600, 7200, 43200):
        cases.append(draw_case(2, [timer(READY, length, length)] * 2, yellow=300))
        for active in (0, 1):
            for remaining in (-4000, -5, 250, length - 7, 36000):
                players = [timer(WAITING, 200, length)] * 2
                players[active] = timer(RUNNING, remaining, length)
                cases.append(draw_case(2, players, yellow=300, red=30, active=active))
                players = list(players)
                players[active] = timer(PAUSED, remaining, length)
                cases.append(draw_case(2, players, yellow=300, red=30, active=active, now=NOW + 1))
    return cases


def native(oracle, lines):
    result = subprocess.run([str(oracle)], input="".join(line + "\n" for line in lines), capture_output=True,
                            text=True, check=True)
    output = result.stdout.split("\n")[:-1]
    if len(output) != len(lines):
        raise SystemExit("the reference program did not answer every case")
    return output


def oracle_line(case):
    words = ["D", case["now"], len(case["timers"]), case["active"], case["yellow"], case["red"], case["round"],
             case["rounds"]]
    for phase, end, remaining, length in case["timers"]:
        words += [phase, end, remaining, length, 1 if case["mode"] == 0 else 0]
    return " ".join(str(word) for word in words)


# ---- The same cases in Berry ----

DRAW_JOB = '''
def t_time(seconds)
    return string.format("%d:%02d:%02d", seconds / 3600, (seconds % 3600) / 60, seconds % 60)
end

# [index, mode, now, yellow, red, round, rounds, active, timers [phase, end, remaining, length], expected]
def t_job(c)
    T.reset()
    T.now = c[2]
    var app = BcpClock()
    var mode = c[1]
    var yellow = mode == 2 ? c[3] * 2 : c[3]    # the app halves them for chess
    var red = mode == 2 ? c[4] * 2 : c[4]
    T.store["yellow"] = string.format("%d:%02d", yellow / 60, yellow % 60)
    T.store["red"] = string.format("%d:%02d", red / 60, red % 60)
    app.mode = mode
    var states = [1, 2, 0, 2]    # phase -> state of a manual timer
    var t = c[8][0]
    if mode == 0
        app.event_id = "x"
        app.id_state = 1
        app.started = true
        app.timer_length = t[3]
        app.end_epoch = t[1]
        app.paused = t[0] == 1
        app.paused_remaining = t[2]
        app.current_round = c[5]
        app.rounds = c[6]
    elif mode == 1
        T.store["offline"] = t_time(t[3])
        app.offline = [states[t[0]], t[1], t[2]]
    else
        T.store["chess"] = t_time(t[3] * 2)
        var u = c[8][1]
        app.chess = [[states[t[0]], t[1], t[2]], [states[u[0]], u[1], u[2]]]
        app.chess_active = c[7]
    end
    t_clear()
    app.draw_countdown()
    var got = t_encode()
    t_check(got == c[9], "frame " + str(c[0]) + ": " + got)
end
'''

FORMAT_JOB = '''
# [index, remaining, length, paused, yellow, red, blink, start, ready, text, color]
def t_job(c)
    var view = format_countdown(c[1], c[2], c[3] == 1, c[4], c[5], c[6] == 1, c[7] == 1, c[8] == 1)
    t_check(view[0] == c[9] && view[1] == c[10], "format " + str(c[0]) + ": " + view[0] + " " + str(view[1]))
end
'''

RUNNER = '''
class TRunner
    var next_case
    def init() self.next_case = 0 end
    def draw() end    # required of an app, nothing to show
    def loop()
        if self.next_case >= size(T_CASES) return end
        var n = 0
        while n < @BATCH@ && self.next_case < size(T_CASES)
            var i = self.next_case
            self.next_case += 1
            t_job(T_CASES[i])
            n += 1
        end
        if self.next_case >= size(T_CASES) log("@TAG@ DONE " + str(T.checks) + " " + str(T.failures)) end
    end
end

return TRunner()
'''

ISO_DATES = ["1970-01-01T00:00:00Z", "2000-02-29T23:59:59Z", "2025-12-06T06:00:00Z", "2026-03-01T12:30:05.250Z",
             "2026-12-31T00:00:00Z", "2038-01-19T03:14:08Z"]


def iso_tests():
    import calendar
    lines = ["def t_test_iso()"]
    for date in ISO_DATES:
        epoch = calendar.timegm(time.strptime(date[:19], "%Y-%m-%dT%H:%M:%S"))
        lines.append(f'    t_check(iso_to_epoch("{date}") == {epoch}, "iso {date}")')
    for bad in ("", "2025-12-06", "2025-13-01T00:00:00Z", "yesterday at noon!!"):
        lines.append(f'    t_check(iso_to_epoch("{bad}") == nil, "iso bad \'{bad}\'")')
    lines += ['    t_check(iso_to_epoch(nil) == nil, "iso nil")', "end"]
    return "\n".join(lines)


# ---- Running on the AWTRIX ----

class Awtrix:
    def __init__(self, address):
        self.base = address if "://" in address else "http://" + address

    def call(self, method, path, body=None, content_type="text/plain"):
        request = urllib.request.Request(self.base + path, data=body, method=method,
                                         headers={"Content-Type": content_type} if body is not None else {})
        with urllib.request.urlopen(request, timeout=30) as response:
            return json.loads(response.read() or b"null")

    def script_error(self):
        for app in self.call("GET", "/api/v1/apps"):
            if app["name"] == SCRIPT:
                return app.get("error")
        return None

    def run(self, source, cases, batch, title):
        """Uploads one test script and waits for its result; returns (checks, failures)."""
        tag = "t%08x" % random.getrandbits(32)
        source += RUNNER.replace("@BATCH@", str(batch))
        source = source.replace("@TAG@", tag)
        answer = self.call("PUT", "/api/v1/apps/script/" + SCRIPT, source.encode("utf-8"))
        if answer.get("error"):
            raise SystemExit(f"{title}: {answer['error']}")
        printed = 0
        deadline = time.time() + 60 + cases / batch * 3
        while time.time() < deadline:
            time.sleep(1)
            lines = [line.split(tag + " ", 1)[1] for line in self.call("GET", "/api/v1/logs")["lines"]
                     if tag + " " in line]
            failures = [line for line in lines if line.startswith("FAIL")]
            for line in failures[printed:]:
                print("  " + line)
            printed = len(failures)
            for line in lines:
                if line.startswith("DONE"):
                    _, checks, failed = line.split()
                    return int(checks), int(failed)
            error = self.script_error()
            if error:
                raise SystemExit(f"{title}: {error}")
        raise SystemExit(f"{title}: no result")

    def remove(self):
        try:
            self.call("DELETE", "/api/v1/apps/" + SCRIPT)
        except urllib.error.HTTPError as error:
            if error.code != 404:
                raise


def berry(value):
    return json.dumps(value)  # numbers, strings and lists are written alike in Berry


def chunks(items, size):
    for i in range(0, len(items), size):
        yield items[i:i + size]


def main():
    parser = argparse.ArgumentParser(description="Tests of the AWTRIX NG app")
    parser.add_argument("address", help="AWTRIX NG address, e.g. 192.168.1.20 or http://127.0.0.1:8099")
    parser.add_argument("--oracle", default=ROOT / ".pio/tc002/host/awtrix_oracle", type=Path,
                        help="the native reference program")
    args = parser.parse_args()
    if not args.oracle.exists():
        raise SystemExit(f"{args.oracle} is missing, build the target awtrix_oracle first")

    head = "import json\nimport string\n" + (TESTS / "stubs.be").read_text(encoding="utf-8") + app_source()

    formats = format_cases()
    expected = native(args.oracle, ["F " + " ".join(map(str, case)) for case in formats])
    format_data = []
    for i, (case, line) in enumerate(zip(formats, expected)):
        text, color = line.split()
        format_data.append([i, *case, text, COLORS[int(color)]])

    draws = draw_cases()
    draw_data = []
    for i, (case, line) in enumerate(zip(draws, native(args.oracle, [oracle_line(c) for c in draws]))):
        draw_data.append([i, case["mode"], case["now"], case["yellow"], case["red"], case["round"],
                          case["rounds"], case["active"], [list(t) for t in case["timers"]], line])

    groups = [("behaviour",
               (TESTS / "behaviour.be").read_text(encoding="utf-8") + "\n" + iso_tests()
               + "\nT_GROUPS.push(t_test_iso)\nvar T_CASES = T_GROUPS\ndef t_job(group) group() end\n", 11, 1)]
    for n, part in enumerate(chunks(format_data, 100)):
        groups.append((f"formats {n + 1}", FORMAT_JOB + "var T_CASES = " + berry(part) + "\n", len(part), 100))
    for n, part in enumerate(chunks(draw_data, 40)):
        groups.append((f"frames {n + 1}", DRAW_JOB + "var T_CASES = " + berry(part) + "\n", len(part), 4))

    awtrix = Awtrix(args.address)
    checks = failures = 0
    try:
        for title, code, cases, batch in groups:
            done, failed = awtrix.run(head + "\n" + code, cases, batch, title)
            print(f"{title}: {done} checks, {failed} failed")
            checks += done
            failures += failed
    finally:
        awtrix.remove()
    print(f"total: {checks} checks ({len(formats)} texts and {len(draws)} frames against the native code), "
          f"{failures} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
