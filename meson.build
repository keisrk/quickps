project(
    'quickps',
    'cpp',
    version: '0.4.0',
    default_options: [
        'warning_level=3',
        'cpp_std=c++20',
        'python.install_env=auto',
        'default_library=static',
        'force_fallback_for=gtest',
        'b_lundef=false',
    ],
)

cxx = meson.get_compiler('cpp')
m_dep = cxx.find_library('m', required: false)
embed_warn_args = cxx.get_supported_arguments(['-Wno-c23-extensions'])
add_project_arguments(
    cxx.get_supported_arguments(['-Wno-nullability-extension']),
    language: 'cpp',
)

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

ubsan_opts = (
    'halt_on_error=1:abort_on_error=1:print_stacktrace=1:suppressions='
    + (meson.project_source_root() / 'tests/ubsan.supp')
)

add_test_setup(
    'default',
    is_default: true,
    env: {
        'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1:abort_on_error=1',
        'UBSAN_OPTIONS': ubsan_opts,
    },
)

add_test_setup(
    'leakcheck',
    env: {
        'ASAN_OPTIONS': 'detect_leaks=1:halt_on_error=1:abort_on_error=1',
        'UBSAN_OPTIONS': ubsan_opts,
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

clang_tidy = find_program('clang-tidy-20', 'clang-tidy', required: false)
if clang_tidy.found()
    python3 = find_program('python3')
    tidy_script = files('scripts/tidy.py')
    run_target(
        'tidy',
        command: [
            python3,
            tidy_script,
            '--clang-tidy', clang_tidy,
            '--root', meson.project_source_root(),
            '--build-dir', meson.project_build_root(),
        ],
    )
endif
