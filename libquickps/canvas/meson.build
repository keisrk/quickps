quickjs_headers_dep = quickjs_dep.partial_dependency(
    includes: true,
    compile_args: true,
)

src = files(
    'base64.c',
    'color.c',
    'context.cpp',
    'context_ops.cpp',
    'font.cpp',
    'font_parse.c',
    'image.cpp',
    'facade.cpp',
    'facade_ops.cpp',
    'js_backend_qjs.cpp',
    'render_backend_bl.cpp',
    'style.c',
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
