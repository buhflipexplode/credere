grep_prog = executable(
    'grep',
    [ 'grep.c', 'file.c', 'queue.c', 'util.c' ],
    include_directories : [inc, cinc],
    link_with : [libcompat, libutil_static],
    install : true,
)

zgrep_script = configure_file(
    input : 'zgrep.sh',
    output : 'zgrep',
    configuration : version_conf,
)
install_data(
    zgrep_script,
    install_dir : bindir,
    install_mode : 'rwxr-xr-x',
)

install_man('grep.1')
install_man('zgrep.1')

# The subset leaves out rgrep, which GNU grep no longer has, and the
# zstdgrep family, which belongs to the zstd package (and, below, the
# manual page links of the zgrep family).
grep_links = ['egrep', 'fgrep', 'rgrep']
zgrep_links = [
    'zfgrep', 'zegrep', 'bzgrep', 'bzegrep', 'bzfgrep',
    'lzgrep', 'lzegrep', 'lzfgrep', 'xzgrep', 'xzegrep', 'xzfgrep',
    'zstdgrep', 'zstdegrep', 'zstdfgrep'
]
if curve
    grep_links = ['egrep', 'fgrep']
    zgrep_links = [
        'zfgrep', 'zegrep', 'bzgrep', 'bzegrep', 'bzfgrep',
        'lzgrep', 'lzegrep', 'lzfgrep', 'xzgrep', 'xzegrep', 'xzfgrep'
    ]
endif

foreach l: grep_links
    install_symlink(l, pointing_to: 'grep', install_dir: bindir)
    install_symlink(l + '.1', pointing_to: 'grep.1', install_dir: man1dir)
endforeach

foreach l: zgrep_links
    install_symlink(l, pointing_to: 'zgrep', install_dir: bindir)
    # the subset leaves out the manual page links of the family, which
    # the bzip2 and xz packages also have under these names
    if not curve
        install_symlink(l + '.1', pointing_to: 'zgrep.1', install_dir: man1dir)
    endif
endforeach
