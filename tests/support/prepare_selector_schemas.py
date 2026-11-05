#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Add Microsoft's selector schema type closures to an existing ECMA directory.

Sources are MS-XLSX sections 5.2/5.3/5.4/5.7. Microsoft publishes internal
schema filenames and places common simple types in its `x` schema. This tool
changes only those import locations/type namespace aliases to the public ECMA
Transitional package, retaining the selected declarations and their transitive
local dependencies. It does not install software or alter the base schemas.
"""
import argparse
import copy
import html
from pathlib import Path
import re
from urllib.request import urlopen
import xml.etree.ElementTree as ET

XS = "http://www.w3.org/2001/XMLSchema"
S = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
C = "http://schemas.openxmlformats.org/officeDocument/2006/sharedTypes"
R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
A = "http://schemas.openxmlformats.org/drawingml/2006/main"
X14 = "http://schemas.microsoft.com/office/spreadsheetml/2009/9/main"
X15 = "http://schemas.microsoft.com/office/spreadsheetml/2010/11/main"
XR10 = "http://schemas.microsoft.com/office/spreadsheetml/2016/revision10"
BASE = "https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/"
SOURCES = {
    "x14": "0a377581-c743-4ace-bfcd-22f359e70165",
    "x15": "e42bbfd7-2a3d-4308-a4f3-30313fc506b9",
    "slicer": "8ccfc6ad-cdae-4ac6-9643-17d999d1a7e6",
    "timeline": "c4febed7-8f37-443b-b83d-668ffd09d082",
}
ET.register_namespace("xsd", XS)

def source(key, cache):
    path = cache / (key + ".xsd")
    if not path.exists():
        page = urlopen(BASE + SOURCES[key], timeout=30).read().decode()
        code = re.search(r"<pre[^>]*>(.*?)</pre>", page, re.S)
        if not code:
            raise ValueError("Microsoft page contains no schema block: " + key)
        path.write_text(html.unescape(re.sub(r"<[^>]*>", "", code.group(1))).replace("\xa0", " "))
    return ET.fromstring(path.read_text().strip())

def closure(root, names):
    declarations = {node.get("name"): node for node in root if node.get("name")}
    queue, selected = list(names), set()
    while queue:
        name = queue.pop()
        if name in selected:
            continue
        node = declarations[name]
        selected.add(name)
        for child in node.iter():
            for attribute in ("type", "base", "ref"):
                value = child.get(attribute, "")
                if value and ":" not in value and value in declarations:
                    queue.append(value)
    return [copy.deepcopy(node) for node in root if node.get("name") in selected]

def write(path, namespace, nodes, imports):
    head = (f'<xsd:schema xmlns:xsd="{XS}" xmlns="{namespace}" targetNamespace="{namespace}" '
            f'elementFormDefault="qualified" xmlns:x="{S}" xmlns:s="{C}" xmlns:r="{R}" '
            f'xmlns:a="{A}" xmlns:x14="{X14}" xmlns:x15="{X15}" xmlns:xr10="{XR10}">')
    body = "".join(f'<xsd:import namespace="{ns}" schemaLocation="{file}"/>' for ns, file in imports)
    for node in nodes:
        for child in node.iter():
            for name, value in list(child.attrib.items()):
                if value in ("x:ST_Xstring", "x:ST_Guid"):
                    child.set(name, value.replace("x:", "s:", 1))
        body += ET.tostring(node, encoding="unicode")
    path.write_text('<?xml version="1.0" encoding="UTF-8"?>\n' + head + body + "</xsd:schema>\n")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("schema_directory", type=Path)
    parser.add_argument("--source-cache", type=Path, default=Path("/tmp/qinda-selector-schema-sources"))
    args = parser.parse_args()
    dest, cache = args.schema_directory, args.source_cache
    if not (dest / "sml.xsd").is_file():
        parser.error("schema_directory must contain the public ECMA Transitional schemas")
    cache.mkdir(parents=True, exist_ok=True)
    roots = {key: source(key, cache) for key in SOURCES}
    common = [(S, "sml.xsd"), (C, "shared-commonSimpleTypes.xsd"), (R, "shared-relationshipReference.xsd"), (XR10, "selector-revision10.xsd")]
    write(dest / "selector-x14.xsd", X14, closure(roots["x14"], ["slicerCacheDefinition", "slicers", "slicerCaches", "slicerList", "slicerStyles", "dxfs", "pivotCacheDefinition"]), common + [(X15, "selector-x15.xsd")])
    write(dest / "selector-x15.xsd", X15, closure(roots["x15"], ["timelineCacheDefinition", "timelines", "timelineCacheRefs", "timelineRefs", "timelineCachePivotCaches", "timelinePivotCacheDefinition", "tableSlicerCache", "slicerCacheHideItemsWithNoData", "slicerCachePivotTables", "timelineStyles", "dxfs", "slicerCaches"]), common + [(X14, "selector-x14.xsd")])
    uid = ET.Element("{" + XS + "}attribute", {"name": "uid", "type": "s:ST_Guid"})
    write(dest / "selector-revision10.xsd", XR10, [uid], [(C, "shared-commonSimpleTypes.xsd")])
    for key in ("slicer", "timeline"):
        root = roots[key]
        write(dest / ("selector-drawing-" + key + ".xsd"), root.get("targetNamespace"),
              [copy.deepcopy(node) for node in root if node.tag != "{" + XS + "}import"],
              [(A, "dml-main.xsd"), (R, "shared-relationshipReference.xsd")])
    for path in sorted(dest.glob("selector-*.xsd")):
        print(path)

if __name__ == "__main__":
    main()
