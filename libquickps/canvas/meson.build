quickjs_headers_dep = quickjs_dep.partial_dependency(
    includes: true,
    compile_args: true,
)

src = files(
    'base64.cc',
    'color.cc',
    'context.cc',
    'context_ops.cc',
    'font.cc',
    'font_parse.cc',
    'image.cc',
    'facade.cc',
    'facade_ops.cc',
    'js_backend_qjs.cc',
    'render_backend_bl.cc',
    'style.cc',
)

canvas = library(
    'canvas',
    src,
    c_args: ['--embed-dir=' + meson.project_source_root()],
    cpp_args: ['--embed-dir=' + meson.project_source_root()],
    include_directories: inc,
    dependencies: [blend2d_dep, quickjs_headers_dep, m_dep],
)

canvas_dep = declare_dependency(
    include_directories: inc,
    link_with: [canvas],
    dependencies: [blend2d_dep, quickjs_headers_dep, m_dep],
)
