# compat library

cinc = include_directories('include')
subdir('compat')

# public util library
subdir('util')

# The subset that Curve uses (docs/credere.rst) builds nothing else.
if curve
    subdir('awk')
    subdir('grep')
    subdir('patch')
    subdir('gzip')
    subdir('libstdbuf')
    subdir('coreutils')
    subdir('diffutils')
    subdir('findutils')
    subdir_done()
endif

# dbcompat library

dbinc = include_directories('dbinclude')
subdir('dbcompat')

# libmp
mpinc = include_directories('libmp')
subdir('libmp')

# standalone toplevel projects

subdir('awk')
subdir('apply')
subdir('compress')
subdir('ed')
subdir('gencat')
subdir('grep')
subdir('jot')
subdir('m4')
subdir('netcat')
subdir('patch')
subdir('sed')
subdir('sh')
subdir('tip')
subdir('unvis')
subdir('bintrans')
subdir('vis')
subdir('which')
subdir('libstdbuf')

if not get_option('pam').disabled() and pam.found()
    subdir('su')
endif

if not get_option('zlib').disabled() and zlib.found()
    subdir('gzip')
endif

if ncurses.found()
    subdir('ee')
    subdir('nvi')
    subdir('telnet')
endif

if libcrypto.found() and libssl.found()
    subdir('libfetch')
    subdir('fetch')
endif

# tool collections

subdir('coreutils')
subdir('diffutils')
subdir('findutils')
subdir('miscutils')
