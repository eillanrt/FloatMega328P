#!/usr/bin/env python
import argparse
import re
import struct
import sys
import time


def double_to_bits(val):
    """Convert a Python float to exact IEEE-754 64-bit double unsigned integer bits."""
    return struct.unpack(">Q", struct.pack(">d", val))[0]


def ulp_distance(left, right):
    """Calculate the Unit in the Last Place (ULP) distance between two 64-bit IEEE floats."""
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def get_python_references(a=6.0, b=3.0):
    """Generate reference IEEE-754 double outputs using host IEEE double precision."""
    return {
        "ADD": double_to_bits(a + b),
        "SUB": double_to_bits(a - b),
        "MUL": double_to_bits(a * b),
        "DIV": double_to_bits(a / b),
    }


def ratio(slow, fast):
    return f"{slow / fast:6.2f}x" if fast > 0 else "   n/a "


def pct(baseline, target):
    """Returns percentage time savings (faster) or time overhead (slower)."""
    if baseline <= 0 or target <= 0:
        return "n/a"
    if target < baseline:
        return f"{((baseline - target) / baseline) * 100:.1f}% faster"
    elif target > baseline:
        return f"{((target - baseline) / baseline) * 100:.1f}% slower"
    return "same speed"


def main():
    parser = argparse.ArgumentParser(description="Read the ATmega328P microbenchmark output.")
    parser.add_argument("--port", default="COM9", help="Serial port (default: COM9)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=120.0)
    args = parser.parse_args()

    try:
        import serial
    except ImportError:
        print("pyserial is required: python -m pip install pyserial", file=sys.stderr)
        return 1

    measurements = {}
    results = {}
    operations = ("ADD", "SUB", "MUL", "DIV")
    phases = ("READY", "SEND", "WAIT", "RECEIVE")
    iterations = None
    precision = "unknown"
    last_line = ""
    firmware_error = None
    started = False
    deadline = time.monotonic() + args.timeout

    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                last_line = line
                if "BENCHMARK_START" in line:
                    measurements.clear()
                    results.clear()
                    iterations = None
                    precision = "unknown"
                    firmware_error = None
                    started = True
                    line = line[line.index("BENCHMARK_START"):]
                if not started:
                    continue
                if line.startswith("BENCHMARK_STATUS_ERROR:"):
                    firmware_error = line
                match = re.search(
                    r"^(NATIVE|SEQUENTIAL|BATCH)_(ADD|SUB|MUL|DIV)_US:\s*(\d+)\s+(?:us|US)$", line
                )
                if match:
                    measurements[(match.group(1), match.group(2))] = int(match.group(3))
                phase_match = re.search(
                    r"^(ADD|SUB|MUL|DIV)_(READY|SEND|WAIT|RECEIVE)_US:\s*(\d+)\s+(?:us|US)$",
                    line,
                )
                if phase_match:
                    measurements[(phase_match.group(1), phase_match.group(2))] = int(
                        phase_match.group(3)
                    )
                iteration_match = re.search(r"\bITERATIONS:\s*(\d+)\b", line)
                if iteration_match:
                    iterations = int(iteration_match.group(1))
                precision_match = re.search(r"\bPRECISION:\s*(.+)$", line)
                if precision_match:
                    precision = precision_match.group(1)
                result_match = re.search(
                    r"^(NATIVE|SEQUENTIAL|BATCH)_RESULTS:\s*"
                    r"(0x[0-9A-Fa-f]{16}),\s*"
                    r"(0x[0-9A-Fa-f]{16}),\s*"
                    r"(0x[0-9A-Fa-f]{16}),\s*"
                    r"(0x[0-9A-Fa-f]{16})$",
                    line,
                )
                if result_match:
                    results[result_match.group(1)] = tuple(
                        int(result_match.group(index), 16) for index in range(2, 6)
                    )
                if line == "BENCHMARK_END":
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    if iterations is None or iterations == 0:
        print(
            "Benchmark output did not include a valid iteration count. "
            f"Last firmware line: {last_line or '<none>'}.",
            file=sys.stderr,
        )
        return 1

    if firmware_error:
        print(firmware_error, file=sys.stderr)
        return 1

    print("\n=== FloatMega328P Microbenchmark ===")
    print("Configuration")
    print(f"  Precision:  {precision}")
    print(f"  Iterations: {iterations}")
    print("\nMedian end-to-end time per operation")
    print("  Operation       Native       Seq (FPGA)     Batch (FPGA)")
    print("  --------------------------------------------------------")
    for operation in operations:
        native_key = ("NATIVE", operation)
        seq_key = ("SEQUENTIAL", operation)
        batch_key = ("BATCH", operation)

        if not all(k in measurements for k in (native_key, seq_key, batch_key)):
            print(f"Missing timing for {operation}. Last firmware line: {last_line or '<none>'}.", file=sys.stderr)
            return 1

        nat_us = measurements[native_key] / iterations
        seq_us = measurements[seq_key] / iterations
        bat_us = measurements[batch_key] / iterations

        print(f"  {operation:<14} {nat_us:>7.3f} us   {seq_us:>9.3f} us   {bat_us:>10.3f} us")

    print("\nSpeedup comparisons (Time saved / overhead)")
    print("  Operation       Seq vs Native             Batch vs Native           Batch vs Seq")
    print("  ------------------------------------------------------------------------------------------")
    for operation in operations:
        nat = measurements[("NATIVE", operation)]
        seq = measurements[("SEQUENTIAL", operation)]
        bat = measurements[("BATCH", operation)]

        seq_nat = f"{ratio(nat, seq)} ({pct(nat, seq)})"
        bat_nat = f"{ratio(nat, bat)} ({pct(nat, bat)})"
        bat_seq = f"{ratio(seq, bat)} ({pct(seq, bat)})"

        print(f"  {operation:<14} {seq_nat:<24} {bat_nat:<24} {bat_seq}")

    if not all(k in results for k in ("NATIVE", "SEQUENTIAL", "BATCH")):
        print("Missing native or offloaded results.", file=sys.stderr)
        return 1

    # Evaluate Accuracy against Python Reference (a = 6.0, b = 3.0)
    py_refs = get_python_references(6.0, 3.0)

    print("\nResult Hex Values vs IEEE-754 Python Reference")
    print("  Op     Python Ref (IEEE)     Native AVR           Seq (FPGA)           Batch (FPGA)")
    print("  ----------------------------------------------------------------------------------------")
    for index, operation in enumerate(operations):
        ref_hex = py_refs[operation]
        nat_hex = results["NATIVE"][index]
        seq_hex = results["SEQUENTIAL"][index]
        bat_hex = results["BATCH"][index]
        print(
            f"  {operation:<6} 0x{ref_hex:016X}   0x{nat_hex:016X}   0x{seq_hex:016X}   0x{bat_hex:016X}"
        )

    print("\nAccuracy & ULP Distance vs IEEE-754 Python Reference")
    print("  Op     Native ULP    Seq ULP    Batch ULP | FPGA Exact? | Native = IEEE?")
    print("  ------------------------------------------+-------------+----------------")
    fpga_all_exact = True
    native_all_ieee = True

    for index, operation in enumerate(operations):
        ref = py_refs[operation]
        nat = results["NATIVE"][index]
        seq = results["SEQUENTIAL"][index]
        bat = results["BATCH"][index]

        nat_ulp = ulp_distance(nat, ref)
        seq_ulp = ulp_distance(seq, ref)
        bat_ulp = ulp_distance(bat, ref)

        fpga_exact = (seq_ulp == 0) and (bat_ulp == 0)
        nat_ieee = (nat_ulp == 0)

        if not fpga_exact:
            fpga_all_exact = False
        if not nat_ieee:
            native_all_ieee = False

        print(
            f"  {operation:<6} {nat_ulp:>10d} {seq_ulp:>10d} {bat_ulp:>12d} | "
            f"{'PASS' if fpga_exact else 'FAIL':>11s} | {'yes' if nat_ieee else 'NO':>14s}"
        )

    print("\nVERDICT SUMMARY:")
    if fpga_all_exact:
        print("  [✓] FPGA (Sequential & Batched): 100% EXACT match with Python IEEE-754 standard.")
    else:
        print("  [X] FPGA: Differs from Python IEEE-754 reference.")

    if native_all_ieee:
        print("  [✓] Native AVR: 100% EXACT match with Python IEEE-754 standard.")
    else:
        print("  [!] Native AVR: Differs from IEEE-754 standard due to soft-float truncation drift.")

    phase_measurements_available = all(
        (operation, phase) in measurements
        for operation in operations
        for phase in phases
    )
    if phase_measurements_available:
        print("\nSequential offload phase breakdown per operation")
        print("  Operation       Ready     SPI send   FPGA wait   SPI receive")
        print("  ------------------------------------------------------------")
        for operation in operations:
            print(
                f"  {operation:<14} "
                f"{measurements[(operation, 'READY')]:>5} us   "
                f"{measurements[(operation, 'SEND')]:>7} us   "
                f"{measurements[(operation, 'WAIT')]:>8} us   "
                f"{measurements[(operation, 'RECEIVE')]:>10} us"
            )

    return 0 if fpga_all_exact else 1


if __name__ == "__main__":
    sys.exit(main())