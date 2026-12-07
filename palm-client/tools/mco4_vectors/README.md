# MCOimg v4 test vectors

`tests/mco4_vectors.tsv` (run by `make test`) comes from upstream's own Dart
codec: [HDDen/meshcore-open](https://github.com/HDDen/meshcore-open)'s
`lib/helpers/mcoimg_v4_codec.dart` (MIT License, Copyright (c) 2025 zjs81).
`bin/gen.dart` builds random documents with upstream's model, encodes them
with upstream's encoder, damages copies of them, and prints what upstream's
decoder made of each, so the Visor's decoder can be compared line by line.

The app's Flutter and crypto imports are stood in for by `shims/`: the codec
only needs a colour type from them.

To make new vectors (needs the Dart SDK and the gh CLI):

```sh
cd tools/mco4_vectors
python3 fetch.py                 # upstream's files at the commit the port follows, into lib/
dart pub get
dart run bin/gen.dart 11 200 2>/dev/null > ../../tests/mco4_vectors.tsv
```

For a bigger offline run, make a few thousand documents with other seeds and
give the file to the test: `build/test_mco4 big.tsv`. Lines are
`kind<TAB>text<TAB>status<TAB>dump`; kind is `doc` or `mut` (damaged),
status is `OK`, `INVALID`, `UNSUPPORTED` or `TEXT` (upstream couldn't read a
text figure's MCOtxt, which the Visor doesn't read).
