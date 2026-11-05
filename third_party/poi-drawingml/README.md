<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Vendored DrawingML preset definitions

`presetShapeDefinitions.xml` is an unmodified resource from Apache POI commit
`7f4d36854109efa17152b27a5fb1b2c7d842c314`:

https://github.com/apache/poi/blob/7f4d36854109efa17152b27a5fb1b2c7d842c314/poi/src/main/resources/org/apache/poi/sl/draw/geom/presetShapeDefinitions.xml

SHA-256: `4a762444d8d85876881c02a5b1dedf6f73006fcd8acb7b4e393435615b37c780`.
The upstream LICENSE and NOTICE from that commit are retained alongside it.
The original XML has no added header so its bytes remain verifiable. This is
vendored data, exempt from local source-file size/header conventions.

The resource describes all 187 ECMA DrawingML shape presets. `office_ooxml`
embeds it through Qt resources and evaluates it offline. No POI Java code or
runtime is included. Adjustments, dependent guides, path layers and text bounds
are interpreted by the suite's own shared geometry evaluator.
