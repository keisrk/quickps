#include "libquickps/canvas/facade_ops.h"

#include <stdlib.h>

namespace qps {

JsVal FacadeC2dCreateImageData(JsCtx& ctx, int argc, const JsVal* argv) {
  int32_t w = 0;
  int32_t h = 0;
  if (argc == 1 && argv != nullptr) {
    JsOwnedVal wv(ctx, JsBackend::GetPropertyStr(ctx, argv[0], "width"));
    JsOwnedVal hv(ctx, JsBackend::GetPropertyStr(ctx, argv[0], "height"));
    JsBackend::ToInt32(ctx, wv.get(), w);
    JsBackend::ToInt32(ctx, hv.get(), h);
  } else if (argc >= 2 && argv != nullptr) {
    if (!JsBackend::ToInt32(ctx, argv[0], w) ||
        !JsBackend::ToInt32(ctx, argv[1], h)) {
      return JsBackend::ExceptionVal();
    }
    if (w == INT32_MIN || h == INT32_MIN) {
      return JsBackend::ThrowRangeError(ctx, "Invalid ImageData dimensions");
    }
    if (w < 0) w = -w;
    if (h < 0) h = -h;
  } else {
    return JsBackend::ThrowTypeError(
        ctx, "createImageData requires 1 or 2 arguments");
  }

  if (w <= 0 || h <= 0 ||
      static_cast<size_t>(w) >
          (static_cast<size_t>(INT32_MAX) / 4u) / static_cast<size_t>(h)) {
    return JsBackend::ThrowRangeError(ctx, "Invalid ImageData dimensions");
  }

  size_t length = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
  JsOwnedVal ta(
      ctx, JsBackend::NewUint8cTypedArray(ctx, static_cast<int32_t>(length)));
  if (JsBackend::IsException(ta.get())) {
    return JsBackend::ExceptionVal();
  }

  JsOwnedVal img_data(ctx, JsBackend::NewObject(ctx));
  JsBackend::SetPropertyStr(ctx, img_data.get(), "width",
                            JsBackend::NewInt32(ctx, w));
  JsBackend::SetPropertyStr(ctx, img_data.get(), "height",
                            JsBackend::NewInt32(ctx, h));
  JsBackend::SetPropertyStr(ctx, img_data.get(), "data", ta.release());
  return img_data.release();
}

JsVal FacadeC2dSetLineDash(JsCtx& ctx, Context2dHandle& c2d, int argc,
                           const JsVal* argv) {
  if (argc != 1 || argv == nullptr || !JsBackend::IsArray(ctx, argv[0])) {
    return JsBackend::ThrowTypeError(ctx, "setLineDash requires an array");
  }

  uint32_t len = 0;
  {
    JsOwnedVal len_val(ctx, JsBackend::GetPropertyStr(ctx, argv[0], "length"));
    JsBackend::ToUint32(ctx, len_val.get(), len);
  }

  JsDashBuf segs(len > 0 ? static_cast<double*>(malloc(
                               static_cast<size_t>(len) * sizeof(double)))
                         : nullptr,
                 len);
  if (len > 0 && !segs.ok()) {
    return JsBackend::ThrowOom(ctx);
  }

  for (uint32_t i = 0; i < len; i++) {
    JsOwnedVal elem(ctx, JsBackend::GetPropertyU32(ctx, argv[0], i));
    if (!JsBackend::ToFloat64(ctx, elem.get(), segs[i])) {
      return JsBackend::ExceptionVal();  // RAII frees segs + elem!
    }
  }

  CanvasBackend::SetLineDash(c2d, segs.data(), len);
  return JsBackend::Undef();
}

JsVal FacadeC2dGetLineDash(JsCtx& ctx, const Context2dHandle& c2d, int argc) {
  if (argc != 0) {
    return JsBackend::ThrowTypeError(ctx, "getLineDash takes 0 arguments");
  }
  JsDashBuf segs;
  qps::Status err = CanvasBackend::GetLineDash(c2d, segs);
  if (err != qps::kOk) {
    return JsBackend::ThrowOom(ctx);
  }
  JsOwnedVal arr(ctx, JsBackend::NewArray(ctx));
  for (size_t i = 0; i < segs.size(); i++) {
    JsBackend::SetPropertyU32(ctx, arr.get(), static_cast<uint32_t>(i),
                              JsBackend::NewFloat64(ctx, segs[i]));
  }
  return arr.release();  // RAII frees segs!
}

JsVal FacadeCanvasToDataUrl(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                            const JsVal* argv) {
  const char* type = "image/png";
  if (argc >= 1 && argv != nullptr && JsBackend::IsString(argv[0])) {
    JsString type_str(ctx, argv[0]);
    if (type_str.ok()) {
      type = type_str.c_str();
    }
    JsDataUrl url;
    qps::Status err = CanvasBackend::ToDataUrl(cvs, type, url);
    if (err != qps::kOk || !url.ok()) {
      return JsBackend::ThrowOom(ctx);
    }
    return JsBackend::NewString(ctx, url.c_str());
  }

  JsDataUrl url;
  qps::Status err = CanvasBackend::ToDataUrl(cvs, type, url);
  if (err != qps::kOk || !url.ok()) {
    return JsBackend::ThrowOom(ctx);
  }
  return JsBackend::NewString(ctx, url.c_str());
}

JsVal FacadeCanvasWrite(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                        const JsVal* argv) {
  if (argc < 1 || argv == nullptr) {
    return JsBackend::NullVal();
  }
  JsString path(ctx, argv[0]);
  if (!path.ok()) {
    return JsBackend::ExceptionVal();
  }
  qps::Status err = CanvasBackend::WriteFile(cvs, path.c_str());
  if (err != qps::kOk) {
    return JsBackend::ThrowInternalError(ctx, "Failed to write image file: %s",
                                         path.c_str());
  }
  return JsBackend::NullVal();  // RAII frees path!
}

}  // namespace qps
