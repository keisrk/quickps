#include "libquickps/status.h"

#include "libquickps/canvas/status.h"

namespace qps {

const char* StatusName(Status status) {
  switch (status) {
    case kOk:
      return "kOk";
    case kErrInvalidArg:
      return "kErrInvalidArg";
    case kErrOom:
      return "kErrOom";
    case kErrIo:
      return "kErrIo";
    case kErrNotFound:
      return "kErrNotFound";
    case kErrInternal:
      return "kErrInternal";
    case kCanvasErrInvalidDim:
      return "kCanvasErrInvalidDim";
    case kCanvasErrLockFailed:
      return "kCanvasErrLockFailed";
    case kCanvasErrCodec:
      return "kCanvasErrCodec";
    case kCanvasErrFontLoad:
      return "kCanvasErrFontLoad";
    case kCanvasErrImageLoad:
      return "kCanvasErrImageLoad";
    case kCanvasErrSurfaceAlloc:
      return "kCanvasErrSurfaceAlloc";
    case kJsErrException:
      return "kJsErrException";
    case kJsErrModuleLoad:
      return "kJsErrModuleLoad";
    case kJsErrCompile:
      return "kJsErrCompile";
    case kJsErrExecute:
      return "kJsErrExecute";
    case kCliErrUsage:
      return "kCliErrUsage";
    case kCliErrInputRead:
      return "kCliErrInputRead";
    case kCliErrOutputWrite:
      return "kCliErrOutputWrite";
    default:
      return "kErrUnknown";
  }
}

}  // namespace qps
