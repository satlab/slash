project('slash', 'c',
  version: '0.2.0',
  license: 'MIT',
  default_options: ['c_std=gnu11', 'buildtype=minsize'])

compiler = meson.get_compiler('c')
slash_compile_args = []
slash_link_args = []
if compiler.check_header('termios.h')
  slash_compile_args += '-DSLASH_HAVE_TERMIOS_H'
endif

if get_option('compile_time_commands')
  slash_compile_args += '-DSLASH_COMPILE_TIME_COMMANDS'
else
  linkerscript_dir = join_paths(meson.current_source_dir(), 'linkerscript')
  slash_link_args = [f'-Wl,-L@linkerscript_dir@', '-Tslash.ld']
endif

slash_inc = include_directories('include')
slash_lib = library('slash', 'src/slash.c', include_directories: slash_inc,
  c_args: slash_compile_args, link_args: slash_link_args)
slash_dep = declare_dependency(link_with: slash_lib, include_directories: slash_inc,
  compile_args: slash_compile_args, link_args: slash_link_args)
meson.override_dependency('slash', slash_dep)

if not meson.is_subproject()
  cmocka_dep = dependency('cmocka')
  if get_option('compile_time_commands')
    slash_test = executable('slash-test', 'test/slash_init_with_commands_test.c',
      dependencies: [slash_dep, cmocka_dep])
  else
    slash_test = executable('slash-test', 'test/test.c', dependencies: [slash_dep, cmocka_dep])
    slash_example = executable('slash-example', 'test/example.c', dependencies: slash_dep)
  endif
  test('test', slash_test)
endif
