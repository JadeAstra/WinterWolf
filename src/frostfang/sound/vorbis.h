// Ogg Vorbis read by a decoder of our own (plans/jadegate-plan.html, part E6), written from Xiph's
// Vorbis I specification: the Ogg pages and packets, the three headers, codebooks, floors of type
// 1, residues of types 0 to 2, channel coupling, the inverse MDCT and the windows' overlap. Not
// read: floors of type 0, which no encoder has made since 2002, and more than two channels.
// Checked against Xiph's own decoder (oggdec) on files Xiph's encoder made (tests/remote/sound).

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace frostfang::sound {

struct VorbisSetup;  // vorbis.cpp

class VorbisStream {
public:
    VorbisStream();
    ~VorbisStream();
    VorbisStream(const VorbisStream&) = delete;
    VorbisStream& operator=(const VorbisStream&) = delete;

    // Reads the headers; false, with `error` saying why, where the bytes are not Ogg Vorbis read
    // here. All a stream needs as it plays is made here, so next() allocates nothing but `out`.
    bool open(std::shared_ptr<const std::vector<uint8_t>> bytes, std::string& error);
    int channels() const { return channels_; }
    int rate() const { return rate_; }
    // Frames in all, from the last page's position; -1 where it cannot be told.
    int64_t frames() const { return frames_; }
    // From the comments LOOPSTART and LOOPLENGTH (or LOOPEND), as games' music often has: frames,
    // or -1.
    int64_t loopStart() const { return loopStart_; }
    int64_t loopEnd() const { return loopEnd_; }

    // The next frames decoded, appended to `out`, interleaved: how many; 0 at the end, -1 where the
    // stream is damaged past reading (error() says how).
    int next(std::vector<float>& out);
    // Back to the first frame.
    void restart();
    // To `frame`: the frames from there appended to `out`, decoded from the page before it (by the
    // pages' positions), so that a loop's start is reached without decoding all before it.
    void seek(int64_t frame, std::vector<float>& out);
    const std::string& error() const { return error_; }

    // All of it, decoded.
    static bool decodeAll(std::shared_ptr<const std::vector<uint8_t>> bytes, int& channels, int& rate, std::vector<float>& samples, int64_t& loopStart,
                          int64_t& loopEnd, std::string& error);

private:
    bool nextPacket();
    int decodePacket(std::vector<float>& out);

    std::shared_ptr<const std::vector<uint8_t>> bytes_;
    std::unique_ptr<VorbisSetup> setup_;
    int channels_ = 0, rate_ = 0;
    int64_t frames_ = -1, loopStart_ = -1, loopEnd_ = -1;
    std::string error_;

    // Where the pages are read from: the page and its segment next to read.
    uint32_t serial_ = 0;
    size_t page_ = 0;
    int segment_ = 0, segments_ = 0;
    size_t segmentData_ = 0;
    bool lastPage_ = false;
    bool primedPacket_ = false;  // a packet goes on onto the next page
    int64_t packetGranule_ = -1;  // the position after the packet just read, where its page gives it
    std::vector<std::pair<size_t, int64_t>> pages_;  // the audio pages: where, and their positions
    std::vector<float> seekBuffer_;
    bool seeking_ = false;
    // Where the first audio packet begins, for restart().
    size_t firstPage_ = 0, firstSegmentData_ = 0;
    int firstSegment_ = 0, firstSegments_ = 0;
    bool firstLastPage_ = false;
    std::vector<uint8_t> packet_;
    int64_t emitted_ = 0;
    bool primed_ = false;  // the first audio packet gives no frames
    int previousSize_ = 0;
};

}  // namespace frostfang::sound
