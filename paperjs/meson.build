compile_bc = subproject('quickjs').get_variable('compile_bc')

bundle_full = find_program('./bundle-full.sh')
bundle_core = find_program('./bundle-core.sh')

# --- Flavor 1: Full (PaperScript + Acorn) ---
paperjs_full_esm = custom_target('paperjs_full_esm',
  input : 'preamble-full.js',
  output : 'paper-full.js',
  depend_files : ['paper-full-entry.js'],
  command : [
    bundle_full, '@INPUT@', '@OUTPUT@'
  ]
)

paperjs_full_bc = custom_target('paperjs_full_bc',
  input : paperjs_full_esm,
  output : 'paper-full.bc',
  command : [
    compile_bc, '@INPUT@', '@OUTPUT@'
  ]
)

cxx = meson.get_compiler('cpp')
embed_warn_args = cxx.get_supported_arguments(['-Wno-c23-extensions'])

paperjs_full = library('paperjs_full',
  ['paper-full.cc', paperjs_full_bc],
  cpp_args : ['--embed-dir=' + meson.current_build_dir()] + embed_warn_args,
  include_directories : inc)

paperjs_full_dep = declare_dependency(
  include_directories : inc,
  link_with : paperjs_full)

# --- Flavor 2: Core (Clean JS + defineScope, 0 Acorn) ---
paperjs_core_esm = custom_target('paperjs_core_esm',
  input : 'preamble-core.js',
  output : 'paper-core.esm',
  depend_files : ['paper-core-entry.js'],
  command : [
    bundle_core, '@INPUT@', '@OUTPUT@'
  ]
)

paperjs_core = library('paperjs_core',
  ['paper-core.cc', paperjs_core_esm],
  cpp_args : ['--embed-dir=' + meson.current_build_dir()] + embed_warn_args,
  include_directories : inc)

paperjs_core_dep = declare_dependency(
  include_directories : inc,
  link_with : paperjs_core)

# Compatibility alias
paperjs_dep = paperjs_full_dep
