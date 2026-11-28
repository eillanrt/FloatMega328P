#!/usr/bin/env python
import argparse
import struct
import sys
import time


ITERATIONS = 6
TARGET = 2.0


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def ulp_distance(left, right):
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def main():
    parser = argparse.ArgumentParser(
        description="Read the Newton-Raphson square-root demo output."
    )
    parser.add_argument("--port", default="COM9", help="Serial port (default: COM9)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=20.0)
    args = parser.parse_args()

    try:
        import serial
    except ImportError:
        print("pyserial is required: python -m pip install pyserial", file=sys.stderr)
        return 1

    native = {}
    offload = {}
    timings = {}
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                if line.startswith("NATIVE_ITER_"):
                    index, value = line[len("NATIVE_ITER_"):].split(": 0x")
                    native[int(index)] = int(value, 16)
                elif line.startswith("OFFLOAD_ITER_"):
                    index, value = line[len("OFFLOAD_ITER_"):].split(": 0x")
                    offload[int(index)] = int(value, 16)
                elif line.startswith("NATIVE_US: "):
                    timings["native"] = int(line.split(": ", 1)[1])
                elif line.startswith("OFFLOAD_US: "):
                    timings["offload"] = int(line.split(": ", 1)[1])
                elif line == "NEWTON_RAPHSON_END":
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    expected = {0: double_to_bits(1.0)}
    value = 1.0
    for iteration in range(1, ITERATIONS + 1):
        value = (0.5 * value) + (1.0 / value)
        expected[iteration] = double_to_bits(value)

    if set(native) != set(expected) or set(offload) != set(expected):
        print("Incomplete Newton-Raphson output.", file=sys.stderr)
        return 1
    if set(timings) != {"native", "offload"}:
        print("Missing Newton-Raphson timing output.", file=sys.stderr)
        return 1

    print("\n=== FloatMega328P Newton-Raphson Demo ===")
    print("Calculating sqrt(2) with x_next = (0.5 * x) + (1 / x)")
    print("\nIteration | Native AVR       | FloatMega328P FPGA | FPGA ULP error")
    print("----------+------------------+--------------------+---------------")
    for iteration in range(ITERATIONS + 1):
        native_value = bits_to_double(native[iteration])
        offload_value = bits_to_double(offload[iteration])
        error = ulp_distance(offload[iteration], expected[iteration])
        print(
            f"{iteration:9d} | {native_value:16.12f} | "
            f"{offload_value:18.12f} | {error:13d}"
        )

    native_error = ulp_distance(native[ITERATIONS], expected[ITERATIONS])
    offload_error = ulp_distance(offload[ITERATIONS], expected[ITERATIONS])
    print("\nFinal answer")
    print(f"  Expected sqrt(2): {bits_to_double(expected[ITERATIONS]):.15f}")
    print(f"  Native AVR:       {bits_to_double(native[ITERATIONS]):.15f}")
    print(f"  FPGA:             {bits_to_double(offload[ITERATIONS]):.15f}")
    print(f"  Native error:     {native_error} ULP")
    print(f"  FPGA error:       {offload_error} ULP")
    print("\nTiming")
    print(f"  Native AVR:       {timings['native']} us")
    print(f"  FloatMega328P:    {timings['offload']} us")
    if timings["offload"] < timings["native"]:
        print(f"  FPGA speedup:     {timings['native'] / timings['offload']:.2f}x")
    else:
        print(f"  FPGA overhead:    {timings['offload'] / timings['native']:.2f}x")

    if native_error > 2048 or offload_error > 2048:
        print("\nFAIL: numerical error exceeded 2048 ULP.")
        return 1
    print("\nPASS: both paths converged to the expected result.")
    return 0


if __name__ == "__main__":
    main()
