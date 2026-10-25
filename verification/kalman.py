#!/usr/bin/env python3
"""Read and validate the compact Kalman benchmark."""

import argparse
import re
import struct
import sys
import time

STATE_RE = re.compile(
    r"(NATIVE_FINAL|OFFLOAD_FINAL):.*?"
    r"([0-9A-Fa-f]{16}).*?([0-9A-Fa-f]{16}).*?"
    r"([0-9A-Fa-f]{16}).*?([0-9A-Fa-f]{16}).*?"
    r"([0-9A-Fa-f]{16}).*?([0-9A-Fa-f]{16})"
)


def f64(raw):
    return struct.unpack("<d", struct.pack("<Q", raw))[0]


def bits(number):
    return struct.unpack("<Q", struct.pack("<d", number))[0]


def measurement(index):
    return 0.75 + ((index * 73) % 100) / 100.0


def step(state, z):
    x0, x1, p00, p01, p10, p11 = state
    dt, q, r = 0.1, 0.0001, 0.01
    xp0, xp1 = x0 + dt * x1, x1
    p00 = p00 + 2.0 * dt * p01 + dt * dt * p11 + q
    p01 = p01 + dt * p11
    p10, p11 = p01, p11 + q
    innovation, denominator = z - xp0, p00 + r
    k0, k1 = p00 / denominator, p10 / denominator
    one_minus_k0 = 1.0 - k0
    updated_p01 = one_minus_k0 * p01
    return (xp0 + k0 * innovation, xp1 + k1 * innovation,
            one_minus_k0 * p00, updated_p01,
            updated_p01, p11 - k1 * p01)


def ulp_distance(a, b):
    def ordered(raw):
        return ((~raw + 1) & 0xFFFFFFFFFFFFFFFF
                if raw >> 63 else raw | 0x8000000000000000)
    return abs(ordered(bits(a)) - ordered(bits(b)))


def state_ulp_distance(actual, reference):
    return max(ulp_distance(a, b) for a, b in zip(actual, reference))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Serial port, for example COM9")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=60.0)
    args = parser.parse_args()
    try:
        import serial
    except ImportError:
        print("pyserial is required: python -m pip install pyserial", file=sys.stderr)
        return 1

    steps = 0
    native_state = offload_state = None
    native_us = offload_us = None
    last_line = ""
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                last_line = line
                match = STATE_RE.search(line)
                if match:
                    state = tuple(f64(int(match.group(i), 16)) for i in range(2, 8))
                    if match.group(1) == "NATIVE_FINAL":
                        native_state = state
                    else:
                        offload_state = state
                iteration = re.search(r"ITERATIONS:\s*(\d+)", line)
                if iteration:
                    steps = int(iteration.group(1))
                timing = re.search(r"(NATIVE|OFFLOAD)_US:\s*(\d+)", line)
                if timing:
                    if timing.group(1) == "NATIVE":
                        native_us = int(timing.group(2))
                    else:
                        offload_us = int(timing.group(2))
                if line == "KALMAN_END":
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    missing = []
    if steps == 0:
        missing.append("ITERATIONS")
    if native_us is None:
        missing.append("NATIVE_US")
    if offload_us is None:
        missing.append("OFFLOAD_US")
    if native_state is None:
        missing.append("NATIVE_FINAL")
    if offload_state is None:
        missing.append("OFFLOAD_FINAL")
    if missing:
        print("Incomplete Kalman benchmark output.", file=sys.stderr)
        print("Missing or malformed fields: " + ", ".join(missing), file=sys.stderr)
        if last_line:
            print(f"Last received line: {last_line}", file=sys.stderr)
        else:
            print("No Kalman output was received from the serial port.", file=sys.stderr)
        return 1
    reference = (0.0, 1.0, 1.0, 0.0, 0.0, 1.0)
    for index in range(steps):
        reference = step(reference, measurement(index))
    native_mismatches = sum(a != b for a, b in zip(native_state, reference))
    offload_mismatches = sum(a != b for a, b in zip(offload_state, reference))
    native_max_ulp = state_ulp_distance(native_state, reference)
    offload_max_ulp = state_ulp_distance(offload_state, reference)
    native_cumulative_error = sum(abs(a - b) for a, b in zip(native_state, reference))
    cumulative_error = sum(abs(a - b) for a, b in zip(offload_state, reference))
    print("\n=== FloatMega328P Kalman Benchmark ===")
    print(f"Iterations: {steps}")
    print(f"Native software latency: {native_us} us ({native_us / steps:.3f} us/iteration)")
    print(f"FPGA offload latency:    {offload_us} us ({offload_us / steps:.3f} us/iteration)")
    print(f"Native reference bit mismatches: {native_mismatches}")
    print(f"Native maximum ULP distance:     {native_max_ulp}")
    print(f"Native cumulative absolute error: {native_cumulative_error:.17g}")
    print(f"FPGA reference bit mismatches:   {offload_mismatches}")
    print(f"FPGA maximum ULP distance:       {offload_max_ulp}")
    print(f"FPGA cumulative absolute error:  {cumulative_error:.17g}")
    if native_us:
        ratio = offload_us / native_us
        difference = native_us - offload_us
        percentage = abs(difference) * 100.0 / native_us
        if difference >= 0:
            print(f"FPGA speedup: {native_us / offload_us:.2f}x ({percentage:.2f}% faster)")
        else:
            print(f"FPGA slowdown: {ratio:.2f}x ({percentage:.2f}% slower)")
    print("\nInterpretation:")
    print("  Timing includes AVR control, SPI transfers, FPGA arithmetic, and result reads.")
    print(f"  Native accuracy: {native_mismatches}/6 fields differ, worst case {native_max_ulp} ULP.")
    print(f"  FPGA accuracy:   {offload_mismatches}/6 fields differ, worst case {offload_max_ulp} ULP.")
    # Exact bits remain visible; acceptance allows bounded rounding divergence.
    passed = (
        steps == 64
        and native_state is not None and offload_state is not None
        and native_max_ulp <= 2048
        and offload_max_ulp <= 2048
    )
    print(f"\nRESULT: {'PASS - accuracy and timing data are valid' if passed else 'FAIL - inspect the metrics above'}")
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())