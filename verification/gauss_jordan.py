#!/usr/bin/env python
import argparse
import struct
import sys
import time


STEPS = ("A01", "B0", "A11", "B1", "Y", "X")
STEP_LABELS = {
    "A01": "a01 = A01 / A00",
    "B0": "b0  = B0 / A00",
    "A11": "a11 = A11 - A10*a01",
    "B1": "b1  = B1 - A10*b0",
    "Y": "y   = b1 / a11",
    "X": "x   = b0 - a01*y",
}
# System: 3x + y = 7, x + 2y = 4  ->  x = 2, y = 1
A00, A01, B0, A10, A11, B1 = 3.0, 1.0, 7.0, 1.0, 2.0, 4.0
ULP_LIMIT = 2048


def bits_to_double(bits):
    return struct.unpack(">d", bits.to_bytes(8, "big"))[0]


def double_to_bits(value):
    return int.from_bytes(struct.pack(">d", value), "big")


def ulp_distance(left, right):
    def ordered(bits):
        return (~bits + 1) & ((1 << 64) - 1) if bits >> 63 else bits | (1 << 63)

    return abs(ordered(left) - ordered(right))


def reference_steps():
    """Same operation order as the firmware, in IEEE double."""
    a01 = A01 / A00
    b0 = B0 / A00
    a11 = A11 - A10 * a01
    b1 = B1 - A10 * b0
    y = b1 / a11
    x = b0 - a01 * y
    return {"A01": a01, "B0": b0, "A11": a11, "B1": b1, "Y": y, "X": x}


def main():
    parser = argparse.ArgumentParser(
        description="Read the Gauss-Jordan elimination demo output."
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
    status = None
    deadline = time.monotonic() + args.timeout
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    continue
                if line.startswith("NATIVE_US: "):
                    timings["native"] = int(line.split(": ", 1)[1])
                elif line.startswith("OFFLOAD_US: "):
                    timings["offload"] = int(line.split(": ", 1)[1])
                elif line.startswith("STATUS: "):
                    status = int(line.split(": ", 1)[1])
                elif line.startswith("NATIVE_") and ": 0x" in line:
                    name, value = line[len("NATIVE_"):].split(": 0x")
                    native[name] = int(value, 16)
                elif line.startswith("OFFLOAD_") and ": 0x" in line:
                    name, value = line[len("OFFLOAD_"):].split(": 0x")
                    offload[name] = int(value, 16)
                elif line == "GAUSS_JORDAN_END":
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    if set(native) != set(STEPS) or set(offload) != set(STEPS):
        print("Incomplete Gauss-Jordan output.", file=sys.stderr)
        return 1
    if set(timings) != {"native", "offload"}:
        print("Missing Gauss-Jordan timing output.", file=sys.stderr)
        return 1

    reference = {name: double_to_bits(value) for name, value in reference_steps().items()}

    print("\n=== FloatMega328P Gauss-Jordan Elimination Demo ===")
    print("Solving 3x + y = 7, x + 2y = 4  (exact answer: x = 2, y = 1)")
    print("\nStep                 | Native AVR       | FloatMega328P FPGA | FPGA ULP error")
    print("---------------------+------------------+--------------------+---------------")
    for name in STEPS:
        error = ulp_distance(offload[name], reference[name])
        print(
            f"{STEP_LABELS[name]:20s} | {bits_to_double(native[name]):16.12f} | "
            f"{bits_to_double(offload[name]):18.12f} | {error:13d}"
        )
    print("(ULP error per step is measured against the same operations in IEEE double.)")

    exact = {"X": double_to_bits(2.0), "Y": double_to_bits(1.0)}
    native_x_error = ulp_distance(native["X"], exact["X"])
    native_y_error = ulp_distance(native["Y"], exact["Y"])
    fpga_x_error = ulp_distance(offload["X"], exact["X"])
    fpga_y_error = ulp_distance(offload["Y"], exact["Y"])

    print("\nFinal answer (error vs exact x = 2, y = 1)")
    print(f"  Native AVR: x = {bits_to_double(native['X']):.15f} ({native_x_error} ULP), "
          f"y = {bits_to_double(native['Y']):.15f} ({native_y_error} ULP)")
    print(f"  FPGA:       x = {bits_to_double(offload['X']):.15f} ({fpga_x_error} ULP), "
          f"y = {bits_to_double(offload['Y']):.15f} ({fpga_y_error} ULP)")

    print("\nTiming")
    print(f"  Native AVR:    {timings['native']} us")
    print(f"  FloatMega328P: {timings['offload']} us")
    if timings["offload"] < timings["native"]:
        print(f"  FPGA speedup:  {timings['native'] / timings['offload']:.2f}x")
    elif timings["native"] > 0:
        print(f"  FPGA overhead: {timings['offload'] / timings['native']:.2f}x")
    else:
        print("  Native time too small to compare.")

    if status:
        print(f"\nFAIL: FPGA reported status {status}.")
        return 1
    if max(native_x_error, native_y_error, fpga_x_error, fpga_y_error) > ULP_LIMIT:
        print(f"\nFAIL: numerical error exceeded {ULP_LIMIT} ULP.")
        return 1
    print("\nPASS: both paths solved the system within tolerance.")
    return 0


if __name__ == "__main__":
    sys.exit(main())