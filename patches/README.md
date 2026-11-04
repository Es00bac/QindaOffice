<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Build-time upstream patches

`qxlsx-sparse-sheet-data.patch` patches the pinned MIT-licensed QXlsx
1.5.1 submodule (`4e82d6c`). D-148 applies it to a build-tree copy of
`xlsxworksheet.cpp` through `cmake/qxlsx_sparse.cmake`; the upstream checkout
stays pristine. Configuration requires the system `patch` command and fails
with the patch output if a future source revision no longer matches. Repeated
configuration preserves an unchanged generated source's timestamp.

The patch derives row spans from stored cells and comments, using the same
zero-based blocks of sixteen rows as the row writer. It writes only occupied,
formatted or commented rows and their stored cells, in sorted coordinate order.
This removes the bounding-rectangle scan that made a sheet with A1 and
XFD1048576 take minutes to save. `tst_calc_io_sparse` checks those edges,
sixteen-row span boundaries, ordering, blank formatted cells, formatted rows
and two schema-validated save/read cycles under a 30-second test timeout.

Reassess the patch when updating QXlsx and remove it when upstream supplies
equivalent behavior. No QXlsx library or patched source is installed separately.
