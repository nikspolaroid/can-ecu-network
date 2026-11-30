"""Live CAN monitor: decodes frames with the project DBC and shows cycle-time statistics.

    python tools/can_monitor.py --port /dev/cu.usbserial-XXXX          # real bus via gateway ESP32
    python tools/can_monitor.py --interface virtual --channel demo     # no hardware
"""
from __future__ import annotations

import argparse
import statistics
import time
from collections import defaultdict, deque
from pathlib import Path

import can
import cantools

DBC = Path(__file__).resolve().parent.parent / "dbc" / "minivehicle.dbc"


def open_bus(args: argparse.Namespace) -> can.BusABC:
    if args.interface == "slcan":
        return can.Bus(interface="slcan", channel=args.port, bitrate=500_000, tty_baudrate=115_200)
    return can.Bus(interface=args.interface, channel=args.channel)


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--interface", default="slcan")
    p.add_argument("--port", help="serial port of the gateway ESP32 (slcan)")
    p.add_argument("--channel", default="vcan0")
    p.add_argument("--stats", action="store_true", help="print cycle-time jitter every 2 s instead of frames")
    p.add_argument("--log", help="also write a .blf/.asc/.log file (python-can format by suffix)")
    args = p.parse_args()

    db = cantools.database.load_file(DBC)
    bus = open_bus(args)
    logger = can.Logger(args.log) if args.log else None
    last_ts: dict[int, float] = {}
    periods: dict[int, deque[float]] = defaultdict(lambda: deque(maxlen=200))
    next_report = time.monotonic() + 2.0

    try:
        for msg in bus:
            if msg is None:
                continue
            if logger:
                logger(msg)
            if msg.arbitration_id in last_ts:
                periods[msg.arbitration_id].append((msg.timestamp - last_ts[msg.arbitration_id]) * 1000)
            last_ts[msg.arbitration_id] = msg.timestamp

            if args.stats:
                if time.monotonic() >= next_report:
                    next_report += 2.0
                    for can_id, ps in sorted(periods.items()):
                        if len(ps) > 2:
                            print(f"0x{can_id:03X}  mean {statistics.mean(ps):6.2f} ms  "
                                  f"jitter(sd) {statistics.stdev(ps):5.2f} ms  max {max(ps):6.2f} ms")
                    print("-" * 60)
                continue

            try:
                decoded = db.decode_message(msg.arbitration_id, msg.data, decode_choices=True)
                name = db.get_message_by_frame_id(msg.arbitration_id).name
                body = "  ".join(f"{k}={v:.2f}" if isinstance(v, float) else f"{k}={v}" for k, v in decoded.items())
                print(f"{msg.timestamp:12.3f}  0x{msg.arbitration_id:03X} {name:<15} {body}")
            except KeyError:
                print(f"{msg.timestamp:12.3f}  0x{msg.arbitration_id:03X} {'?':<15} {msg.data.hex(' ')}")
    except KeyboardInterrupt:
        pass
    finally:
        if logger:
            logger.stop()
        bus.shutdown()


if __name__ == "__main__":
    main()
