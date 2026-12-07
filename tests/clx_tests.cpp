// Tests for src/clx_waveform.cpp. No framework: each CHECK prints on failure,
// and the exit code is the number of failures.
//
//   clx_tests [file.rwf [out.ppm]]
//
// With a .rwf (a Clockworks cache file), it also sends that file through the
// whole path a real transfer takes, and can write the drawn image as a PPM.
#include "clx_waveform.h"

#include <msgpack11.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

static int failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            failures++;                                                   \
        }                                                                 \
    } while (0)

using msgpack11::MsgPack;

// The 0x05 packets for a waveform, encoded as the Viewer's waveform_packets()
// does: the msgpack WaveformData (Hash and Data as bin) cut into 1200-byte
// fragments, each in a ClxDataPacket whose Hash is an array of ints.
static std::vector<std::vector<uint8_t>> viewerPackets(const std::string& hash,
                                                       const std::vector<uint8_t>& rwf,
                                                       bool replace, bool withTotalPackets = true) {
    MsgPack::binary hashBin(hash.begin(), hash.end());
    MsgPack::object inner{{"Hash", hashBin}, {"Data", MsgPack::binary(rwf)}, {"Replace", replace}};
    std::string serialized = MsgPack(inner).dump();

    MsgPack::array hashInts;
    for (char c : hash) hashInts.push_back(MsgPack(uint8_t(c)));

    const size_t chunk = 1200;
    size_t count = (serialized.size() + chunk - 1) / chunk;
    std::vector<std::vector<uint8_t>> packets;
    for (size_t i = 0; i < count; i++) {
        size_t begin = i * chunk;
        size_t end = std::min(serialized.size(), begin + chunk);
        MsgPack::object packet{{"Type", "waveform"},
                               {"Hash", hashInts},
                               {"Total", uint64_t(serialized.size())},
                               {"Order", uint32_t(i)},
                               {"Data", MsgPack::binary(serialized.begin() + begin, serialized.begin() + end)}};
        if (withTotalPackets) packet["TotalPackets"] = uint32_t(count);
        std::string encoded = MsgPack(packet).dump();
        std::vector<uint8_t> bytes{0x05};
        bytes.insert(bytes.end(), encoded.begin(), encoded.end());
        packets.push_back(std::move(bytes));
    }
    return packets;
}

static bool receive(clx::Reassembler& reassembler, const std::vector<uint8_t>& packet,
                    std::vector<uint8_t>& payload, int64_t now = 0) {
    clx::Fragment fragment;
    if (packet.empty() || packet[0] != 0x05) return false;
    if (!clx::decodeFragment(packet.data() + 1, packet.size() - 1, fragment)) return false;
    return reassembler.add("10.0.0.1", fragment, now, payload);
}

static std::vector<uint8_t> syntheticRwf(int length, bool colors) {
    std::vector<uint8_t> rwf;
    auto put = [&rwf](int32_t v) {
        for (int i = 0; i < 4; i++) rwf.push_back(uint8_t(uint32_t(v) >> (8 * i)));
    };
    put(2);       // version
    put(1);       // channels
    put(44100);   // sample rate
    put(124);     // samples per pixel
    put(8);       // bits
    put(length);
    for (int i = 0; i < length; i++) {
        int amp = (i * 7) % 128;
        rwf.push_back(uint8_t(int8_t(-amp)));
        rwf.push_back(uint8_t(int8_t(std::min(amp, 127))));
    }
    if (colors) {
        rwf.insert(rwf.end(), {'C', 'L', 'R', 'S'});
        put(length);
        for (int i = 0; i < length; i++) {
            rwf.push_back(uint8_t(i));
            rwf.push_back(200);
            rwf.push_back(10);
        }
    }
    return rwf;
}

static void testMd5() {
    CHECK(clx::md5Hex("") == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(clx::md5Hex("abc") == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(clx::md5Hex("The quick brown fox jumps over the lazy dog") ==
          "9e107d9d372bb6826bd81d3542a419d6");
    // 80 bytes: the length spills into a second padding block.
    CHECK(clx::md5Hex("1234567890123456789012345678901234567890123456789012345678901234567890"
                      "1234567890") == "57edf4a22be3c955ac49da2e2107b67a");
    // Exactly 55 and 56 bytes: the edges of the one-block padding case.
    CHECK(clx::md5Hex(std::string(55, 'a')) == "ef1772b6dff9a122358552954ad0df65");
    CHECK(clx::md5Hex(std::string(56, 'a')) == "3b0c8ac703f828b04c6c197006d17218");
    // UTF-8 titles hash as bytes.
    CHECK(clx::md5Hex("Caf\xc3\xa9") == "4655bd14eebfaf444e5b33d6851dbbd0");
    CHECK(clx::trackHash("").empty());
}

static void testNormalize() {
    std::string hex = "0123456789ABCDEF0123456789abcdef";
    std::vector<uint8_t> bytes(hex.begin(), hex.end());
    CHECK(clx::normalizeHash(bytes) == "0123456789abcdef0123456789abcdef");
    bytes.push_back(0);
    bytes.push_back(' ');
    CHECK(clx::normalizeHash(bytes) == "0123456789abcdef0123456789abcdef");
    std::vector<uint8_t> raw(32, 0xab);  // a raw digest, not hex
    CHECK(clx::normalizeHash(raw).empty());
    CHECK(clx::normalizeHash({}).empty());
}

static void testRoundTrip(const std::vector<uint8_t>& rwf, const std::string& hash, bool withTotalPackets) {
    auto packets = viewerPackets(hash, rwf, true, withTotalPackets);
    CHECK(packets.size() > 1);

    // Out of order, with a duplicate.
    std::mt19937 rng(42);
    std::vector<std::vector<uint8_t>> shuffled = packets;
    shuffled.push_back(packets[0]);
    std::shuffle(shuffled.begin(), shuffled.end(), rng);

    clx::Reassembler reassembler;
    std::vector<uint8_t> payload;
    int completed = 0;
    for (const auto& packet : shuffled) {
        std::vector<uint8_t> out;
        if (receive(reassembler, packet, out)) {
            completed++;
            payload = out;
        }
    }
    CHECK(completed == 1);
    CHECK(reassembler.pending() == 0 || !withTotalPackets);

    clx::WaveformPayload decoded;
    CHECK(clx::decodeWaveformPayload(payload, decoded));
    CHECK(decoded.hash == hash);
    CHECK(decoded.replace);
    CHECK(decoded.data == rwf);

    clx::Waveform waveform;
    CHECK(clx::parseRwf(decoded.data, waveform));
}

static void testMissingFragment() {
    auto rwf = syntheticRwf(5000, true);
    auto packets = viewerPackets(clx::trackHash("A Track"), rwf, false);
    clx::Reassembler reassembler;
    std::vector<uint8_t> payload;
    bool done = false;
    for (size_t i = 0; i < packets.size(); i++) {
        if (i == 2) continue;  // lost
        done |= receive(reassembler, packets[i], payload);
    }
    CHECK(!done);
    CHECK(reassembler.pending() == 1);
    // The retry completes it, and a stale transfer times out on its own.
    done = receive(reassembler, packets[2], payload);
    CHECK(done);
    receive(reassembler, packets[0], payload, 0);
    CHECK(reassembler.pending() == 1);
    receive(reassembler, packets[1], payload, clx::Reassembler::kTimeoutMs + 1);
    CHECK(reassembler.pending() == 1);  // the old one dropped, this one new
}

static void testParseAndDraw() {
    auto rwf = syntheticRwf(1000, true);
    clx::Waveform waveform;
    CHECK(clx::parseRwf(rwf, waveform));
    CHECK(waveform.length == 1000);
    CHECK(waveform.channels == 1);
    CHECK(waveform.colors.size() == 3000);
    CHECK(waveform.duration() > 2.8 && waveform.duration() < 2.82);

    // Truncated and hostile files are refused.
    std::vector<uint8_t> cut(rwf.begin(), rwf.begin() + 100);
    CHECK(!clx::parseRwf(cut, waveform) || waveform.length == 1000);
    clx::Waveform none;
    CHECK(!clx::parseRwf(cut, none));
    std::vector<uint8_t> bad = rwf;
    bad[20] = 0xff; bad[21] = 0xff; bad[22] = 0xff; bad[23] = 0x7f;  // huge length
    CHECK(!clx::parseRwf(bad, none));

    clx::Waveform plain;
    CHECK(clx::parseRwf(syntheticRwf(1000, false), plain));
    CHECK(plain.colors.empty());

    // Shrinking keeps the extremes of every column's span.
    auto columns = clx::resample(waveform, 10);
    CHECK(columns.size() == 10);
    for (const auto& c : columns) {
        CHECK(c.max > 0.9f);
        CHECK(c.min < -0.9f);
        CHECK(c.colored);
    }
    // Growing repeats pixels rather than reading past the end.
    CHECK(clx::resample(waveform, 4000).size() == 4000);

    const float white[3] = {1, 1, 1};
    auto image = clx::drawImage(waveform, 200, 64, true, white);
    CHECK(image.size() == 200u * 64 * 4);
    int opaque = 0;
    for (size_t i = 3; i < image.size(); i += 4) opaque += image[i] == 255;
    CHECK(opaque > 200);
    // The table's green is used, not the fallback white.
    CHECK(image[(32 * 200 + 100) * 4 + 1] == 200);
    auto fallback = clx::drawImage(waveform, 200, 64, false, white);
    CHECK(fallback[(32 * 200 + 100) * 4 + 1] == 255);

    auto data = clx::peakData(waveform, 50, true, white);
    CHECK(data.size() == 50u * 2 * 4);
    CHECK(data[0] < 0 && data[1] > 0 && data[3] == 1.0f);
    CHECK(data[50 * 4 + 1] > 0.78f && data[50 * 4 + 1] < 0.79f);  // 200/255
}

static int testRealFile(const char* path, const char* ppm) {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> rwf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(!rwf.empty());
    clx::Waveform waveform;
    CHECK(clx::parseRwf(rwf, waveform));
    std::printf("%s: %d px, %d ch, %.1f s, %s\n", path, waveform.length, waveform.channels,
                waveform.duration(), waveform.colors.empty() ? "no colours" : "coloured");

    testRoundTrip(rwf, clx::trackHash("Real Track"), true);

    if (ppm) {
        const int w = 2048, h = 256;
        const float white[3] = {1, 1, 1};
        auto pixels = clx::drawImage(waveform, w, h, true, white);
        std::ofstream out(ppm, std::ios::binary);
        out << "P6\n" << w << " " << h << "\n255\n";
        for (int y = h - 1; y >= 0; y--) {  // PPM is top row first
            for (int x = 0; x < w; x++) {
                const uint8_t* p = &pixels[(size_t(y) * w + x) * 4];
                out.put(char(p[0])).put(char(p[1])).put(char(p[2]));
            }
        }
    }
    return 0;
}

int main(int argc, char** argv) {
    testMd5();
    testNormalize();
    testRoundTrip(syntheticRwf(20000, true), clx::trackHash("Synthetic"), true);
    testRoundTrip(syntheticRwf(20000, false), clx::trackHash("Old sender"), false);
    testMissingFragment();
    testParseAndDraw();
    if (argc > 1) testRealFile(argv[1], argc > 2 ? argv[2] : nullptr);
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures;
}
