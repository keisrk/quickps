#!/usr/bin/env python3
"""Run clang-format on all project C/C++ sources and headers."""

import argparse
from pathlib import Path
import subprocess
import sys

SOURCE_DIRS = (
    "libquickps",
    "paperjs",
    "quickps",
    "quickps-core",
    "tests",
)
EXTENSIONS = frozenset({".c", ".h", ".cc", ".cpp", ".hpp"})


def collect_files(root: Path) -> list[str]:
  files: list[str] = []
  for rel in SOURCE_DIRS:
    base = root / rel
    if not base.exists():
      continue
    for path in sorted(base.rglob("*")):
      if path.is_file() and path.suffix in EXTENSIONS:
        files.append(str(path))
  return files


def main() -> int:
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("--clang-format", default="clang-format-20")
  parser.add_argument("--root", type=Path, default=Path.cwd())
  parser.add_argument(
      "--check",
      action="store_true",
      help="Check formatting without modifying files.",
  )
  args = parser.parse_args()

  files = collect_files(args.root.resolve())
  if not files:
    return 0

  cmd = [args.clang_format, "--style=file"]
  if args.check:
    cmd += ["--dry-run", "--Werror"]
  else:
    cmd.append("-i")
  cmd += files

  result = subprocess.run(cmd, check=False)
  return result.returncode


if __name__ == "__main__":
  sys.exit(main())
