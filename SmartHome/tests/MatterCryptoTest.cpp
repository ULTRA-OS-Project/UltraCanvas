// SmartHome/tests/MatterCryptoTest.cpp
// The in-tree cryptography of the Matter backend, against published vectors
// (FIPS 180-4, FIPS 197, RFC 4231, RFC 5869, RFC 7914, RFC 6979) and against
// values made by Python's cryptography package (AES-CCM, ECDH, P-256 points,
// a signature, reductions mod n), so no value here was made by this code.
//
// Author: UltraCanvas Framework

#include "MatterCrypto.h"

#include <cstdio>
#include <string>

using namespace UltraCanvas::SmartHome::MatterCrypto;

static int failures = 0;

static void Check(bool condition, const char* what) {
    if (condition) { std::printf("ok  %s\n", what); }
    else           { std::printf("FAIL %s\n", what); ++failures; }
    std::fflush(stdout);
}

static Bytes H(const std::string& hex) {
    Bytes out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return out;
}
static Bytes S(const std::string& text) { return Bytes(text.begin(), text.end()); }
static std::string Hex(const Bytes& b) {
    std::string out;
    char part[3];
    for (uint8_t c : b) { std::snprintf(part, sizeof part, "%02x", c); out += part; }
    return out;
}

int main() {
    // ---- SHA-256 ----
    Check(Hex(Sha256Of(S("abc"))) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 \"abc\"");
    Check(Hex(Sha256Of({})) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 of nothing");
    Check(Hex(Sha256Of(S("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))) ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256 of 448 bits (two blocks of padding)");
    {
        Sha256 streamed;
        const Bytes a = S("abcdbcdecdefdefgefghfghighij"), b = S("hijkijkljklmklmnlmnomnopnopq");
        streamed.Update(a);
        streamed.Update(b);
        Check(Hex(streamed.Final()) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
              "SHA-256 fed in two parts");
    }

    // ---- HMAC, HKDF, PBKDF2 ----
    Check(Hex(HmacSha256(Bytes(20, 0x0b), S("Hi There"))) ==
              "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", "HMAC RFC 4231 case 1");
    Check(Hex(HmacSha256(S("Jefe"), S("what do ya want for nothing?"))) ==
              "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "HMAC RFC 4231 case 2");
    Check(Hex(HmacSha256(Bytes(131, 0xaa), S("Test Using Larger Than Block-Size Key - Hash Key First"))) ==
              "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", "HMAC with a key longer than a block");
    {
        Bytes salt, info;
        for (int i = 0; i < 13; ++i) salt.push_back(static_cast<uint8_t>(i));
        for (int i = 0xf0; i < 0xfa; ++i) info.push_back(static_cast<uint8_t>(i));
        Check(Hex(Hkdf(Bytes(22, 0x0b), salt, info, 42)) ==
                  "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865",
              "HKDF RFC 5869 case 1");
        Check(Hex(Hkdf(Bytes(22, 0x0b), {}, {}, 42)) ==
                  "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8",
              "HKDF without salt or info");
    }
    Check(Hex(Pbkdf2Sha256(S("passwd"), S("salt"), 1, 64)) ==
              "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
              "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783",
          "PBKDF2-SHA256 RFC 7914");
    Check(Hex(Pbkdf2Sha256(H("01020304"), S("SPAKE2P Key Salt"), 1000, 80)) ==
              "bb56ca14dd363cb9a3f23858c984ed1961a8aab57b29b0c31df90d6ebe890e12854fb4e5632b0b841f6f28e9a4df16c1"
              "4fa4a70355d0e9b7941cba280028d44c36b0fa532899bff46ede565e555643cf",
          "PBKDF2-SHA256, 1000 iterations, 80 bytes (a Matter verifier's shape)");

    // ---- AES ----
    {
        uint8_t key[16], out[16];
        for (int i = 0; i < 16; ++i) key[i] = static_cast<uint8_t>(i);
        const Bytes in = H("00112233445566778899aabbccddeeff");
        Aes128EncryptBlock(key, in.data(), out);
        Check(Hex(Bytes(out, out + 16)) == "69c4e0d86a7b0430d8cdb78070b4c55a", "AES-128 FIPS 197 appendix C.1");
    }
    {
        const Bytes key = H("5eded244e2532b6b3dae4cfe6ab0c5a6"), nonce = H("00112233445566778899aabbcc");
        const Bytes aad = H("0102030405060708");
        const Bytes pt = S("Matter message payload, 41 bytes long!...");
        const Bytes ct = AesCcmEncrypt(key, nonce, aad, pt);
        Check(Hex(ct) == "16fe80b1aab2e5e9580831d827183798a7073b3c009d9c6e9793ec841a9db8d23b5e122132a5328021474eedf10ff5200295716bb253138c29",
              "AES-CCM, 13-byte nonce, 16-byte tag, with associated data");
        Bytes back;
        Check(AesCcmDecrypt(key, nonce, aad, ct, back) && back == pt, "AES-CCM decrypts its own");
        Bytes tampered = ct;
        tampered[3] ^= 1;
        Check(!AesCcmDecrypt(key, nonce, aad, tampered, back) && back == Bytes(pt.size(), 0),
              "a changed byte fails the tag, and nothing is returned");
        Bytes otherAad = aad;
        otherAad[0] ^= 1;
        Check(!AesCcmDecrypt(key, nonce, otherAad, ct, back), "changed associated data fails the tag");
        Check(Hex(AesCcmEncrypt(key, nonce, {}, Bytes(16, 'x'))) == "23e78cbdb7b8bdfc45033ac138056f90dfc4ab2689f3d9727cd642554523a6d0",
              "AES-CCM without associated data");
        Check(Hex(AesCcmEncrypt(key, nonce, aad, {})) == "77fe7accb4ae0f390e6d7a502d71552d", "AES-CCM of nothing: the tag alone");
    }

    // ---- P-256 ----
    namespace E = P256;
    const Bytes rfcKey = H("c9afa9d845ba75166b5c215767b1d6934e50c3db36e89b127b8a622b120f6721");
    Bytes pub;
    Check(E::PublicKeyOf(rfcKey, pub) &&
              Hex(pub) == "0460fed4ba255a9d31c961eb74c6356d68c049b8923b61fa6ce669622e60f29fb6"
                          "7903fe1008b8bc99a41ae9e95628bc64f2f1b20c2d7e9f5177a3c294d4462299",
          "RFC 6979 key: the public key");
    Bytes sig;
    Check(E::Sign(rfcKey, S("sample"), sig) &&
              Hex(sig) == "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
                          "f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8",
          "RFC 6979 A.2.5: deterministic signature of \"sample\"");
    Check(E::Sign(rfcKey, S("test"), sig) &&
              Hex(sig) == "f1abb023518351cd71d881567b1ea663ed3efcf6c5132b354f28d3b0b7d38367"
                          "019f4113742a2b14bd25926b49c649155f267e60d3814b4c0cc84250e46f0083",
          "RFC 6979 A.2.5: deterministic signature of \"test\"");
    Check(E::Verify(pub, S("test"), sig), "our signature verifies");
    Check(!E::Verify(pub, S("tesT"), sig), "against another message it does not");
    {
        const Bytes apub = H("04471c3e758c4904285bba7e53118ed0f524adeb0757d25bd2f8e7b0d76dfa714c"
                             "dd520f7aca8a8b917acc37f51de8f0c9bbe3ad858382e702dc25a12d09f7a858");
        const Bytes asig = H("f56d900db176036bad228508aa54d019462f9c12693acc6c48e3bbde7dcdf429"
                             "05ed9bb91aa8bc85bc8df1d35901a098d4113888add8188fdcb6319decd591e3");
        Check(E::Verify(apub, S("verify me"), asig), "a signature made by OpenSSL (via Python) verifies");
        Bytes der = E::SignatureToDer(asig), raw;
        Check(der.size() > 64 && der[0] == 0x30 && E::SignatureFromDer(der, raw) && raw == asig,
              "a signature round-trips through DER");
        Bytes a;
        Check(E::PublicKeyOf(H("1234567890abcdef1234567890abcdef1234567890abcdef1234567890abcdef"), a) && a == apub,
              "a second key's public key");
        Bytes shared;
        Check(E::Ecdh(H("1234567890abcdef1234567890abcdef1234567890abcdef1234567890abcdef"),
                      H("0458893cc65cc5c0da46a14c5a42878d877003623cdceec62cb9a9069fa2c02ea4"
                        "0265ab8ca5eec646d3f4cdebdb55f31ceee66e947cff69ef3a22746be8b394d4"),
                      shared) &&
                  Hex(shared) == "e2fd6197b8017aee20a946f6232f57fa0931e13d692e52a86996d1b8bea33a44",
              "ECDH shared secret as OpenSSL computes it");
    }
    {
        Bytes g, g2, g3, sum, neg, back;
        Bytes one(32, 0), two(32, 0), three(32, 0);
        one[31] = 1; two[31] = 2; three[31] = 3;
        Check(E::MultiplyBase(one, g) && E::MultiplyBase(two, g2) && E::MultiplyBase(three, g3), "1G, 2G and 3G");
        Check(Hex(g2) == "047cf27b188d034f7e8a52380304b51ac3c08969e277f21b35a60b48fc4766997807775510db8ed040293d9ac69f7430dbba7dade63ce982299e04b79d227873d1",
              "2G as OpenSSL has it");
        Check(E::Add(g, g2, sum) && sum == g3 &&
                  Hex(g3) == "045ecbe4d1a6330a44c8f7ef951d4bf165e6c6b721efada985fb41661bc6e7fd6c8734640c4998ff7e374b06ce1a64a2ecd82ab036384fb83d9a79b127a27d5032",
              "G + 2G = 3G");
        Check(E::Add(g, g, sum) && sum == g2, "G + G doubles");
        Check(E::Negate(g, neg) && !E::Add(g, neg, back), "G + (-G) is the point at infinity, which has no encoding");
        Check(E::Multiply(three, g, sum) && sum == g3, "3 x G through Multiply");
        Bytes bad = g;
        bad[64] ^= 1;
        Check(!E::IsValidPoint(bad), "a point off the curve is refused");
        Bytes private1, public1, private2, public2, s1, s2;
        Check(E::GenerateKey(private1, public1) && E::GenerateKey(private2, public2) &&
                  E::Ecdh(private1, public2, s1) && E::Ecdh(private2, public1, s2) && s1 == s2,
              "two random keys agree on a shared secret");
    }
    Check(Hex(E::ReduceScalar(Bytes(40, 0xab))) == "5757575654545454d8aa60ef1d5241ed08d16f4d43a95bddb2f0dad5fec47624",
          "a 40-byte value mod n (SPAKE2+'s w0s)");
    Check(Hex(E::ReduceScalar(Bytes(64, 0xff))) == "66e12d94f3d956202845b2392b6bec594699799c49bd6fa683244c95be79eea1",
          "the largest 64-byte value mod n");

    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
