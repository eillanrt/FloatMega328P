#!/usr/bin/env python
import sys

def main():
    if len(sys.argv) != 2:
        print("Usage: python benchmark.py <test_vectors.json>")
        sys.exit(1)

    test_vectors_file = sys.argv[1]

    try:
        with open(test_vectors_file, "r") as f:
            test_vectors = f.read()
            print(f"Successfully read test vectors from {test_vectors_file}")
    except Exception as e:
        print(f"Error reading test vectors file: {e}")
        sys.exit(1)

if __name__ == "__main__":
    main()