#pragma once
// CAPTURE's ears when nothing is routed into KNOKKIN: what the computer is playing (Windows' loopback of the default
// output, the DAW's own master out). FL Studio gives an instrument no audio input unless a track is routed to its
// side-chain, so without this CAPTURE heard silence. Plain C++ here; the Windows code lives in Loopback.cpp.
#include <vector>
#include <string>
#include <memory>

namespace knokk
{
class Loopback
{
public:
    Loopback();
    ~Loopback();
    /// Start listening (resampled to `rate`, mono). False with a reason when the system can't do it (macOS, no device).
    bool start (double rate);
    void stop();
    bool running() const;
    /// Samples heard so far (at the rate given to start). Lock-free: the audio thread reads it at the bar line.
    int size() const;
    /// A copy of what was heard from sample `from` on.
    std::vector<float> copy (int from = 0) const;
    /// The sample index of a moment (now100ns() units), on the sound card's clock: the bar line CAPTURE starts on.
    int indexAt (long long t100ns) const;
    static long long now100ns();   // lock-free, safe on the audio thread
    std::string problem() const;
    struct Impl;
private:
    std::unique_ptr<Impl> impl;
};
} // namespace knokk
