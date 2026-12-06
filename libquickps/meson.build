subdir('canvas')

src = files(
    'logger.c',
    'quickps.cpp',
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
    'canvas/color.test.cpp',
    'canvas/context.test.cpp',
    'canvas/font.test.cpp',
    'e2e.test.cpp',
    'paperjs.test.cpp',
    'quickps.test.cpp',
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
