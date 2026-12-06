#ifndef QUICKPS_CANVAS_STATUS_H_
#define QUICKPS_CANVAS_STATUS_H_

#include "libquickps/status.h"

namespace qps {

static const int kMaxCanvasDim = 16384;
static const int kMaxSaveDepth = 1024;

// Canvas subproject errors (Slot 1: 1024..2047).
enum CanvasErr : uint32_t {
  kCanvasErrInvalidDim = static_cast<uint32_t>(kSlotCanvas) *
                             static_cast<uint32_t>(kStatusStride) +
                         1,
  kCanvasErrLockFailed = static_cast<uint32_t>(kSlotCanvas) *
                             static_cast<uint32_t>(kStatusStride) +
                         2,
  kCanvasErrCodec = static_cast<uint32_t>(kSlotCanvas) *
                        static_cast<uint32_t>(kStatusStride) +
                    3,
  kCanvasErrFontLoad = static_cast<uint32_t>(kSlotCanvas) *
                           static_cast<uint32_t>(kStatusStride) +
                       4,
  kCanvasErrImageLoad = static_cast<uint32_t>(kSlotCanvas) *
                            static_cast<uint32_t>(kStatusStride) +
                        5,
  kCanvasErrSurfaceAlloc = static_cast<uint32_t>(kSlotCanvas) *
                               static_cast<uint32_t>(kStatusStride) +
                           6,
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_STATUS_H_
