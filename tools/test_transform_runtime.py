#!/usr/bin/env python3
"""Benchmark dct2_transform and fast_hada_transform on individual blocks."""

from __future__ import annotations

import argparse
import os
import pathlib
import subprocess
import tempfile
from textwrap import dedent

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build" / "cxx"
SRC_DIR = ROOT / "src"

CPP_BENCH = dedent(
    r"""
    #include <algorithm>
    #include <chrono>
    #include <cstdint>
    #include <iomanip>
    #include <iostream>
    #include <vector>

    #include "transform.h"

    using Method = Block (Transform::*)(const Block&) const;
    static volatile int64_t benchmarkSink = 0;

    static double time_one(
        Transform& transform,
        const Block& input,
        Method method,
        int iterations)
    {
      for (int i = 0; i < 20; ++i) {
        Block output = (transform.*method)(input);
      }

      const auto start = std::chrono::steady_clock::now();
      for (int i = 0; i < iterations; ++i) {
        Block output = (transform.*method)(input);
      }
      const auto stop = std::chrono::steady_clock::now();

      // Read a result outside the timed interval to keep the output observable.
      const Block output = (transform.*method)(input);
      int64_t checksum = 0;
      for (int i = 0; i < output.size().numSamples(); ++i)
        checksum += output.data()[i];
      benchmarkSink = benchmarkSink + checksum;

      const double elapsedNs =
          std::chrono::duration<double, std::nano>(stop - start).count();
      return elapsedNs / iterations;
    }

    static double median(std::vector<double> values)
    {
      std::sort(values.begin(), values.end());
      return values[values.size() / 2];
    }

    int main(int argc, char** argv)
    {
      if (argc != 3)
        return 2;

      const int iterations = std::stoi(argv[1]);
      const int samples = std::stoi(argv[2]);

      initTransROM();
      Transform transform;
      const Method methods[] = {
          &Transform::dct2_transform,
          &Transform::fast_hada_transform,
          &Transform::hada_transform
      };
      const char* names[] = {"dct2", "fast_hada", "hada"};

      std::cout << std::fixed << std::setprecision(1);
      for (int n : {4, 8, 16, 32, 64}) {
        Block input(Size(n, n));
        for (int y = 0; y < n; ++y)
          for (int x = 0; x < n; ++x)
            input[y][x] = (x * 17 + y * 31) % 256;

      constexpr int methodCount = 3;
      std::vector<double> timings[methodCount];

      for (int sample = 0; sample < samples; ++sample) {
        const int first = sample % methodCount;
        for (int offset = 0; offset < methodCount; ++offset) {
          const int method = (first + offset) % methodCount;
          timings[method].push_back(
              time_one(transform, input, methods[method], iterations));
        }
      }

      double ns[methodCount];
      for (int method = 0; method < methodCount; ++method) {
        ns[method] = median(timings[method]);
      }

      std::cout << n << "x" << n;
      for (int method = 0; method < methodCount; ++method)
        std::cout << "  " << names[method] << ": " << ns[method] << " ns/block";
      std::cout << "  dct2/fast_hada: " << ns[0] / ns[1] << "x"
                << "  dct2/hada: " << ns[0] / ns[2] << "x\n";
      }
    }
    """
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--iterations", type=int, default=500,
                        help="calls per timed sample (default: 500)")
    parser.add_argument("--samples", type=int, default=7,
                        help="samples per transform and size (default: 7)")
    args = parser.parse_args()
    if args.iterations < 1 or args.samples < 1:
        parser.error("--iterations and --samples must be positive")

    BUILD.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="transform_runtime_", dir=BUILD) as td:
        td_path = pathlib.Path(td)
        cpp_path = td_path / "transform_runtime.cpp"
        exe_path = td_path / ("transform_runtime.exe" if os.name == "nt"
                              else "transform_runtime")
        cpp_path.write_text(CPP_BENCH, encoding="utf-8")

        sources = [p for p in SRC_DIR.glob("*.cpp") if p.name != "main.cpp"]
        command = [
            "g++", "-std=c++20", "-O3", "-DNDEBUG",
            "-I", str(SRC_DIR), "-I", str(BUILD),
            str(cpp_path), *map(str, sources), "-o", str(exe_path),
        ]
        print("Compiling optimized benchmark...", flush=True)
        subprocess.run(command, cwd=ROOT, check=True)
        subprocess.run(
            [str(exe_path), str(args.iterations), str(args.samples)],
            cwd=ROOT,
            check=True,
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())