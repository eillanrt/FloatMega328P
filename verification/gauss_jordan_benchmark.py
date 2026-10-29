#!/usr/bin/env python
import argparse
import struct
import sys
import time


SOLUTION_KEYS = ("NATIVE_X", "SEQUENTIAL_X", "HYBRID_X", "OFFLOAD_X")
TIMING_KEYS = ("OPS", "HYBRID_CALLS", "OFFLOAD_CALLS", "NATIVE_US", "SEQUENTIAL_US", "HYBRID_US", "OFFLOAD_US")
ULP_LIMIT = 2048


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def ulp_distance(left, right):
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def matrix_value(n, i, j):
    """Keep identical to matrix_value() in the firmware."""
    if j == n:
        return sum(matrix_value(n, i, c) * (c + 1) for c in range(n))
    if i == j:
        return 3 * n + 2 + (i % 3)
    return ((i * 5 + j * 3) % 7) - 3


def reference_solution(n):
    """Gauss-Jordan in IEEE double, same operation order as the firmware."""
    m = [[float(matrix_value(n, i, j)) for j in range(n + 1)] for i in range(n)]
    for k in range(n):
        pivot = m[k][k]
        for j in range(k + 1, n + 1):
            m[k][j] = m[k][j] / pivot
        for i in range(n):
            if i == k:
                continue
            factor = m[i][k]
            for j in range(k + 1, n + 1):
                m[i][j] = m[i][j] - factor * m[k][j]
    return [double_to_bits(m[i][n]) for i in range(n)]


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
    parser = argparse.ArgumentParser(description="Read the Gauss-Jordan scaling benchmark.")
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
                elif line == "GAUSS_JORDAN_BENCHMARK_END":
                    finished = True
                    break
                elif line.startswith("BATCH_LIMIT: "):
                    header["batch_limit"] = int(line.split(": ", 1)[1])
                elif line.startswith("REPEATS: "):
                    header["repeats"] = int(line.split(": ", 1)[1])
                elif line.startswith("CASE_START: "):
                    current = {"n": int(line.split(": ", 1)[1])}
                elif line.startswith("CASE_END: "):
                    if current is not None:
                        cases.append(current)
                    current = None
                elif current is not None:
                    for key in SOLUTION_KEYS:
                        if line.startswith(key + ":"):
                            try:
                                current[key] = tuple(
                                    int(item.strip(), 16) for item in line.split(":", 1)[1].split(",") if item.strip()
                                )
                            except ValueError:
                                pass
                    for key in TIMING_KEYS:
                        if line.startswith(key + ": "):
                            current[key] = int(line.split(": ", 1)[1])
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    complete = all(
        all(key in case for key in SOLUTION_KEYS + TIMING_KEYS) for case in cases
    )
    if not finished or not cases or not complete:
        print("Incomplete Gauss-Jordan benchmark output.", file=sys.stderr)
        return 1
    if status_error:
        print("FPGA reported an arithmetic or batch status error.", file=sys.stderr)
        return 1

    print("\n=== FloatMega328P Gauss-Jordan Scaling Benchmark ===")
    print(f"Dense NxN systems, exact solution x_i = i + 1; "
          f"batch limit {header.get('batch_limit', '?')} ops, "
          f"{header.get('repeats', '?')} timed repeats, median reported per size")

    print("\nTiming (median per solve)")
    print("  N |  Ops | FPGA calls seq/hyb/batch | Native (us) | Seq (us) | Hybrid (us) | "
          "Batch (us) | seq/nat | hyb/nat | batch/nat | batch/seq")
    print("----+------+--------------------------+-------------+----------+-------------+"
          "------------+---------+---------+-----------+----------")
    for case in cases:
        calls = f"{case['OPS']}/{case['HYBRID_CALLS']}/{case['OFFLOAD_CALLS']}"
        print(
            f"{case['n']:3d} | {case['OPS']:4d} | {calls:>24s} | "
            f"{case['NATIVE_US']:11d} | {case['SEQUENTIAL_US']:8d} | "
            f"{case['HYBRID_US']:11d} | {case['OFFLOAD_US']:10d} | "
            f"{ratio(case['NATIVE_US'], case['SEQUENTIAL_US'])} | "
            f"{ratio(case['NATIVE_US'], case['HYBRID_US'])} | "
            f"{ratio(case['NATIVE_US'], case['OFFLOAD_US'])}   | "
            f"{ratio(case['SEQUENTIAL_US'], case['OFFLOAD_US'])}"
        )
    print("Ratios above 1.00x mean the second-named path is faster.")

    print("\nAccuracy: worst ULP distance over the solution vector")
    print("  N | vs Python reference (same ops)       | vs exact answer (x_i = i + 1)       | FPGA exact | Native=IEEE")
    print("    |  native    seq  hybrid  batch        |  native    seq  hybrid  batch       |            |")
    print("----+--------------------------------------+-------------------------------------+------------+-----------")
    failures = 0
    native_differs = 0
    for case in cases:
        n = case["n"]
        reference = tuple(reference_solution(n))
        exact = tuple(double_to_bits(float(i + 1)) for i in range(n))
        paths = (case["NATIVE_X"], case["SEQUENTIAL_X"], case["HYBRID_X"], case["OFFLOAD_X"])
        vs_ref = [max(ulp_distance(a, b) for a, b in zip(path, reference)) for path in paths]
        vs_exact = [max(ulp_distance(a, b) for a, b in zip(path, exact)) for path in paths]
        fpga_exact = vs_ref[1] == 0 and vs_ref[2] == 0 and vs_ref[3] == 0
        native_ieee = vs_ref[0] == 0
        failures += (not fpga_exact) or max(vs_exact) > ULP_LIMIT
        native_differs += not native_ieee
        print(
            f"{n:3d} | {vs_ref[0]:7d} {vs_ref[1]:6d} {vs_ref[2]:7d} {vs_ref[3]:6d}        | "
            f"{vs_exact[0]:7d} {vs_exact[1]:6d} {vs_exact[2]:7d} {vs_exact[3]:6d}       | "
            f"{'PASS' if fpga_exact else 'FAIL':>10s} | "
            f"{'yes' if native_ieee else 'NO':>9s}"
        )
    print("FPGA exact = sequential, hybrid and batched FPGA all equal the Python (IEEE double)")
    print("reference bit for bit. This decides PASS/FAIL.")
    print("Native=IEEE is informational: the AVR software floating point may round")
    print("differently from IEEE, which is a property of the baseline, not the FPGA.")

    biggest = cases[-1]
    print(f"\nLargest system (N = {biggest['n']}): {biggest['OPS']} operations per solve")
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
    print("\nPASS: sequential, hybrid and batched FPGA match the IEEE reference at every size.")
    if native_differs:
        print(f"NOTE: native AVR differs from IEEE rounding at {native_differs} of "
              f"{len(cases)} sizes (see the Accuracy table).")
    return 0


if __name__ == "__main__":
    sys.exit(main())