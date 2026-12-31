/* UltraShield in the browser: the puzzle the account's doors ask for.

   Making an account, asking for the confirmation link again and asking for a
   new password are free for a household's worth of requests an hour; a
   network that asks for more is given a puzzle with each (accounts/shield.py
   says why, and what it is not). This solves it:

     a nonce - decimal digits - with
     SHA-256( SHA-256(challenge) || nonce )  starting with `bits` zero bits

   the challenge and the nonce as their ASCII bytes, the inner digest as its
   32 bytes, so a try is one block of SHA-256. The browser's own
   crypto.subtle answers through a promise, which is far too slow for a
   quarter of a million tries; this is SHA-256 written out, with nothing
   allocated per try. The work is done in slices, so the page stays alive.

   portal.js wires it to the forms (data-shield). Also loadable by node, for
   the test that compares it with the server's answers.

   Version: 0.1.0 */
var UltraShield = (function () {
  "use strict";

  var K = new Int32Array([
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2]);
  var W = new Int32Array(64);

  function start(h) {
    h[0] = 0x6a09e667; h[1] = 0xbb67ae85; h[2] = 0x3c6ef372; h[3] = 0xa54ff53a;
    h[4] = 0x510e527f; h[5] = 0x9b05688c; h[6] = 0x1f83d9ab; h[7] = 0x5be0cd19;
  }

  // One block: the 64 bytes of `block` from `at`, into the state `h`.
  function compress(h, block, at) {
    var i, s0, s1, t1, t2;
    for (i = 0; i < 16; i++, at += 4)
      W[i] = (block[at] << 24) | (block[at + 1] << 16) | (block[at + 2] << 8) | block[at + 3];
    for (i = 16; i < 64; i++) {
      s0 = W[i - 15]; s0 = ((s0 >>> 7) | (s0 << 25)) ^ ((s0 >>> 18) | (s0 << 14)) ^ (s0 >>> 3);
      s1 = W[i - 2]; s1 = ((s1 >>> 17) | (s1 << 15)) ^ ((s1 >>> 19) | (s1 << 13)) ^ (s1 >>> 10);
      W[i] = (W[i - 16] + s0 + W[i - 7] + s1) | 0;
    }
    var a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (i = 0; i < 64; i++) {
      s1 = ((e >>> 6) | (e << 26)) ^ ((e >>> 11) | (e << 21)) ^ ((e >>> 25) | (e << 7));
      t1 = (k + s1 + ((e & f) ^ (~e & g)) + K[i] + W[i]) | 0;
      s0 = ((a >>> 2) | (a << 30)) ^ ((a >>> 13) | (a << 19)) ^ ((a >>> 22) | (a << 10));
      t2 = (s0 + ((a & b) ^ (a & c) ^ (b & c))) | 0;
      k = g; g = f; f = e; e = (d + t1) | 0; d = c; c = b; b = a; a = (t1 + t2) | 0;
    }
    h[0] = (h[0] + a) | 0; h[1] = (h[1] + b) | 0; h[2] = (h[2] + c) | 0; h[3] = (h[3] + d) | 0;
    h[4] = (h[4] + e) | 0; h[5] = (h[5] + f) | 0; h[6] = (h[6] + g) | 0; h[7] = (h[7] + k) | 0;
  }

  // SHA-256 of bytes, as the eight words of its state.
  function sha256(bytes) {
    var h = new Int32Array(8), length = bytes.length;
    var padded = new Uint8Array(((length + 9 + 63) >> 6) << 6), end = padded.length;
    padded.set(bytes);
    padded[length] = 0x80;
    var high = Math.floor(length / 0x20000000), low = (length << 3) >>> 0;
    padded[end - 8] = high >>> 24; padded[end - 7] = high >>> 16; padded[end - 6] = high >>> 8; padded[end - 5] = high;
    padded[end - 4] = low >>> 24; padded[end - 3] = low >>> 16; padded[end - 2] = low >>> 8; padded[end - 1] = low;
    start(h);
    for (var at = 0; at < end; at += 64) compress(h, padded, at);
    return h;
  }

  function ascii(text) {
    var bytes = new Uint8Array(text.length);
    for (var i = 0; i < text.length; i++) bytes[i] = text.charCodeAt(i) & 0xff;
    return bytes;
  }

  function hex(h) {
    var out = "";
    for (var i = 0; i < 8; i++) out += ("0000000" + (h[i] >>> 0).toString(16)).slice(-8);
    return out;
  }

  function zeroBits(h) {
    var bits = 0;
    for (var i = 0; i < 8; i++) {
      if (h[i] === 0) { bits += 32; continue; }
      return bits + Math.clz32(h[i]);
    }
    return bits;
  }

  // A search: where it stands, and the block it hashes - the seed, then the
  // nonce's digits, then SHA-256's own ending.
  function search(challenge, bits) {
    var seed = sha256(ascii(challenge)), block = new Uint8Array(64);
    for (var i = 0; i < 8; i++) {
      block[i * 4] = seed[i] >>> 24; block[i * 4 + 1] = seed[i] >>> 16; block[i * 4 + 2] = seed[i] >>> 8; block[i * 4 + 3] = seed[i];
    }
    return { bits: bits, block: block, digits: [0], tries: 0, state: new Int32Array(8) };
  }

  // Up to `count` more tries. The nonce that solves it, or "" when none did.
  function tryMore(s, count) {
    var block = s.block, digits = s.digits, h = s.state, i, n, total;
    for (; count > 0; count--, s.tries++) {
      n = digits.length;
      for (i = 0; i < n; i++) block[32 + i] = 48 + digits[n - 1 - i];
      block[32 + n] = 0x80;
      for (i = 33 + n; i < 62; i++) block[i] = 0;
      total = (32 + n) * 8;
      block[62] = total >>> 8; block[63] = total & 0xff;
      start(h);
      compress(h, block, 0);
      if (zeroBits(h) >= s.bits) {
        var nonce = "";
        for (i = n - 1; i >= 0; i--) nonce += digits[i];
        return nonce;
      }
      // The next number: the digits are kept lowest first.
      for (i = 0; i < n && digits[i] === 9; i++) digits[i] = 0;
      if (i === n) digits.push(1); else digits[i]++;
    }
    return "";
  }

  // The whole of it at once: for node, and for a test.
  function solveNow(challenge, bits) {
    var s = search(challenge, bits), nonce = "";
    while (!nonce) nonce = tryMore(s, 65536);
    return nonce;
  }

  // In slices of about a fortieth of a second, so that the page stays alive;
  // `done(nonce)` when it is solved. Answers a function that stops it.
  function solve(challenge, bits, done) {
    var s = search(challenge, bits), stopped = false, slice = 20000;
    function work() {
      if (stopped) return;
      var began = Date.now(), nonce = tryMore(s, slice);
      if (nonce) return done(nonce);
      var took = Date.now() - began;
      if (took < 15) slice *= 2; else if (took > 50 && slice > 2000) slice = Math.floor(slice / 2);
      setTimeout(work, 0);
    }
    setTimeout(work, 0);
    return function () { stopped = true; };
  }

  return { solve: solve, solveNow: solveNow, sha256Hex: function (text) { return hex(sha256(ascii(text))); } };
})();
if (typeof module !== "undefined") module.exports = UltraShield;
