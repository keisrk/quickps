project(
    'quickps',
    'c', 'cpp',
    version: '0.3.0',
    default_options: [
        'warning_level=3',
        'c_std=c23',
        'cpp_std=c++20',
        'python.install_env=auto',
        'default_library=static',
        'force_fallback_for=gtest',
        'b_lundef=false',
    ],
)

add_project_arguments(['-D_XOPEN_SOURCE=700'], language: 'c')

cc = meson.get_compiler('c')
m_dep = cc.find_library('m', required: false)

blend2d_dep = dependency('blend2d')
gtest_dep = dependency('gtest_main', fallback: ['gtest', 'gtest_main_dep'])
quickjs_dep = dependency('quickjs')

inc = include_directories('.')
subdir('paperjs')
subdir('libquickps')
subdir('quickps')
subdir('quickps-core')
subdir('examples')
subdir('tests')

add_test_setup(
    'default',
    is_default: true,
    env: {
        'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1:abort_on_error=1',
        'UBSAN_OPTIONS': 'halt_on_error=1:abort_on_error=1:print_stacktrace=1',
    },
)

add_test_setup(
    'leakcheck',
    env: {
        'ASAN_OPTIONS': 'detect_leaks=1:halt_on_error=1:abort_on_error=1',
        'UBSAN_OPTIONS': 'halt_on_error=1:abort_on_error=1:print_stacktrace=1',
    },
)

clang_format = find_program('clang-format-20', 'clang-format', required: false)
if clang_format.found()
    python3 = find_program('python3')
    format_script = files('scripts/format.py')
    run_target(
        'format',
        command: [
            python3,
            format_script,
            '--clang-format', clang_format,
            '--root', meson.project_source_root(),
        ],
    )
    run_target(
        'format-check',
        command: [
            python3,
            format_script,
            '--clang-format', clang_format,
            '--root', meson.project_source_root(),
            '--check',
        ],
    )
endif
