integration_tests = files(
    'e2e.test.cpp',
    'paperjs.test.cpp',
)

integration_test_exe = executable(
    'integration_test',
    integration_tests,
    include_directories: inc,
    cpp_args: ['-Wno-pedantic'],
    dependencies: [gtest_dep, quickps_dep],
)

test(
    'integration test',
    integration_test_exe,
    protocol: 'gtest',
    workdir: meson.current_build_dir(),
)

subdir('cbmc')
