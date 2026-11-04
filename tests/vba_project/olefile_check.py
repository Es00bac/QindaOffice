# SPDX-License-Identifier: GPL-3.0-or-later
# An independent MS-CFB reader for tst_vba_project (M114, D-131): python's
# olefile (dev-python/olefile) opens a compound file QindaOffice wrote and
# prints every stream as "path<TAB>size<TAB>sha1", one per line, sorted.
# The test compares that listing with what it wrote. Run with python3 -I.
import hashlib
import sys

import olefile


def main() -> int:
    if not olefile.isOleFile(sys.argv[1]):
        print("not an OLE file")
        return 2
    with olefile.OleFileIO(sys.argv[1]) as ole:
        rows = []
        for entry in ole.listdir(streams=True, storages=False):
            path = "/".join(entry)
            data = ole.openstream(entry).read()
            rows.append(f"{path}\t{len(data)}\t{hashlib.sha1(data).hexdigest()}")
        for row in sorted(rows):
            print(row)
    return 0


if __name__ == "__main__":
    sys.exit(main())
