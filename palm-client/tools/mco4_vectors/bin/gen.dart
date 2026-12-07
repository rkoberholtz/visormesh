// Differential vectors for the Visor's MCOimg v4 decoder, from upstream's own codec.
// Usage: dart run bin/gen.dart <seed> <documents> [<texts>]
//    or: dart run bin/gen.dart check < lines  (each kind<TAB>text, decoded upstream)
// Prints TSV lines: kind text status [dump]
//   kind: doc (an encoded document) or mut (a damaged one)
//   status: OK, INVALID, UNSUPPORTED
// then, with <texts>, MCOtxt streams on their own (kind txt, encoded by upstream, some damaged):
//   txt <bitLength>:<hex bytes, bits in v4's order> status <runes>
import 'dart:io';
import 'dart:typed_data';

import 'package:meshcore_open/MCOtxt/mcotxt.dart';
import 'package:meshcore_open/helpers/mcoimg_dynamic_palettes.dart';
import 'package:meshcore_open/helpers/mcoimg_palette.dart';
import 'package:meshcore_open/helpers/mcoimg_types.dart';
import 'package:meshcore_open/helpers/mcoimg_v4_codec.dart';
import 'package:meshcore_open/helpers/mcoimg_v4_model.dart';

int _seed = 1;
int rnd(int n) {
  _seed = (_seed * 1664525 + 1013904223) & 0xffffffff;
  return ((_seed / 4294967296) * n).floor();
}

bool chance(int n) => rnd(n) == 0;

const _alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'
    '!#\$%&()*+,./:;<=>?@[]^_`{|}~"';

String base91(List<int> data) {
  var b = 0, n = 0;
  final out = StringBuffer();
  for (final byte in data) {
    b |= byte << n;
    n += 8;
    if (n > 13) {
      var v = b & 8191;
      if (v > 88) {
        b >>= 13;
        n -= 13;
      } else {
        v = b & 16383;
        b >>= 14;
        n -= 14;
      }
      out.write(_alphabet[v % 91]);
      out.write(_alphabet[v ~/ 91]);
    }
  }
  if (n > 0) {
    out.write(_alphabet[b % 91]);
    if (n > 7 || b > 90) out.write(_alphabet[b ~/ 91]);
  }
  return out.toString();
}

int profileSize(PaletteProfile p) => p.isDynamic
    ? MCOImageDynamicPalette.indicesFor(p).length
    : MCOImagePalette.colorsFor(p).length;

// Profile ref -> the colour value documents and layers carry (global index for dynamic profiles).
int colourOf(PaletteProfile p, int ref) =>
    p.isDynamic ? MCOImageDynamicPalette.globalIndexForProfileColorId(p, ref) : ref;

int refOf(PaletteProfile p, int colour) =>
    p.isDynamic ? MCOImageDynamicPalette.profileColorIdForGlobalIndex(p, colour)! : colour;

late int W, H, mx, my;
late PaletteProfile profile;
late List<int> palette;

int margin(int size) => MCOImageV4Codec.coordinateMarginForCanvasSize(size);
int cx() => rnd(W + 2 * mx) - mx;
int cy() => rnd(H + 2 * my) - my;
bool inX(int x) => x >= -mx && x < W + mx;
bool inY(int y) => y >= -my && y < H + my;
bool ok(MCOImageV4Figure f) {
  bool q(MCOImageV4Point v) => inX(v.x) && inY(v.y);
  switch (f) {
    case MCOImageV4Dot(:final point): return q(point);
    case MCOImageV4Line(:final start, :final end): return q(start) && q(end);
    case MCOImageV4Rect(:final first, :final second, :final third): return q(first) && q(second) && q(third);
    case MCOImageV4Ellipse(:final first, :final second, :final third): return q(first) && q(second) && q(third);
    case MCOImageV4Path(:final points): return points.every(q);
    case MCOImageV4Wave(:final start, :final end): return q(start) && q(end);
    case MCOImageV4Text(:final origin): return q(origin);
    case MCOImageV4RasterLayer(:final x, :final y): return inX(x) && inY(y);
    case MCOImageV4Group(:final figures): return figures.every(ok);
  }
}

MCOImageV4Point pt() => MCOImageV4Point(cx(), cy());

MCOImageV4Point near(MCOImageV4Point p, int r) {
  for (var i = 0; i < 20; i++) {
    final q = MCOImageV4Point(p.x + rnd(2 * r + 1) - r, p.y + rnd(2 * r + 1) - r);
    if (inX(q.x) && inY(q.y)) return q;
  }
  return p;
}

int? colour({int nullOneIn = 3}) => chance(nullOneIn) ? null : rnd(palette.length);

MCOImageV4Style style({bool needStroke = false}) {
  final maxWidth = W > H ? W : H;
  final width = chance(2) ? 1 : 1 + rnd(chance(4) ? maxWidth : (maxWidth < 6 ? maxWidth : 6));
  return MCOImageV4Style(
    fillColor: colour(nullOneIn: 2),
    strokeColor: needStroke ? rnd(palette.length) : colour(),
    strokeWidth: width,
  );
}

MCOImageV4Figure? area(MCOImageV4Style s, bool ellipse) {
  final a = pt();
  MCOImageV4Point b, c;
  switch (chance(3) ? 1 : rnd(3)) {
    case 0: // axis aligned
      b = chance(2) ? pt() : near(a, 6);
      c = chance(2) ? MCOImageV4Point(a.x, b.y) : MCOImageV4Point(b.x, a.y);
    case 1: // depth form: an integer chord length
      const triples = [[1, 0], [0, 1], [3, 4], [4, 3], [6, 8], [5, 12], [2, 0], [0, 4]];
      final t = triples[rnd(triples.length)];
      final k = 1 + rnd(chance(2) ? 3 : 8);
      final dx = t[0] * k * (chance(2) ? 1 : -1), dy = t[1] * k * (chance(2) ? 1 : -1);
      b = MCOImageV4Point(a.x + dx, a.y + dy);
      final len = (dx * dx + dy * dy);
      var l = 0;
      while (l * l < len) l++;
      final depth = (1 + rnd(chance(2) ? 6 : 24)) * (chance(2) ? 1 : -1);
      final nx = (a.x + b.x) * l - 2 * dy * depth, ny = (a.y + b.y) * l + 2 * dx * depth;
      if (nx % (2 * l) != 0 || ny % (2 * l) != 0) {
        c = near(a, 5);
      } else {
        c = MCOImageV4Point(nx ~/ (2 * l), ny ~/ (2 * l));
      }
    default:
      b = near(a, chance(2) ? 6 : 40);
      c = near(b, 6);
  }
  if (!inX(b.x) || !inY(b.y) || !inX(c.x) || !inY(c.y)) return null;
  if (a == b || a == c || b == c) return null;
  return ellipse
      ? MCOImageV4Ellipse(first: a, second: b, third: c, style: s)
      : MCOImageV4Rect(first: a, second: b, third: c, style: s);
}

MCOImageV4Figure? path(MCOImageV4Style s) {
  final closed = chance(2);
  final n = (closed ? 3 : 2) + rnd(chance(3) ? 16 : 4);
  final pts = <MCOImageV4Point>[pt()];
  final kind = rnd(4);
  while (pts.length < n) {
    final p = pts.last;
    MCOImageV4Point q;
    switch (kind) {
      case 0: // orthogonal
        final d = rnd(9) - 4;
        q = chance(2) ? MCOImageV4Point(p.x + d, p.y) : MCOImageV4Point(p.x, p.y + d);
      case 1:
        q = near(p, 3);
      case 2:
        q = chance(4) ? pt() : near(p, 12);
      default:
        q = pt();
    }
    if (!inX(q.x) || !inY(q.y)) continue;
    pts.add(q);
  }
  return MCOImageV4Path(points: pts, closed: closed, style: s);
}

const _texts = ['Hi', 'hello world', 'Привет, мир', 'Grüße\naus Berlin', 'ok 👍', 'A', 'Bonjour à tous', '123 test'];

// Pieces texts are made of: every language's letters, capitals, digits, the
// punctuation page, and characters no model has (UTF8_RUN, RAW_UTF8).
const _pieces = [
  'the', 'quick', 'brown', 'fox', 'mesh', 'radio', 'hello', 'world', 'test', '42', '919.5',
  'Привет', 'мир', 'сеть', 'їжак', 'ґанок', 'ўсё', 'Беларусь', 'Grüße', 'Straße', 'ÄÖÜ',
  'élève', 'Ça', 'garçon', 'œuvre', 'città', 'perché', 'ciao', 'OK', 'HELLO WORLD', 'MiXeD',
  ' ', ' ', ' ', '\n', '.', ',', '!', '?', ':', ';', '-', '—', '_', "'", '"', '«', '»', '“', '”',
  '„', '‘', '’', '(', ')', '[', ']', '/', '\\', '@', '#', '%', '&', '+', '=',
  '👍', '你好', '☃', 'é', 'ß', 'ÿ', 'Ω', '€', '~', '{', '}', '\t', 'q', 'Q', 'x', 'X',
  '\uFEFF', '\u0000', '\u{10FFFF}', '\u00A0',
];

String randomText() {
  if (chance(4)) return _texts[rnd(_texts.length)];
  final n = 1 + rnd(chance(3) ? 30 : 8);
  final b = StringBuffer();
  for (var i = 0; i < n; i++) {
    b.write(_pieces[rnd(_pieces.length)]);
  }
  return b.toString();
}

String runes(String t) => t.isEmpty ? '-' : t.runes.map((r) => r.toRadixString(16)).join('.');

String status(Object e) {
  if (e is MCOtxtCodecException) {
    return (e.code == MCOtxtCodecError.unknownVersion ||
            e.code == MCOtxtCodecError.unsupportedModelGeneration ||
            e.code == MCOtxtCodecError.modelUnavailable)
        ? 'UNSUPPORTED'
        : 'INVALID';
  }
  throw e;
}

// One MCOtxt stream, its bits laid out as a v4 body carries them.
String txtLine(Uint8List data, int bitLength) {
  final v4 = Uint8List((bitLength + 7) >> 3);
  for (var i = 0; i < bitLength; i++) {
    if ((data[i >> 3] >> (7 - (i & 7))) & 1 != 0) v4[i >> 3] |= 1 << (i & 7);
  }
  final hex = v4.map((b) => b.toRadixString(16).padLeft(2, '0')).join();
  try {
    final text = MCOtxtCodec.decode(data, bitLength: bitLength).text;
    return 'txt\t$bitLength:$hex\tOK\t${runes(text)}';
  } catch (e) {
    return 'txt\t$bitLength:$hex\t${status(e)}';
  }
}

// A stream from (value, bits) fields, most significant bit first.
(Uint8List, int) bits(List<(int, int)> fields) {
  final out = <int>[];
  var n = 0;
  for (final (v, w) in fields) {
    for (var i = w - 1; i >= 0; i--) {
      if (n % 8 == 0) out.add(0);
      if ((v >> i) & 1 != 0) out[n >> 3] |= 1 << (7 - (n & 7));
      n++;
    }
  }
  return (Uint8List.fromList(out), n);
}

// Streams upstream's encoder never writes, built by hand for its decoder to rule on:
// the extended language header, RAW_UTF8 and UTF8_RUN bytes, controls, header fields.
List<(Uint8List, int)> crafted() {
  const head = [(1, 3), (0, 3)];                       // version 1, generation 0
  pair8(int a, int b, List<(int, int)> t) => bits([...head, (7, 3), (0, 3), (a, 8), (b, 8), ...t]);
  raw(List<int> bytes) => bits([...head, (7, 3), (1, 3), (0, 4), for (final x in bytes) (x, 8)]);
  inline(int a, int b, List<(int, int)> t) => bits([...head, (a, 3), (b, 3), ...t]);
  run(List<int> bytes) => [(63, 6), (2, 3), (bytes.length - 1, 5), for (final x in bytes) (x, 8)];
  const p3 = [(2, 2), (3, 5)], toggle = [(62, 6)], shift = [(30, 5)];
  final utf8s = [
    [0x41], [0xC3, 0xA9], [0xC0, 0x80], [0xC1, 0xBF], [0xE0, 0x80, 0x80], [0xE0, 0xA0, 0x80],
    [0xED, 0x9F, 0xBF], [0xED, 0xA0, 0x80], [0xED, 0xBF, 0xBF], [0xEE, 0x80, 0x80],
    [0xF0, 0x80, 0x80, 0x80], [0xF0, 0x90, 0x80, 0x80], [0xF4, 0x8F, 0xBF, 0xBF], [0xF4, 0x90, 0x80, 0x80],
    [0xF5, 0x80, 0x80, 0x80], [0xEF, 0xBB, 0xBF, 0x41], [0x80], [0xC3], [0xE2, 0x82], [0xFE], [0xFF], [0x00],
    [0x41, 0xC3, 0x41], [0xF0, 0x9F, 0x91, 0x8D], [0xEF, 0xBB, 0xBF, 0xEF, 0xBB, 0xBF, 0x41], [0x41, 0xEF, 0xBB, 0xBF],
  ];
  return [
    pair8(0, 255, p3), pair8(0, 255, [...p3, ...toggle]), pair8(0, 1, [...p3, ...toggle, ...p3]),
    pair8(255, 0, p3), pair8(7, 255, p3), pair8(0, 7, p3), pair8(6, 5, [...toggle, ...p3, ...toggle]),
    for (final u in utf8s) raw(u),
    for (final u in utf8s) inline(0, 7, [...p3, ...run(u), ...p3]),
    inline(0, 7, [(14, 4), (4, 5)]), inline(0, 7, [(14, 4), (5, 5)]), inline(1, 7, [(14, 4), (11, 5)]),
    inline(1, 7, [(14, 4), (12, 5)]),
    inline(0, 7, [(63, 6), (0, 3), (2, 8), ...p3]), inline(0, 7, [(63, 6), (0, 3), (7, 8)]),
    inline(0, 7, [(63, 6), (0, 3), (255, 8)]), inline(0, 7, [(63, 6), (4, 3)]), inline(0, 7, [(63, 6), (7, 3)]),
    inline(0, 7, [...shift, ...p3]), inline(0, 7, [...p3, ...shift]), inline(0, 7, [...shift, ...shift, ...p3]),
    inline(0, 7, [...shift, (6, 3), (0, 5)]), inline(0, 7, [...shift, (63, 6), (1, 3), ...p3]),
    inline(0, 7, [(63, 6), (3, 3), ...p3, ...shift, ...p3, (63, 6), (3, 3), ...p3]),
    inline(0, 7, [...toggle]), inline(0, 1, [(63, 6), (0, 3), (2, 8), ...toggle]),
    inline(7, 2, p3), inline(7, 3, p3), inline(0, 7, []), raw([]),
    bits([(1, 3), (1, 3), (0, 3), (7, 3), ...p3]), bits([(1, 3), (7, 3), (0, 8), (0, 3), (7, 3), ...p3]),
    bits([(1, 3), (7, 3), (1, 8), (7, 3), (1, 3), (0, 4), (0x41, 8)]), bits([(2, 3), (0, 3), (0, 3), (7, 3)]),
    bits([(7, 3), (0, 8), (0, 3), (0, 3), (7, 3)]), bits([(1, 3), (0, 3), (7, 3), (1, 3), (1, 4), (0x41, 8)]),
    bits([(1, 3), (0, 3), (7, 3), (1, 3), (0, 4), (0x41, 8), (1, 3)]), bits([(1, 3)]),
  ];
}

void texts(StringBuffer out, int count) {
  const langs = MCOtxtLanguageId.values;
  for (final (d, n) in crafted()) {
    out.writeln(txtLine(d, n));
  }
  for (var i = 0; i < count; i++) {
    final text = randomText();
    MCOtxtEncodeResult enc;
    try {
      MCOtxtLanguageId? a, b;
      if (chance(2)) {
        a = langs[rnd(langs.length)];
        if (chance(2)) {
          b = langs[rnd(langs.length)];
          if (b == a) b = null;
        }
      }
      enc = MCOtxtCodec.encode(text,
          options: MCOtxtEncodeOptions(languageA: a, languageB: b, collectStats: false));
    } catch (e) {
      continue;
    }
    final data = enc.data, len = enc.bitLength;
    out.writeln(txtLine(data, len));
    for (var m = 0; m < 2; m++) {
      final d = Uint8List((len + 7 + 64) >> 3)..setAll(0, data);
      var n = len;
      switch (rnd(5)) {
        case 0:
          n = rnd(len + 1);
        case 1:
          final k = 1 + rnd(16);
          for (var j = 0; j < k; j++) {
            if (rnd(2) == 1) d[(len + j) >> 3] |= 1 << (7 - ((len + j) & 7));
          }
          n = len + k;
        case 2:
          d[rnd(1 + (len > 14 ? 1 : 0))] ^= 1 << rnd(8);   // the header
        default:
          for (var f = 0; f <= rnd(3); f++) {
            final bit = rnd(len);
            d[bit >> 3] ^= 1 << (7 - (bit & 7));
          }
      }
      out.writeln(txtLine(d, n));
    }
  }
}

MCOImageV4Figure? figure({bool inGroup = false}) {
  switch (rnd(inGroup ? 8 : 9)) {
    case 0:
      return MCOImageV4Dot(point: pt(), style: style(needStroke: true));
    case 1:
      final a = pt();
      final b = chance(2) ? near(a, 5) : (chance(2) ? MCOImageV4Point(a.x, cy()) : MCOImageV4Point(cx(), a.y));
      return MCOImageV4Line(start: a, end: b, style: style());
    case 2:
      return area(style(), false);
    case 3:
      return area(style(), true);
    case 4:
      return path(style());
    case 5:
      final a = pt();
      final b = chance(2) ? near(a, 8) : pt();
      final maxDepth = W > H ? W : H;
      final d = (1 + rnd(chance(3) ? maxDepth : (maxDepth < 8 ? maxDepth : 8))) * (chance(2) ? 1 : -1);
      return MCOImageV4Wave(start: a, end: b, depth: d, closed: chance(2), style: style());
    case 6:
      final maxSize = W > H ? W : H;
      return MCOImageV4Text(
        origin: pt(),
        width: chance(2) ? null : 1 + rnd(W),
        fontSize: chance(2) ? MCOImageV4Text.defaultFontSizeFor(W) : 1 + rnd(maxSize),
        align: MCOImageV4TextAlign.values[rnd(3)],
        text: randomText(),
        style: style(),
      );
    case 7:
      if (inGroup) return null;
      final kids = <MCOImageV4Figure>[];
      final n = 1 + rnd(4);
      while (kids.length < n) {
        final f = chance(5) && kids.isNotEmpty
            ? kids.last.translated(rnd(5) - 2, rnd(5) - 2)
            : figure(inGroup: true);
        if (f != null && ok(f)) kids.add(f);
      }
      return MCOImageV4Group(figures: kids);
    default:
      return figure(inGroup: inGroup);
  }
}

MCOImageV4RasterLayer layer() {
  final w = 1 + rnd(chance(3) ? 24 : 8), h = 1 + rnd(chance(3) ? 24 : 8);
  final size = profileSize(profile);
  final ncol = 1 + rnd(size < 6 ? size : 6);
  final cols = <int>[];
  while (cols.length < ncol) {
    final c = rnd(size);
    if (!cols.contains(c)) cols.add(c);
  }
  final px = List<int>.generate(w * h, (i) => colourOf(profile, cols[chance(2) ? 0 : rnd(ncol)]));
  return MCOImageV4RasterLayer(
    x: cx(),
    y: cy(),
    width: w,
    height: h,
    pixels: px,
    transparentColor: chance(3) ? px[rnd(px.length)] : null,
  );
}

MCOImageV4Document document() {
  profile = PaletteProfile.values[rnd(16)];
  switch (rnd(6)) {
    case 0:
      W = H = 1 + rnd(64);
    case 1:
      W = 1 + rnd(32);
      H = 1 + rnd(32);
    case 2:
      W = 1 + rnd(64);
      H = 1 + rnd(64);
    case 3:
      W = H = 65 + rnd(192);
    case 4:
      W = 1 + rnd(256);
      H = 1 + rnd(256);
    default:
      W = 8 + rnd(40);
      H = W;
  }
  mx = margin(W);
  my = margin(H);
  final size = profileSize(profile);
  final white = MCOImagePalette.whiteIndexFor(profile), black = MCOImagePalette.blackIndexFor(profile);
  palette = <int>[];
  if (!chance(5)) palette.add(white);
  if (!chance(5)) palette.add(black);
  final extra = rnd(size < 6 ? size : 6);
  for (var i = 0; i < extra; i++) {
    final c = colourOf(profile, rnd(size));
    if (!palette.contains(c)) palette.add(c);
  }
  if (palette.isEmpty) palette.add(colourOf(profile, rnd(size)));
  final figures = <MCOImageV4Figure>[];
  final n = 1 + rnd(chance(4) ? 24 : 8);
  final mixed = chance(4);
  while (figures.length < n) {
    final r = rnd(10);
    MCOImageV4Figure? f;
    if (r == 0 && figures.isNotEmpty) {
      // a repeat, perhaps restyled
      final prev = figures.last is MCOImageV4RasterLayer ? null : figures.last;
      if (prev != null) {
        f = prev.translated(rnd(9) - 4, rnd(9) - 4);
        if (chance(3)) f = f.withStyle(style(needStroke: f is MCOImageV4Dot));
      }
    } else if (r == 1 && figures.length >= 2) {
      final back = figures[figures.length - 1 - rnd(figures.length < 8 ? figures.length : 8)];
      if (back is! MCOImageV4RasterLayer) f = back.translated(rnd(41) - 20, rnd(41) - 20);
    } else if (r == 2 && figures.isNotEmpty && figures.last is! MCOImageV4RasterLayer) {
      // a run of translated copies, colours changing
      final stroke = chance(2);
      final dx = rnd(9) - 4, dy = rnd(9) - 4;
      var prev = figures.last;
      final count = 2 + rnd(4);
      for (var i = 0; i < count; i++) {
        var s = prev.style;
        if (chance(2)) {
          s = stroke ? s.copyWith(strokeColor: rnd(palette.length)) : s.copyWith(fillColor: rnd(palette.length));
        }
        final next = prev.translated(dx, dy).withStyle(s);
        if (!ok(next)) break;
        prev = next;
        figures.add(prev);
      }
      // something new in the run's last style: it must carry over
      if (chance(2)) {
        final f = chance(2)
            ? MCOImageV4Line(start: pt(), end: pt(), style: prev.style)
            : (prev.style.strokeColor != null ? MCOImageV4Dot(point: pt(), style: prev.style) : null);
        if (f != null && ok(f)) figures.add(f);
      }
      continue;
    } else if (r == 3) {
      // a run of dots
      final s = style(needStroke: true);
      var p = pt();
      final count = 2 + rnd(5);
      for (var i = 0; i < count; i++) {
        figures.add(MCOImageV4Dot(point: p, style: s));
        p = chance(2) ? near(p, 3) : pt();
      }
      continue;
    } else if (r == 4 && mixed) {
      f = layer();
    } else {
      f = figure();
    }
    if (f != null && ok(f)) figures.add(f);
  }
  final bg = rnd(4);
  return MCOImageV4Document(
    mode: MCOImageV4Mode.vector,
    width: W,
    height: H,
    paletteProfile: profile,
    palette: palette,
    backgroundColor: bg == 0 ? null : (bg == 1 ? rnd(palette.length) : (palette.contains(white) ? palette.indexOf(white) : null)),
    initialStyle: const MCOImageV4Style(strokeColor: 0),
    figures: figures,
  );
}

// ---- the dump the C tests compare: colours as profile refs ----

String c(int? local, MCOImageV4Document d) =>
    local == null ? '-' : '${refOf(d.paletteProfile, d.palette[local])}';

String s(MCOImageV4Style st, MCOImageV4Document d) => 'S ${c(st.fillColor, d)} ${c(st.strokeColor, d)} ${st.strokeWidth}';

String p(MCOImageV4Point q) => '${q.x} ${q.y}';

String fig(MCOImageV4Figure f, MCOImageV4Document d) {
  switch (f) {
    case MCOImageV4Dot(:final point):
      return 'D ${p(point)} ${s(f.style, d)}';
    case MCOImageV4Line(:final start, :final end):
      return 'L ${p(start)} ${p(end)} ${s(f.style, d)}';
    case MCOImageV4Rect(:final first, :final second, :final third):
      return 'R ${p(first)} ${p(second)} ${p(third)} ${s(f.style, d)}';
    case MCOImageV4Ellipse(:final first, :final second, :final third):
      return 'E ${p(first)} ${p(second)} ${p(third)} ${s(f.style, d)}';
    case MCOImageV4Path(:final points, :final closed):
      return 'P ${closed ? 1 : 0} ${points.length} ${points.map(p).join(' ')} ${s(f.style, d)}';
    case MCOImageV4Wave(:final start, :final end, :final depth, :final closed):
      return 'W ${p(start)} ${p(end)} $depth ${closed ? 1 : 0} ${s(f.style, d)}';
    case MCOImageV4Text(:final origin, :final width, :final fontSize, :final align, :final text):
      return 'T ${p(origin)} ${width ?? '-'} $fontSize ${align.index} ${runes(text)} ${s(f.style, d)}';
    case MCOImageV4RasterLayer(:final x, :final y, :final width, :final height, :final pixels, :final transparentColor):
      final pr = d.paletteProfile;
      return 'I $x $y $width $height ${transparentColor == null ? '-' : refOf(pr, transparentColor)} '
          '${pixels.map((g) => refOf(pr, g)).join(',')}';
    case MCOImageV4Group(:final figures):
      return 'G ${figures.length} ${s(f.style, d)} ${figures.map((k) => fig(k, d)).join(' ')}';
  }
}

String dump(MCOImageV4Document d) =>
    'M ${d.mode.index} ${d.width} ${d.height} ${d.paletteProfile.index} ${c(d.backgroundColor, d)} '
    '${d.figures.length} ${d.figures.map((f) => fig(f, d)).join(' ')}';

String line(String kind, String text) {
  try {
    final d = const MCOImageV4Codec().decodeText(text);
    return '$kind\t$text\tOK\t${dump(d.document)}';
  } on MCOImageUnsupportedFormatException {
    return '$kind\t$text\tUNSUPPORTED';
  } on MCOImageInvalidPayloadException {
    return '$kind\t$text\tINVALID';
  }
}

void main(List<String> args) {
  if (args.isNotEmpty && args[0] == 'check') {
    // lines "kind<TAB>text" on stdin (the Visor's encoder: build/test_mco4 --encoded),
    // each with what upstream's decoder makes of it
    String? l;
    while ((l = stdin.readLineSync()) != null) {
      final f = l!.split('\t');
      if (f.length >= 2) print(line(f[0], f[1]));
    }
    return;
  }
  _seed = int.parse(args[0]);
  final count = int.parse(args[1]);
  final out = StringBuffer();
  var failed = 0;
  for (var i = 0; i < count; i++) {
    final doc = document();
    Uint8List body;
    try {
      body = const MCOImageV4Codec()
          .encode(doc,
              nonce: rnd(256),
              targetName: chance(6) ? 'Bob' : null,
              replyTimestamp: chance(6) ? rnd(1 << 30) : null)
          .body;
    } catch (e) {
      failed++;
      stderr.writeln('reject: $e');
      continue;
    }
    out.writeln(line('doc', 'im4:${base91(body)}'));
    for (var m = 0; m < 3; m++) {
      var b = Uint8List.fromList(body);
      final r = rnd(6);
      if (r == 0 && b.length > 1) {
        b = Uint8List.sublistView(b, 0, 1 + rnd(b.length - 1));
      } else if (r == 1) {
        b = Uint8List.fromList([...b, rnd(256)]);
      } else if (b.length > 1) {
        for (var f = 0; f <= r % 3; f++) {
          b[1 + rnd(b.length - 1)] ^= 1 << rnd(8);
        }
      }
      out.writeln(line('mut', 'im4:${base91(b)}'));
    }
  }
  if (args.length > 2) texts(out, int.parse(args[2]));
  print(out.toString().trimRight());
  if (failed > 0) {
    // the generator makes documents the encoder rejects now and then; say how many
    print('#\tencoder rejected $failed of $count documents');
  }
}
