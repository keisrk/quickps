#include "libquickps/canvas/facade_ops.h"

#include <stdlib.h>

namespace qps {

JsVal facade_c2d_create_image_data(JsCtx& ctx, int argc, const JsVal* argv) {
  int32_t w = 0;
  int32_t h = 0;
  if (argc == 1) {
    JsOwnedVal wv(ctx, JsBackend::get_property_str(ctx, argv[0], "width"));
    JsOwnedVal hv(ctx, JsBackend::get_property_str(ctx, argv[0], "height"));
    JsBackend::to_int32(ctx, wv.get(), w);
    JsBackend::to_int32(ctx, hv.get(), h);
  } else if (argc >= 2) {
    if (!JsBackend::to_int32(ctx, argv[0], w) ||
        !JsBackend::to_int32(ctx, argv[1], h)) {
      return JsBackend::exception_val();
    }
    if (w == INT32_MIN || h == INT32_MIN) {
      return JsBackend::throw_range_error(ctx, "Invalid ImageData dimensions");
    }
    if (w < 0) w = -w;
    if (h < 0) h = -h;
  } else {
    return JsBackend::throw_type_error(
        ctx, "createImageData requires 1 or 2 arguments");
  }

  if (w <= 0 || h <= 0 ||
      static_cast<size_t>(w) >
          (static_cast<size_t>(INT32_MAX) / 4u) / static_cast<size_t>(h)) {
    return JsBackend::throw_range_error(ctx, "Invalid ImageData dimensions");
  }

  size_t length = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
  JsOwnedVal ta(ctx, JsBackend::new_uint8c_typed_array(
                         ctx, static_cast<int32_t>(length)));
  if (JsBackend::is_exception(ta.get())) {
    return JsBackend::exception_val();
  }

  JsOwnedVal img_data(ctx, JsBackend::new_object(ctx));
  JsBackend::set_property_str(ctx, img_data.get(), "width",
                              JsBackend::new_int32(ctx, w));
  JsBackend::set_property_str(ctx, img_data.get(), "height",
                              JsBackend::new_int32(ctx, h));
  JsBackend::set_property_str(ctx, img_data.get(), "data", ta.release());
  return img_data.release();
}

JsVal facade_c2d_set_line_dash(JsCtx& ctx, Context2dHandle& c2d, int argc,
                               const JsVal* argv) {
  if (argc != 1 || !JsBackend::is_array(ctx, argv[0])) {
    return JsBackend::throw_type_error(ctx, "setLineDash requires an array");
  }

  uint32_t len = 0;
  {
    JsOwnedVal len_val(ctx,
                       JsBackend::get_property_str(ctx, argv[0], "length"));
    JsBackend::to_uint32(ctx, len_val.get(), len);
  }

  OwnedBuf<double> segs(len > 0
                            ? static_cast<double*>(malloc(
                                  static_cast<size_t>(len) * sizeof(double)))
                            : nullptr);
  if (len > 0 && !segs.ok()) {
    return JsBackend::throw_oom(ctx);
  }

  for (uint32_t i = 0; i < len; i++) {
    JsOwnedVal elem(ctx, JsBackend::get_property_u32(ctx, argv[0], i));
    if (!JsBackend::to_float64(ctx, elem.get(), segs[i])) {
      return JsBackend::exception_val();  // RAII frees segs + elem!
    }
  }

  CanvasBackend::set_line_dash(c2d, segs.get(), len);
  return JsBackend::undef();
}

JsVal facade_c2d_get_line_dash(JsCtx& ctx, const Context2dHandle& c2d,
                               int argc) {
  if (argc != 0) {
    return JsBackend::throw_type_error(ctx, "getLineDash takes 0 arguments");
  }
  OwnedBuf<double> segs;
  size_t count = 0;
  qps::Status err = CanvasBackend::get_line_dash(c2d, segs, count);
  if (err != qps::kOk) {
    return JsBackend::throw_oom(ctx);
  }
  JsOwnedVal arr(ctx, JsBackend::new_array(ctx));
  for (size_t i = 0; i < count; i++) {
    JsBackend::set_property_u32(ctx, arr.get(), static_cast<uint32_t>(i),
                                JsBackend::new_float64(ctx, segs[i]));
  }
  return arr.release();  // RAII frees segs!
}

JsVal facade_canvas_to_data_url(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                                const JsVal* argv) {
  const char* type = "image/png";
  if (argc >= 1 && JsBackend::is_string(argv[0])) {
    JsString type_str(ctx, argv[0]);
    if (type_str.ok()) {
      type = type_str.c_str();
    }
    OwnedBuf<char> url;
    qps::Status err = CanvasBackend::to_data_url(cvs, type, url);
    if (err != qps::kOk || !url.ok()) {
      return JsBackend::throw_oom(ctx);
    }
    return JsBackend::new_string(ctx, url.get());
  }

  OwnedBuf<char> url;
  qps::Status err = CanvasBackend::to_data_url(cvs, type, url);
  if (err != qps::kOk || !url.ok()) {
    return JsBackend::throw_oom(ctx);
  }
  return JsBackend::new_string(ctx, url.get());
}

JsVal facade_canvas_write(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                          const JsVal* argv) {
  if (argc < 1) {
    return JsBackend::null_val();
  }
  JsString path(ctx, argv[0]);
  if (!path.ok()) {
    return JsBackend::exception_val();
  }
  qps::Status err = CanvasBackend::write_file(cvs, path.c_str());
  if (err != qps::kOk) {
    return JsBackend::throw_internal_error(
        ctx, "Failed to write image file: %s", path.c_str());
  }
  return JsBackend::null_val();  // RAII frees path!
}

}  // namespace qps
