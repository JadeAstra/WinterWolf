// Ogg Vorbis read by a decoder of our own (vorbis.h), from Xiph's Vorbis I specification. The
// numbered sections in the comments are the specification's.

#include "vorbis.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

#include "../../section_ffsound.h"  // last: this file's own code goes in its section (D161)

namespace frostfang::sound {

namespace {

constexpr double kPi = 3.14159265358979323846;

int ilog(int64_t x) {
    int bits = 0;
    while (x > 0) {
        bits++;
        x >>= 1;
    }
    return bits;
}

// 9.2.2: a packed float of the codebooks.
float unpackFloat(uint32_t x) {
    double mantissa = static_cast<double>(x & 0x1fffff);
    const int exponent = static_cast<int>((x & 0x7fe00000) >> 21);
    if (x & 0x80000000u) mantissa = -mantissa;
    return static_cast<float>(std::ldexp(mantissa, exponent - 788));
}

// 9.2.3: the largest r such that r to the power `dimensions` is at most `entries`.
int64_t lookup1Values(int64_t entries, int dimensions) {
    int64_t r = static_cast<int64_t>(std::floor(std::pow(static_cast<double>(entries), 1.0 / dimensions)));
    auto power = [&](int64_t v) {
        int64_t p = 1;
        for (int i = 0; i < dimensions; i++) {
            p *= v;
            if (p > entries) return entries + 1;
        }
        return p;
    };
    while (r > 0 && power(r) > entries) r--;
    while (power(r + 1) <= entries) r++;
    return r;
}

// A packet's bits, least significant first within each byte (2.1.4). Reading past its end gives
// zeros and sets `ended`, which the decoder takes as the specification's end of packet.
struct Bits {
    const uint8_t* data;
    size_t size;
    size_t at = 0;  // in bits
    bool ended = false;

    int64_t left() const { return static_cast<int64_t>(size * 8) - static_cast<int64_t>(at); }
    // Up to 25 bits, zeros past the end, not taken.
    uint32_t peek(int n) const {
        const size_t byte = at >> 3;
        uint64_t w = 0;
        for (size_t i = 0; i < 5 && byte + i < size; i++) w |= static_cast<uint64_t>(data[byte + i]) << (8 * i);
        return static_cast<uint32_t>(w >> (at & 7)) & ((n == 32) ? 0xffffffffu : ((1u << n) - 1));
    }
    uint32_t read(int n) {
        if (n == 0) return 0;
        if (left() < n) {
            ended = true;
            at = size * 8;
            return 0;
        }
        uint32_t v;
        if (n <= 24) {
            v = peek(n);
        } else {
            v = peek(16);
            at += 16;
            v |= peek(n - 16) << 16;
            at -= 16;
        }
        at += static_cast<size_t>(n);
        return v;
    }
    bool flag() { return read(1) != 0; }
};

// 3: a codebook. Its codewords are found by a table of the first kTableBits bits as they come,
// and past those by walking the tree of the rest.
struct Codebook {
    static constexpr int kTableBits = 10;
    int dimensions = 0;
    int entries = 0;
    std::vector<uint8_t> lengths;
    std::vector<int32_t> tree;  // two children a node: 0 none, > 0 a node, < 0 the entry -(v + 1)
    std::vector<uint8_t> full;
    std::vector<int16_t> table;     // the entry, or -1
    std::vector<uint8_t> tableLength;
    int single = -1;  // the one entry, where only one has a codeword
    std::vector<float> vq;  // entries × dimensions, where it has a lookup

    int node() {
        tree.push_back(0);
        tree.push_back(0);
        full.push_back(0);
        return static_cast<int>(full.size()) - 1;
    }
    bool fullAt(int32_t child) const { return child < 0 || (child > 0 && full[static_cast<size_t>(child)]); }
    // 3.2.1: the lowest codeword of `length` bits free, for `entry`: the tree's leftmost free place
    // at that depth, under no codeword and over none.
    bool place(int at, int depth, int length, int entry, uint32_t prefix, uint32_t& code) {
        if (full[static_cast<size_t>(at)]) return false;
        for (int bit = 0; bit < 2; bit++) {
            int32_t& child = tree[static_cast<size_t>(at) * 2 + static_cast<size_t>(bit)];
            if (depth + 1 == length) {
                if (child != 0) continue;
                child = -(entry + 1);
                code = (prefix << 1) | static_cast<uint32_t>(bit);
            } else {
                if (child < 0) continue;
                if (child == 0) {
                    const int made = node();
                    tree[static_cast<size_t>(at) * 2 + static_cast<size_t>(bit)] = made;  // node() may have moved `tree`
                }
                if (!place(tree[static_cast<size_t>(at) * 2 + static_cast<size_t>(bit)], depth + 1, length, entry, (prefix << 1) | static_cast<uint32_t>(bit), code))
                    continue;
            }
            full[static_cast<size_t>(at)] = fullAt(tree[static_cast<size_t>(at) * 2]) && fullAt(tree[static_cast<size_t>(at) * 2 + 1]);
            return true;
        }
        return false;
    }
    bool build(std::string& error) {
        int used = 0, last = -1;
        for (int i = 0; i < entries; i++)
            if (lengths[static_cast<size_t>(i)] != 0) {
                used++;
                last = i;
            }
        table.assign(size_t{1} << kTableBits, -1);
        tableLength.assign(size_t{1} << kTableBits, 0);
        if (used == 1) {
            // One codeword, whatever its bits (as Xiph's decoder takes it).
            single = last;
            return true;
        }
        node();
        for (int i = 0; i < entries; i++) {
            const int length = lengths[static_cast<size_t>(i)];
            if (length == 0) continue;
            uint32_t code = 0;
            if (!place(0, 0, length, i, 0, code)) {
                error = "a codebook has more codewords than its lengths allow";
                return false;
            }
            if (length <= kTableBits) {
                // The codeword's first bit comes first: its bits reversed, as peek() gives them.
                uint32_t reversed = 0;
                for (int b = 0; b < length; b++)
                    if (code & (1u << (length - 1 - b))) reversed |= 1u << b;
                for (uint32_t fill = 0; fill < (1u << (kTableBits - length)); fill++) {
                    table[reversed | (fill << length)] = static_cast<int16_t>(i);
                    tableLength[reversed | (fill << length)] = static_cast<uint8_t>(length);
                }
            }
        }
        return true;
    }
    // The next entry, or -1 at the packet's end or a codeword it does not have.
    int decode(Bits& b) const {
        if (single >= 0) {
            b.read(lengths[static_cast<size_t>(single)]);
            return b.ended ? -1 : single;
        }
        const uint32_t first = b.peek(kTableBits);
        const int found = table[first];
        if (found >= 0) {
            const int length = tableLength[first];
            if (b.left() < length) {
                b.ended = true;
                return -1;
            }
            b.at += static_cast<size_t>(length);
            return found;
        }
        int32_t at = 0;
        for (;;) {
            if (b.left() <= 0) {
                b.ended = true;
                return -1;
            }
            const uint32_t bit = b.peek(1);
            b.at++;
            const int32_t next = tree[static_cast<size_t>(at) * 2 + bit];
            if (next == 0) return -1;
            if (next < 0) return -next - 1;
            at = next;
        }
    }
};

// 7: a floor of type 1.
struct Floor1 {
    int partitions = 0;
    int partitionClass[32] = {};
    int classDimensions[16] = {}, classSubclasses[16] = {}, classMasterbook[16] = {};
    int subclassBooks[16][8] = {};
    int multiplier = 1;
    int values = 0;
    int x[65] = {};
    int order[65] = {};  // the values by x
    int low[65] = {}, high[65] = {};
};

// 8: a residue.
struct Residue {
    int type = 0;
    int begin = 0, end = 0, partitionSize = 1, classifications = 1, classbook = 0;
    int books[64][8] = {};
};

// 4.2.4: a mapping (type 0).
struct Mapping {
    int submaps = 1;
    int couplingSteps = 0;
    int magnitude[256] = {}, angle[256] = {};
    int mux[256] = {};
    int submapFloor[16] = {}, submapResidue[16] = {};
};

struct Mode {
    int blockflag = 0;
    int mapping = 0;
};

// The inverse MDCT of n samples from n / 2 coefficients (4.3.6, after the specification's
// reference), by a DCT-IV of n / 2 points done with a complex FFT of n / 4:
// y[i] = sum over k of X[k] cos(2 pi / n (i + 1/2 + n/4)(k + 1/2)).
struct Imdct {
    int n = 0;
    std::vector<std::complex<float>> twiddle;  // before the FFT: e^(-i pi (j + 1/4) / (n/2)), j < n/4
    std::vector<std::complex<float>> after;    // after it: e^(-i pi k / (n/2))
    std::vector<std::complex<float>> roots;    // the FFT's e^(-2 pi i k / (n/4))
    std::vector<int> reversed;
    std::vector<std::complex<float>> work;
    std::vector<float> u;

    void make(int size) {
        n = size;
        const int m = n / 2, p = n / 4;
        twiddle.resize(static_cast<size_t>(p));
        for (int j = 0; j < p; j++) twiddle[static_cast<size_t>(j)] = std::polar(1.0f, static_cast<float>(-kPi * (4 * j + 1) / (4.0 * m)));
        after.resize(static_cast<size_t>(p));
        for (int k = 0; k < p; k++) after[static_cast<size_t>(k)] = std::polar(1.0f, static_cast<float>(-kPi * k / m));
        roots.resize(static_cast<size_t>(p / 2 > 0 ? p / 2 : 1));
        for (int k = 0; k < p / 2; k++) roots[static_cast<size_t>(k)] = std::polar(1.0f, static_cast<float>(-2 * kPi * k / p));
        reversed.resize(static_cast<size_t>(p));
        const int bits = ilog(p) - 1;
        for (int i = 0; i < p; i++) {
            int r = 0;
            for (int b = 0; b < bits; b++)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            reversed[static_cast<size_t>(i)] = r;
        }
        work.resize(static_cast<size_t>(p));
        u.resize(static_cast<size_t>(m));
    }
    void run(const float* x, float* y) {
        const int m = n / 2, p = n / 4;
        for (int j = 0; j < p; j++)
            work[static_cast<size_t>(reversed[static_cast<size_t>(j)])] =
                std::complex<float>(x[2 * j], x[m - 1 - 2 * j]) * twiddle[static_cast<size_t>(j)];
        for (int len = 2; len <= p; len <<= 1) {
            const int half = len / 2, stride = p / len;
            for (int start = 0; start < p; start += len)
                for (int k = 0; k < half; k++) {
                    const std::complex<float> t = work[static_cast<size_t>(start + k + half)] * roots[static_cast<size_t>(k * stride)];
                    const std::complex<float> a = work[static_cast<size_t>(start + k)];
                    work[static_cast<size_t>(start + k)] = a + t;
                    work[static_cast<size_t>(start + k + half)] = a - t;
                }
        }
        for (int k = 0; k < p; k++) {
            const std::complex<float> w = work[static_cast<size_t>(k)] * after[static_cast<size_t>(k)];
            u[static_cast<size_t>(2 * k)] = w.real();
            u[static_cast<size_t>(m - 1 - 2 * k)] = -w.imag();
        }
        // The DCT-IV's values folded into the n outputs.
        const int q = n / 4;
        for (int i = 0; i < q; i++) y[i] = u[static_cast<size_t>(i + q)];
        for (int i = q; i < 3 * q; i++) y[i] = -u[static_cast<size_t>(3 * q - 1 - i)];
        for (int i = 3 * q; i < n; i++) y[i] = -u[static_cast<size_t>(i - 3 * q)];
    }
};

uint32_t crcTable[256];
bool crcMade = false;
void makeCrc() {
    if (crcMade) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t r = i << 24;
        for (int b = 0; b < 8; b++) r = (r & 0x80000000u) ? (r << 1) ^ 0x04c11db7u : r << 1;
        crcTable[i] = r;
    }
    crcMade = true;
}

uint32_t readLe32(const uint8_t* p) { return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24; }

// 10.1: the floor's amplitudes in decibels, 0 to 255, as factors: 10^((i - 255) × 7 / 256), from
// about 1.06e-7 (-140 dB) to 1.
float inverseDb[256];
bool inverseDbMade = false;

}  // namespace

struct VorbisSetup {
    int blocksize[2] = {256, 2048};
    std::vector<Codebook> books;
    std::vector<Floor1> floors;
    std::vector<Residue> residues;
    std::vector<Mapping> mappings;
    std::vector<Mode> modes;
    Imdct imdct[2];
    std::vector<float> slope[2];  // a window's rising half, blocksize / 2 long

    // Room for one packet's work, made once.
    std::vector<std::vector<float>> residue;    // per channel, blocksize1 / 2
    std::vector<std::vector<float>> pcm;        // per channel, blocksize1
    std::vector<std::vector<float>> previous;   // per channel, the last block's right half
    std::vector<std::vector<int>> floorY;       // per channel, up to 65
    std::vector<float> curve;
    std::vector<float> interleaved;
    std::vector<int> classes;
    std::vector<uint8_t> floorUsed, noResidue;
};

namespace {

bool readCodebook(Bits& b, Codebook& c, std::string& error) {
    if (b.read(24) != 0x564342) {
        error = "a codebook does not begin as one";
        return false;
    }
    c.dimensions = static_cast<int>(b.read(16));
    c.entries = static_cast<int>(b.read(24));
    c.lengths.assign(static_cast<size_t>(c.entries), 0);
    if (b.flag()) {  // ordered
        int entry = 0;
        int length = static_cast<int>(b.read(5)) + 1;
        while (entry < c.entries) {
            const int number = static_cast<int>(b.read(ilog(c.entries - entry)));
            if (entry + number > c.entries || length > 32) {
                error = "a codebook's lengths run past its entries";
                return false;
            }
            for (int i = 0; i < number; i++) c.lengths[static_cast<size_t>(entry + i)] = static_cast<uint8_t>(length);
            entry += number;
            length++;
            if (b.ended) break;
        }
    } else {
        const bool sparse = b.flag();
        for (int i = 0; i < c.entries; i++) {
            if (sparse && !b.flag()) continue;
            c.lengths[static_cast<size_t>(i)] = static_cast<uint8_t>(b.read(5) + 1);
        }
    }
    const int lookup = static_cast<int>(b.read(4));
    if (lookup == 1 || lookup == 2) {
        const float minimum = unpackFloat(b.read(32));
        const float delta = unpackFloat(b.read(32));
        const int valueBits = static_cast<int>(b.read(4)) + 1;
        const bool sequence = b.flag();
        const int64_t values = lookup == 1 ? lookup1Values(c.entries, c.dimensions) : static_cast<int64_t>(c.entries) * c.dimensions;
        if (values > (int64_t{1} << 24)) {
            error = "a codebook's lookup is too large";
            return false;
        }
        std::vector<uint32_t> multiplicands(static_cast<size_t>(values));
        for (auto& m : multiplicands) m = b.read(valueBits);
        if (b.ended) {
            error = "the setup header ends inside a codebook";
            return false;
        }
        // 3.2.1's vectors, worked out for every entry once.
        c.vq.assign(static_cast<size_t>(c.entries) * static_cast<size_t>(c.dimensions), 0.0f);
        for (int entry = 0; entry < c.entries; entry++) {
            float last = 0;
            int64_t divisor = 1;
            for (int i = 0; i < c.dimensions; i++) {
                const int64_t offset = lookup == 1 ? (entry / divisor) % values : static_cast<int64_t>(entry) * c.dimensions + i;
                const float value = static_cast<float>(multiplicands[static_cast<size_t>(offset)]) * delta + minimum + last;
                c.vq[static_cast<size_t>(entry) * static_cast<size_t>(c.dimensions) + static_cast<size_t>(i)] = value;
                if (sequence) last = value;
                if (lookup == 1) divisor *= values;
            }
        }
    } else if (lookup != 0) {
        error = "a codebook has a lookup of a type Vorbis I has not";
        return false;
    }
    if (b.ended) {
        error = "the setup header ends inside a codebook";
        return false;
    }
    return c.build(error);
}

bool readFloor1(Bits& b, Floor1& f, int books, std::string& error) {
    f.partitions = static_cast<int>(b.read(5));
    int maximumClass = -1;
    for (int i = 0; i < f.partitions; i++) {
        f.partitionClass[i] = static_cast<int>(b.read(4));
        maximumClass = std::max(maximumClass, f.partitionClass[i]);
    }
    for (int c = 0; c <= maximumClass; c++) {
        f.classDimensions[c] = static_cast<int>(b.read(3)) + 1;
        f.classSubclasses[c] = static_cast<int>(b.read(2));
        if (f.classSubclasses[c] != 0) {
            f.classMasterbook[c] = static_cast<int>(b.read(8));
            if (f.classMasterbook[c] >= books) {
                error = "a floor names a codebook there is not";
                return false;
            }
        }
        for (int j = 0; j < (1 << f.classSubclasses[c]); j++) {
            f.subclassBooks[c][j] = static_cast<int>(b.read(8)) - 1;
            if (f.subclassBooks[c][j] >= books) {
                error = "a floor names a codebook there is not";
                return false;
            }
        }
    }
    f.multiplier = static_cast<int>(b.read(2)) + 1;
    const int rangeBits = static_cast<int>(b.read(4));
    f.x[0] = 0;
    f.x[1] = 1 << rangeBits;
    f.values = 2;
    for (int i = 0; i < f.partitions; i++) {
        const int c = f.partitionClass[i];
        for (int j = 0; j < f.classDimensions[c]; j++) {
            if (f.values >= 65) {
                error = "a floor has more than 65 points";
                return false;
            }
            f.x[f.values++] = static_cast<int>(b.read(rangeBits));
        }
    }
    for (int i = 0; i < f.values; i++) f.order[i] = i;
    std::sort(f.order, f.order + f.values, [&](int a, int c) { return f.x[a] < f.x[c]; });
    for (int i = 1; i < f.values; i++)
        if (f.x[f.order[i]] == f.x[f.order[i - 1]]) {
            error = "a floor has two points at one place";
            return false;
        }
    // 9.2.4, 9.2.5: each point's nearest neighbours before it in the list, below and above it.
    for (int i = 2; i < f.values; i++) {
        int low = 0, high = 1, lowX = -1, highX = 1 << 30;
        for (int j = 0; j < i; j++) {
            if (f.x[j] < f.x[i] && f.x[j] > lowX) {
                lowX = f.x[j];
                low = j;
            }
            if (f.x[j] > f.x[i] && f.x[j] < highX) {
                highX = f.x[j];
                high = j;
            }
        }
        f.low[i] = low;
        f.high[i] = high;
    }
    return !b.ended;
}

// 9.2.6
int renderPoint(int x0, int y0, int x1, int y1, int x) {
    const int dy = y1 - y0, adx = x1 - x0;
    const int ady = std::abs(dy);
    const int err = ady * (x - x0);
    const int off = err / adx;
    return dy < 0 ? y0 - off : y0 + off;
}

// 9.2.7, into factors (10.1), up to `n`.
void renderLine(int x0, int y0, int x1, int y1, float* v, int n) {
    const int dy = y1 - y0, adx = x1 - x0;
    int ady = std::abs(dy);
    const int base = dy / adx;
    const int sy = dy < 0 ? base - 1 : base + 1;
    int x = x0, y = y0, err = 0;
    ady -= std::abs(base) * adx;
    if (x < n) v[x] = inverseDb[std::clamp(y, 0, 255)];
    for (x = x0 + 1; x < x1 && x < n; x++) {
        err += ady;
        if (err >= adx) {
            err -= adx;
            y += sy;
        } else {
            y += base;
        }
        v[x] = inverseDb[std::clamp(y, 0, 255)];
    }
}

}  // namespace

VorbisStream::VorbisStream() = default;
VorbisStream::~VorbisStream() = default;

bool VorbisStream::nextPacket() {
    const std::vector<uint8_t>& data = *bytes_;
    packet_.clear();
    for (;;) {
        if (segment_ >= segments_) {
            // To the next page; the first stream's pages only, and none past its last.
            if (lastPage_) return false;
            size_t next = page_;
            if (page_ + 27 <= data.size()) {
                size_t length = 27 + data[page_ + 26];
                for (int i = 0; i < data[page_ + 26]; i++) length += data[page_ + 27 + static_cast<size_t>(i)];
                next = page_ + length;
            }
            for (;;) {
                if (next + 27 > data.size() || std::memcmp(&data[next], "OggS", 4) != 0) return false;
                const size_t count = data[next + 26];
                if (next + 27 + count > data.size()) return false;
                size_t length = 27 + count;
                for (size_t i = 0; i < count; i++) length += data[next + 27 + i];
                if (readLe32(&data[next + 14]) == serial_) break;
                next += length;
            }
            page_ = next;
            segments_ = data[page_ + 26];
            segment_ = 0;
            segmentData_ = page_ + 27 + static_cast<size_t>(segments_);
            lastPage_ = (data[page_ + 5] & 4) != 0;
            // A packet carried on from the page before, where none was begun here (after
            // restart()), is skipped.
            if ((data[page_ + 5] & 1) && packet_.empty() && !primedPacket_) {
                while (segment_ < segments_) {
                    const int lace = data[page_ + 27 + static_cast<size_t>(segment_)];
                    segmentData_ += static_cast<size_t>(lace);
                    segment_++;
                    if (lace < 255) break;
                }
            }
            primedPacket_ = false;
            continue;
        }
        const int lace = data[page_ + 27 + static_cast<size_t>(segment_)];
        if (segmentData_ + static_cast<size_t>(lace) > data.size()) return false;
        packet_.insert(packet_.end(), data.begin() + static_cast<ptrdiff_t>(segmentData_), data.begin() + static_cast<ptrdiff_t>(segmentData_ + static_cast<size_t>(lace)));
        segmentData_ += static_cast<size_t>(lace);
        segment_++;
        if (lace < 255) {
            // The page's position is the one after the last packet ending on it.
            packetGranule_ = -1;
            bool later = false;
            for (int i = segment_; i < segments_ && !later; i++) later = data[page_ + 27 + static_cast<size_t>(i)] < 255;
            if (!later) {
                int64_t granule = 0;
                for (int i = 7; i >= 0; i--) granule = (granule << 8) | data[page_ + 6 + static_cast<size_t>(i)];
                packetGranule_ = granule;
            }
            return true;
        }
        primedPacket_ = true;  // the packet goes on: a page carrying it on is not skipped
    }
}

bool VorbisStream::open(std::shared_ptr<const std::vector<uint8_t>> bytes, std::string& error) {
    bytes_ = std::move(bytes);
    const std::vector<uint8_t>& data = *bytes_;
    makeCrc();
    if (!inverseDbMade) {
        for (int i = 0; i < 256; i++) inverseDb[i] = static_cast<float>(std::pow(10.0, (i - 255) * 7.0 / 256.0));
        inverseDbMade = true;
    }
    // Every page checked once (its CRC), and the last page of the first stream found, whose
    // position is the frames in all.
    if (data.size() < 27 || std::memcmp(data.data(), "OggS", 4) != 0) {
        error = "not an Ogg file (it does not begin with OggS)";
        return false;
    }
    const uint32_t serial = readLe32(&data[14]);
    serial_ = serial;
    for (size_t at = 0; at + 27 <= data.size();) {
        if (std::memcmp(&data[at], "OggS", 4) != 0) {
            error = "the Ogg file is damaged at byte " + std::to_string(at) + " (no page begins there)";
            return false;
        }
        const size_t count = data[at + 26];
        if (at + 27 + count > data.size()) break;
        size_t length = 27 + count;
        for (size_t i = 0; i < count; i++) length += data[at + 27 + i];
        if (at + length > data.size()) {
            error = "the Ogg file ends inside a page (it was cut short)";
            return false;
        }
        uint32_t crc = 0;
        for (size_t i = 0; i < length; i++) {
            const uint8_t byte = (i >= 22 && i < 26) ? 0 : data[at + i];
            crc = (crc << 8) ^ crcTable[((crc >> 24) ^ byte) & 0xff];
        }
        if (crc != readLe32(&data[at + 22])) {
            error = "the Ogg file is damaged at byte " + std::to_string(at) + " (a page's checksum is wrong)";
            return false;
        }
        if (readLe32(&data[at + 14]) == serial) {
            int64_t granule = 0;
            for (int i = 7; i >= 0; i--) granule = (granule << 8) | data[at + 6 + static_cast<size_t>(i)];
            if (granule >= 0) frames_ = granule;
            pages_.emplace_back(at, granule);
            if (data[at + 5] & 4) break;
        }
        at += length;
    }

    // The three headers (4.2).
    page_ = 0;
    segments_ = data[26];
    segment_ = 0;
    segmentData_ = 27 + static_cast<size_t>(segments_);
    lastPage_ = (data[5] & 4) != 0;
    primedPacket_ = false;
    auto header = [&](int type) -> bool {
        if (!nextPacket() || packet_.size() < 7 || packet_[0] != type || std::memcmp(&packet_[1], "vorbis", 6) != 0) {
            error = type == 1 ? "not Ogg Vorbis (its first packet is not Vorbis's)" : "the Vorbis headers are damaged or missing";
            return false;
        }
        return true;
    };
    if (!header(1)) return false;
    {
        Bits b{packet_.data(), packet_.size()};
        b.at = 7 * 8;
        if (b.read(32) != 0) {
            error = "a version of Vorbis after Vorbis I";
            return false;
        }
        channels_ = static_cast<int>(b.read(8));
        rate_ = static_cast<int>(b.read(32));
        b.read(32);
        b.read(32);
        b.read(32);
        setup_ = std::make_unique<VorbisSetup>();
        setup_->blocksize[0] = 1 << b.read(4);
        setup_->blocksize[1] = 1 << b.read(4);
        if (!b.flag() || channels_ == 0 || rate_ == 0 || setup_->blocksize[0] < 64 || setup_->blocksize[1] > 8192 ||
            setup_->blocksize[0] > setup_->blocksize[1]) {
            error = "the Vorbis identification header is damaged";
            return false;
        }
        if (channels_ > 2) {
            error = "Vorbis with " + std::to_string(channels_) + " channels: Frostfang plays one or two";
            return false;
        }
    }
    if (!header(3)) return false;
    {
        // The comments: LOOPSTART and LOOPLENGTH or LOOPEND, where they are.
        Bits b{packet_.data(), packet_.size()};
        b.at = 7 * 8;
        const uint32_t vendor = b.read(32);
        b.at += static_cast<size_t>(vendor) * 8;
        const uint32_t count = b.ended ? 0 : b.read(32);
        int64_t loopLength = -1;
        for (uint32_t i = 0; i < count && !b.ended; i++) {
            const uint32_t length = b.read(32);
            if (b.left() < static_cast<int64_t>(length) * 8) break;
            std::string comment(reinterpret_cast<const char*>(&packet_[b.at / 8]), length);
            b.at += static_cast<size_t>(length) * 8;
            const size_t equals = comment.find('=');
            if (equals == std::string::npos) continue;
            std::string key = comment.substr(0, equals);
            for (char& ch : key) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            const std::string value = comment.substr(equals + 1);
            char* end = nullptr;
            const long long number = std::strtoll(value.c_str(), &end, 10);
            if (end == value.c_str() || number < 0) continue;
            if (key == "LOOPSTART") loopStart_ = number;
            if (key == "LOOPLENGTH") loopLength = number;
            if (key == "LOOPEND") loopEnd_ = number;
        }
        if (loopStart_ >= 0 && loopLength > 0) loopEnd_ = loopStart_ + loopLength;
        if (loopStart_ >= 0 && loopEnd_ < 0) loopEnd_ = -1;
    }
    if (!header(5)) return false;
    VorbisSetup& s = *setup_;
    Bits b{packet_.data(), packet_.size()};
    b.at = 7 * 8;
    const int bookCount = static_cast<int>(b.read(8)) + 1;
    s.books.resize(static_cast<size_t>(bookCount));
    for (Codebook& c : s.books)
        if (!readCodebook(b, c, error)) return false;
    const int times = static_cast<int>(b.read(6)) + 1;
    for (int i = 0; i < times; i++)
        if (b.read(16) != 0) {
            error = "the setup header is damaged (a time transform not 0)";
            return false;
        }
    const int floorCount = static_cast<int>(b.read(6)) + 1;
    s.floors.resize(static_cast<size_t>(floorCount));
    for (Floor1& f : s.floors) {
        const uint32_t type = b.read(16);
        if (type == 0) {
            error = "a floor of type 0, which encoders stopped making in 2002, is not read here";
            return false;
        }
        if (type != 1 || !readFloor1(b, f, bookCount, error)) {
            if (error.empty()) error = "the setup header is damaged (a floor)";
            return false;
        }
    }
    const int residueCount = static_cast<int>(b.read(6)) + 1;
    s.residues.resize(static_cast<size_t>(residueCount));
    for (Residue& r : s.residues) {
        r.type = static_cast<int>(b.read(16));
        if (r.type > 2) {
            error = "the setup header is damaged (a residue of a type Vorbis I has not)";
            return false;
        }
        r.begin = static_cast<int>(b.read(24));
        r.end = static_cast<int>(b.read(24));
        r.partitionSize = static_cast<int>(b.read(24)) + 1;
        r.classifications = static_cast<int>(b.read(6)) + 1;
        r.classbook = static_cast<int>(b.read(8));
        if (r.classbook >= bookCount) {
            error = "a residue names a codebook there is not";
            return false;
        }
        int cascade[64];
        for (int i = 0; i < r.classifications; i++) {
            int low = static_cast<int>(b.read(3));
            if (b.flag()) low |= static_cast<int>(b.read(5)) << 3;
            cascade[i] = low;
        }
        for (int i = 0; i < r.classifications; i++)
            for (int j = 0; j < 8; j++) {
                r.books[i][j] = -1;
                if (cascade[i] & (1 << j)) {
                    r.books[i][j] = static_cast<int>(b.read(8));
                    if (r.books[i][j] >= bookCount || s.books[static_cast<size_t>(r.books[i][j])].vq.empty()) {
                        error = "a residue names a codebook it cannot use";
                        return false;
                    }
                }
            }
    }
    const int mappingCount = static_cast<int>(b.read(6)) + 1;
    s.mappings.resize(static_cast<size_t>(mappingCount));
    for (Mapping& m : s.mappings) {
        if (b.read(16) != 0) {
            error = "the setup header is damaged (a mapping not of type 0)";
            return false;
        }
        m.submaps = b.flag() ? static_cast<int>(b.read(4)) + 1 : 1;
        if (b.flag()) {
            m.couplingSteps = static_cast<int>(b.read(8)) + 1;
            const int bits = ilog(channels_ - 1);
            for (int i = 0; i < m.couplingSteps; i++) {
                m.magnitude[i] = static_cast<int>(b.read(bits));
                m.angle[i] = static_cast<int>(b.read(bits));
                if (m.magnitude[i] == m.angle[i] || m.magnitude[i] >= channels_ || m.angle[i] >= channels_) {
                    error = "the setup header is damaged (channels coupled wrongly)";
                    return false;
                }
            }
        }
        if (b.read(2) != 0) {
            error = "the setup header is damaged (a mapping's reserved bits)";
            return false;
        }
        if (m.submaps > 1)
            for (int ch = 0; ch < channels_; ch++) {
                m.mux[ch] = static_cast<int>(b.read(4));
                if (m.mux[ch] >= m.submaps) {
                    error = "the setup header is damaged (a channel in a submap there is not)";
                    return false;
                }
            }
        for (int i = 0; i < m.submaps; i++) {
            b.read(8);
            m.submapFloor[i] = static_cast<int>(b.read(8));
            m.submapResidue[i] = static_cast<int>(b.read(8));
            if (m.submapFloor[i] >= floorCount || m.submapResidue[i] >= residueCount) {
                error = "the setup header is damaged (a submap names a floor or residue there is not)";
                return false;
            }
        }
    }
    const int modeCount = static_cast<int>(b.read(6)) + 1;
    s.modes.resize(static_cast<size_t>(modeCount));
    for (Mode& m : s.modes) {
        m.blockflag = b.flag() ? 1 : 0;
        if (b.read(16) != 0 || b.read(16) != 0) {
            error = "the setup header is damaged (a mode's window or transform)";
            return false;
        }
        m.mapping = static_cast<int>(b.read(8));
        if (m.mapping >= mappingCount) {
            error = "the setup header is damaged (a mode names a mapping there is not)";
            return false;
        }
    }
    if (!b.flag() || b.ended) {
        error = "the setup header is damaged (it ends wrongly)";
        return false;
    }

    // All the work's room, once.
    for (int i = 0; i < 2; i++) {
        const int n = s.blocksize[i];
        s.imdct[i].make(n);
        const int half = n / 2;
        s.slope[i].resize(static_cast<size_t>(half));
        for (int j = 0; j < half; j++) {
            const double t = std::sin((j + 0.5) / half * kPi / 2);
            s.slope[i][static_cast<size_t>(j)] = static_cast<float>(std::sin(kPi / 2 * t * t));
        }
    }
    const size_t big = static_cast<size_t>(s.blocksize[1]);
    s.residue.assign(static_cast<size_t>(channels_), std::vector<float>(big / 2));
    s.pcm.assign(static_cast<size_t>(channels_), std::vector<float>(big));
    s.previous.assign(static_cast<size_t>(channels_), std::vector<float>(big / 2));
    s.floorY.assign(static_cast<size_t>(channels_), std::vector<int>(65));
    s.curve.resize(big / 2);
    s.interleaved.resize(big / 2 * static_cast<size_t>(channels_));
    int mostPartitions = 0;
    for (const Residue& r : s.residues) mostPartitions = std::max(mostPartitions, static_cast<int>(big / 2) * channels_ / r.partitionSize + 64);
    s.classes.resize(static_cast<size_t>(mostPartitions) * static_cast<size_t>(channels_));
    s.floorUsed.resize(static_cast<size_t>(channels_));
    s.noResidue.resize(static_cast<size_t>(channels_));

    firstPage_ = page_;
    firstSegment_ = segment_;
    firstSegments_ = segments_;
    firstSegmentData_ = segmentData_;
    firstLastPage_ = lastPage_;
    // The audio pages alone, for seek().
    pages_.erase(std::remove_if(pages_.begin(), pages_.end(), [&](const std::pair<size_t, int64_t>& p) { return p.first < firstPage_; }), pages_.end());
    restart();
    return true;
}

void VorbisStream::restart() {
    page_ = firstPage_;
    segment_ = firstSegment_;
    segments_ = firstSegments_;
    segmentData_ = firstSegmentData_;
    lastPage_ = firstLastPage_;
    primedPacket_ = false;
    emitted_ = 0;
    primed_ = false;
    previousSize_ = 0;
}

void VorbisStream::seek(int64_t frame, std::vector<float>& out) {
    const std::vector<uint8_t>& data = *bytes_;
    const int channels = channels_;
    // The last page whose position is two long blocks or more before `frame`: decoding begins at
    // the page after it, and the frames are placed by the first position a page gives after that.
    const int64_t margin = 2 * static_cast<int64_t>(setup_->blocksize[1]);
    size_t chosen = pages_.size();
    for (size_t i = 0; i < pages_.size(); i++) {
        if (pages_[i].second < 0) continue;
        if (pages_[i].second > frame - margin) break;
        chosen = i;
    }
    seekBuffer_.clear();
    int64_t first = 0;  // the frame seekBuffer_ begins at
    if (chosen + 1 >= pages_.size() || frame <= margin) {
        // Near the start: decoded from it.
        restart();
        while (emitted_ <= frame) {
            if (next(seekBuffer_) <= 0) break;
        }
    } else {
        const size_t at = pages_[chosen + 1].first;
        page_ = at;
        segments_ = data[at + 26];
        segment_ = 0;
        segmentData_ = at + 27 + static_cast<size_t>(segments_);
        lastPage_ = (data[at + 5] & 4) != 0;
        primedPacket_ = false;
        if (data[at + 5] & 1)  // the end of a packet begun on the page before: passed over
            while (segment_ < segments_) {
                const int lace = data[at + 27 + static_cast<size_t>(segment_)];
                segmentData_ += static_cast<size_t>(lace);
                segment_++;
                if (lace < 255) break;
            }
        primed_ = false;
        previousSize_ = 0;
        seeking_ = true;
        bool placed = false;
        for (;;) {
            if (!nextPacket()) break;
            if (decodePacket(seekBuffer_) < 0) break;
            const int64_t held = static_cast<int64_t>(seekBuffer_.size()) / channels;
            if (!placed && packetGranule_ >= 0) {
                placed = true;
                first = packetGranule_ - held;
            }
            if (placed && first + held > frame) break;
        }
        seeking_ = false;
        if (!placed) {  // no page said where: from the start after all
            restart();
            seekBuffer_.clear();
            first = 0;
            while (emitted_ <= frame) {
                if (next(seekBuffer_) <= 0) break;
            }
        } else {
            emitted_ = first + static_cast<int64_t>(seekBuffer_.size()) / channels;
            if (frames_ >= 0 && emitted_ > frames_) {
                seekBuffer_.resize(static_cast<size_t>(std::max<int64_t>(0, frames_ - first)) * static_cast<size_t>(channels));
                emitted_ = frames_;
            }
        }
    }
    const int64_t skip = std::clamp<int64_t>(frame - first, 0, static_cast<int64_t>(seekBuffer_.size()) / channels);
    out.insert(out.end(), seekBuffer_.begin() + skip * channels, seekBuffer_.end());
}

int VorbisStream::next(std::vector<float>& out) {
    for (;;) {
        if (frames_ >= 0 && emitted_ >= frames_) return 0;
        if (!nextPacket()) return 0;
        const int made = decodePacket(out);
        if (made < 0) return -1;
        if (made > 0) return made;
    }
}

int VorbisStream::decodePacket(std::vector<float>& out) {
    VorbisSetup& s = *setup_;
    if (packet_.empty()) return 0;
    Bits b{packet_.data(), packet_.size()};
    if (b.read(1) != 0) return 0;  // not an audio packet: passed over
    const uint32_t modeNumber = b.read(ilog(static_cast<int64_t>(s.modes.size()) - 1));
    if (modeNumber >= s.modes.size() || b.ended) return 0;
    const Mode& mode = s.modes[modeNumber];
    const int n = s.blocksize[mode.blockflag];
    const int half = n / 2;
    bool previousLong = false, nextLong = false;
    if (mode.blockflag) {
        previousLong = b.flag();
        nextLong = b.flag();
    }
    const Mapping& map = s.mappings[static_cast<size_t>(mode.mapping)];

    // 4.3.2: the floors.
    for (int ch = 0; ch < channels_; ch++) {
        const Floor1& f = s.floors[static_cast<size_t>(map.submapFloor[map.mux[ch]])];
        std::vector<int>& y = s.floorY[static_cast<size_t>(ch)];
        bool used = b.flag();
        if (used) {
            static const int kRanges[4] = {256, 128, 86, 64};
            const int range = kRanges[f.multiplier - 1];
            const int bits = ilog(range - 1);
            y[0] = static_cast<int>(b.read(bits));
            y[1] = static_cast<int>(b.read(bits));
            int offset = 2;
            for (int i = 0; i < f.partitions && used; i++) {
                const int c = f.partitionClass[i];
                const int dims = f.classDimensions[c], cbits = f.classSubclasses[c];
                const int csub = (1 << cbits) - 1;
                int cval = 0;
                if (cbits > 0) {
                    cval = s.books[static_cast<size_t>(f.classMasterbook[c])].decode(b);
                    if (cval < 0) used = false;
                }
                for (int j = 0; j < dims && used; j++) {
                    const int book = f.subclassBooks[c][cval & csub];
                    cval >>= cbits;
                    if (book >= 0) {
                        const int v = s.books[static_cast<size_t>(book)].decode(b);
                        if (v < 0) used = false;
                        y[static_cast<size_t>(offset + j)] = v;
                    } else {
                        y[static_cast<size_t>(offset + j)] = 0;
                    }
                }
                offset += dims;
            }
            if (b.ended) used = false;
        }
        s.floorUsed[static_cast<size_t>(ch)] = used;
        s.noResidue[static_cast<size_t>(ch)] = !used;
    }
    // 4.3.3: channels coupled are decoded together.
    for (int i = 0; i < map.couplingSteps; i++)
        if (!s.noResidue[static_cast<size_t>(map.magnitude[i])] || !s.noResidue[static_cast<size_t>(map.angle[i])]) {
            s.noResidue[static_cast<size_t>(map.magnitude[i])] = 0;
            s.noResidue[static_cast<size_t>(map.angle[i])] = 0;
        }

    // 4.3.4, 8.6: the residues, submap by submap.
    for (int ch = 0; ch < channels_; ch++) std::fill(s.residue[static_cast<size_t>(ch)].begin(), s.residue[static_cast<size_t>(ch)].begin() + half, 0.0f);
    for (int sub = 0; sub < map.submaps; sub++) {
        float* vectors[256];
        bool skip[256];
        int count = 0;
        for (int ch = 0; ch < channels_; ch++)
            if (map.mux[ch] == sub) {
                vectors[count] = s.residue[static_cast<size_t>(ch)].data();
                skip[count] = s.noResidue[static_cast<size_t>(ch)] != 0;
                count++;
            }
        const Residue& r = s.residues[static_cast<size_t>(map.submapResidue[sub])];
        int vectorCount = count;
        int size = half;
        float* one[1];
        bool oneSkip[1] = {false};
        float** into = vectors;
        bool* skipping = skip;
        if (r.type == 2) {
            bool any = false;
            for (int i = 0; i < count; i++) any = any || !skip[i];
            if (!any) continue;
            std::fill(s.interleaved.begin(), s.interleaved.begin() + half * count, 0.0f);
            one[0] = s.interleaved.data();
            into = one;
            skipping = oneSkip;
            vectorCount = 1;
            size = half * count;
        }
        const Codebook& classbook = s.books[static_cast<size_t>(r.classbook)];
        const int begin = std::min(r.begin, size), end = std::min(r.end, size);
        const int perCodeword = classbook.dimensions;
        const int toRead = (end - begin) / r.partitionSize;
        const int stride = toRead + perCodeword;
        bool stop = toRead <= 0 || perCodeword <= 0;
        for (int pass = 0; pass < 8 && !stop; pass++) {
            int partition = 0;
            while (partition < toRead && !stop) {
                if (pass == 0)
                    for (int j = 0; j < vectorCount && !stop; j++) {
                        if (skipping[j]) continue;
                        int temp = classbook.decode(b);
                        if (temp < 0) {
                            stop = true;
                            break;
                        }
                        for (int i = perCodeword - 1; i >= 0; i--) {
                            s.classes[static_cast<size_t>(j * stride + i + partition)] = temp % r.classifications;
                            temp /= r.classifications;
                        }
                    }
                for (int i = 0; i < perCodeword && partition < toRead && !stop; i++, partition++)
                    for (int j = 0; j < vectorCount && !stop; j++) {
                        if (skipping[j]) continue;
                        const int vqclass = s.classes[static_cast<size_t>(j * stride + partition)];
                        const int vqbook = r.books[vqclass][pass];
                        if (vqbook < 0) continue;
                        const Codebook& book = s.books[static_cast<size_t>(vqbook)];
                        float* v = into[j] + begin + partition * r.partitionSize;
                        const int dims = book.dimensions;
                        if (r.type == 0) {
                            const int step = r.partitionSize / dims;
                            for (int k = 0; k < step; k++) {
                                const int entry = book.decode(b);
                                if (entry < 0) {
                                    stop = true;
                                    break;
                                }
                                const float* q = &book.vq[static_cast<size_t>(entry) * static_cast<size_t>(dims)];
                                for (int d = 0; d < dims; d++) v[k + d * step] += q[d];
                            }
                        } else {
                            for (int k = 0; k < r.partitionSize;) {
                                const int entry = book.decode(b);
                                if (entry < 0) {
                                    stop = true;
                                    break;
                                }
                                const float* q = &book.vq[static_cast<size_t>(entry) * static_cast<size_t>(dims)];
                                for (int d = 0; d < dims && k < r.partitionSize; d++) v[k++] += q[d];
                            }
                        }
                    }
            }
        }
        if (r.type == 2)
            for (int i = 0; i < half; i++)
                for (int j = 0; j < count; j++) vectors[j][i] = s.interleaved[static_cast<size_t>(i * count + j)];
    }

    // 4.3.5: coupling undone, the last step first.
    for (int i = map.couplingSteps - 1; i >= 0; i--) {
        float* m = s.residue[static_cast<size_t>(map.magnitude[i])].data();
        float* a = s.residue[static_cast<size_t>(map.angle[i])].data();
        for (int j = 0; j < half; j++) {
            const float mv = m[j], av = a[j];
            if (mv > 0) {
                if (av > 0) {
                    a[j] = mv - av;
                } else {
                    a[j] = mv;
                    m[j] = mv + av;
                }
            } else {
                if (av > 0) {
                    a[j] = mv + av;
                } else {
                    a[j] = mv;
                    m[j] = mv - av;
                }
            }
        }
    }

    // 4.3.6: each channel's floor curve (7.2.4) times its residue, the inverse MDCT, the window.
    const int leftN = (mode.blockflag && !previousLong) ? s.blocksize[0] / 2 : half;
    const int rightN = (mode.blockflag && !nextLong) ? s.blocksize[0] / 2 : half;
    const int leftStart = n / 4 - leftN / 2;
    const int rightStart = 3 * n / 4 - rightN / 2;
    const std::vector<float>& leftSlope = s.slope[leftN == s.blocksize[0] / 2 ? 0 : 1];
    const std::vector<float>& rightSlope = s.slope[rightN == s.blocksize[0] / 2 ? 0 : 1];
    for (int ch = 0; ch < channels_; ch++) {
        float* pcm = s.pcm[static_cast<size_t>(ch)].data();
        if (!s.floorUsed[static_cast<size_t>(ch)]) {
            std::fill(pcm, pcm + n, 0.0f);
            continue;
        }
        const Floor1& f = s.floors[static_cast<size_t>(map.submapFloor[map.mux[ch]])];
        const std::vector<int>& y = s.floorY[static_cast<size_t>(ch)];
        static const int kRanges[4] = {256, 128, 86, 64};
        const int range = kRanges[f.multiplier - 1];
        int finalY[65];
        bool step2[65];
        finalY[0] = y[0];
        finalY[1] = y[1];
        step2[0] = step2[1] = true;
        for (int i = 2; i < f.values; i++) {
            const int low = f.low[i], high = f.high[i];
            const int predicted = renderPoint(f.x[low], finalY[low], f.x[high], finalY[high], f.x[i]);
            const int val = y[static_cast<size_t>(i)];
            const int highroom = range - predicted, lowroom = predicted;
            const int room = highroom < lowroom ? highroom * 2 : lowroom * 2;
            if (val != 0) {
                step2[low] = step2[high] = true;
                step2[i] = true;
                if (val >= room)
                    finalY[i] = highroom > lowroom ? val - lowroom + predicted : predicted - val + highroom - 1;
                else
                    finalY[i] = (val & 1) ? predicted - (val + 1) / 2 : predicted + val / 2;
            } else {
                step2[i] = false;
                finalY[i] = predicted;
            }
        }
        float* curve = s.curve.data();
        int hx = 0, hy = 0, lx = 0, ly = finalY[f.order[0]] * f.multiplier;
        for (int i = 1; i < f.values; i++) {
            const int at = f.order[i];
            if (!step2[at]) continue;
            hy = finalY[at] * f.multiplier;
            hx = f.x[at];
            renderLine(lx, ly, hx, hy, curve, half);
            lx = hx;
            ly = hy;
        }
        if (hx < half) renderLine(hx, hy, half, hy, curve, half);
        float* r = s.residue[static_cast<size_t>(ch)].data();
        for (int i = 0; i < half; i++) r[i] *= curve[i];
        s.imdct[mode.blockflag].run(r, pcm);
        for (int i = 0; i < leftStart; i++) pcm[i] = 0;
        for (int i = 0; i < leftN; i++) pcm[leftStart + i] *= leftSlope[static_cast<size_t>(i)];
        for (int i = 0; i < rightN; i++) pcm[rightStart + i] *= rightSlope[static_cast<size_t>(rightN - 1 - i)];
        for (int i = rightStart + rightN; i < n; i++) pcm[i] = 0;
    }

    // 4.3.7, 4.3.8: overlapped with the last block's right half, from its middle to this one's.
    int made = 0;
    if (primed_) {
        const int start = n / 4 - previousSize_ / 4;  // the last block's middle, in this block's places
        made = half - start;
        int keep = made;
        if (frames_ >= 0 && !seeking_ && emitted_ + keep > frames_) keep = static_cast<int>(std::max<int64_t>(0, frames_ - emitted_));
        const size_t base = out.size();
        out.resize(base + static_cast<size_t>(keep) * static_cast<size_t>(channels_));
        float* o = out.data() + base;
        const int previousHalf = previousSize_ / 2;
        for (int ch = 0; ch < channels_; ch++) {
            const float* pcm = s.pcm[static_cast<size_t>(ch)].data();
            const float* last = s.previous[static_cast<size_t>(ch)].data();
            for (int i = 0; i < keep; i++) {
                const int c = start + i;
                float v = c >= 0 ? pcm[c] : 0.0f;
                if (i < previousHalf) v += last[i];
                o[static_cast<size_t>(i) * static_cast<size_t>(channels_) + static_cast<size_t>(ch)] = v;
            }
        }
        made = keep;
        if (!seeking_) emitted_ += keep;
    }
    for (int ch = 0; ch < channels_; ch++)
        std::copy(s.pcm[static_cast<size_t>(ch)].begin() + half, s.pcm[static_cast<size_t>(ch)].begin() + n, s.previous[static_cast<size_t>(ch)].begin());
    previousSize_ = n;
    primed_ = true;
    return made;
}

bool VorbisStream::decodeAll(std::shared_ptr<const std::vector<uint8_t>> bytes, int& channels, int& rate, std::vector<float>& samples, int64_t& loopStart,
                             int64_t& loopEnd, std::string& error) {
    VorbisStream v;
    if (!v.open(std::move(bytes), error)) return false;
    channels = v.channels();
    rate = v.rate();
    loopStart = v.loopStart();
    loopEnd = v.loopEnd();
    if (v.frames() > 0) samples.reserve(static_cast<size_t>(v.frames()) * static_cast<size_t>(channels));
    for (;;) {
        const int made = v.next(samples);
        if (made < 0) {
            error = v.error();
            return false;
        }
        if (made == 0) break;
    }
    return true;
}

}  // namespace frostfang::sound
