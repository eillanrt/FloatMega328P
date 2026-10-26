#!/usr/bin/env python
import argparse
import re
import sys
import time


def main():
    parser = argparse.ArgumentParser(description="Read the ATmega328P stress-test output.")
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
    mismatches = {}
    operations = ("ADD", "SUB", "MUL", "DIV")
    phases = ("READY", "SEND", "WAIT", "RECEIVE")
    iterations = None
    precision = "unknown"
    deadline = time.monotonic() + args.timeout
    progress_interval = 5.0
    last_progress = time.monotonic()
    received_lines = 0
    benchmark_complete = False
    try:
        with serial.Serial(args.port, args.baud, timeout=0.5) as connection:
            print(
                f"[progress] Connected to {args.port} at {args.baud} baud.",
                flush=True,
            )
            print(
                f"[progress] Waiting for benchmark output (timeout: {args.timeout:g}s)...",
                flush=True,
            )
            while time.monotonic() < deadline:
                line = connection.readline().decode("ascii", errors="replace").strip()
                if not line:
                    now = time.monotonic()
                    if now - last_progress >= progress_interval:
                        elapsed = args.timeout - max(0.0, deadline - now)
                        print(
                            f"[progress] Still waiting for the device... "
                            f"{elapsed:.0f}s elapsed.",
                            flush=True,
                        )
                        last_progress = now
                    continue
                received_lines += 1
                print(f"[device] {line}", flush=True)
                match = re.match(
                    r"^(NATIVE|OFFLOAD)_(ADD|SUB|MUL|DIV)_US:\s*(\d+)\s+us$", line
                )
                if match:
                    measurements[(match.group(1), match.group(2))] = int(match.group(3))
                mismatch_match = re.match(r"^MISMATCH_(ADD|SUB|MUL|DIV):\s*(\d+)$", line)
                if mismatch_match:
                    mismatches[mismatch_match.group(1)] = int(mismatch_match.group(2))
                phase_match = re.match(
                    r"^(ADD|SUB|MUL|DIV)_(READY|SEND|WAIT|RECEIVE)_US:\s*(\d+)\s+us$",
                    line,
                )
                if phase_match:
                    measurements[(phase_match.group(1), phase_match.group(2))] = int(
                        phase_match.group(3)
                    )
                iteration_match = re.match(r"^ITERATIONS:\s*(\d+)$", line)
                if iteration_match:
                    iterations = int(iteration_match.group(1))
                precision_match = re.match(r"^PRECISION:\s*(.+)$", line)
                if precision_match:
                    precision = precision_match.group(1)
                result_match = re.match(
                    r"^(NATIVE|OFFLOAD)_RESULTS:\s*"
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
                    benchmark_complete = True
                    break
    except serial.SerialException as error:
        print(f"Serial error: {error}", file=sys.stderr)
        return 1

    if not benchmark_complete:
        elapsed = args.timeout
        print(
            f"[progress] Timed out after {elapsed:g}s without receiving BENCHMARK_END "
            f"({received_lines} device lines received).",
            file=sys.stderr,
            flush=True,
        )
    else:
        print(
            f"[progress] Benchmark complete ({received_lines} device lines received).",
            flush=True,
        )

    if iterations is None or iterations == 0:
        print("Benchmark output did not include a valid iteration count.", file=sys.stderr)
        return 1

    print("\n=== FloatMega328P Stress Test Benchmark ===")
    print("Configuration")
    print(f"  Precision:  {precision}")
    print(f"  Iterations: {iterations}")
    print("\nEnd-to-end average per operation")
    print("  Operation       Native       Offloaded       Result")
    print("  ------------------------------------------------------")
    timing_rows = []
    for operation in operations:
        native_key = ("NATIVE", operation)
        offload_key = ("OFFLOAD", operation)
        if native_key not in measurements or offload_key not in measurements:
            print(f"Missing timing for {operation}.", file=sys.stderr)
            return 1

        native_us = measurements[native_key]
        offload_us = measurements[offload_key]
        native_per_operation = native_us / iterations
        offload_per_operation = offload_us / iterations
        if native_us:
            if offload_us < native_us:
                percent_faster = (native_us - offload_us) * 100 / native_us
                comparison = (
                    f"{native_us / offload_us:.1f}x faster "
                    f"({percent_faster:.0f}% faster)"
                )
            elif offload_us > native_us:
                percent_slower = (offload_us - native_us) * 100 / native_us
                comparison = (
                    f"{offload_us / native_us:.1f}x slower "
                    f"({percent_slower:.0f}% slower)"
                )
            else:
                comparison = "same speed"
        else:
            comparison = "below 4 us resolution"
        timing_rows.append(
            (operation, native_per_operation, offload_per_operation, comparison)
        )
    for operation, native_per_operation, offload_per_operation, comparison in timing_rows:
        print(
            f"  {operation:<14} {native_per_operation:>8.3f} us "
            f"{offload_per_operation:>11.3f} us   {comparison}"
        )

    if "NATIVE" not in results or "OFFLOAD" not in results:
        print("Missing native or offloaded results.", file=sys.stderr)
        return 1

    print("\nResult comparison")
    print("  Operation       Native result        Offloaded result     Match")
    print("  ---------------------------------------------------------------")
    for index, operation in enumerate(operations):
        native_result = results["NATIVE"][index]
        offloaded_result = results["OFFLOAD"][index]
        match = native_result == offloaded_result
        print(
            f"  {operation:<14} 0x{native_result:016X}   "
            f"0x{offloaded_result:016X}   {'PASS' if match else 'FAIL'}"
        )

    missing_mismatch = [operation for operation in operations if operation not in mismatches]
    if missing_mismatch:
        print(
            "Missing mismatch counters for: " + ", ".join(missing_mismatch),
            file=sys.stderr,
        )
        return 1
    print("\nStress-test result validation")
    for operation in operations:
        print(f"  {operation}: {mismatches[operation]} mismatches")
    if any(mismatches[operation] for operation in operations):
        print("Stress test detected result mismatches.", file=sys.stderr)
        return 1

    phase_measurements_available = all(
        (operation, phase) in measurements
        for operation in operations
        for phase in phases
    )
    if phase_measurements_available:
        print("\nOffload phase breakdown per operation")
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
    else:
        print("\nOffload phase breakdown: not collected in latency mode")

    if results["NATIVE"] != results["OFFLOAD"]:
        print("Native and offloaded results do not match.", file=sys.stderr)
        return 1

    return 0

if __name__ == "__main__":
    main()