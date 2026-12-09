project('slash', 'c',
    version: '0.2.0',
    license: 'MIT',
    meson_version: '>=1.1.0',
    default_options: ['c_std=gnu11', 'buildtype=minsize'])

compiler = meson.get_compiler('c')
slash_public_c_args = []
if compiler.check_header('termios.h')
    slash_public_c_args += '-DSLASH_HAVE_TERMIOS_H'
endif
if get_option('select')
    slash_public_c_args += '-DSLASH_HAVE_SELECT'
endif
if get_option('disable_exit')
    slash_public_c_args += '-DSLASH_NO_EXIT'
endif

slash_link_args = []
slash_linkerscript = files('linkerscript/slash.ld')
slash_linkerscript_args = ['-Wl,-T,' + meson.current_source_dir() / 'linkerscript/slash.ld']
slash_link_depends = []
if get_option('linkerscript')
    slash_link_args = slash_linkerscript_args
    slash_link_depends = slash_linkerscript
endif

slash_inc = include_directories('include')
slash_headers_dep = declare_dependency(
    include_directories: slash_inc,
    compile_args: slash_public_c_args,
)
slash_lib = library('slash', 'src/slash.c', dependencies: slash_headers_dep,
    link_args: slash_link_args, link_depends: slash_link_depends)
slash_dep = declare_dependency(
    link_with: slash_lib,
    dependencies: slash_headers_dep,
    link_args: slash_link_args,
)

if get_option('tests')
# Test application
    cmocka_dep = dependency('cmocka')
    slash_test = executable('slash-test', 'test/test.c',
        dependencies: [slash_dep, cmocka_dep], link_depends: slash_link_depends)
    test('test', slash_test)
endif

if get_option('examples')
    slash_example = executable('slash-example', 'test/example.c',
        dependencies: slash_dep, link_depends: slash_link_depends)
endif
