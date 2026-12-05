cbmc = find_program('cbmc', required: false)
goto_cc = find_program('goto-cc', required: false)

if cbmc.found() and goto_cc.found()
    src_root = meson.project_source_root()
    goto_cc_common_args = [
        '--native-compiler', cc.cmd_array()[-1],
        '-std=c23',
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
            files('cbmc_base64.c'),
            files('../libquickps/canvas/base64.c'),
        ],
        depend_files: files('../libquickps/canvas/base64.h'),
        output: 'cbmc_base64.gb',
        command: [goto_cc] + goto_cc_common_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc base64',
        cbmc,
        args: cbmc_common_args + ['--unwind', '16', base64_gb],
        timeout: 60,
    )

    color_gb = custom_target(
        'cbmc_color_gb',
        input: [
            files('cbmc_color.c'),
            files('../libquickps/canvas/color.c'),
        ],
        depend_files: files(
            '../libquickps/canvas/color.h',
            '../libquickps/canvas/strutil.h',
        ),
        output: 'cbmc_color.gb',
        command: [goto_cc] + goto_cc_common_args + ['@INPUT@', '-o', '@OUTPUT@'],
    )

    test(
        'cbmc color parser',
        cbmc,
        args: cbmc_common_args + ['--unwind', '12', color_gb],
        timeout: 60,
    )

    font_parse_gb = custom_target(
        'cbmc_font_parse_gb',
        input: [
            files('cbmc_font_parse.c'),
            files('../libquickps/canvas/font_parse.c'),
        ],
        depend_files: files(
            '../libquickps/canvas/font_parse.h',
            '../libquickps/canvas/strutil.h',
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
        timeout: 90,
    )

    facade_gb = custom_target(
        'cbmc_facade_gb',
        input: files('cbmc_facade.c'),
        depend_files: files(
            '../libquickps/canvas/facade.c',
            '../libquickps/canvas/facade.h',
        ),
        output: 'cbmc_facade.gb',
        command: [goto_cc] + goto_cc_common_args + [
            '-I' + (src_root / 'subprojects/quickjs'),
            '-I' + (src_root / 'subprojects/blend2d'),
            '@INPUT@',
            '-o', '@OUTPUT@',
        ],
    )

    test(
        'cbmc facade',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '8',
            facade_gb,
        ],
        timeout: 90,
    )

    context_gb = custom_target(
        'cbmc_context_gb',
        input: files('cbmc_context.c'),
        depend_files: files(
            '../libquickps/canvas/context.c',
            '../libquickps/canvas/context.h',
        ),
        output: 'cbmc_context.gb',
        command: [goto_cc] + goto_cc_common_args + [
            '-DQPS_MAX_FONT_FAMILIES=1',
            '-DQPS_MAX_FONT_NAME_LEN=8',
            '-I' + (src_root / 'subprojects/blend2d'),
            '@INPUT@',
            '-o', '@OUTPUT@',
        ],
    )

    test(
        'cbmc context',
        cbmc,
        args: cbmc_common_args + [
            '--unwind', '5',
            context_gb,
        ],
        timeout: 90,
    )
endif
