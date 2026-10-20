.. SPDX-License-Identifier: 0BSD

=======
credere
=======

What credere is
===============

credere is a fork of chimerautils, the port of the FreeBSD userland to Linux
maintained by the Chimera Linux project. It is the source of the FreeBSD
tools that Curve Linux uses in place of the GNU diffutils, patch, gzip, grep,
findutils, awk and parts of GNU coreutils.

The fork exists so that Curve's changes to chimerautils live in one
repository, as commits, instead of a patch series applied to a release
tarball at build time.

Relation to chimerautils
========================

* The fork starts at the upstream tag ``v15.1.2`` (commit ``6937121c``,
  FreeBSD 15.1-RELEASE sources). The first commit of credere is that tree
  unchanged.
* The upstream repository is https://github.com/chimera-linux/chimerautils.
  It is configured as the ``upstream`` remote of the fork. Changes from
  upstream are merged or rebased by hand when Curve updates.
* Upstream's ``LICENSE`` (BSD-2-Clause for the custom tools and glue, BSD
  terms for the FreeBSD code) and ``COPYRIGHT`` are kept as they are, and
  upstream's source files keep their own notices.
* Curve's changes are licensed under 0BSD (``COPYING``). Every file added by
  the fork carries ``SPDX-License-Identifier: 0BSD``; a change to an existing
  upstream file does not alter that file's notice.

Subset that Curve builds
========================

Curve builds a subset of the tree. Programs that are not listed here are not
built, packaged or used by Curve.

.. list-table::
   :header-rows: 1
   :widths: 14 86

   * - Phase
     - Programs
   * - 2
     - ``diff``, ``diff3``, ``sdiff``, ``cmp``, ``patch``, ``gzip`` with its
       links (``gunzip``, ``gzcat``, ``zcat``, ``uncompress``), the ``z*``
       scripts (``gzexe``, ``zdiff``, ``zforce``, ``zmore``, ``znew``,
       ``zgrep``) and their links (``zcmp``, ``zless``, ``zegrep``,
       ``bzgrep``, ``xzdiff`` and the like)
   * - 3
     - ``grep`` with ``egrep`` and ``fgrep``, ``find``, ``xargs``, ``sort``,
       ``awk``, ``join``, ``unexpand``, ``pathchk``, ``stdbuf`` and
       ``libstdbuf.so``

Building
========

The whole tree builds as upstream's does. It needs ``meson``, ``ninja``,
``flex``, ``byacc`` or ``bison``, ``libxo`` and ``libacl``, and optionally
``ncurses``, ``libedit`` and OpenSSL; see ``README.md``::

    meson setup build
    ninja -C build

The subset that Curve uses is built with the option ``subset``::

    meson setup build --prefix=/opt/curve --libdir=lib --buildtype=plain \
        -Dsubset=curve -Dinstall-lib=false
    ninja -C build
    DESTDIR=/stage meson install -C build

The subset needs a C compiler, ``meson``, ``ninja``, ``byacc`` (found as
``byacc``; Bison is never called in a subset build), and zlib, bzip2, liblzma
and zstd for ``gzip``. It needs none of ``libacl``, ``libxo``, ``flex``, a C++
compiler, ``ncurses``, ``libedit`` or OpenSSL, and ignores the options for
them. ``--libdir=lib`` matters: ``stdbuf`` is built with the absolute path of
``libstdbuf.so`` (``PREFIX/LIBDIR/libstdbuf.so``) as the library to preload.

Why an option
-------------

The subset could have been a second meson file that replaces ``meson.build``
at build time, as Curve's Phase 2 and Phase 3 build scripts did before the
fork. An option was chosen instead:

* There is one ``meson.build``. Nothing is copied over it, so a plain
  ``meson setup`` of the tree and a ``-Dsubset=curve`` one read the same
  files, and the subset cannot drift away from the code it builds.
* With the default ``-Dsubset=all`` the build is upstream's: the set of
  build targets and the options are the same as in v15.1.2 (168 targets in
  both, checked by comparing ``meson introspect`` output).
* The differences are small and sit next to the lines they change, so
  merging a later upstream release shows a conflict only where upstream
  changed those lines. A duplicate meson file would have copied upstream's
  definitions (compiler flags, the generator for ``byacc``, the include
  directories) and needed the same changes made twice.

What the option changes
-----------------------

``subset=curve`` differs from the full build as follows.

* Only the programs of the table above are built: the subdirectories
  ``awk``, ``grep``, ``patch``, ``gzip``, ``libstdbuf``, ``diffutils`` and
  ``findutils`` (without ``locate``) of ``src.freebsd``, and from
  ``coreutils`` the programs ``join``, ``pathchk``, ``sort``, ``stdbuf`` and
  ``unexpand``. ``src.custom``, ``dbcompat`` and ``libmp`` are not built.
* ``libacl``, ``libxo`` and ``flex`` are not required, no C++ compiler is
  looked for, and ``byacc`` is required.
* The compat copy of ``strftime`` is not compiled: ``strftime_bsd`` is
  defined as ``strftime`` for the whole build, so ``diff`` and ``find``
  call the C library. See the license note below.
* Install layout: ``zgrep`` and its links are installed without ``rgrep``,
  the ``zstdgrep`` family (the zstd package owns these names) and the manual
  page links of the ``zgrep`` family (``zgrep.1`` is the one page);
  ``bzmore``, ``bzless``, ``lzmore``, ``lzless``, ``xzmore``, ``xzless`` and
  ``uncompress`` are installed as links to ``zmore`` and ``gzip``;
  ``unexpand.1`` is a copy of ``expand.1`` instead of a link to it, because
  ``expand`` is not built.

Version output
==============

Every program that the subset builds prints one line for ``--version``, on
standard output, and exits with status 0::

    NAME (credere) VERSION

``NAME`` is the name that the program was run under (``egrep`` for the link
to ``grep``, ``gunzip`` for the link to ``gzip``). ``VERSION`` is the version
of the upstream release that the tree is based on, ``15.1.2`` as ``project()``
in ``meson.build`` holds it, plus the suffix ``-curve``: ``15.1.2-curve``.
``meson.build`` builds the string from ``meson.project_version()`` and passes
it as ``CREDERE_VERSION`` to the C compiler and, for the scripts, as
``@CREDERE_VERSION@``. A merge of a later upstream release changes the
``project()`` line and so the version, with no further edit. The line has no
copyright text after it.

The programs that print it are ``awk`` (also as ``-version``), ``grep`` (with
``egrep`` and ``fgrep``, ``-V`` too), ``find``, ``xargs``, ``sort``, ``join``,
``unexpand``, ``pathchk``, ``stdbuf``, ``diff``, ``diff3``, ``sdiff``,
``cmp``, ``patch`` (``-v`` too), ``gzip`` and its links (``-V`` too), and the
scripts ``zdiff``, ``zforce``, ``zmore``, ``znew``, ``gzexe`` and ``zgrep``
with their links. The earlier output named the BSD program (``grep (BSD grep,
GNU compatible) 2.6.0-FreeBSD``, ``sort 2.3-FreeBSD``, ``awk version
20250804``, ``FreeBSD gzip 20190107`` on standard error).

``--version`` is meant for a person and for a check that a program is the
right one. A script that tests the output for the word ``GNU`` does not find
it. Of the scripts that read the output, in the sources that Curve builds:

* The ``configure`` scripts of autoconf (``AC_PROG_GREP`` and the like) take
  a ``grep`` whose ``--version`` has the word ``GNU`` at once, and test any
  other with a line of 20 KB that ``-e 'GREP$'`` has to find. The earlier
  line of ``grep`` (``BSD grep, GNU compatible``) was taken at once; this
  line is tested, and ``grep`` passes the test.
* ``version-check.sh`` of Linux From Scratch takes the first number of the
  line, ``15.1.2``, which satisfies every minimum it names. ``sort`` gave
  ``2.3`` before and did not satisfy the minimum for Coreutils. Its test
  that ``awk`` is GNU Awk fails, as it did.
* The ``pot-update`` rule of the ``po`` directories of gettext tests ``find
  --version`` for ``GNU`` and uses ``grep`` when it is not found; the maintainer
  targets of ``maint.mk`` (``syntax-check``) test ``$(AWK) --version`` the
  same way. No build uses them.

``include/credere-version.h`` holds the one function-like macro that prints
the line. It is new and 0BSD.

Changes from upstream
=====================

Each change is one commit; its message says what was changed and why.
Commits are listed here by their subject, in groups and in order within a
group.

Fork

* Add COPYING and docs/credere.rst.

Phase 2 programs (diff, diff3, sdiff, cmp, patch, gzip)

* patch: no backup files unless -b is given.
* diff3, sdiff, zgrep, gzexe: find the Curve tools. The programs call each
  other by absolute path; the paths are ``/opt/curve/bin``, Curve's install
  prefix. A build for another prefix has to change them.
* patch: remove files that the patch header says do not exist.
* patch: ignore file names from the patch that leave the directory.
* patch: accept --binary.
* cmp: do not report EOF when -n stops the comparison.
* diff: replace ``xmalloc.c`` and ``xmalloc.h`` with new 0BSD files.
* patch: replace ``backupfile.c`` and ``backupfile.h`` with new 0BSD files.

Phase 3 programs (find, sort, grep, xargs, stdbuf, pathchk)

* find: remove ACL support, so that find does not link libacl and libattr
  (both LGPL).
* find: GNU primaries and ``-printf`` directives.
* sort: ``-R`` without OpenSSL, so that sort does not link libcrypto.
* grep: GNU options and messages.
* xargs: GNU exit statuses, empty input and options.
* stdbuf: stop option parsing at the command.
* grep: ``-F`` matches after a NUL byte in a line; in a binary file a NUL
  byte ends a line, as in GNU grep, and ``-w`` takes a NUL byte for a
  character that is not part of a word.
* pathchk: an empty name is an error with or without ``-p`` and ``-P``, and
  ``-p`` accepts a component that starts with ``-`` (only ``-P`` rejects it).
* xargs: ``-I`` has no limit of 255 bytes for a replaced argument. Without
  ``-S`` the limit is the size of the command line (128 KiB unless ``-s``
  gives another size), as in GNU xargs; ``-S`` still sets an explicit limit.
  The messages are ``argument line too long`` and ``command too long``.
* grep: the empty pattern (``-e ''``) with ``-w`` matches where no word
  character is on either side, and with ``-v -c`` and no ``-w`` or ``-x``
  (or an empty ``-f`` file) ends at once with status 1 and no count, as GNU
  grep does. ``-c`` gives way to ``-l`` and ``-L``, ``-v -o`` prints
  nothing, ``-m 0`` reads nothing, ``-q`` stops at the first match, and
  ``-o`` and ``--color`` show the matches of the other patterns when an
  empty pattern is given. A directory is an error (``grep: d: Is a
  directory``, status 2, no message with ``-s``) and counts as a file with no
  line. The messages for ``-d``, ``-A``, ``-C`` and ``-m`` with a bad
  argument and the usage text for a bad option are those of GNU grep.
* find: the ``,`` operator (lowest precedence, below ``-o``), ``-fls`` and
  ``-files0-from`` (start points as NUL-ended names in a file, or ``-`` for
  standard input; no start point may be on the command line). ``-help``,
  ``--help`` and ``-version`` as well as ``--version``. ``-ls`` and ``-fls``
  print the link count in three columns and escape the name as GNU find does
  (space, backslash, control characters and bytes above 0x7e). ``-fprint``,
  ``-fprint0``, ``-fprintf`` and ``-fls`` share the stream of a file that is
  named twice, and ``/dev/stdout`` and ``/dev/stderr`` are the streams of
  find itself. In the default regular expression syntax a dot does not match
  a newline in a file name (the POSIX types do match it). The messages are
  those of GNU find (``unknown predicate``, ``missing argument to``,
  ``paths must precede expression``, the quoted names in the messages of a
  missing file) and ``-printf`` prints an unknown directive as it is, with a
  warning.
* xargs: ``--show-limits`` and ``--process-slot-var``. A line that ends with
  a blank goes on in the next one for ``-L``, and an empty line or one of
  blanks is no line. With ``-I`` the blanks of a line stay in the argument
  (only leading ones are dropped) and a line with no argument runs nothing.
  ``-x`` needs no ``-n``. ``-p`` ends with status 1 if ``/dev/tty`` cannot be
  opened, and ``-o`` gives status 125 for it (the command ends with a
  signal), as GNU xargs does. ``-I``, ``-L`` and ``-n`` replace each other
  with a warning, the last one wins. A backslash at the end of the input is
  dropped. ``--help`` and the messages (``unmatched single quote``, ``cannot
  fit single argument``, ``invalid number``, ``Try 'xargs --help'``,
  ``terminated by signal``) are those of GNU xargs.
* join: ``-i``, ``-j`` (which names one field for both files; the historic
  ``-j1`` and ``-j2`` and a bare ``-a`` are gone), ``-o auto``, ``-z``,
  ``--check-order``, ``--nocheck-order`` and ``--header`` (long forms
  ``--ignore-case`` and ``--zero-terminated``). The files are read as GNU
  join reads them: a set of lines is gathered when two lines match, so
  ``--check-order`` ends before the pair of that set is written, and
  without either option a file that is not sorted is reported once, after a
  line with no pair has been seen, and join exits with 1 at the end.
  ``-a`` and ``-v`` can be given together. The messages are those of GNU
  join (``invalid field number``, ``incompatible join fields``, ``missing
  operand``).

Version string

* All programs: ``--version`` prints ``NAME (credere) VERSION`` (see
  `Version output`_).

License cleanup

* xargs: replace ``strnsubst.c`` with a new 0BSD file. The original carries
  a notice of its own that is not on Curve's list of licenses.

Build

* meson: add the ``subset`` option (above).

``import-src.sh`` and ``patches/src.freebsd.patch`` are upstream's tools for
importing a new FreeBSD release. They are not used for the changes above,
which are commits to the tree; an import would overwrite them, so a release
is merged from upstream's repository instead.

Licenses
========

Curve's own changes and files are 0BSD (``COPYING``). The rest of the tree
keeps the notices it has. The files that the subset builds fall in these
groups.

BSD-2-Clause and BSD-3-Clause
    Most of the FreeBSD, NetBSD and OpenBSD code: ``grep``, ``find`` (except
    ``getdate.y``), ``xargs`` (except ``strnsubst.c``), ``sort``, ``join``,
    ``pathchk``, ``stdbuf``, ``unexpand``, ``gzip``, ``cmp``, most of
    ``diff``, ``libstdbuf`` and the compat and util libraries. Some files
    have a notice without an SPDX line but with the same conditions.

BSD-2-Clause glue
    ``src.compat/b64.c``, ``err.c``, ``reallocf.c``, ``strlfuncs.c`` and
    ``strtonum.c``, and the header ``src.freebsd/include/rpmatch.h``, have no
    notice of their own. Upstream's ``LICENSE`` says that custom glue code
    has always been BSD-2-Clause, and these files are covered by that
    statement.

Lucent Technologies notice (awk)
    Every source file of ``awk`` (``src.freebsd/awk``) carries the Lucent
    Technologies 1997 permission notice, which has no exact SPDX identifier
    (it is HPND-style); the text is in ``src.freebsd/awk/LICENSE``. It
    allows use, copying, modification and distribution without fee if the
    copyright and permission notices stay, and forbids the use of the name
    of Lucent or its entities in advertising or publicity without written
    permission. It is accepted for ``awk`` (Curve ADR 0014).

Caldera notice (diff, diff3)
    ``diff/diffreg.c`` and ``diff3/diff3.c`` carry the Caldera International
    license of 2001, which adds to the two BSD conditions an advertising
    condition (advertising that mentions features or use of the software
    must acknowledge Caldera International) and a ban on endorsement with
    the owner's name; parts of the same files have University of California
    BSD-3-Clause notices. It is accepted for these two files and for nothing
    else (Curve ADR 0026). The advertising condition applies to advertising
    that names ``diff`` or ``diff3``.

Larry Wall notice (patch)
    ``patch/patch.c``, ``pch.c``, ``inp.c``, ``util.c``, the headers
    ``common.h``, ``inp.h``, ``pch.h`` and ``util.h``, and ``patch.1``
    carry Larry Wall's 1986 notice, which is the one-condition BSD license
    (SPDX ``BSD-1-Clause``). It is accepted for these files (Curve
    ADR 0026).

Public domain
    ``find/getdate.y`` (the date parser: "in the public domain and has no
    copyright"), the files of ``sdiff`` ("Public domain"),
    ``patch/pathnames.h`` (placed in the public domain by Todd C. Miller)
    and ``src.compat/signames.c``. byacc, which generates
    the parsers of ``awk`` and ``find`` and is needed only to build, is also
    in the public domain; the generated parsers contain its skeleton and no
    Bison text.

0BSD
    The files that replace upstream's: ``diff/xmalloc.c`` and ``xmalloc.h``,
    ``patch/backupfile.c`` and ``backupfile.h``, and
    ``xargs/strnsubst.c``. The first four replace files with notices that
    Curve does not accept; ``strnsubst.c`` replaces a file whose notice is
    not on Curve's list. All five were written without reading the files
    they replace.

BSD-4.3-Tahoe (``src.freebsd/compat/strftime.c``), not linked
    ``strftime.c`` has the four-clause BSD notice with an acknowledgement
    clause ("acknowledge that the software was developed by the University
    of California, Berkeley"). It stays in the tree, because the full build
    uses it for ``strftime_bsd`` in programs such as ``date``, ``ls``, ``who``
    and ``stat``. The subset does not use it: with ``-Dsubset=curve`` the
    file is not compiled, and ``strftime_bsd`` is defined as ``strftime``
    for the whole build, so that ``diff`` (``diffreg.c``) and ``find``
    (``ls.c``) call the C library. To verify that it is not linked, from the
    build directory of a subset build:

    * ``ninja -C build -t targets all | grep strftime`` prints nothing: no
      object file is built from it, and the static library ``libcompat.a``
      has no member of that name (``ar t build/src.freebsd/compat/libcompat.a
      | grep strftime``).
    * ``readelf -Ws --dyn-syms`` (or ``nm -D``) of each installed program
      shows no symbol ``strftime_bsd``; ``strings -a`` finds no text of the
      acknowledgement clause in them.
    * Linking fails if a subset program ever refers to ``strftime_bsd``
      without the definition, because the function does not exist then.

    A build with ``-Dsubset=all`` links the file into the programs that call
    ``strftime_bsd``. It is not part of what Curve ships.

Files that the subset builds contain no GPL, LGPL or AGPL notice.
Of the libraries, the programs link only the C library, ``libm`` (``awk``,
``diff``) and, for ``gzip``, zlib, bzip2, liblzma and zstd.
