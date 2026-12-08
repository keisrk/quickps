stub_conformance_tests = files(
    'stubs/js_backend_stub_test.cc',
    'stubs/render_backend_stub_test.cc',
)

stub_conformance_exe = executable(
    'stub_conformance_test',
    stub_conformance_tests,
    include_directories: inc,
    cpp_args: ['-Wno-pedantic'],
    dependencies: [gtest_dep, quickps_dep],
)

test(
    'stub conformance test',
    stub_conformance_exe,
    protocol: 'gtest',
    workdir: meson.current_build_dir(),
)

cbmc = find_program('cbmc', required: false)
goto_cc = find_program('goto-cc', required: false)
src_root = meson.project_source_root()

if cbmc.found() and goto_cc.found()
    cxx = meson.get_compiler('cpp')
    goto_cc_cpp_args = [
        '--native-compiler', cxx.cmd_array()[-1],
        '-std=c++11',
        '-D__CPROVER__',
        '-I' + src_root,
    ]
    cbmc_common_args = [
        '--bounds-check',
        '--pointer-check',
        '--memory-leak-check',
        '--malloc-may-fail',
        '--malloc-fail-null',
        '--div-by-zero-check',
        '--signed-overflow-check',
        '--unsigned-overflow-check',
    ]

    base64_gb = custom_target(
        'cbmc_base64_gb',
        input: [
            files('base64_harness.cc'),
            files('../../libquickps/canvas/base64.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/base64.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_base64.gb',
        command: [goto_cc] + goto_cc_cpp_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc base64',
        cbmc,
        args: cbmc_common_args + ['--unwind', '16', base64_gb],
        suite: 'cbmc',
        is_parallel: false,
        priority: -10,
        timeout: 60,
    )

    color_gb = custom_target(
        'cbmc_color_gb',
        input: [
            files('color_harness.cc'),
            files('../../libquickps/canvas/color.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/color.h',
            '../../libquickps/canvas/strutil.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_color.gb',
        command: [goto_cc] + goto_cc_cpp_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc color parser',
        cbmc,
        args: cbmc_common_args + ['--unwind', '12', color_gb],
        suite: 'cbmc',
        timeout: 60,
    )

    font_parse_gb = custom_target(
        'cbmc_font_parse_gb',
        input: [
            files('font_parse_harness.cc'),
            files('../../libquickps/canvas/font_parse.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/font_parse.h',
            '../../libquickps/canvas/strutil.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_font_parse.gb',
        command: [goto_cc] + goto_cc_cpp_args + [
            '-DQPS_MAX_FONT_FAMILIES=2',
            '-DQPS_MAX_FONT_NAME_LEN=8',
            '@INPUT@',
            '-o', '@OUTPUT@',
        ],
    )

    test(
        'cbmc font parser',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '5',
            '--no-unwinding-assertions',
            font_parse_gb,
        ],
        suite: 'cbmc',
        is_parallel: false,
        priority: -10,
        timeout: 90,
    )

    facade_gb = custom_target(
        'cbmc_facade_gb',
        input: [
            files('facade_harness.cc'),
            files('stubs/js_backend_stub.cc'),
            files('../../libquickps/canvas/facade_ops.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/facade_ops.h',
            '../../libquickps/canvas/js_backend.h',
            '../../libquickps/canvas/status.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_facade.gb',
        command: [goto_cc] + goto_cc_cpp_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc facade',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '8',
            facade_gb,
        ],
        suite: 'cbmc',
        timeout: 90,
    )

    context_gb = custom_target(
        'cbmc_context_gb',
        input: [
            files('context_harness.cc'),
            files('stubs/render_backend_stub.cc'),
            files('../../libquickps/canvas/context_ops.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/context_ops.h',
            '../../libquickps/canvas/render_backend.h',
            '../../libquickps/canvas/status.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_context.gb',
        command: [goto_cc] + goto_cc_cpp_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc context',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '5',
            context_gb,
        ],
        suite: 'cbmc',
        timeout: 90,
    )

    image_gb = custom_target(
        'cbmc_image_gb',
        input: [
            files('image_harness.cc'),
            files('stubs/render_backend_stub.cc'),
            files('../../libquickps/canvas/image.cc'),
            files('../../libquickps/canvas/base64.cc'),
        ],
        depend_files: files(
            '../../libquickps/canvas/base64.h',
            '../../libquickps/canvas/image.h',
            '../../libquickps/canvas/render_backend.h',
            '../../libquickps/canvas/status.h',
            '../../libquickps/status.h',
        ),
        output: 'cbmc_image.gb',
        command: [goto_cc] + goto_cc_cpp_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc image',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '12',
            image_gb,
        ],
        suite: 'cbmc',
        is_parallel: false,
        priority: -10,
        timeout: 90,
    )
endif
