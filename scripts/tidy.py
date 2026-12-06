#!/usr/bin/env python3
"""Run clang-tidy in parallel on all project translation units."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
import os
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


def collect_tus(root: Path, build_dir: Path) -> list[str]:
  compdb_path = build_dir / "compile_commands.json"
  if not compdb_path.exists():
    sys.stderr.write(f"Missing {compdb_path}; run meson setup/compile first.\n")
    sys.exit(1)

  entries = json.loads(compdb_path.read_text())
  seen: set[str] = set()
  tus: list[str] = []
  for entry in entries:
    file_path = Path(entry["file"])
    if not file_path.is_absolute():
      file_path = (Path(entry["directory"]) / file_path).resolve()
    else:
      file_path = file_path.resolve()
    try:
      rel = file_path.relative_to(root)
    except ValueError:
      continue
    if rel.parts and rel.parts[0] in SOURCE_DIRS:
      s = str(file_path)
      if s not in seen:
        seen.add(s)
        tus.append(s)
  return sorted(tus)


def run_one(clang_tidy: str, build_dir: Path, tu: str) -> tuple[str, int, str]:
  cmd = [clang_tidy, "-p", str(build_dir), "--quiet", tu]
  proc = subprocess.run(
      cmd,
      stdout=subprocess.PIPE,
      stderr=subprocess.STDOUT,
      text=True,
      check=False,
  )
  return tu, proc.returncode, proc.stdout


def main() -> int:
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("--clang-tidy", default="clang-tidy-20")
  parser.add_argument("--root", type=Path, default=Path.cwd())
  parser.add_argument("--build-dir", type=Path, required=True)
  parser.add_argument(
      "-j",
      "--jobs",
      type=int,
      default=max(1, os.cpu_count() or 1),
  )
  args = parser.parse_args()

  root = args.root.resolve()
  build_dir = args.build_dir.resolve()
  tus = collect_tus(root, build_dir)
  if not tus:
    return 0

  rc = 0
  with ThreadPoolExecutor(max_workers=args.jobs) as pool:
    futs = [pool.submit(run_one, args.clang_tidy, build_dir, tu) for tu in tus]
    for fut in as_completed(futs):
      _, code, out = fut.result()
      if out.strip():
        sys.stdout.write(out)
        if not out.endswith("\n"):
          sys.stdout.write("\n")
      if code != 0:
        rc = code
  return rc


if __name__ == "__main__":
  sys.exit(main())
