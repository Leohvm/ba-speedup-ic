#!/usr/bin/env python3
"""Quick regression test: compare `hada_transform` vs `fast_hada_transform`.

The script builds a tiny temporary C++ test program against the project sources
(excluding `src/main.cpp`), then runs it on a handful of random square block
sizes. It exits with a non-zero status on the first mismatch.
"""

from __future__ import annotations

import os
import pathlib
import subprocess
import tempfile
from textwrap import dedent

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build" / "cxx"
SRC_DIR = ROOT / "src"

CPP_TEST = dedent(
    r'''
    #include <cstdint>
    #include <iostream>
    #include <random>

    #include "transform.h"

    static bool compare_once(Transform& tr, int n, std::mt19937& rng, int iter)
    {
      Block in(Size(n, n));
      std::uniform_int_distribution<int> dist(-1024, 1023);
      for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
          in[y][x] = dist(rng);

      Block oldB = tr.hada_transform(in);
      Block newB = tr.fast_hada_transform(in);

      if (oldB.size() != newB.size())
      {
        std::cerr << "size mismatch for " << n << "x" << n << " on iter " << iter << '\n';
        return false;
      }

      for (int y = 0; y < n; ++y)
      {
        for (int x = 0; x < n; ++x)
        {
          if (oldB[y][x] != newB[y][x])
          {
            std::cerr << "mismatch at size " << n << "x" << n
                      << ", iter " << iter
                      << ", pos (" << x << ',' << y << ")"
                      << ": old=" << oldB[y][x]
                      << " new=" << newB[y][x] << '\n';
            return false;
          }
        }
      }
      return true;
    }

    int main()
    {
      initTransROM();
      Transform tr;
      std::mt19937 rng(0xC0FFEEu);
      const int sizes[] = {4, 8, 16, 32, 64};
      for (int n : sizes)
      {
        for (int iter = 0; iter < 50; ++iter)
        {
          if (!compare_once(tr, n, rng, iter))
            return 1;
        }
      }

      std::cout << "hada_transform and fast_hada_transform match on all tested blocks.\n";
      return 0;
    }
    '''
)


def main() -> int:
    BUILD.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="hada_compare_", dir=str(BUILD)) as td:
        td_path = pathlib.Path(td)
        cpp_path = td_path / "hada_compare.cpp"
        exe_path = td_path / ("hada_compare.exe" if os.name == "nt" else "hada_compare")
        cpp_path.write_text(CPP_TEST, encoding="utf-8")

        sources = [p for p in SRC_DIR.glob("*.cpp") if p.name != "main.cpp"]
        cmd = [
            "g++",
            "-std=c++20",
            "-O2",
            "-I", str(SRC_DIR),
            "-I", str(BUILD),
            str(cpp_path),
            *map(str, sources),
            "-o", str(exe_path),
        ]
        print("Compiling test program...", flush=True)
        subprocess.run(cmd, cwd=ROOT, check=True)
        print("Running compare...", flush=True)
        subprocess.run([str(exe_path)], cwd=ROOT, check=True)

    return 0


if __name__ == "__main__":
  raise SystemExit(main())


