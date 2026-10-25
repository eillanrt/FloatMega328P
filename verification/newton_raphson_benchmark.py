#!/usr/bin/env python
import argparse
import struct
import sys
import time


TARGETS = (2.0, 3.0, 5.0, 10.0)
ITERATIONS = 6


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def main():
    parser = argparse.ArgumentParser(
        description="Read the batched Newton-Raphson throughput benchmark."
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

    values = {}
    timings = {}
    status_error = False
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                if line == "BENCHMARK_STATUS_ERROR":
                    status_error = True
                elif line.startswith("NATIVE_US: "):
                    timings["native"] = int(line.split(": ", 1)[1])
                elif line.startswith("OFFLOAD_US: "):
                    timings["offload"] = int(line.split(": ", 1)[1])
                elif line.startswith("NATIVE_RESULTS:"):
                    values["native"] = tuple(
                        int(item, 16)
                        for item in line.split(":", 1)[1].split(",")
                    )
                elif line.startswith("OFFLOAD_RESULTS:"):
                    values["offload"] = tuple(
                        int(item, 16)
                        for item in line.split(":", 1)[1].split(",")
                    )
                elif line == "NEWTON_RAPHSON_BENCHMARK_END":
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    expected = []
    for target in TARGETS:
        value = 1.0
        for _ in range(ITERATIONS):
            value = (0.5 * value) + ((target * 0.5) / value)
        expected.append(double_to_bits(value))

    if len(values.get("native", ())) != len(TARGETS) or len(
        values.get("offload", ())
    ) != len(TARGETS):
        print("Incomplete Newton-Raphson benchmark output.", file=sys.stderr)
        return 1
    if status_error:
        print("FPGA reported an arithmetic status error.", file=sys.stderr)
        return 1
    if set(timings) != {"native", "offload"}:
        print("Missing Newton-Raphson benchmark timing output.", file=sys.stderr)
        return 1

    print("\n=== FloatMega328P Newton-Raphson Throughput Benchmark ===")
    print("Four independent square-root calculations, six iterations each")
    print("\nTarget | Native AVR       | FloatMega328P FPGA | Expected match")
    print("-------+------------------+--------------------+---------------")
    failures = 0
    for index, target in enumerate(TARGETS):
        native = values["native"][index]
        offload = values["offload"][index]
        match = native == expected[index] and offload == expected[index]
        failures += not match
        print(
            f"{target:6.1f} | {bits_to_double(native):16.12f} | "
            f"{bits_to_double(offload):18.12f} | {'PASS' if match else 'FAIL'}"
        )

    print("\nTiming for the complete workload")
    print(f"  Native AVR:    {timings['native']} us")
    print(f"  FloatMega328P: {timings['offload']} us")
    if timings["offload"] < timings["native"]:
        print(f"  FPGA speedup:  {timings['native'] / timings['offload']:.2f}x")
    else:
        print(f"  FPGA overhead: {timings['offload'] / timings['native']:.2f}x")
    print("  FPGA batching: 8 independent operations per iteration")

    if failures:
        print("\nFAIL: one or more results differ from the Python reference.")
        return 1
    print("\nPASS: all batched results match the Python reference.")
    return 0


if __name__ == "__main__":
    main()
