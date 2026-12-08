subdir('canvas')

src = files(
    'logger.cc',
    'quickps.cc',
    'status.cc',
)

quickps = library(
    'quickps',
    src,
    include_directories: inc,
    dependencies: [canvas_dep, paperjs_full_dep, quickjs_dep],
)

quickps_dep = declare_dependency(
    include_directories: inc,
    link_with: quickps,
    dependencies: [canvas_dep, paperjs_full_dep, quickjs_dep],
)

tests = files(
    'canvas/base64_test.cc',
    'canvas/bl_test.cc',
    'canvas/color_test.cc',
    'canvas/context_ops_test.cc',
    'canvas/context_test.cc',
    'canvas/facade_test.cc',
    'canvas/font_test.cc',
    'canvas/image_test.cc',
    'canvas/strutil_test.cc',
    'canvas/style_test.cc',
    'logger_test.cc',
    'qjs_test.cc',
    'quickps_test.cc',
    'status_test.cc',
)

unit_test = executable(
    'unit_test',
    tests,
    include_directories: inc,
    cpp_args: ['-Wno-pedantic'],
    dependencies: [gtest_dep, quickps_dep],
)

test(
    'unit test',
    unit_test,
    protocol: 'gtest',
    workdir: meson.current_build_dir(),
)
