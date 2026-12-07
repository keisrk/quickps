# C-with-Classes Subset of C++ — Profile Definition & CBMC Constraints

Technical reference for `quickps` development. This document defines the
language subset, pointer conventions, empirical CBMC 6.11.0 parser limits, and
known verification blind spots.

---

## 1. Build & Verification Context

- **Production build:** Meson compiles with `-std=c++20` (`clang++-20` or
  `g++` 15+) for Blend2D/AsmJit, GoogleTest, and C23 `#embed`.
- **CBMC build:** `tests/cbmc/meson.build` compiles verified translation units
  with `goto-cc --native-compiler <cxx> -std=c++11 -D__CPROVER__` (using the
  configured Meson C++ compiler).

---

## 2. Language Subset Rules

Applies to production code in `libquickps/` and `quickps/`, and to CBMC
harnesses and stubs in `tests/cbmc/`. Unit and E2E tests (`*_test.cc`) are not
parsed by CBMC and may use full C++20 STL.

- **STL is prohibited wholesale** (`<memory>`, `<utility>`, `<type_traits>`,
  `<optional>`, `<vector>`, `<string>`, `<algorithm>`, etc. — including
  `std::unique_ptr`).
  - *Cause:* CBMC's `goto-cc` uses a hand-written C++ parser that fails on
    modern host `libstdc++` headers. Use C standard headers only (`<stddef.h>`,
    `<stdint.h>`, `<stdlib.h>`, `<string.h>`, `<stdio.h>`, `<assert.h>`) and
    colocated, non-template RAII newtype classes (e.g., `SvgText`,
    `Base64Bytes`, `PixelBuf`, `OwnedCanvas`, `ScopedFile`) defined alongside
    their domain APIs or call sites.
  - *No `#ifdef __CPROVER__` STL swaps:* Do not swap custom RAII types for
    `std::unique_ptr` in production builds; minor semantic differences (e.g.,
    self-reset safety vs. double-free UB in `std::unique_ptr::reset(u.get())`)
    make CBMC proofs diverge from production.
- **No generic smart-pointer headers or third-party C++ polyfills**
  (`nonstd-lite`, `ETL`, `Boost.Move`, `pw::UniquePtr`, etc.).
  - *Cause:* Third-party polyfills either pull in STL headers rejected by
    `goto-cc`, require C++17/move semantics, or trigger `goto-cc` template/EBO
    parser bugs. Colocated non-template newtypes also provide stronger nominal
    type safety and can bundle domain metadata (such as `ptr` + `len`).
- **No rvalue references or move semantics** (`T&&`, `std::move`, move
  constructors, move assignment).
  - *Cause:* Rvalue references in templates/overloads are fragile in `goto-cc`.
    Keeping the codebase lvalue-only enforces one uniform dialect and makes
    ownership transfer explicit (`swap`, `reset`, `release`).
- **No `Optional<T>` / `std::optional`.**
  - *Cause:* Without move semantics, heap-owning types cannot be returned in an
    `Optional<T>`. Use `QPS_NODISCARD qps::Status` + lvalue owning-newtype
    out-ref for fallible allocations, and `QPS_NODISCARD bool` + lvalue out-ref
    for fallible value parsers (`TryParseColor`, `TryParseCssFont`, etc.).
- **No exceptions or RTTI** (`try`, `catch`, `throw`, `dynamic_cast`, `typeid`).
- **CBMC acceptance is the law for uniform style:** If a C++ construct is rejected
  by `goto-cc`, ban it uniformly across the repository rather than splitting
  dialects between CBMC-parsed and non-CBMC files.
- **No `operator->()` or `operator*()` anywhere in the repository.**
  - *Cause:* `goto-cc` rejects `operator->()` on both field assignment (`not an
    lvalue`) and method calls (`symbol 'operator->' is unknown`). Because
    `operator->()` and `operator*()` are a paired smart-pointer idiom in C++,
    dropping `operator->()` leaves `operator*()` as an incomplete half-pattern,
    so both are banned repo-wide. Owning RAII newtypes expose `T& value()` /
    `const T& value() const` instead (pairing with `ok()` per Google C++ Style);
    access via `owner.value().Method()` or `T& ref = owner.value();`.
- **No `T* get()` on owning RAII newtypes.**
  - *Cause:* Returning a nullable raw pointer from an owning object wrapper
    breaks the non-null `T&` borrow contract. Use `value()` (after checking
    `ok()`) for owning object wrappers (`OwnedCanvas`, `OwnedContext`,
    `OwnedImage`), `data()` / `c_str()` for contiguous buffers and strings, and
    `raw()` only for C-library handle guards (`BlImage`, `BlContext`, etc.).

---

## 3. Pointer Ownership & Nullability Conventions

Every pointer in a header must state both ownership and nullability:

| Meaning | Type | Checked By |
| :--- | :--- | :--- |
| Owning resource (`malloc`, `FILE*`, `Canvas`, `Context`, `Image`, backend handles) | Colocated non-template RAII newtype (e.g., `SvgText`, `Base64Text`, `Base64Bytes`, `PixelBuf`, `LineDashBuf`, `DataUrl`, `OwnedCanvas`, `OwnedContext`, `OwnedImage`, `ScopedFile`) | Compiler (deleted copy, no move), CBMC `--memory-leak-check`, LSAN |
| Non-owning, non-null | `T&` / `const T&` | Compiler |
| Non-owning, non-null (C API pointer) | `T* QPS_NONNULL` (e.g., `FILE* QPS_NONNULL`) | `clang++-20`, `clang-tidy-20` (`clang-analyzer-nullability.*`) |
| Non-owning, nullable | `T* QPS_NULLABLE` (e.g., `JsGetCanvas`) | `clang++-20`, `clang-tidy-20`, CBMC `--pointer-check` |

- Do not return owning raw pointers from public APIs. Raw `Destroy` functions
  exist only for colocated RAII destructors and QuickJS C finalizers
  (`JS_SetOpaque(obj, ptr.release())`).
- `QPS_NULLABLE` / `QPS_NONNULL` (`libquickps/status.h`) expand to Clang's
  `_Nullable` / `_Nonnull` under `__clang__` (excluding `__CPROVER__`) and empty
  under GCC and CBMC.
- If a header uses `QPS_NULLABLE` or `QPS_NONNULL`, annotate every pointer in
  that header to satisfy `-Wnullability-completeness`.

---

## 4. Empirical CBMC 6.11.0 Parser Constraints

Observed failures in `goto-cc --native-compiler <cxx> -std=c++11`. Follow these
replacements in any file parsed by CBMC:

| Do Not Use | Use Instead | Observed `goto-cc` Failure |
| :--- | :--- | :--- |
| `using Alias = Type;` / alias templates | `typedef Type Alias;` | `found no match for symbol` |
| `explicit operator bool() const` | `bool ok() const` | `only constructors can be explicit` |
| `Deleter::Fn(p)` or local `Deleter d;` inside a template destructor | Non-template colocated RAII class calling the cleanup function directly | `scope 'Deleter' not found` / `template parameter without instance` |
| Function-local `using std::swap;` | Explicit 3-line swap | Internal invariant abort (`parse.cpp: rStatement: Unimplemented`) |
| Member template constructors | Non-template constructors | Overload resolution failure on copy-initialization |
| `__CPROVER_requires` / `__CPROVER_ensures` | `assert(...)` / `__CPROVER_assert` + harness `__CPROVER_assume` | C-only syntax; C++ parse error |
| `__attribute__((nonnull))` | `QPS_NONNULL` (for `clang-tidy`) + explicit null check / `assert` | Parsed but silently ignored by CBMC |
| `<math.h>` `isfinite` | `qps::IsFiniteDouble` / `qps::IsFiniteFloat` (`libquickps/canvas/strutil.h`) | Host `<math.h>` `isfinite` macro/overloads fail under `goto-cc` (`strutil.h` uses `__CPROVER_isfinited` / `__CPROVER_isfinitef` under `__CPROVER__`) |
| Reference members in CBMC-parsed structs | Pointer members (e.g., `JsCtx* ctx_` in `js_backend.h`) | C++11 reference-member initialization error |
| Anonymous `namespace { ... }` | Named `namespace foo_detail { ... }` (without `static`) | `unique namespace not supported yet` |
| `operator->()` and `operator*()` on RAII wrappers (`owner->field`, `owner->Method()`, `*owner`) | `T& value()` / `const T& value() const` (`owner.value().Method()` or `T& ref = owner.value();`); ban `operator->()`, `operator*()`, and `T* get()` repo-wide | `assignment error: 'operator->(...)' not an lvalue` / `symbol 'operator->' is unknown` (and `operator*()` is removed alongside it as the other half of the smart-pointer pair) |
| Unqualified `T` in `static_cast<T*>` / `sizeof(T)` inside a static method of `T` | `qps::T* raw = static_cast<qps::T*>(calloc(1, sizeof(*raw)));` | `symbol 'T' does not uniquely resolve` (collides with constructors) |
| Returning `static_cast<const ForwardStruct*>(void_ptr)` from a member function | `static_cast<ForwardStruct*>(void_ptr)` (implicitly converts to `const ForwardStruct*`) | `invalid implicit conversion from 'const struct ... *' to 'struct ... *'` |

---

## 5. Known Limitations & CBMC Blind Spots

CBMC verification in this repository is **partial and conditional**. Do not
treat a passing `cbmc` suite as a proof of the entire binary:

1. **Unverified code (stubs hide real backends):** CBMC-verified modules
   (`base64.cc`, `color.cc`, `font_parse.cc`, `context_ops.cc`, `facade_ops.cc`,
   `image.cc`) cannot include `<blend2d/blend2d.h>` or `<quickjs.h>`. They call
   narrow seam interfaces (`render_backend.h`, `js_backend.h`) backed by stubs
   in `tests/cbmc/stubs/`. CBMC checks **zero** lines of non-seam files (e.g.,
   `*_bl.cc`, `*_qjs.cc`, `context.cc`, `facade.cc`, `font.cc`, `style.cc`,
   `quickps.cc`, `qpsc.cc`), Blend2D, or QuickJS. Those files rely on
   `clang-tidy`, ASAN/UBSAN/LSAN, and unit/E2E tests.
2. **Stub mismatch can produce false passes:** If a stub in `tests/cbmc/stubs/`
   assumes a backend call always succeeds when the real adapter (`*_bl.cc`,
   `*_qjs.cc`) can fail or return `nullptr`, CBMC will report `VERIFICATION
   SUCCESSFUL` even though production can crash. Stubs must model every failure
   mode (OOM, `nullptr`, `false`, boundary sizes) that the real adapter can
   return, and must be updated whenever the real adapter changes.
   - *Mitigation (stub conformance tests):* Colocate a GTest file next to each
     stub (e.g., `tests/cbmc/stubs/foo_stub_test.cc` beside `foo_stub.cc`).
     Link the test against the **real** production adapter (not the stub, which
     defines the same symbols) and assert that the real adapter satisfies every
     precondition, postcondition, and failure mode modeled by the stub under
     ASAN/UBSAN/LSAN. GTest files are not parsed by CBMC and may use full C++20
     STL, Blend2D, and QuickJS.
3. **Bounded loop/input coverage:** CBMC only checks executions up to the input
   sizes and `--unwind` limits in `tests/cbmc/meson.build`. Harnesses using
   `--no-unwinding-assertions` (e.g., `font_parse`) do not prove properties
   beyond the unwind depth.
4. **Nullability annotations are Clang-only:** `QPS_NULLABLE` / `QPS_NONNULL`
   are not checked by GCC or CBMC, and neither prevents dangling pointers
   (use-after-free on non-owning pointers).

---

## 6. Verification Commands

Run all checks before committing (`--setup=leakcheck` requires `build` to be
configured with `-Db_sanitize=address,undefined` for ASAN/UBSAN/LSAN to be
active):

```bash
meson compile -C build
meson compile -C build format-check
meson compile -C build tidy
meson test -C build --no-suite cbmc --setup=leakcheck --print-errorlogs
meson test -C build --suite cbmc --print-errorlogs
```
