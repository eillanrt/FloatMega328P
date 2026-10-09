#!/usr/bin/env python

from pathlib import Path
from serial import Serial
import json
import struct

SERIAL_PORT = "COM3"
BAUD_RATE = 115200
TIMEOUT_SEC = 2

TEST_VECTORS_FILE = Path(__file__).with_name("test_vectors.json")

COMMAND_SIZE = 17
RESPONSE_SIZE = 9

def read_response(ser):
    response = ser.read(RESPONSE_SIZE)

    if len(response) != RESPONSE_SIZE:
        raise RuntimeError(
            f"incomplete response: received {len(response)} of {RESPONSE_SIZE} bytes"
        )

    return struct.unpack(">QB", response)

def main():
    passed = 0
    failed = 0

    with open(TEST_VECTORS_FILE, "r") as f:
        test_vectors = json.load(f)

        test_cases = test_vectors["test_cases"]

        print(f"Number of test cases: {len(test_cases)}")
        print(f"Opening serial port {SERIAL_PORT} at {BAUD_RATE} baud...")

        with Serial(SERIAL_PORT, BAUD_RATE, timeout=TIMEOUT_SEC) as ser:
            for test_case in test_cases:
                operand_a = int(test_case["opA"], 16)
                operand_b = int(test_case["opB"], 16)
                op_code = int(test_case["op_code"], 16)

                expected_result = int(test_case["expected_result"], 16)
                expected_status = int(test_case["expected_status"], 16)

                command_packet = struct.pack(">BQQ", op_code, operand_a, operand_b)

                if len(command_packet) != COMMAND_SIZE:
                    raise RuntimeError("command packet has an unexpected size")

                ser.write(command_packet)
                ser.flush()

                actual_result, actual_status = read_response(ser)

                if (actual_result, actual_status) == (expected_result, expected_status):
                    passed += 1
                    print(f"Test case passed: {test_case['id']}")
                else:
                    failed += 1
                    print(
                        f"Test case failed: {test_case['id']}\n"
                        f"got 0x{actual_result:016X}/0x{actual_status:02X}, "
                        f"expected 0x{expected_result:016X}/0x{expected_status:02X}"
                    )

    print(f"Total tests: {passed + failed}")
    print(f"Passed: {passed}")
    print(f"Failed: {failed}")

if __name__ == "__main__":
    main()