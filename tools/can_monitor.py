"""
can_monitor.py
Read the master's UART telemetry lines and show a live per-node table.
usage: python3 can_monitor.py <serial port>      e.g. /dev/tty.usbserial-0001

Line format (app/master.c): t,node,state,flags,tec,rec,data
Lines starting with '#' are boot/status messages from the master.
"""
import sys
import time

import serial  # pip install pyserial

STATES = {0: "INIT", 1: "RUN", 2: "SAFE"}
FLAGS = [(0x01, "SAFE"), (0x02, "ERR_PASSIVE"), (0x04, "BUSOFF_SEEN"),
         (0x08, "WDG_RESET"), (0x10, "ESTOP")]
STALE_S = 1.0
REDRAW_S = 0.2


def parse(line):
    """Returns (node, fields) for a telemetry line, None for anything else."""
    parts = line.split(",")
    if len(parts) != 7:
        return None
    try:
        t, node, state, flags, tec, rec, data = parts
        return int(node), {
            "t_ms": int(t),
            "state": STATES.get(int(state), f"?{state}"),
            "flags": int(flags, 16),
            "tec": int(tec),
            "rec": int(rec),
            "data": int(data),
        }
    except ValueError:
        return None


def flag_names(flags):
    names = [name for bit, name in FLAGS if flags & bit]
    return " ".join(names) if names else "-"


def draw(nodes, last_msg):
    now = time.monotonic()
    out = ["\x1b[2J\x1b[H",  # clear screen, cursor home
           f"{'node':>4}  {'state':<5}  {'tec':>3}  {'rec':>3}  {'data':>10}  {'age':>6}  flags",
           "-" * 64]
    for node in sorted(nodes):
        n = nodes[node]
        age = now - n["seen"]
        row = (f"{node:>4}  {n['state']:<5}  {n['tec']:>3}  {n['rec']:>3}  "
               f"{n['data']:>10}  {age:>5.1f}s  {flag_names(n['flags'])}")
        if age > STALE_S:
            row = f"\x1b[31m{row}  <- not seen\x1b[0m"
        out.append(row)
    if last_msg:
        out += ["", last_msg]
    sys.stdout.write("\n".join(out) + "\n")
    sys.stdout.flush()


def main():
    if len(sys.argv) != 2:
        print(__doc__.strip())
        sys.exit(1)
    port = serial.Serial(sys.argv[1], 115200, timeout=REDRAW_S)
    nodes = {}
    last_msg = ""
    last_draw = 0.0
    while True:
        line = port.readline().decode(errors="ignore").strip()
        if line.startswith("#"):
            last_msg = line
        elif line:
            parsed = parse(line)
            if parsed:
                node, fields = parsed
                fields["seen"] = time.monotonic()
                nodes[node] = fields
        if time.monotonic() - last_draw >= REDRAW_S:
            draw(nodes, last_msg)
            last_draw = time.monotonic()


if __name__ == "__main__":
    main()
