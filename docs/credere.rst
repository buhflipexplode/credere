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

Changes from upstream
=====================

Each change is one commit; its message says what was changed and why. The
list of changes is completed with the last commit of the series that
introduced this file.
