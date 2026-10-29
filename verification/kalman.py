#!/usr/bin/env python
"""Read and validate the Kalman filter-bank benchmark."""

import argparse
import struct
import sys
import time

SOLUTION_KEYS = ("NATIVE_STATE", "SEQUENTIAL_STATE", "HYBRID_STATE", "OFFLOAD_STATE")
NUMBER_KEYS = (
    "OPS", "HYBRID_CALLS", "OFFLOAD_CALLS",
    "NATIVE_US", "SEQUENTIAL_US", "HYBRID_US", "OFFLOAD_US",
)
FIELDS = 5  # x, v, p00, p01, p11 per filter
ULP_LIMIT = 2048

# Keep identical to the constants and tables in kalman.cpp.
DT, TWO_DT, DT2, Q, R = 0.1, 0.2, 0.01, 0.0001, 0.01
Z_TABLE_SIZE = 32
Z_TABLE = [0.75 + ((k * 73) % 128) * 0.0078125 for k in range(Z_TABLE_SIZE)]


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def ulp_distance(left, right):
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def reference(filters, iterations):
    """Kalman filter bank in IEEE double, same operation order as the firmware.

    Returns the flat tuple of final state bits and whether any intermediate value
    was subnormal (the FPGA may flush those, which would break exactness).
    """
    bits = []
    subnormal = False
    for f in range(filters):
        x, v, p00, p01, p11 = f * 0.5, 1.0 + f * 0.25, 1.0, 0.0, 1.0
        for it in range(iterations):
            z = Z_TABLE[(it + 5 * f) % Z_TABLE_SIZE]
            xp = x + DT * v
            pp00 = p00 + TWO_DT * p01 + DT2 * p11 + Q
            pp01 = p01 + DT * p11
            pp11 = p11 + Q
            den = pp00 + R
            k0 = pp00 / den
            k1 = pp01 / den
            err = z - xp
            omk0 = 1.0 - k0
            x, v = xp + k0 * err, v + k1 * err
            p00, p01, p11 = omk0 * pp00, omk0 * pp01, pp11 - k1 * pp01
            for value in (xp, pp00, pp01, pp11, den, k0, k1, err, x, v, p00, p01, p11):
                if value != 0.0 and abs(value) < sys.float_info.min:
                    subnormal = True
        bits.extend(double_to_bits(value) for value in (x, v, p00, p01, p11))
    return tuple(bits), subnormal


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
    parser = argparse.ArgumentParser(description=__doc__)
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
    last_line = ""
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                last_line = line
                if line == "BENCHMARK_STATUS_ERROR":
                    status_error = True
                elif line == "KALMAN_BENCHMARK_END":
                    finished = True
                    break
                elif line.startswith(("BATCH_LIMIT: ", "ITERATIONS: ", "REPEATS: ",  "MIN_FREE_SRAM: ")):
                    key, value = line.split(": ", 1)
                    header[key] = int(value)
                elif line.startswith("CASE_START: "):
                    current = {"filters": int(line.split(": ", 1)[1])}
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
                    for key in NUMBER_KEYS:
                        if line.startswith(key + ": "):
                            current[key] = int(line.split(": ", 1)[1])
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    complete = all(
        all(key in case for key in SOLUTION_KEYS + NUMBER_KEYS)
        and all(len(case[key]) == FIELDS * case["filters"] for key in SOLUTION_KEYS)
        for case in cases
    )
    if not finished or not cases or not complete or "ITERATIONS" not in header:
        print("Incomplete Kalman benchmark output.", file=sys.stderr)
        print(f"Last received line: {last_line or '(none)'}", file=sys.stderr)
        return 1
    if status_error:
        print("FPGA reported an arithmetic or batch status error.", file=sys.stderr)
        return 1

    iterations = header["ITERATIONS"]
    print("\n=== FloatMega328P Kalman Filter-Bank Benchmark ===")
    print(f"2-state constant-velocity filters, {iterations} iterations each, "
          f"23 operations per step; batch limit {header.get('BATCH_LIMIT', '?')} ops, "
          f"{header.get('REPEATS', '?')} timed repeats, median reported")
    print(f"Minimum free SRAM during run: {header.get('MIN_FREE_SRAM', '?')} bytes")
    print("FPGA paths: seq = one call per op; hybrid = 4+3 multiplies batched per filter "
          "(the old kalman.cpp);")
    print("            batch = 8 dependency stages per step, each batched across all filters")

    print("\nTiming (median per run)")
    print("Filters |   Ops | FPGA calls seq/hyb/batch | Native (us) | Seq (us) | Hybrid (us) | "
          "Batch (us) | seq/nat | hyb/nat | batch/nat | batch/seq")
    print("--------+-------+--------------------------+-------------+----------+-------------+"
          "------------+---------+---------+-----------+----------")
    for case in cases:
        calls = f"{case['OPS']}/{case['HYBRID_CALLS']}/{case['OFFLOAD_CALLS']}"
        print(
            f"{case['filters']:7d} | {case['OPS']:5d} | {calls:>24s} | "
            f"{case['NATIVE_US']:11d} | {case['SEQUENTIAL_US']:8d} | "
            f"{case['HYBRID_US']:11d} | {case['OFFLOAD_US']:10d} | "
            f"{ratio(case['NATIVE_US'], case['SEQUENTIAL_US'])} | "
            f"{ratio(case['NATIVE_US'], case['HYBRID_US'])} | "
            f"{ratio(case['NATIVE_US'], case['OFFLOAD_US'])}   | "
            f"{ratio(case['SEQUENTIAL_US'], case['OFFLOAD_US'])}"
        )
    print("Ratios above 1.00x mean the second-named path is faster.")

    print("\nAccuracy: worst ULP distance over all final state values")
    print("Filters | vs Python reference (same ops)       | FPGA exact | Native=IEEE")
    print("        |  native    seq  hybrid  batch        |            |")
    print("--------+--------------------------------------+------------+------------")
    failures = 0
    native_differs = 0
    subnormal_seen = False
    for case in cases:
        expected, subnormal = reference(case["filters"], iterations)
        subnormal_seen |= subnormal
        paths = [case[key] for key in SOLUTION_KEYS]  # native, seq, hybrid, batch
        vs_ref = [max(ulp_distance(a, b) for a, b in zip(path, expected)) for path in paths]
        fpga_exact = not any(vs_ref[1:])
        native_ieee = vs_ref[0] == 0
        failures += (not fpga_exact) or max(vs_ref[1:]) > ULP_LIMIT
        native_differs += not native_ieee
        print(
            f"{case['filters']:7d} | {vs_ref[0]:7d} {vs_ref[1]:6d} {vs_ref[2]:7d} {vs_ref[3]:6d}        | "
            f"{'PASS' if fpga_exact else 'FAIL':>10s} | {'yes' if native_ieee else 'NO':>10s}"
        )
    print("FPGA exact = sequential, hybrid and batched FPGA all equal the Python (IEEE double)")
    print("reference bit for bit. This decides PASS/FAIL.")
    print("Native=IEEE is informational: the AVR software floating point may round")
    print("differently from IEEE, which is a property of the baseline, not the FPGA.")
    if subnormal_seen:
        print("WARNING: the reference produced subnormal values; an FPGA that flushes")
        print("subnormals to zero would legitimately differ from it.")

    biggest = cases[-1]
    print(f"\nLargest case ({biggest['filters']} filters, {biggest['OPS']} operations)")
    print(f"  Native AVR:                  {biggest['NATIVE_US']} us")
    print(f"  FPGA, one op per call:       {biggest['SEQUENTIAL_US']} us "
          f"({biggest['OPS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['SEQUENTIAL_US'])} ({pct(biggest['NATIVE_US'], biggest['SEQUENTIAL_US'])})")
    print(f"  FPGA, hybrid batching:       {biggest['HYBRID_US']} us "
          f"({biggest['HYBRID_CALLS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['HYBRID_US'])} ({pct(biggest['NATIVE_US'], biggest['HYBRID_US'])})")
    print(f"  FPGA, full batching:         {biggest['OFFLOAD_US']} us "
          f"({biggest['OFFLOAD_CALLS']} calls) -> {ratio(biggest['NATIVE_US'], biggest['OFFLOAD_US'])} ({pct(biggest['NATIVE_US'], biggest['OFFLOAD_US'])})")
    print(f"  Full Batching vs Seq FPGA:   {ratio(biggest['SEQUENTIAL_US'], biggest['OFFLOAD_US'])} ({pct(biggest['SEQUENTIAL_US'], biggest['OFFLOAD_US'])})")

    if failures:
        print("\nFAIL: the FPGA differs from the Python reference at one or more sizes.")
        return 1
    print("\nPASS: sequential, hybrid and fully batched FPGA match the IEEE reference at every size.")
    if native_differs:
        print(f"NOTE: native AVR differs from IEEE rounding at {native_differs} of "
              f"{len(cases)} sizes (see the Accuracy table).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())