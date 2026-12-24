#!/usr/bin/env python3
"""Check Improv Wi-Fi over serial on a connected board.

Run it with ESP-IDF's Python, which has pyserial. Opening the port resets the board.
  scripts/with-board.sh python scripts/improv-check.py /dev/cu.usbserial-410
It tries to join a network that does not exist, so an existing Wi-Fi connection drops briefly.
It saves nothing on the board.
"""

import argparse
import secrets
import sys
import time

import serial

HEADER = b"IMPROV\x01"
STATE, ERROR, RPC, RESULT = 1, 2, 3, 4
STATES = {0: "stopped", 2: "ready", 3: "provisioning", 4: "provisioned"}


def frame(kind, data):
    body = HEADER + bytes([kind, len(data)]) + data
    return body + bytes([sum(body) & 0xFF])


def rpc(command, payload=b""):
    return frame(RPC, bytes([command, len(payload)]) + payload)


def strings(data):
    out, rest = [], data[2:]
    while rest:
        out.append(rest[1 : 1 + rest[0]].decode())
        rest = rest[1 + rest[0] :]
    return out


class Board:
    def __init__(self, port):
        self.serial = serial.Serial(port, 115200, timeout=0.1)
        self.buffer = b""
        self.log = b""

    def read(self, timeout):
        """Return the next valid frame as (kind, data), or None. Other bytes go to self.log."""
        end = time.monotonic() + timeout
        while True:
            start = self.buffer.find(HEADER)
            if start >= 0 and len(self.buffer) >= start + 10:
                size = 10 + self.buffer[start + 8]
                raw = self.buffer[start : start + size]
                if len(raw) == size:
                    self.log += self.buffer[:start]
                    self.buffer = self.buffer[start + size :]
                    if raw != frame(raw[7], raw[9:-1]):
                        sys.exit(f"FAIL: damaged frame from the board: {raw!r}")
                    return raw[7], raw[9:-1]
            if time.monotonic() > end:
                return None
            self.buffer += self.serial.read(max(1, self.serial.in_waiting))

    def ask(self, data, done, timeout=5):
        """Send bytes and collect frames until done(kind, data) is true."""
        self.serial.write(data)
        frames = []
        while reply := self.read(timeout):
            frames.append(reply)
            if done(*reply):
                return frames
        return frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--boot", type=float, default=6, help="seconds to wait after opening")
    parser.add_argument("--show-log", action="store_true", help="print the board's log output")
    parser.add_argument("--scan", action="store_true", help="fail if the Wi-Fi scan fails")
    args = parser.parse_args()

    board = Board(args.port)
    while board.read(args.boot):
        pass
    failed = False

    def check(name, ok, detail):
        nonlocal failed
        failed |= not ok
        print(f"{'ok  ' if ok else 'FAIL'}  {name}: {detail}")

    def result_of(command):
        return lambda kind, data: (kind == RESULT and data[0] == command) or (
            kind == ERROR and data[0] != 0
        )

    def error(frames):
        codes = [data[0] for kind, data in frames if kind == ERROR and data[0]]
        return codes[0] if codes else None

    frames = board.ask(rpc(3), result_of(3))
    info = [strings(data) for kind, data in frames if kind == RESULT]
    check("device info", bool(info) and len(info[0]) >= 4, info)

    frames = board.ask(rpc(2), lambda kind, _: kind == STATE)
    states = [data[0] for kind, data in frames if kind == STATE]
    check("current state", len(states) == 1, [STATES.get(s, s) for s in states])
    if states == [4]:
        reply = board.read(2)
        url = strings(reply[1]) if reply and reply[0] == RESULT else None
        check("url", bool(url) and url[0].startswith("http://"), url)

    broken = bytearray(rpc(3))
    broken[-1] ^= 0xFF
    frames = board.ask(bytes(broken), lambda kind, _: kind == ERROR)
    check("bad checksum", error(frames) == 1, f"error {error(frames)}")

    frames = board.ask(rpc(1, b"\x05ab"), lambda kind, data: kind == ERROR and data[0])
    check("malformed settings", error(frames) == 1, f"error {error(frames)}")

    frames = board.ask(rpc(3, b"x"), lambda kind, data: kind == ERROR and data[0])
    check("unexpected payload", error(frames) == 1, f"error {error(frames)}")

    frames = board.ask(rpc(0x63), lambda kind, data: kind == ERROR and data[0])
    check("unknown command", error(frames) == 2, f"error {error(frames)}")

    frames = board.ask(
        rpc(4), lambda kind, d: (kind == RESULT and d[1] == 0) or (kind == ERROR and d[0]), 15
    )
    names = [strings(data) for kind, data in frames if kind == RESULT and data[1]]
    finished = bool(frames) and frames[-1] == (RESULT, b"\x04\x00")
    failed_cleanly = not args.scan and error(frames) == 0xFF
    check("scan", finished or failed_cleanly, f"{len(names)} networks, error {error(frames)}")

    ssid = b"improv-check-" + secrets.token_hex(4).encode()
    password = secrets.token_hex(12).encode()
    settings = bytes([len(ssid)]) + ssid + bytes([len(password)]) + password
    frames = board.ask(rpc(1, settings), lambda kind, data: kind == ERROR and data[0], 60)
    check("wrong credentials", error(frames) == 3, f"error {error(frames)}")
    after = board.read(2)
    check("state after failure", after is not None and after[0] == STATE and after[1][0] != 3, after)

    board.read(0.5)
    board.log += board.buffer
    check("password not logged", password not in board.log, "searched the log output")
    if args.show_log:
        print(board.log.decode(errors="replace"))
    sys.exit(failed)


if __name__ == "__main__":
    main()
