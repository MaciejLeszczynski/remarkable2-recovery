#!/usr/bin/env python3
"""
Probe a suspected UART header on a robot vacuum mainboard.

  --listen   sweep common baud rates and dump whatever the board emits
  --tuya     pretend to be a Tuya Wi-Fi module and see if the MCU answers

Listen mode is safe with only GND + the board's TX wired to the adapter's RX.
Tuya mode also needs the adapter's TX wired to the board's RX.

Requires: pip install pyserial
"""
import argparse
import sys
import time

try:
    import serial
except ImportError:  # pragma: no cover
    sys.exit("pyserial missing:  pip install pyserial")

HDR = b"\x55\xaa"
BAUDS = [9600, 115200, 57600, 38400, 19200, 4800]

# Tuya MCU serial protocol command bytes
CMDS = {
    0x00: "heartbeat",
    0x01: "product info",
    0x02: "working mode",
    0x03: "wifi status",
    0x04: "wifi reset",
    0x05: "wifi select",
    0x06: "dp deliver (module -> mcu)",
    0x07: "dp report (mcu -> module)",
    0x08: "dp query",
    0x0E: "ota",
    0x1C: "time sync",
}
DP_TYPES = {0: "raw", 1: "bool", 2: "int", 3: "string", 4: "enum", 5: "bitmap"}


def checksum(body: bytes) -> int:
    return sum(body) & 0xFF


def build(cmd: int, payload: bytes = b"", version: int = 0x00) -> bytes:
    """Build a module-side frame: 55 AA ver cmd len_hi len_lo payload chk"""
    body = HDR + bytes([version, cmd]) + len(payload).to_bytes(2, "big") + payload
    return body + bytes([checksum(body)])


def parse(buf: bytes):
    """Yield (frame, checksum_ok) and return the unconsumed tail."""
    frames, i = [], 0
    while True:
        j = buf.find(HDR, i)
        if j < 0 or len(buf) - j < 7:
            break
        length = int.from_bytes(buf[j + 4 : j + 6], "big")
        end = j + 6 + length + 1
        if end > len(buf):
            break
        f = buf[j:end]
        frames.append((f, checksum(f[:-1]) == f[-1]))
        i = end
    return frames, buf[i:]


def describe(f: bytes) -> str:
    ver, cmd = f[2], f[3]
    payload = f[6:-1]
    out = f"ver=0x{ver:02x} cmd=0x{cmd:02x} ({CMDS.get(cmd, '?')}) len={len(payload)}"
    if not payload:
        return out
    printable = "".join(chr(b) if 32 <= b < 127 else "." for b in payload)
    out += f"\n        payload : {payload.hex(' ')}"
    out += f"\n        ascii   : {printable}"
    if cmd in (0x06, 0x07) and len(payload) >= 4:
        dpid, dptype = payload[0], payload[1]
        dlen = int.from_bytes(payload[2:4], "big")
        val = payload[4 : 4 + dlen]
        shown = int.from_bytes(val, "big") if dptype in (1, 2, 4, 5) and val else val.hex(" ")
        out += (
            f"\n        -> datapoint {dpid}  type={DP_TYPES.get(dptype, dptype)}"
            f"  value={shown}"
        )
    return out


def hexdump(data: bytes) -> str:
    lines = []
    for off in range(0, len(data), 16):
        chunk = data[off : off + 16]
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"  {off:04x}  {chunk.hex(' '):<47}  |{text}|")
    return "\n".join(lines)


def listen(port: str, seconds: float):
    print("Listen-only sweep. Power-cycle the robot while this runs.\n")
    for baud in BAUDS:
        print(f"--- {baud} 8N1 ---")
        try:
            with serial.Serial(port, baud, timeout=0.2) as ser:
                ser.reset_input_buffer()
                deadline, buf = time.time() + seconds, b""
                while time.time() < deadline:
                    buf += ser.read(256)
        except serial.SerialException as e:
            print(f"  cannot open: {e}")
            continue
        if not buf:
            print("  (silence)")
            continue
        print(hexdump(buf[:512]))
        frames, _ = parse(buf)
        if frames:
            print(f"\n  *** {len(frames)} Tuya-style 55AA frame(s) seen at {baud} ***")
            for f, ok in frames[:8]:
                print(f"  {f.hex(' ')}  chk={'ok' if ok else 'BAD'}\n        {describe(f)}")
        print()


def tuya(port: str, baud: int, seconds: float):
    probes = [
        ("heartbeat", build(0x00)),
        ("product info", build(0x01)),
        ("working mode", build(0x02)),
        ("query datapoints", build(0x08)),
    ]
    bauds = [baud] if baud else [9600, 115200]
    for b in bauds:
        print(f"=== Tuya probe at {b} 8N1 ===")
        try:
            ser = serial.Serial(port, b, timeout=0.2)
        except serial.SerialException as e:
            print(f"  cannot open: {e}")
            continue
        with ser:
            ser.reset_input_buffer()
            got_any = False
            for name, frame in probes:
                print(f"  -> {name:16} {frame.hex(' ')}")
                ser.write(frame)
                ser.flush()
                deadline, buf = time.time() + seconds, b""
                while time.time() < deadline:
                    buf += ser.read(256)
                if not buf:
                    print("     <- (nothing)")
                    continue
                frames, tail = parse(buf)
                if not frames:
                    print(f"     <- non-Tuya bytes: {buf[:64].hex(' ')}")
                    continue
                got_any = True
                for f, ok in frames:
                    print(f"     <- {f.hex(' ')}  chk={'ok' if ok else 'BAD'}")
                    print(f"        {describe(f)}")
                if tail:
                    print(f"     .. {len(tail)} trailing byte(s): {tail[:32].hex(' ')}")
            if got_any:
                print(f"\n  *** This MCU speaks the Tuya serial protocol at {b}. ***")
                print("  *** Go to docs/05 step 4 and flash esphome/tuya-bridge.yaml. ***\n")
                return
        print()
    print("No Tuya response. Try the other wire order (TX/RX swapped), confirm")
    print("you have the right pins, and make sure grounds are common.")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", required=True, help="e.g. /dev/ttyUSB0")
    ap.add_argument("--listen", action="store_true", help="passive baud sweep")
    ap.add_argument("--tuya", action="store_true", help="active Tuya module probe")
    ap.add_argument("--baud", type=int, default=0, help="force one baud rate")
    ap.add_argument("--seconds", type=float, default=3.0, help="listen window per step")
    a = ap.parse_args()

    if not (a.listen or a.tuya):
        ap.error("pick --listen or --tuya")
    if a.listen:
        listen(a.port, a.seconds)
    if a.tuya:
        tuya(a.port, a.baud, a.seconds)


if __name__ == "__main__":
    main()
