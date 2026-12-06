<p align="center">
  <img src="https://imgur.com/MjyBMrT.png" height="100" alt="quickps">
</p>

---

The swiss army knife of vector graphics scripting that fits in your pocket.

quickps combines the power of [Paper.js](http://paperjs.org/) and small footprint of [QuickJS](https://bellard.org/quickjs/).

It is an image processing program that takes PaperScript as input, processes it using the Paper.js library in conjunction
with QuickJS runtime and generates a canvas image as output.

## What is PaperScript?

[PaperScript](http://paperjs.org/tutorials/getting-started/working-with-paper-js/) is the plain old JavaScript with some
built-in niceties;

<dl>
<dt>Batteries included</dt>
<dd>

`Path`, `Shape`, `Text`, etc. are basic building blocks in Paper.js and are always available in the scope of your script.
Just instantiate one them and Paper.js draws it on the canvas right away.

</dd>

<dt>Operator overloading</dt>
<dd>

`Point` and `Size` play a central role in Paper.js when exploring the 2D canvas space. They accept the basic arithmetic
operators (`+`, `-`, `*`, `/` and `%`). This makes it easy and intuitive to script your graphical ideas. A vector is a first
class citizen in PaperScript.

</dd>

<dt>Tweening</dt>
<dd>

In PaperScript, you can use `Tween` to animate any property of a Paper.js object, such as its position, size, color, or
opacity. Simply specify the starting and ending states of the object, as well as the duration of the transition. The `Tween`
will then automatically update the property over the course of the specified duration.

</dd>
</dl>

## Installation

Download the precompiled static binary from [GitHub Releases](https://github.com/keisrk/quickps/releases):

```bash
# Extract and install binary to ~/.local/bin
tar -xzf quickps-full-*-linux-x86_64.tar.gz
mkdir -p ~/.local/bin
mv quickps-full-*-linux-x86_64/qpsc ~/.local/bin/
```

Or build from source (see [Development](#development)).

## Usage

Compile a PaperScript file into a raster (PNG) or vector (SVG) image:

```bash
# Render to PNG (default size: 640x480)
qpsc -i script.js -o output.png

# Export to SVG
qpsc -i script.js -o output.svg

# Specify canvas dimensions
qpsc -i script.js -o output.png -s 1280x720

# Pre-load an image for document.getElementById('logo')
qpsc -i script.js -o output.png -I logo=logo.png

# Pipe from stdin
cat script.js | qpsc -o output.png
```

## Development

The core (`libquickps`, `qpsc`, `qps.so`) is written in a **C-with-classes** subset of C++ (C standard library, minimal RAII wrappers, no STL/exceptions/RTTI) kept deliberately within what CBMC (`goto-cc -std=c++11`) can model-check, plus C23 `#embed` for embedding Paper.js bytecode. Meson compiles the project with `-std=c++20` for Blend2D/AsmJit and GTest compatibility.

- Requires Meson, ninja, a C++20 compiler with `#embed` support (`clang` 20+ or `gcc` 15+), and `curl` to compile the project.

```bash
git clone git@github.com:keisrk/quickps.git
cd quickps
CC=clang-20 CXX=clang++-20 meson setup build
meson compile -C build
meson test -C build
```

For an optimized (`-O3`), statically linked `qpsc` release binary:

```bash
CC=clang-20 CXX=clang++-20 meson setup build --buildtype=release
meson compile -C build
```

### Model Checking (CBMC)

If [CBMC](https://www.cprover.org/cbmc/) (`cbmc` and `goto-cc`) is installed, `meson test -C build` runs the bounded model checking harnesses in `tests/cbmc/` (see `tests/cbmc/meson.build` for unwind/input bounds and enabled checks):

```bash
meson test -C build --suite cbmc
```

### Sanitizers (ASAN / UBSAN / LSAN)

Build with `AddressSanitizer` and `UndefinedBehaviorSanitizer` enabled, and run tests with `LeakSanitizer` via the `leakcheck` test setup (upstream QuickJS UBSAN suppressions in `tests/ubsan.supp` are applied automatically):

```bash
meson configure build --buildtype=debugoptimized -Db_sanitize=address,undefined
meson test -C build --no-suite cbmc --setup=leakcheck
```

### Formatting & Linting

If `clang-format` / `clang-tidy` (20+) are installed, Meson provides targets to format and lint the codebase:

```bash
ninja -C build format
ninja -C build format-check
ninja -C build tidy
```

### Integration Tests

Optionally, activate a Python virtual environment and run more tests in `examples`
directory.

```bash
pip install -e ./examples
meson setup --reconfigure build
meson test -C build
```

It creates a test report (`./build/examples.html`).
