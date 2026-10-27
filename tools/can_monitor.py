"""
can_monitor.py
Read the master's UART telemetry lines and show a live per-node table.
usage: python3 can_monitor.py /dev/tty.usbserial-XXXX
"""
import sys
import serial  # pip install pyserial


def main():
    port = serial.Serial(sys.argv[1], 115200, timeout=1)
    nodes = {}
    while True:
        line = port.readline().decode(errors="ignore").strip()
        if not line:
            continue
        # TODO: parse "t,node,state,flags,tec,rec,data" into nodes[node]
        # TODO: redraw table; flag nodes not seen in > 1 s
        print(line)


if __name__ == "__main__":
    main()
