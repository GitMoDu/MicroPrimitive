# ![MicroPrimitive banner](media/banner.svg)

Arduino-compatible primitives for embedded applications. Include `<MicroPrimitive.h>` to use the library; types are under the `MicroPrimitive` namespace.

## Features

- **Hashing:** SipHash-2-4 and HalfSipHash-2-4, Jenkins one-at-a-time, seeded xorshift integer hash, Xoodyak hash and XOF.
- **Authentication and derivation:** Xoodyak HMAC and HKDF.
- **Key agreement:** P-256 and P-192 ECDH using micro-ecc.
- **Checksums:** Fletcher-16 and Fletcher-32; configurable CRCs and named profiles.
- **Encoding:** COBS, unsigned LEB128 (ULEB128) and signed LEB128 (SLEB128).
- **Line coding:** Manchester, 4B/5B and 8B/10B.
- **Random generation:** caller-seeded Xoodoo SpongePRNG and non-cryptographic PCG32.

## Getting started

Install the library in your Arduino libraries directory and include its umbrella header. For example, compute a non-cryptographic Fletcher-16 checksum:

```cpp
#include <MicroPrimitive.h>

const uint8_t data[] = { 0x01, 0x02, 0x03 };
const uint16_t checksum = MicroPrimitive::Checksum::Fletcher::Calculator16::Checksum(data, sizeof(data));
```

The [GettingStarted sketch](examples/GettingStarted/GettingStarted.ino) prints the result (`0xA06`) at 115200 baud.

The library includes compiled third-party sources; use an Arduino library build rather than copying the umbrella header alone. Crypto primitives are building blocks, not a complete secure communication protocol.

## Hashing

### Truncated output

Integer hashes support `DigestTruncated<T>()` and one-shot `HashTruncated<T>(...)`; the seeded xorshift integer hash provides `HashTruncated<T>(value)`. `T` must be `uint8_t`, `uint16_t`, `uint32_t` or `uint64_t`, no wider than the full result. They return its least-significant bits; Jenkins folded variants are different from truncation. For example:

```cpp
const uint8_t data[] = { 0x01, 0x02, 0x03 };
const uint16_t hash = MicroPrimitive::Hash::Jenkins::Hasher32::HashTruncated<uint16_t>(data, sizeof(data));
```

Xoodyak and SipHash-128 also support these typed methods, interpreting the first `sizeof(T)` output bytes in little-endian order. For an arbitrary byte prefix, `DigestTruncated(output, length)` and `HashTruncated(data, length, output, outputLength)` return `bool` (SipHash additionally takes the key first); lengths from zero through `DigestSize` are accepted, a null output is valid only at length zero, and invalid output arguments return false without writing. Nonempty input buffers must be valid. Digest operations do not alter the streaming state, including after XOF squeezing. Xoodyak produces only the requested bytes. SipHash-128 skips its second output round for prefixes of at most 8 bytes, and HalfSipHash-64 does so for typed prefixes of at most 4 bytes; other integer hashes compute their full result internally. Shorter outputs increase collision risk, and truncated keyed tags weaken forgery resistance.

### Jenkins one-at-a-time

`Hash::Jenkins` hashes byte buffers with results of 8, 16, or 32 bits. The 32 bit variant implements Jenkins one-at-a-time; the native 8 and 16 bit variants are experimental. Additional 8 and 16 bit variants XOR-fold a wider digest. All support incremental updates and saved state.

These are non-cryptographic hashes, suitable for uses such as hash tables, not authentication or collision resistance against an adversary.

### Seeded xorshift integer hash

`Hash::SeededXorShiftHash` hashes individual unsigned integers with matching seed, input, and output widths of 8, 16, 32, or 64 bits. It is deterministic and does not advance state when hashing. The seed changes an XOR offset, not the input collision pattern. It is non-cryptographic and is not suitable for secrets or authentication.

### SipHash-2-4 and HalfSipHash-2-4

| Specification variant | Type in `Crypto::Hash` | Key | Result |
| --- | --- | --- | --- |
| SipHash-2-4-64 | `SipHash::Hasher2_4_64` | 16 bytes | 64-bit integer |
| SipHash-2-4-128 | `SipHash::Hasher2_4_128` | 16 bytes | 16 bytes |
| HalfSipHash-2-4-32 | `HalfSipHash::Hasher2_4_32` | 8 bytes | 32-bit integer |
| HalfSipHash-2-4-64 | `HalfSipHash::Hasher2_4_64` | 8 bytes | 64-bit integer |

The type names specify compression rounds, finalization rounds, and output width in bits. Construct a hasher with a key, call `Update` for incremental input, and call `Digest` to preview without changing state; `Reset(key)` starts a new message. `GetState` and `SetState` save and restore the complete keyed state. For integer results, the hasher's static `Hash(key, data, length)` hashes one buffer. For SipHash-128, `Digest(output)` and `Hash(key, data, length, output)` write 16 bytes. Keys and nonempty inputs must point to readable buffers, and full-output buffers must have `DigestSize` bytes. Integer results and typed prefixes correspond to little-endian reference output bytes. The wider-output variants are distinct constructions, not extensions or truncations of the shorter variants.

Keys must be secret and unpredictable and protected like other key material, including saved states. SipHash is intended for keyed hashing such as hash-table collision-DoS resistance, not as a general-purpose unkeyed hash. HalfSipHash has only a 64-bit key; its 32-bit output particularly limits forgery resistance. Short outputs likewise limit security, so use a dedicated modern MAC for protocol authentication. Measure on your target rather than assuming a variant will be faster.

The implementation follows the [original paper](https://www.aumasson.jp/siphash/siphash.pdf) and the authors' [reference implementation and CC0 test vectors](https://github.com/veorq/SipHash).

### Xoodyak hash and XOF

`Crypto::Hash::Xoodyak::Hasher` provides incremental Xoodyak hashing with a 256 bit digest and extendable output. `Digest` writes `DigestSize` bytes without changing the state; `Squeeze` writes the requested number of bytes and advances the XOF state. After squeezing, `Digest` previews the next `DigestSize` bytes. Repeated squeezes continue the output stream; a nonempty update after squeezing starts a new absorb phase. Zero-length updates and squeezes do nothing, unlike LoLa's underlying Xoodyak calls, which can change phase even at length zero. Nonzero-length buffers must be valid; `Digest` and `Hash` require a `DigestSize` byte output buffer.

`Update` accepts bytes or unsigned integers of 8, 16, or 32 bits; integers are absorbed least-significant byte first for LoLa compatibility. `Reset`, `GetState`, and `SetState` support reuse and snapshots. The plain hash is not a MAC; use a separately designed keyed construction for authentication.

## Keyed authentication and derivation

`Crypto::Mac::Xoodyak::Hmac::Calculator` implements HMAC using Xoodyak-Hash and a 64 byte HMAC block. Call `Reset(key, length)` and `Update` before `Digest` or `Verify`; each returns a status. The key buffer is borrowed and must remain valid and unchanged until reset, clear or destruction. Digests do not advance the state; tag lengths from 1 to 32 bytes are prefixes of the full digest, verified without early exit. Short tags weaken forgery resistance; applications must enforce an appropriate minimum and rate limits. `Clear` and the destructor erase internal state but do not erase the caller's key. Copies are disabled.

`Crypto::Kdf::Xoodyak::Hkdf::Deriver::Derive` derives up to 8160 bytes using Xoodyak-HMAC, returning a status. Empty key, salt and info buffers may be null; nonempty buffers must be valid, and output must not overlap inputs. HKDF does not turn a low-entropy password into a strong key. These keyed constructions differ from LoLa's existing hash-based protocol calculations and do not provide nonce or replay protection.

## Key agreement

`Crypto::KeyAgreement::P256::Ecdh` and `Crypto::KeyAgreement::P192::Ecdh` wrap micro-ecc P-256 and P-192 ECDH, respectively. P-192 offers roughly 96 bits of classical security versus 128 for P-256; it is a weaker legacy option, not recommended for new designs. Set a cryptographically secure random callback with `SetRandomSource` before calling `GenerateKeyPair`, `ComputePublicKey` or `ComputeSharedSecret`. The callback fills its buffer and returns 1 on success or 0 on failure; a caller-seeded Xoodoo SpongePRNG can supply it. The upstream callback is global and shared between both curves: set it during initialization and do not change it during concurrent operations. Some host platforms have an upstream system RNG by default; embedded callers must provide one. Test-only deterministic generators are not secure.

For P-256, private keys and shared secrets are 32 bytes and public keys are 64 bytes. For P-192, they are 24, 24 and 48 bytes respectively. Values are big-endian; public keys consist of x followed by y, without the SEC1 `04` prefix. The corresponding size constants are `PrivateKeySize`, `PublicKeySize` and `SharedSecretSize`. `GenerateKeyPair` takes `(publicKey, privateKey)`, `ComputePublicKey` takes `(privateKey, publicKey)`, and `ComputeSharedSecret` takes `(privateKey, peerPublicKey, secret)`.

Buffers must have the stated sizes and outputs must not overlap inputs or each other. Check every returned status; on operation failure the affected output is cleared, while invalid arguments or an unavailable callback leave output unchanged. Peer points and private-key range are validated before agreement. Private-key validation uses an additional public-key computation. The upstream default ladder rejects the rare valid scalars 1, n-2 and n-1; key generation retries and imported keys can fail. The raw shared secret is not an encryption key: authenticate the peer and use a protocol-specific KDF with context before use. ECDH itself does not authenticate peers or prevent replay.

The vendored implementation and license are described in `src/Vendor/micro-ecc/UPSTREAM.md`. Side-channel and stack requirements depend on the target and compiler; see the upstream documentation and measure on the actual device. The upstream implementation uses stack temporaries for private values and does not guarantee their erasure after operations; callers must separately protect and erase their own key and secret buffers.

## Checksums and CRCs

### Fletcher

`Checksum::Fletcher` provides Fletcher-16 over bytes and Fletcher-32 over little-endian words of 16 bits. Both support incremental updates and saved state; Fletcher-32 retains an odd trailing byte across updates.

For fixed-length data, both detect every error in a single data bit, but do not guarantee detection of every error involving multiple bits. For example, replacing `00` with `ff` is invisible to Fletcher-16; replacing `00 00` with `ff ff` is invisible to Fletcher-32. They are not cryptographic integrity checks.

### CRC

`Crc::Generic::Calculator` supports configurable CRCs of 8, 16, 32, and 64 bits. Named profiles are CRC-8/AUTOSAR, CRC-16/IBM-3740, CRC-16/T10-DIF, CRC-32C, and CRC-64/ECMA-182. Calculators support incremental updates and saved state.

For a fixed-length message and its correctly checked CRC, these CRCs detect every error in a single bit and every burst error spanning at most the CRC width in the profile's bit order: 8, 16, 32, or 64 bits. Detection of arbitrary errors involving multiple bits depends on the polynomial and message length; a wider CRC alone does not establish a guarantee for a particular number of changed bits. CRCs detect accidental corruption, not deliberate tampering.

## Encoding

### COBS

`Encoding::Cobs::Codec` encodes byte packets without zero bytes. It does not add or remove a zero packet delimiter. Encode requires separate input and output buffers and the capacity returned by `GetEncodedBufferSize`. Decode supports separate buffers or exactly in-place operation.

The default decoder checks block structure and capacity but does not reject zero payload bytes; it may leave partial output on error. `Decode<true>` validates the entire packet before writing and leaves output unchanged on error. Both return a status and length. Neither supports size discovery by passing a null output: use `Codec::GetDecodedSize(data, length)` to validate a complete encoded packet and obtain its exact decoded size. COBS provides framing, not error detection or cryptographic protection.

`Encoding::Cobs::StreamDecoder` incrementally decodes zero-delimited frames into a caller-owned buffer. Errors may leave partial output; after an oversized frame, discard input through its delimiter before resetting the decoder. For direct includes, use `Encoding/Cobs/Codec.h` and `Encoding/Cobs/StreamDecoder.h`; `Encoding/Cobs/Cobs.h` contains the shared model only.

### LEB128

`Encoding::Uleb128::Codec<T>` and `Encoding::Sleb128::Codec<T>` encode one unsigned or signed integer, respectively, of 8, 16, 32, or 64 bits in variable-length groups of 7 bits. Use the corresponding `uintN_t` or `intN_t` type. `GetEncodedSize` and `MaxEncodedSize` specify buffer sizes; `Encode` and `Decode` return a status, length and value. Encoding uses the shortest form; decoding accepts non-minimal encodings within the destination width's maximum encoded size and reports truncation or overflow. A successful decode consumes one integer and reports its length, leaving any trailing bytes for the caller. Errors return length and value zero; encoding errors leave the output unchanged. Neither codec provides integrity or cryptographic protection.

## Line coding

### Manchester

`LineCoding::Manchester::Codec` encodes bytes into packed, MSB-first half bit cells. It supports both polarities and rejects invalid cell pairs when decoding. This is a byte-buffer transformation, not a physical waveform driver or an integrity check.

### 4B/5B

`LineCoding::FourBFiveB::Codec` encodes bytes into packed, MSB-first data symbols of 5 bits, with zero padding in the last byte. It supports the standard data codebook or a custom codebook and rejects invalid symbols and padding. Framing and physical signaling are outside the codec; it does not provide an integrity check.

### 8B/10B

`LineCoding::EightBTenB::Codec` encodes IBM-style data characters, not control characters or HDMI TMDS. `EncodeSymbol` and `DecodeSymbol` take a byte or 10-bit symbol and an initial `Disparity::Negative` or `Disparity::Positive`; their result includes the symbol or byte in `Value` and `NextDisparity`. The symbol's most significant bit is transmitted first. `Encode` and `Decode` take `(input, length, output, capacity, initialDisparity)` and return status, byte length and next disparity. Use `GetEncodedBufferSize` to size encoded output. Buffers must not overlap. On errors, length is zero and disparity is unchanged; decode may have written a partial output.

Packed buffers use MSB-first symbols and zero tail padding. Their encoded length must describe whole input bytes; decode rejects invalid symbols, incorrect disparity and nonzero padding. Pass the returned disparity to the next chunk, but do not transmit the padding between chunks: only chunks containing a multiple of four input bytes are byte-aligned for concatenation. For other boundaries, pack symbols into a continuous bitstream externally. Control symbols, comma alignment, framing and physical signaling are outside this codec. Invalid-symbol detection is not a substitute for a CRC.

## Random generation

### Xoodoo SpongePRNG

`Crypto::Random::Xoodyak::Generator` wraps the vendored Xoodoo-based SpongePRNG. Supply unpredictable, secret seed material to `Seed` before `Generate`; the caller is responsible for entropy quality, seed protection and reseeding with fresh entropy. A device ID or timestamp alone is not a secure seed. Instances cannot be copied; `Clear` and destruction erase their internal state.

`Seed` also invokes the upstream system entropy source, which can use a weak fallback when unavailable. It returns `OkWithoutSystemEntropy` in that case, after mixing the caller's seed; security must then rely on that seed. `Reseed` mixes caller material and resets the upstream public reseed counter; this wrapper relies on the vendored PRNG's counter and 16-byte block accounting. `Generate` returns `ReseedRequired` without writing output when a request would exceed the 16384-byte budget; a smaller request can still use any remaining budget. Each call consumes a multiple of 16 bytes, rounded up, so short requests use the budget faster. A zero-length request does not consume state. Unexpected upstream reseed failure clears the output and generator state and returns `SystemEntropyFailure`.

### PCG32

`Random::Pcg::Generator32` generates values of 32 bits using a state of 64 bits and an explicitly supplied seed and stream. It is deterministic and supports saving and restoring state. PCG32 is not cryptographically secure and must not be used for keys, tokens, or other security-sensitive randomness.

## Examples and tests

Start with [GettingStarted](examples/GettingStarted/GettingStarted.ino); self-tests and benchmarks for individual feature groups are in `examples/UnitTests`. The crypto tests include a combined P-192/P-256 sketch at `examples/UnitTests/Crypto/Ecc`, SipHash-family and Xoodyak hash tests at `examples/UnitTests/Crypto/Hash`, plus separate Xoodyak keyed and random sketches. The crypto hash sketch benchmarks 32 one-shot hashes of 16-byte messages; keyed hash timings include key setup. It also measures representative truncated outputs. Timed loops consume all result bits or bytes; checksum costs differ by output size, and byte-prefix paths include a status check. The non-crypto sketch measures Jenkins-32 and seeded xorshift-32 truncated to 16 bits alongside their full results. Open the desired sketch and run it on the target; see its serial output for results. Baseline measurements and methodology are recorded in [benchmarks/performance-baselines.txt](benchmarks/performance-baselines.txt).

## Licenses and provenance

MicroPrimitive is distributed under the [MIT license](LICENSE). Vendored components have their own notices: [Xoodyak](src/Vendor/lwc-finalists/Xoodyak/UPSTREAM.md), [micro-ecc](src/Vendor/micro-ecc/UPSTREAM.md), and [PCG](src/Random/PCG-LICENSE.txt).
