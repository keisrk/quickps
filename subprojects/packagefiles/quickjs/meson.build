project('quickjs', 'c', version : '2026-06-04')
inc = include_directories('.', is_system : true)
cc = meson.get_compiler('c')
m_dep = cc.find_library('m')
dl_dep = dependency('dl')
thread_dep = dependency('threads')
src = files(
  'cutils.c',
  'dtoa.c',
  'libunicode.c',
  'libregexp.c',
  'quickjs.c',
)
extra_args = [
  '-D_GNU_SOURCE',
  '-DCONFIG_VERSION="@0@"'.format(meson.project_version()),
  '-w',
]

quickjs = both_libraries('quickjs', src,
  c_args : extra_args,
  override_options : ['c_std=gnu11'],
  dependencies: [m_dep, dl_dep, thread_dep])

quickjs_dep = declare_dependency(
  include_directories : inc,
  link_with : quickjs.get_static_lib())

qjs = executable('qjs',
  'qjs.c',
  'quickjs-libc.c',
  'repl_stub.c',
  c_args : extra_args,
  override_options : ['c_std=gnu11'],
  dependencies : [quickjs_dep, m_dep, dl_dep, thread_dep],
  export_dynamic : true,
  native : true,
)
meson.override_find_program('qjs', qjs)

compile_bc = executable('compile_bc',
  'compile_bc.c',
  'quickjs-libc.c',
  c_args : extra_args,
  override_options : ['c_std=gnu11'],
  dependencies : [quickjs_dep, m_dep, dl_dep, thread_dep],
  native : true,
)
meson.override_find_program('compile_bc', compile_bc)
