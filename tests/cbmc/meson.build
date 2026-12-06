cbmc = find_program('cbmc', required: false)
goto_cc = find_program('goto-cc', required: false)
src_root = meson.project_source_root()

if cbmc.found() and goto_cc.found()
    cxx = meson.get_compiler('cpp')
    goto_cc_common_args = [
        '--native-compiler', cc.cmd_array()[-1],
        '-std=c23',
        '-D__CPROVER__',
        '-I' + src_root,
    ]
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
            files('base64_harness.c'),
            files('../../libquickps/canvas/base64.c'),
        ],
        depend_files: files('../../libquickps/canvas/base64.h'),
        output: 'cbmc_base64.gb',
        command: [goto_cc] + goto_cc_common_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc base64',
        cbmc,
        args: cbmc_common_args + ['--unwind', '16', base64_gb],
        suite: 'cbmc',
        timeout: 60,
    )

    color_gb = custom_target(
        'cbmc_color_gb',
        input: [
            files('color_harness.c'),
            files('../../libquickps/canvas/color.c'),
        ],
        depend_files: files(
            '../../libquickps/canvas/color.h',
            '../../libquickps/canvas/strutil.h',
        ),
        output: 'cbmc_color.gb',
        command: [goto_cc] + goto_cc_common_args + ['@INPUT@', '-o', '@OUTPUT@'],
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
            files('font_parse_harness.c'),
            files('../../libquickps/canvas/font_parse.c'),
        ],
        depend_files: files(
            '../../libquickps/canvas/font_parse.h',
            '../../libquickps/canvas/strutil.h',
        ),
        output: 'cbmc_font_parse.gb',
        command: [goto_cc] + goto_cc_common_args + [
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
        timeout: 90,
    )

    facade_gb = custom_target(
        'cbmc_facade_gb',
        input: [
            files('facade_harness.cpp'),
            files('stubs/js_backend_stub.cpp'),
            files('../../libquickps/canvas/facade_ops.cpp'),
        ],
        depend_files: files(
            '../../libquickps/canvas/facade_ops.hpp',
            '../../libquickps/canvas/js_backend.hpp',
            '../../libquickps/canvas/status.h',
            '../../libquickps/owned.hpp',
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
            files('context_harness.cpp'),
            files('stubs/render_backend_stub.cpp'),
            files('../../libquickps/canvas/context_ops.cpp'),
        ],
        depend_files: files(
            '../../libquickps/canvas/context_ops.hpp',
            '../../libquickps/canvas/render_backend.hpp',
            '../../libquickps/canvas/status.h',
            '../../libquickps/owned.hpp',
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
endif
