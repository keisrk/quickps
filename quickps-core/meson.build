qps_so_link_args = ['-Wl,--exclude-libs,ALL']
if get_option('b_sanitize') == 'none' and cxx.has_link_argument('-static-libgcc')
    qps_so_link_args += ['-static-libgcc']
endif

# Native QuickJS C-Module (qps.so) for stock qjs interpreter
qps_so = shared_module(
    'qps',
    ['module.cc', '../libquickps/logger.cc'],
    name_prefix: '',
    gnu_symbol_visibility: 'hidden',
    include_directories: inc,
    link_args: qps_so_link_args,
    dependencies: [canvas_dep, paperjs_core_dep],
    install: true,
)

qjs = find_program('qjs')

test_script = configure_file(
    input: 'test_module.js',
    output: 'test_module.js',
    copy: true,
)

test(
    'qps native module test',
    qjs,
    args: ['--std', '-m', test_script],
    depends: [qps_so],
    workdir: meson.current_build_dir(),
)
