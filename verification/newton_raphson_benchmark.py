#!/usr/bin/env python
import argparse
import math
import struct
import sys
import time


SOLUTION_KEYS = ("NATIVE_X", "SEQUENTIAL_X", "HYBRID_X", "OFFLOAD_X")
NUMBER_KEYS = (
    "OPS", "HYBRID_CALLS", "OFFLOAD_CALLS",
    "NATIVE_US", "SEQUENTIAL_US", "HYBRID_US", "OFFLOAD_US",
)
ULP_LIMIT = 2048


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def ulp_distance(left, right):
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def target(index):
    """Keep identical to init_targets() in the firmware."""
    return float((index % 9) + 2)


def reference(count, iterations):
    """Newton-Raphson in IEEE double, same operation order as the firmware."""
    values = []
    for index in range(count):
        half = target(index) * 0.5
        x = 1.0
        for _ in range(iterations):
            x = (0.5 * x) + (half / x)
        values.append(double_to_bits(x))
    return tuple(values)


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
    parser = argparse.ArgumentParser(
        description="Read the Newton-Raphson scaling benchmark."
    )
    parser.add_argument("--port", default="COM9", help="Serial port (default: COM9)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=120.0)
    args = parser.parse_args()

    try:
        import serial
    except ImportError:
        print("pyserial is required: python -m pip install pyserial", file=sys.stderr)
        return 1

    cases = []
    current = None
    header = {}
    status_error = False
    finished = False
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                if line == "BENCHMARK_STATUS_ERROR":
                    status_error = True
                elif line == "NEWTON_RAPHSON_BENCHMARK_END":
                    finished = True
                    break
                elif line.startswith(("BATCH_LIMIT: ", "ITERATIONS: ", "REPEATS: ")):
                    key, value = line.split(": ", 1)
                    header[key] = int(value)
                elif line.startswith("CASE_START: "):
                    current = {"count": int(line.split(": ", 1)[1])}
                elif line.startswith("CASE_END: "):
                    if current is not None:
                        cases.append(current)
                    current = None
                elif current is not None:
                    for key in SOLUTION_KEYS:
                        if line.startswith(key + ":"):
                            current[key] = tuple(
                                int(item, 16) for item in line.split(":", 1)[1].split(",")
                            )
                    for key in NUMBER_KEYS:
                        if line.startswith(key + ": "):
                            current[key] = int(line.split(": ", 1)[1])
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    complete = all(
        all(key in case for key in SOLUTION_KEYS + NUMBER_KEYS) for case in cases
    )
    if not finished or not cases or not complete:
        print("Incomplete Newton-Raphson benchmark output.", file=sys.stderr)
        return 1
    if status_error:
        print("FPGA reported an arithmetic or batch status error.", file=sys.stderr)
        return 1

    iterations = header.get("ITERATIONS", 6)
    print("\n=== FloatMega328P Newton-Raphson Scaling Benchmark ===")
    print(f"Square roots of 2..10, {iterations} iterations each, x_next = 0.5*x + (t/2)/x; "
          f"batch limit {header.get('BATCH_LIMIT', '?')} ops, "
          f"{header.get('REPEATS', '?')} timed repeats, median reported")
    print("FPGA paths: seq = one call per op; hybrid = mul/div batched, adds single; "
          "batch = everything batched")

    print("\nTiming (median per run)")
    print("Values |  Ops | FPGA calls seq/hyb/batch | Native (us) | Seq (us) | Hybrid (us) | "
          "Batch (us) | seq/nat | hyb/nat | batch/nat | batch/seq")
    print("-------+------+--------------------------+-------------+----------+-------------+"
          "------------+---------+---------+-----------+----------")
    for case in cases:
        calls = f"{case['OPS']}/{case['HYBRID_CALLS']}/{case['OFFLOAD_CALLS']}"
        print(
            f"{case['count']:6d} | {case['OPS']:4d} | {calls:>24s} | "
            f"{case['NATIVE_US']:11d} | {case['SEQUENTIAL_US']:8d} | "
            f"{case['HYBRID_US']:11d} | {case['OFFLOAD_US']:10d} | "
            f"{ratio(case['NATIVE_US'], case['SEQUENTIAL_US'])} | "
            f"{ratio(case['NATIVE_US'], case['HYBRID_US'])} | "
            f"{ratio(case['NATIVE_US'], case['OFFLOAD_US'])}   | "
            f"{ratio(case['SEQUENTIAL_US'], case['OFFLOAD_US'])}"
        )
    print("Ratios above 1.00x mean the second-named path is faster.")

    print("\nAccuracy: worst ULP distance over all values")
    print("Values | vs Python reference (same ops)       | vs true sqrt        | FPGA exact | Native=IEEE")
    print("       |  native    seq  hybrid  batch        |  native   batch     |            |")
    print("-------+--------------------------------------+---------------------+------------+------------")
    failures = 0
    native_differs = 0
    for case in cases:
        count = case["count"]
        expected = reference(count, iterations)
        true_root = tuple(double_to_bits(math.sqrt(target(i))) for i in range(count))
        paths = [case[key] for key in SOLUTION_KEYS]  # native, seq, hybrid, batch
        vs_ref = [max(ulp_distance(a, b) for a, b in zip(path, expected)) for path in paths]
        vs_true = [max(ulp_distance(a, b) for a, b in zip(path, true_root))
                   for path in (paths[0], paths[3])]
        fpga_exact = not any(vs_ref[1:])
        native_ieee = vs_ref[0] == 0
        failures += (not fpga_exact) or max(vs_true) > ULP_LIMIT
        native_differs += not native_ieee
        print(
            f"{count:6d} | {vs_ref[0]:7d} {vs_ref[1]:6d} {vs_ref[2]:7d} {vs_ref[3]:6d}        | "
            f"{vs_true[0]:7d} {vs_true[1]:7d}     | "
            f"{'PASS' if fpga_exact else 'FAIL':>10s} | {'yes' if native_ieee else 'NO':>10s}"
        )
    print("FPGA exact = sequential, hybrid and batched FPGA all equal the Python (IEEE double)")
    print("reference bit for bit. This decides PASS/FAIL.")
    print("Native=IEEE is informational: the AVR software floating point may round")
    print("differently from IEEE, which is a property of the baseline, not the FPGA.")

    biggest = cases[-1]
    print(f"\nLargest case ({biggest['count']} values, {biggest['OPS']} operations)")
    print(f"  Native AVR:                 {biggest['NATIVE_US']} us")
    print(f"  FPGA, one op per call:      {biggest['SEQUENTIAL_US']} us "
          f"({biggest['OPS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['SEQUENTIAL_US'])} ({pct(biggest['NATIVE_US'], biggest['SEQUENTIAL_US'])})")
    print(f"  FPGA, hybrid batching:      {biggest['HYBRID_US']} us "
          f"({biggest['HYBRID_CALLS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['HYBRID_US'])} ({pct(biggest['NATIVE_US'], biggest['HYBRID_US'])})")
    print(f"  FPGA, full batching:        {biggest['OFFLOAD_US']} us "
          f"({biggest['OFFLOAD_CALLS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['OFFLOAD_US'])} ({pct(biggest['NATIVE_US'], biggest['OFFLOAD_US'])})")
    print(f"  Full Batching vs Seq FPGA:  {ratio(biggest['SEQUENTIAL_US'], biggest['OFFLOAD_US'])} ({pct(biggest['SEQUENTIAL_US'], biggest['OFFLOAD_US'])})")

    if failures:
        print("\nFAIL: the FPGA differs from the Python reference at one or more sizes "
              f"or exceeds {ULP_LIMIT} ULP.")
        return 1
    print("\nPASS: sequential, hybrid and fully batched FPGA match the IEEE reference at every size.")
    if native_differs:
        print(f"NOTE: native AVR differs from IEEE rounding at {native_differs} of "
              f"{len(cases)} sizes (see the Accuracy table).")
    return 0


if __name__ == "__main__":
    sys.exit(main())