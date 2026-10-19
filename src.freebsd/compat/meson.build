libcompat_sources = [
    'getbsize.c',
    'heapsort.c',
    'humanize_number.c',
    'merge.c',
    'mktemp.c',
    'ohash.c',
    'setmode.c',
    'strmode.c',
    'strptime.c',
    'stringlist.c',
    'expand_number.c',
    'unvis.c',
    'vis.c',
    '../../src.compat/b64.c',
    '../../src.compat/err.c',
    '../../src.compat/strlfuncs.c',
    '../../src.compat/signames.c',
    '../../src.compat/strtonum.c',
    '../../src.compat/reallocf.c',
]

# The subset leaves out the copy of strftime(3), whose license has an
# advertising clause; top-level meson.build maps strftime_bsd to the C
# library's strftime.
if not curve
    libcompat_sources += ['strftime.c']
endif

libcompat = static_library(
    'compat',
    libcompat_sources,
    include_directories: [inc, cinc],
    c_args: ['-DHAVE_NBTOOL_CONFIG_H'],
)
