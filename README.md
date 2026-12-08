# MicroPrimitive

Arduino-compatible, header-only primitives for embedded applications. Include `<MicroPrimitive.h>` to use the library. Types are under the `MicroPrimitive` namespace.

## Hashing

### Jenkins one-at-a-time

`Hash::Jenkins` hashes byte buffers with results of 8, 16, or 32 bits. The 32 bit variant implements Jenkins one-at-a-time; the native 8 and 16 bit variants are experimental. Additional 8 and 16 bit variants XOR-fold a wider digest. All support incremental updates and saved state.

These are non-cryptographic hashes, suitable for uses such as hash tables, not authentication or collision resistance against an adversary.

### Seeded xorshift integer hash

`Hash::SeededXorShiftHash` hashes individual unsigned integers with matching seed, input, and output widths of 8, 16, 32, or 64 bits. It is deterministic and does not advance state when hashing. The seed changes an XOR offset, not the input collision pattern. It is non-cryptographic and is not suitable for secrets or authentication.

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

The default decoder checks block structure and capacity but does not reject zero payload bytes; it may leave partial output on error. `Decode<true>` validates the entire packet before writing and leaves output unchanged on error. Both return a status and length. COBS provides framing, not error detection or cryptographic protection.

### ULEB128

`Encoding::Uleb128::Codec<T>` encodes one unsigned integer of 8, 16, 32, or 64 bits in variable-length groups of 7 bits. Encoding uses the shortest form; decoding also accepts non-minimal encodings within the destination width's maximum encoded size. It provides no integrity or cryptographic protection.

## Line coding

### Manchester

`LineCoding::Manchester::Codec` encodes bytes into packed, MSB-first half bit cells. It supports both polarities and rejects invalid cell pairs when decoding. This is a byte-buffer transformation, not a physical waveform driver or an integrity check.

### 4B/5B

`LineCoding::FourBFiveB::Codec` encodes bytes into packed, MSB-first data symbols of 5 bits, with zero padding in the last byte. It supports the standard data codebook or a custom codebook and rejects invalid symbols and padding. Framing and physical signaling are outside the codec; it does not provide an integrity check.

## Random generation

### PCG32

`Random::Pcg::Generator32` generates values of 32 bits using a state of 64 bits and an explicitly supplied seed and stream. It is deterministic and supports saving and restoring state. PCG32 is not cryptographically secure and must not be used for keys, tokens, or other security-sensitive randomness.
