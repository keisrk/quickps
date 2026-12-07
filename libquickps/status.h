#ifndef QUICKPS_STATUS_H_
#define QUICKPS_STATUS_H_

#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#define QPS_NODISCARD __attribute__((warn_unused_result))
#else
#define QPS_NODISCARD
#endif

#if defined(__clang__) && !defined(__CPROVER__)
#define QPS_NULLABLE _Nullable
#define QPS_NONNULL _Nonnull
#else
#define QPS_NULLABLE
#define QPS_NONNULL
#endif

namespace qps {

typedef uint32_t Status;

static const Status kOk = 0u;

// Stride-partitioned error ranges (1024 codes per subproject slot).
enum : uint32_t {
  kStatusStrideBits = 10u,
  kStatusStride = 1u << kStatusStrideBits,
};

inline Status StatusBegin(uint32_t slot) { return slot * kStatusStride; }
inline uint32_t StatusSlotOf(Status status) {
  return status >> kStatusStrideBits;
}

enum StatusSlot : uint32_t {
  kSlotCore = 0,     // 0..1023: common cross-cutting errors + libquickps
  kSlotCanvas = 1,   // 1024..2047: libquickps/canvas
  kSlotPaperJs = 2,  // 2048..3071: paperjs / QuickJS bridge
  kSlotCli = 3,      // 3072..4095: quickps (qpsc)
};

// Common Slot-0 errors usable by any subproject without duplication.
enum CoreErr : uint32_t {
  kErrInvalidArg = 1,
  kErrOom = 2,
  kErrIo = 3,
  kErrNotFound = 4,
  kErrInternal = 5,
};

// PaperJS / QuickJS bridge errors (Slot 2).
enum JsErr : uint32_t {
  kJsErrException = static_cast<uint32_t>(kSlotPaperJs) *
                        static_cast<uint32_t>(kStatusStride) +
                    1,
  kJsErrModuleLoad = static_cast<uint32_t>(kSlotPaperJs) *
                         static_cast<uint32_t>(kStatusStride) +
                     2,
  kJsErrCompile = static_cast<uint32_t>(kSlotPaperJs) *
                      static_cast<uint32_t>(kStatusStride) +
                  3,
  kJsErrExecute = static_cast<uint32_t>(kSlotPaperJs) *
                      static_cast<uint32_t>(kStatusStride) +
                  4,
};

// CLI errors (Slot 3).
enum CliErr : uint32_t {
  kCliErrUsage =
      static_cast<uint32_t>(kSlotCli) * static_cast<uint32_t>(kStatusStride) +
      1,
  kCliErrInputRead =
      static_cast<uint32_t>(kSlotCli) * static_cast<uint32_t>(kStatusStride) +
      2,
  kCliErrOutputWrite =
      static_cast<uint32_t>(kSlotCli) * static_cast<uint32_t>(kStatusStride) +
      3,
};

const char* QPS_NONNULL StatusName(Status status);

}  // namespace qps

#endif  // QUICKPS_STATUS_H_
