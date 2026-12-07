# MCOimg v4 test vectors

`tests/mco4_vectors.tsv` (run by `make test`) comes from upstream's own Dart
codec: [HDDen/meshcore-open](https://github.com/HDDen/meshcore-open)'s
`lib/helpers/mcoimg_v4_codec.dart` (MIT License, Copyright (c) 2025 zjs81).
`bin/gen.dart` builds random documents with upstream's model, encodes them
with upstream's encoder, damages copies of them, and prints what upstream's
decoder made of each, so the Visor's decoder can be compared line by line.
It does the same for MCOtxt, the text inside text figures: random texts
encoded by upstream's MCOtxt codec and damaged copies, plus streams built by
hand for what the encoder never writes (the extended language header, odd
UTF-8, every control).

The app's Flutter and crypto imports are stood in for by `shims/`: the codec
only needs a colour type from them.

To make new vectors (needs the Dart SDK and the gh CLI):

```sh
cd tools/mco4_vectors
python3 fetch.py                 # upstream's files at the commit the port follows, into lib/
dart pub get
dart run bin/gen.dart 11 200 250 2>/dev/null > ../../tests/mco4_vectors.tsv
```

For a bigger offline run, make a few thousand documents with other seeds and
give the file to the test: `build/test_mco4 big.tsv`. Lines are
`kind<TAB>text<TAB>status<TAB>dump`; kind is `doc` or `mut` (damaged), or
`txt` for an MCOtxt stream (`<bits>:<hex>`, its bits in the order a v4 body
holds them, and the text as code points); status is `OK`, `INVALID` or
`UNSUPPORTED`.

`tests/mco4_encoded.tsv` holds the other direction: 600 random sketches
written by the Visor's encoder (`src/mco4_enc.c`), with what upstream's
decoder made of each. The test checks that every one still encodes to the
same text and that upstream read it as the Visor does. After a deliberate
change to the encoder, make it again from `palm-client`:

```sh
cc -std=c99 -Isrc -o /tmp/test_mco4 tests/test_mco4.c src/mco4.c src/mco4_draw.c \
   src/mco4_enc.c src/mcoimg.c src/mcotxt.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
/tmp/test_mco4 --encoded | (cd tools/mco4_vectors && dart run bin/gen.dart check 2>/dev/null) \
   > tests/mco4_encoded.tsv
```

Every line's status must be `OK`.

`tools/mcotxt_tables.py` makes `src/mcotxt_tab.h`, the MCOtxt language
models, from the same `lib/`.
