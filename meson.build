project(
    'chimerautils',
    ['c'],
    version: '15.1.2',
    default_options: [
        'c_std=c99',
        'cpp_rtti=false',
        'warning_level=2',
        'buildtype=debugoptimized'
    ],
    license: 'BSD-3-Clause',
    meson_version: '>=0.61'
)

# -Dsubset=curve builds only the programs that Curve uses (docs/credere.rst).
# It needs a C compiler and byacc, and none of libacl, libxo, flex, a C++
# compiler or the optional libraries.
curve = get_option('subset') == 'curve'
langs = ['c']
if not curve
    add_languages('cpp', native: false)
    langs += ['cpp']
endif

# to be reused
bindir = get_option('bindir')
sbindir = get_option('sbindir')
man1dir = join_paths(get_option('mandir'), 'man1')
man5dir = join_paths(get_option('mandir'), 'man5')
man8dir = join_paths(get_option('mandir'), 'man8')
tiny = get_option('tiny')

cc = meson.get_compiler('c')

# FreeBSD code sometimes ignores things
add_global_arguments(['-Wno-unused-result'], language: langs)

# Avoid a pointless warning in some programs
if cc.has_argument('-Wstring-plus-int')
    add_global_arguments(['-Wno-string-plus-int'], language: ['c'])
endif

# Find lex
if not curve
    lex_prog = find_program('flex', 'lex', required: true)
    lex = generator(
        lex_prog,
        output: ['@BASENAME@.c'],
        arguments: ['-o', '@OUTPUT0@', '@INPUT@'],
    )
endif

# Find yacc
# (With help from libxkbcommon at https://github.com/xkbcommon/libxkbcommon)
# (The subset requires byacc, so that no Bison code ends up in the programs.)
byacc = find_program('byacc', required: curve)
if byacc.found()
    yacc = generator(
        byacc,
        output: ['@BASENAME@.c', '@BASENAME@.h'],
        arguments: ['-H', '@OUTPUT1@', '-o', '@OUTPUT0@', '@INPUT@'],
    )
else
    bison = find_program('bison', required: false)
    if bison.found()
        yacc = generator(
            bison,
            output: ['@BASENAME@.c', '@BASENAME@.h'],
            arguments: ['--defines=@OUTPUT1@', '-o', '@OUTPUT0@', '@INPUT@'],
        )
    else
        error('Could not find a compatible yacc(1) program (bison or byacc)')
    endif
endif

# The version that the programs print for --version (include/credere-version.h):
# the version of the upstream release that the tree is based on, which
# project() holds, plus Curve's suffix.
credere_version = meson.project_version() + '-curve'
add_project_arguments('-DCREDERE_VERSION="@0@"'.format(credere_version), language: langs)
# the same version for the scripts, which have @CREDERE_VERSION@ in them
version_conf = configuration_data()
version_conf.set('CREDERE_VERSION', credere_version)

# Build everything with _GNU_SOURCE enabled
add_project_arguments('-D_GNU_SOURCE', language: langs)

# Always use 64-bit file offsets on glibc
add_project_arguments('-D_FILE_OFFSET_BITS=64', language: langs)

# Determine whether we can include config-compat.h from public compat code
add_project_arguments('-D_CHIMERAUTILS_BUILD', language: langs)

# Get rid of unused metadata variables
add_project_arguments('-Dlint', language: ['c'])

# The subset uses the C library's strftime instead of the compat copy
# (src.freebsd/compat/strftime.c, whose license has an advertising clause).
# The compat copy is not built in the subset, so a program cannot link it.
if curve
    add_project_arguments('-Dstrftime_bsd=strftime', language: ['c'])
endif

# locate ncurses, and try accounting for separate tinfo if necessary
# as e.g. color ls functionality needs just terminfo and not full curses
tinfo = dependency('tinfo', required: false)

# in that order of preference; 'curses' will fall back to whatever
# meson built-in behavior, which may or may not be correct, in an
# attempt to be compatible with netbsd curses and so on
#
# some stuff needs full curses (nvi, telnet)
foreach opt: ['ncursesw', 'ncurses', 'curses']
    ncurses = dependency(opt, required: false)
    if ncurses.found()
        break
    endif
endforeach

# if tinfo is not found, use ncurses; it may be integrated
if not tinfo.found()
    tinfo = ncurses
endif

curses_incdefs = []
diff_incdefs = []

if cc.has_header('ncursesw/ncurses.h', dependencies: ncurses)
    curses_incdefs += ['-DHAVE_NCURSESW_NCURSES_H']
elif cc.has_header('ncurses.h', dependencies: ncurses)
    curses_incdefs += ['-DHAVE_NCURSES_H']
endif

if cc.has_header('stdckdint.h')
    diff_incdefs += ['-DHAVE_STDCKDINT_H']
endif

# whether to use our own realpath
chimera_realpath = get_option('chimera_realpath')

# libacl is needed in several tools
libacl = dependency('libacl', required: not curve)

# bc(1) needs libedit
libedit = dependency('libedit', required: curve ? false : get_option('libedit'))

# dc(1), install(1), sort(1), fetch(1) need libcrypto
libcrypto = dependency('libcrypto', required: curve ? false : get_option('openssl'))

# fetch(1) needs libssl
libssl = dependency('libssl', required: curve ? false : get_option('openssl'))

# seq(1) needs libm
libm = cc.find_library('m', required: true)

# df(1) needs libxo
libxo = dependency('libxo', required: not curve)

# gzip needs zlib
zlib = dependency('zlib', required: get_option('zlib'))

# gzip needs bzip2
bzip2 = cc.find_library('bz2', required: get_option('bzip2'))

# gzip needs liblzma
lzma = dependency('liblzma', required: get_option('lzma'))

# gzip needs zstd
zstd = dependency('libzstd', required: get_option('zstd'))

# su needs pam
pam = dependency('pam', required: get_option('pam'))
# could be openpam, in which case pam_misc is not present
pam_misc = dependency('pam_misc', required: false)

# sort needs pthreads
libpthread = dependency('threads')

# meson at the moment provides no way to rename installed executables
install_as = files('install-as.sh')

libselinux = dependency('libselinux', required: get_option('selinux'))
if libselinux.found()
  add_project_arguments('-DHAVE_SELINUX', language: 'c')
endif

# Include all of the relevant subdirectories
subdir('include')
subdir('src.freebsd')
if not curve
    subdir('src.custom')
endif
