// Stand-ins for the Flutter symbols the MCOimg codec touches.
class Color {
  final int value;
  const Color(this.value);
  const Color.fromARGB(int a, int r, int g, int b)
      : value = ((a & 0xff) << 24) | ((r & 0xff) << 16) | ((g & 0xff) << 8) | (b & 0xff);
  int toARGB32() => value & 0xffffffff;
}
void debugPrint(String? message, {int? wrapWidth}) {}
