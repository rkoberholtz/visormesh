// The codec never reaches the channel hashing that uses these.
class _Digest { final List<int> bytes; const _Digest(this.bytes); }
class Hash { const Hash(); _Digest convert(List<int> input) => throw UnsupportedError('crypto shim'); }
const Hash sha256 = Hash();
class Hmac { Hmac(Hash h, List<int> key); _Digest convert(List<int> input) => throw UnsupportedError('crypto shim'); }
