#!/usr/bin/env python

from serial import Serial
import json, time, struct

SERIAL_PORT = "COM3"
BAUD_RATE = 115200
TIMEOUT_SEC = 2

TEST_VECTORS_FILE = "test_vectors.json"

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
                opA = test_case["opA"]
                opB = test_case["opB"]
                op_code = test_case["op_code"]

                expected_output = test_case["expected_output"]

                # Send input data to the device
                ser.write(input_data.encode())

                # Read the output from the device
                actual_output = ser.readline().decode().strip()

                # Compare actual output with expected output
                if actual_output == expected_output:
                    print(f"Test case passed: {input_data} -> {actual_output}")
                else:
                    print(f"Test case failed: {input_data} -> {actual_output}, expected: {expected_output}")

if __name__ == "__main__":
    main()