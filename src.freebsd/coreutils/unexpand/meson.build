unexpand_prog = executable(
    'unexpand',
    [ 'unexpand.c' ],
    include_directories : inc,
    install : true,
)

# references expand in another dir
if curve
    # expand is not built in the subset, so the link would dangle
    install_data('../expand/expand.1', install_dir: man1dir, rename: 'unexpand.1')
else
    install_symlink('unexpand.1', pointing_to: 'expand.1', install_dir: man1dir)
endif
