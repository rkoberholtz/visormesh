# Credits

VisorMesh builds on other people's open source work and public data. This page lists what was used, where it came from and its licence.

## The look of the app: MeshTerm

The app's screens take inspiration from [MeshTerm](https://meshterm.net), a MeshCore client for the terminal.

## MCOimg pictures and MCOtxt: meshcore-open

The MCOimg picture decoder (`palm-client/src/mcoimg.c`) follows the MCOimg v3 reference and its JavaScript codec in [HDDen/meshcore-open](https://github.com/HDDen/meshcore-open). Its palette greys (`palm-client/src/mcoimg_tab.h`) and test fixtures (`palm-client/tests/mcoimg_fixtures.h`) are generated from that repository's files by `palm-client/tools/mcoimg_tables.py`. The MCOimg v4 decoder and drawing (`palm-client/src/mco4.c`, `palm-client/src/mco4_draw.c`) are ported from the same repository's Dart codec and painter, and their test vectors (`palm-client/tests/mco4_vectors.tsv`) are made by that codec (`palm-client/tools/mco4_vectors/`). The MCOtxt text decoder (`palm-client/src/mcotxt.c`) is ported from its MCOtxt codec, and its language models (`palm-client/src/mcotxt_tab.h`) are generated from that repository's model files by `palm-client/tools/mcotxt_tables.py`. MIT License, Copyright (c) 2025 zjs81.

## sq1 songs: meshseq

The sq1 song decoder (`palm-client/src/sq1.c`) follows SPEC.md and the reference decoder in [gurton-thego/meshseq](https://github.com/gurton-thego/meshseq). Its test vectors (`palm-client/tests/sq1_vectors.h`) are generated from that repository's `test-vectors.json` by `palm-client/tools/sq1_vectors.py`. MIT License, Copyright (c) 2026 gurton-thego.

## Maps

Local maps are made from OpenStreetMap data, © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.

The world map is made from [Natural Earth](https://www.naturalearthdata.com), which is in the public domain.
