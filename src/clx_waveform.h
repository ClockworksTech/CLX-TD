// CLX waveforms: everything between the 0x05 fragments a sender transmits and
// the pixels the CLX Waveform TOP uploads. Independent of the TouchDesigner SDK,
// so tests/clx_tests.cpp can exercise it on its own.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace clx {

// The CLX track hash: lowercase hex MD5 of the track title, or "" for an empty
// title. A deck's Meta packet carries the title; the hash names its waveform.
std::string trackHash(const std::string& title);

std::string md5Hex(const std::string& data);
std::string toHex(const std::vector<uint8_t>& bytes);

// A Hash field as a track hash: 32 ASCII hex characters, lowercased. Padding
// with NULs or spaces is tolerated. Empty for anything else.
std::string normalizeHash(const std::vector<uint8_t>& hash);

// One [0x05][msgpack] packet: a fragment of a larger payload.
struct Fragment {
    std::string type;  // "waveform", "beatgrid", "cues", "leader", ...
    std::vector<uint8_t> hash;
    uint64_t total = 0;          // bytes in the whole payload
    uint32_t order = 0;          // this fragment's index
    uint32_t totalPackets = 0;   // fragment count; 0 from senders that predate it
    std::vector<uint8_t> data;
};

// Decodes a 0x05 packet's msgpack (the bytes after the 0x05). Hash may be
// msgpack bin or an array of ints: the Viewer sends the latter.
bool decodeFragment(const uint8_t* data, size_t size, Fragment& out);

// Rebuilds payloads from fragments that can arrive out of order, repeated or
// not at all. Port of CLX-Unity's CLXReassembler, which follows the rules the
// Viewer settled on. Not thread-safe.
class Reassembler {
public:
    static constexpr int64_t kTimeoutMs = 30000;
    static constexpr uint64_t kMaxPayloadBytes = 64ull * 1024 * 1024;
    static constexpr size_t kMaxTransfers = 32;

    // Returns true with the whole payload once the last missing fragment
    // arrives. `source` (the sender's address) keeps two senders apart.
    bool add(const std::string& source, const Fragment& fragment, int64_t nowMs,
             std::vector<uint8_t>& payload);

    size_t pending() const { return m_transfers.size(); }

private:
    struct Transfer {
        uint64_t total = 0;
        uint32_t expectedPackets = 0;
        uint64_t received = 0;
        uint32_t maxOrder = 0;
        int64_t startedAt = 0;
        std::map<uint32_t, std::vector<uint8_t>> fragments;  // ordered by index

        void restart(uint64_t t, uint32_t expected, int64_t now);
    };

    void dropExpired(int64_t now);
    void dropOldest();

    std::unordered_map<std::string, Transfer> m_transfers;
};

// The reassembled payload of a "waveform" transfer.
struct WaveformPayload {
    std::string hash;  // normalized track hash
    std::vector<uint8_t> data;  // the .rwf file
    bool replace = false;
};

bool decodeWaveformPayload(const std::vector<uint8_t>& payload, WaveformPayload& out);

// A parsed .rwf file. Little-endian:
//   int32 version, channels, sampleRate, samplesPerPixel, bits, length
//   int8  peaks[length * channels * 2]    min, max per channel per pixel
//   "CLRS", int32 colorCount, uint8 rgb[colorCount * 3]    optional
struct Waveform {
    std::string hash;
    int32_t version = 0;
    int32_t channels = 0;
    int32_t sampleRate = 0;
    int32_t samplesPerPixel = 0;
    int32_t length = 0;  // pixels
    std::vector<int8_t> peaks;
    std::vector<uint8_t> colors;  // rgb per pixel, length * 3; empty without a colour table

    double duration() const {
        return sampleRate <= 0 ? 0.0 : double(length) * samplesPerPixel / sampleRate;
    }
};

bool parseRwf(const std::vector<uint8_t>& data, Waveform& out);

// One output column: the peaks and average colour of the waveform pixels it covers.
struct Column {
    float min = 0.0f;  // -1..1
    float max = 0.0f;  // -1..1
    float r = 1.0f, g = 1.0f, b = 1.0f;  // 0..1
    bool colored = false;  // from the waveform's colour table
};

// Resamples to `width` columns: each takes the extremes of the pixels it spans
// (every channel), so no peak is lost when shrinking.
std::vector<Column> resample(const Waveform& waveform, int width);

// The waveform drawn as RGBA8 pixels, bottom row first: each column filled from
// its min to its max on a transparent background, centred vertically.
// `color` is used where the waveform has no colour table, or always when
// `useWaveformColors` is false.
std::vector<uint8_t> drawImage(const Waveform& waveform, int width, int height,
                               bool useWaveformColors, const float color[3]);

// The peaks as RGBA32F data, two rows of `width` texels, bottom row first:
// row 0 is (min, max, 0, 1), row 1 the colour (r, g, b, 1).
std::vector<float> peakData(const Waveform& waveform, int width, bool useWaveformColors,
                            const float color[3]);

}  // namespace clx
