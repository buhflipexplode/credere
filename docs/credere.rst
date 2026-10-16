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

The upstream build is unchanged at this point in the history. It needs
``meson``, ``ninja``, ``flex``, ``byacc`` or ``bison``, ``libxo`` and
``libacl``, and optionally ``ncurses``, ``libedit`` and OpenSSL; see
``README.md``::

    meson setup build
    ninja -C build

Changes from upstream
=====================

Each change is one commit; its message says what was changed and why. The
list of changes is completed with the last commit of the series that
introduced this file.
