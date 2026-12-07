#include "clx_waveform.h"

#include <msgpack11.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace clx {

// ---------------------------------------------------------------- MD5 (RFC 1321)

namespace {

struct Md5 {
    uint32_t a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476;

    static uint32_t rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

    void block(const uint8_t* p) {
        static const uint32_t K[64] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613,
            0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193,
            0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d,
            0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
            0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122,
            0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
            0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244,
            0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb,
            0xeb86d391};
        static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                  5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                  4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                  6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
        uint32_t m[16];
        for (int i = 0; i < 16; i++) {
            m[i] = uint32_t(p[i * 4]) | uint32_t(p[i * 4 + 1]) << 8 | uint32_t(p[i * 4 + 2]) << 16 |
                   uint32_t(p[i * 4 + 3]) << 24;
        }
        uint32_t A = a, B = b, C = c, D = d;
        for (int i = 0; i < 64; i++) {
            uint32_t f;
            int g;
            if (i < 16) {
                f = (B & C) | (~B & D);
                g = i;
            } else if (i < 32) {
                f = (D & B) | (~D & C);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = B ^ C ^ D;
                g = (3 * i + 5) % 16;
            } else {
                f = C ^ (B | ~D);
                g = (7 * i) % 16;
            }
            uint32_t next = B + rotl(A + f + K[i] + m[g], S[i]);
            A = D;
            D = C;
            C = B;
            B = next;
        }
        a += A;
        b += B;
        c += C;
        d += D;
    }
};

const char kHexDigits[] = "0123456789abcdef";

}  // namespace

std::string md5Hex(const std::string& input) {
    Md5 md5;
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(input.data());
    size_t size = input.size();
    size_t whole = size / 64 * 64;
    for (size_t i = 0; i < whole; i += 64) md5.block(bytes + i);

    // Last block(s): the rest, 0x80, zeros, then the bit length.
    uint8_t tail[128] = {0};
    size_t rest = size - whole;
    std::memcpy(tail, bytes + whole, rest);
    tail[rest] = 0x80;
    size_t tailSize = rest < 56 ? 64 : 128;
    uint64_t bits = uint64_t(size) * 8;
    for (int i = 0; i < 8; i++) tail[tailSize - 8 + i] = uint8_t(bits >> (8 * i));
    md5.block(tail);
    if (tailSize == 128) md5.block(tail + 64);

    std::string hex;
    hex.reserve(32);
    for (uint32_t word : {md5.a, md5.b, md5.c, md5.d}) {
        for (int i = 0; i < 4; i++) {
            uint8_t byte = uint8_t(word >> (8 * i));
            hex += kHexDigits[byte >> 4];
            hex += kHexDigits[byte & 0x0f];
        }
    }
    return hex;
}

std::string trackHash(const std::string& title) {
    return title.empty() ? std::string() : md5Hex(title);
}

std::string toHex(const std::vector<uint8_t>& bytes) {
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (uint8_t byte : bytes) {
        hex += kHexDigits[byte >> 4];
        hex += kHexDigits[byte & 0x0f];
    }
    return hex;
}

std::string normalizeHash(const std::vector<uint8_t>& hash) {
    size_t length = hash.size();
    while (length > 0 && (hash[length - 1] == 0 || hash[length - 1] == ' ')) length--;
    if (length != 32) return std::string();
    std::string out(32, '0');
    for (size_t i = 0; i < 32; i++) {
        uint8_t c = hash[i];
        if (c >= 'A' && c <= 'F') c = uint8_t(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return std::string();
        out[i] = char(c);
    }
    return out;
}

// ---------------------------------------------------------------- fragments

namespace {

// msgpack bin, or an array of small ints (how serde encodes [u8; N] without
// serde_bytes, which is what the Viewer puts in the envelope Hash).
bool readBytes(const msgpack11::MsgPack& value, std::vector<uint8_t>& out) {
    if (value.is_binary()) {
        out = value.binary_items();
        return true;
    }
    if (value.is_array()) {
        const auto& items = value.array_items();
        out.clear();
        out.reserve(items.size());
        for (const auto& item : items) {
            if (!item.is_number()) return false;
            out.push_back(uint8_t(item.int_value()));
        }
        return true;
    }
    if (value.is_string()) {
        const std::string& s = value.string_value();
        out.assign(s.begin(), s.end());
        return true;
    }
    return false;
}

}  // namespace

bool decodeFragment(const uint8_t* data, size_t size, Fragment& out) {
    std::string err;
    msgpack11::MsgPack msg = msgpack11::MsgPack::parse(reinterpret_cast<const char*>(data), size, err);
    if (!err.empty() || !msg.is_object()) return false;
    out = Fragment();
    out.type = msg["Type"].string_value();
    out.total = msg["Total"].uint64_value();
    out.order = msg["Order"].uint32_value();
    out.totalPackets = msg["TotalPackets"].uint32_value();
    readBytes(msg["Hash"], out.hash);
    if (!readBytes(msg["Data"], out.data)) return false;
    return !out.type.empty();
}

// ---------------------------------------------------------------- reassembly

void Reassembler::Transfer::restart(uint64_t t, uint32_t expected, int64_t now) {
    total = t;
    expectedPackets = expected;
    received = 0;
    maxOrder = 0;
    startedAt = now;
    fragments.clear();
}

bool Reassembler::add(const std::string& source, const Fragment& fragment, int64_t nowMs,
                      std::vector<uint8_t>& payload) {
    dropExpired(nowMs);

    if (fragment.total > kMaxPayloadBytes) return false;
    if (fragment.totalPackets != 0 && fragment.order >= fragment.totalPackets) return false;

    // Keyed on the hex form: senders disagree on what the envelope Hash holds,
    // and some of those values aren't valid text.
    std::string key = source + "/" + fragment.type + "/" + toHex(fragment.hash);
    auto it = m_transfers.find(key);
    if (it == m_transfers.end()) {
        if (m_transfers.size() >= kMaxTransfers) dropOldest();
        it = m_transfers.emplace(key, Transfer()).first;
        it->second.restart(fragment.total, fragment.totalPackets, nowMs);
    }
    Transfer& transfer = it->second;

    // A retry after packet loss, or a Replace waveform for the same hash, can
    // land on what an earlier attempt left behind. Splicing the two would
    // corrupt the payload, so anything that doesn't match restarts.
    bool sameShape = fragment.total == transfer.total &&
                     (fragment.totalPackets == 0 || transfer.expectedPackets == 0 ||
                      fragment.totalPackets == transfer.expectedPackets);
    auto stored = transfer.fragments.find(fragment.order);
    bool differs = stored != transfer.fragments.end() && stored->second != fragment.data;
    if (!sameShape || differs) transfer.restart(fragment.total, fragment.totalPackets, nowMs);

    // A later fragment may be the first to carry the count.
    if (transfer.expectedPackets == 0) transfer.expectedPackets = fragment.totalPackets;

    if (transfer.fragments.find(fragment.order) == transfer.fragments.end()) {
        transfer.fragments[fragment.order] = fragment.data;
        transfer.received += fragment.data.size();
        transfer.maxOrder = std::max(transfer.maxOrder, fragment.order);
        if (transfer.received > kMaxPayloadBytes) {
            m_transfers.erase(it);
            return false;
        }
    }

    size_t count = transfer.fragments.size();
    bool complete = transfer.expectedPackets != 0
                        ? count == transfer.expectedPackets
                        : transfer.received == transfer.total && count == size_t(transfer.maxOrder) + 1;
    if (!complete) return false;

    payload.clear();
    payload.reserve(size_t(transfer.received));
    for (const auto& part : transfer.fragments) {
        payload.insert(payload.end(), part.second.begin(), part.second.end());
    }
    m_transfers.erase(it);
    return true;
}

void Reassembler::dropExpired(int64_t now) {
    for (auto it = m_transfers.begin(); it != m_transfers.end();) {
        if (now - it->second.startedAt >= kTimeoutMs)
            it = m_transfers.erase(it);
        else
            ++it;
    }
}

void Reassembler::dropOldest() {
    auto oldest = m_transfers.end();
    for (auto it = m_transfers.begin(); it != m_transfers.end(); ++it) {
        if (oldest == m_transfers.end() || it->second.startedAt < oldest->second.startedAt) oldest = it;
    }
    if (oldest != m_transfers.end()) m_transfers.erase(oldest);
}

// ---------------------------------------------------------------- waveform payload

bool decodeWaveformPayload(const std::vector<uint8_t>& payload, WaveformPayload& out) {
    std::string err;
    msgpack11::MsgPack msg = msgpack11::MsgPack::parse(
        reinterpret_cast<const char*>(payload.data()), payload.size(), err);
    if (!err.empty() || !msg.is_object()) return false;
    std::vector<uint8_t> hash;
    if (!readBytes(msg["Hash"], hash)) return false;
    out.hash = normalizeHash(hash);
    if (out.hash.empty()) return false;
    if (!readBytes(msg["Data"], out.data)) return false;
    out.replace = msg["Replace"].bool_value();
    return true;
}

// ---------------------------------------------------------------- .rwf

namespace {

int32_t readInt32(const std::vector<uint8_t>& data, size_t offset) {
    return int32_t(uint32_t(data[offset]) | uint32_t(data[offset + 1]) << 8 |
                   uint32_t(data[offset + 2]) << 16 | uint32_t(data[offset + 3]) << 24);
}

}  // namespace

bool parseRwf(const std::vector<uint8_t>& data, Waveform& out) {
    const size_t kHeader = 24;
    // Guards the arithmetic and allocations against a hostile header.
    const int32_t kMaxLength = 256 * 1024 * 1024;
    const int32_t kMaxChannels = 64;
    if (data.size() < kHeader) return false;

    Waveform w;
    w.version = readInt32(data, 0);
    w.channels = readInt32(data, 4);
    w.sampleRate = readInt32(data, 8);
    w.samplesPerPixel = readInt32(data, 12);
    int32_t bits = readInt32(data, 16);
    w.length = readInt32(data, 20);
    if (w.length <= 0 || w.length > kMaxLength) return false;
    if (w.channels <= 0 || w.channels > kMaxChannels) return false;
    if (bits != 8) return false;  // peaks are always int8 in practice

    uint64_t peakBytes = uint64_t(w.length) * uint64_t(w.channels) * 2;
    if (peakBytes > data.size() - kHeader) return false;
    w.peaks.resize(size_t(peakBytes));
    std::memcpy(w.peaks.data(), data.data() + kHeader, size_t(peakBytes));

    size_t marker = kHeader + size_t(peakBytes);
    if (data.size() >= marker + 8 && std::memcmp(data.data() + marker, "CLRS", 4) == 0) {
        int64_t colors = std::min<int64_t>(readInt32(data, marker + 4), w.length);
        uint64_t colorBytes = colors > 0 ? uint64_t(colors) * 3 : 0;
        if (colors > 0 && colorBytes <= data.size() - (marker + 8)) {
            // A table shorter than the waveform still colours what it covers.
            w.colors.assign(size_t(w.length) * 3, 0);
            std::memcpy(w.colors.data(), data.data() + marker + 8, size_t(colorBytes));
        }
    }

    out = std::move(w);
    return true;
}

// ---------------------------------------------------------------- drawing

std::vector<Column> resample(const Waveform& waveform, int width) {
    std::vector<Column> columns(size_t(std::max(width, 0)));
    const int64_t length = waveform.length;
    const int channels = waveform.channels;
    if (width <= 0 || length <= 0 || waveform.peaks.size() < size_t(length) * channels * 2) {
        return columns;
    }
    const bool hasColors = waveform.colors.size() >= size_t(length) * 3;

    for (int x = 0; x < width; x++) {
        int64_t first = int64_t(x) * length / width;
        int64_t last = std::max(first + 1, int64_t(x + 1) * length / width);
        last = std::min(last, length);

        int mn = 127, mx = -128;
        uint64_t r = 0, g = 0, b = 0;
        for (int64_t p = first; p < last; p++) {
            for (int c = 0; c < channels; c++) {
                size_t i = size_t((p * channels + c) * 2);
                mn = std::min<int>(mn, waveform.peaks[i]);
                mx = std::max<int>(mx, waveform.peaks[i + 1]);
            }
            if (hasColors) {
                r += waveform.colors[size_t(p) * 3];
                g += waveform.colors[size_t(p) * 3 + 1];
                b += waveform.colors[size_t(p) * 3 + 2];
            }
        }
        Column& column = columns[size_t(x)];
        column.min = mn / 128.0f;
        column.max = mx / 128.0f;
        if (hasColors) {
            float n = float(last - first) * 255.0f;
            column.r = r / n;
            column.g = g / n;
            column.b = b / n;
            column.colored = true;
        }
    }
    return columns;
}

namespace {

uint8_t toByte(float v) {
    return uint8_t(std::lround(std::min(std::max(v, 0.0f), 1.0f) * 255.0f));
}

}  // namespace

std::vector<uint8_t> drawImage(const Waveform& waveform, int width, int height,
                               bool useWaveformColors, const float color[3]) {
    std::vector<uint8_t> pixels(size_t(std::max(width, 0)) * size_t(std::max(height, 0)) * 4, 0);
    if (width <= 0 || height <= 0) return pixels;
    std::vector<Column> columns = resample(waveform, width);

    for (int x = 0; x < width; x++) {
        const Column& column = columns[size_t(x)];
        bool own = useWaveformColors && column.colored;
        uint8_t r = toByte(own ? column.r : color[0]);
        uint8_t g = toByte(own ? column.g : color[1]);
        uint8_t b = toByte(own ? column.b : color[2]);

        // -1..1 onto rows 0..height-1, bottom row first. A silent column still
        // gets its centre row, so the waveform reads as one continuous line.
        int lo = int(std::floor((column.min + 1.0f) * 0.5f * (height - 1) + 0.5f));
        int hi = int(std::floor((column.max + 1.0f) * 0.5f * (height - 1) + 0.5f));
        if (lo > hi) std::swap(lo, hi);
        lo = std::max(lo, 0);
        hi = std::min(hi, height - 1);
        for (int y = lo; y <= hi; y++) {
            uint8_t* p = &pixels[(size_t(y) * width + x) * 4];
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    }
    return pixels;
}

std::vector<float> peakData(const Waveform& waveform, int width, bool useWaveformColors,
                            const float color[3]) {
    std::vector<float> texels(size_t(std::max(width, 0)) * 2 * 4, 0.0f);
    std::vector<Column> columns = resample(waveform, width);
    for (int x = 0; x < width; x++) {
        const Column& column = columns[size_t(x)];
        bool own = useWaveformColors && column.colored;
        float* peaks = &texels[size_t(x) * 4];
        peaks[0] = column.min;
        peaks[1] = column.max;
        peaks[2] = 0.0f;
        peaks[3] = 1.0f;
        float* rgb = &texels[(size_t(width) + x) * 4];
        rgb[0] = own ? column.r : color[0];
        rgb[1] = own ? column.g : color[1];
        rgb[2] = own ? column.b : color[2];
        rgb[3] = 1.0f;
    }
    return texels;
}

}  // namespace clx
