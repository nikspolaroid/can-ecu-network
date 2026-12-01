"""Minimal UDS tester for the STM32 ECU (single-frame ISO-TP, 0x7E0 -> 0x7E8).

    python tools/uds_tester.py --port /dev/cu.usbserial-XXXX

Once multi-frame ISO-TP exists on the ECU, replace this with udsoncan + can-isotp.
"""
from __future__ import annotations

import argparse
import time

import can

REQ_ID, RESP_ID = 0x7E0, 0x7E8
NRC = {0x11: "serviceNotSupported", 0x12: "subFunctionNotSupported", 0x13: "incorrectMessageLength",
       0x14: "responseTooLong", 0x31: "requestOutOfRange"}
DTC_NAMES = {0xC10000: "Lost comm with ESP32 sensor", 0xC10100: "E2E failure 0x100", 0x010100: "Over-temperature"}


class Tester:
    def __init__(self, bus: can.BusABC, timeout: float = 0.2):
        self.bus, self.timeout = bus, timeout

    def request(self, payload: bytes) -> bytes:
        assert 1 <= len(payload) <= 7, "single frame only"
        data = bytes([len(payload)]) + payload + b"\xCC" * (7 - len(payload))
        self.bus.send(can.Message(arbitration_id=REQ_ID, data=data, is_extended_id=False))
        deadline = time.monotonic() + self.timeout
        while time.monotonic() < deadline:
            msg = self.bus.recv(timeout=deadline - time.monotonic())
            if msg is not None and msg.arbitration_id == RESP_ID:
                length = msg.data[0] & 0x0F
                resp = bytes(msg.data[1:1 + length])
                if resp[0] == 0x7F:
                    raise RuntimeError(f"NRC 0x{resp[2]:02X} {NRC.get(resp[2], '')} for SID 0x{resp[1]:02X}")
                return resp
        raise TimeoutError("no response on 0x7E8")


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--port", required=True)
    args = p.parse_args()

    bus = can.Bus(interface="slcan", channel=args.port, bitrate=500_000, tty_baudrate=115_200,
                  can_filters=[{"can_id": RESP_ID, "can_mask": 0x7FF}])
    t = Tester(bus)
    try:
        print("TesterPresent      ", t.request(b"\x3E\x00").hex(" "))
        print("Extended session   ", t.request(b"\x10\x03").hex(" "))
        sw = t.request(b"\x22\xF1\x95")[3:]
        print(f"SW version          {sw[0]}.{sw[1]}.{sw[2]}")
        print("Throttle %         ", t.request(b"\x22\x01\x00")[3])
        temp_raw = t.request(b"\x22\x01\x01")[3]
        print(f"Temperature         {temp_raw * 0.5 - 40:.1f} degC")
        print("Servo angle deg    ", t.request(b"\x22\x02\x00")[3])
        n_active = t.request(b"\x19\x01\x01")[5]
        n_confirmed = t.request(b"\x19\x01\x08")[5]
        print(f"DTCs                {n_active} active, {n_confirmed} confirmed")
        try:
            t.request(b"\x22\xDE\xAD")
        except RuntimeError as e:
            print("Unknown DID        ", e)
        if input("Clear DTCs? [y/N] ").lower() == "y":
            print("ClearDTC           ", t.request(b"\x14\xFF\xFF\xFF").hex(" "))
    finally:
        bus.shutdown()


if __name__ == "__main__":
    main()
