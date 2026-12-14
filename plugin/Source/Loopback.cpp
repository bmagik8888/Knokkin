#include "Loopback.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <cmath>
#include <algorithm>
#include <chrono>

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <mmdeviceapi.h>
 #include <audioclient.h>
 #include <mmreg.h>
 #pragma comment (lib, "ole32.lib")
#endif

namespace knokk
{
struct Loopback::Impl
{
    mutable std::mutex m;
    std::vector<float> buf;
    std::atomic<bool> run { false }, quit { false };
    std::atomic<int> count { 0 };
    std::thread th;
    std::string why;
    double rate = 44100;

#if defined (_WIN32)
    void loop()
    {
        HRESULT hrInit = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr; IAudioClient* ac = nullptr; IAudioCaptureClient* cc = nullptr; WAVEFORMATEX* wf = nullptr;
        auto fail = [&] (const char* w) { std::lock_guard<std::mutex> g (m); why = w; };
        do
        {
            if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) &en))) { fail ("no audio devices"); break; }
            if (FAILED (en->GetDefaultAudioEndpoint (eRender, eConsole, &dev))) { fail ("no output device"); break; }
            if (FAILED (dev->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) &ac))) { fail ("the output device refused"); break; }
            if (FAILED (ac->GetMixFormat (&wf))) { fail ("no mix format"); break; }
            if (FAILED (ac->Initialize (AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, wf, nullptr))) { fail ("loopback isn't allowed on this device"); break; }
            if (FAILED (ac->GetService (__uuidof (IAudioCaptureClient), (void**) &cc))) { fail ("no capture service"); break; }
            bool isFloat = wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT
                        || (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE && ((WAVEFORMATEXTENSIBLE*) wf)->SubFormat.Data1 == 3);   // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT
            int ch = std::max<int> (1, wf->nChannels), bits = wf->wBitsPerSample;
            double inRate = wf->nSamplesPerSec, step = inRate / rate, phase = 0;
            float prev = 0;
            if (FAILED (ac->Start())) { fail ("couldn't start listening"); break; }
            run.store (true);
            std::vector<float> mono;
            auto t0 = std::chrono::steady_clock::now();
            while (! quit.load())
            {
                Sleep (8);
                UINT32 packet = 0; bool got = false;
                while (SUCCEEDED (cc->GetNextPacketSize (&packet)) && packet > 0)
                {
                    got = true;
                    BYTE* data = nullptr; UINT32 frames = 0; DWORD flags = 0;
                    if (FAILED (cc->GetBuffer (&data, &frames, &flags, nullptr, nullptr))) break;
                    mono.assign (frames, 0.f);
                    if (! (flags & AUDCLNT_BUFFERFLAGS_SILENT) && data != nullptr)
                        for (UINT32 f = 0; f < frames; ++f)
                        {
                            float s = 0;
                            for (int c = 0; c < ch; ++c)
                            {
                                if (isFloat && bits == 32) s += ((const float*) data)[f * ch + c];
                                else if (bits == 16) s += ((const int16_t*) data)[f * ch + c] / 32768.f;
                                else if (bits == 32) s += ((const int32_t*) data)[f * ch + c] / 2147483648.f;
                                else if (bits == 24) { const uint8_t* b = data + (f * ch + c) * 3; int v = (b[0] << 8 | b[1] << 16 | b[2] << 24) >> 8; s += v / 8388608.f; }
                            }
                            mono[f] = s / (float) ch;
                        }
                    cc->ReleaseBuffer (frames);
                    // to the plug-in's rate, linear
                    std::lock_guard<std::mutex> g (m);
                    for (UINT32 f = 0; f < frames; ++f)
                    {
                        float cur = mono[f];
                        while (phase < 1.0) { buf.push_back (prev + (cur - prev) * (float) phase); phase += step; }
                        phase -= 1.0; prev = cur;
                    }
                    count.store ((int) buf.size());
                    if (buf.size() > (size_t) (rate * 600)) quit.store (true);   // ten minutes at most
                }
                // Windows sends nothing while nothing plays: that time is silence, so the bars stay in time
                if (! got)
                {
                    double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                    size_t want = (size_t) std::max (0.0, (el - .03) * rate);
                    std::lock_guard<std::mutex> g (m);
                    if (buf.size() < want) { buf.resize (want, 0.f); count.store ((int) buf.size()); }
                }
            }
            ac->Stop();
        } while (false);
        if (cc) cc->Release(); if (ac) ac->Release(); if (dev) dev->Release(); if (en) en->Release(); if (wf) CoTaskMemFree (wf);
        run.store (false);
        if (SUCCEEDED (hrInit)) CoUninitialize();
    }
#endif
};

Loopback::Loopback() : impl (std::make_unique<Impl>()) {}
Loopback::~Loopback() { stop(); }

bool Loopback::start (double rate)
{
    stop();
    { std::lock_guard<std::mutex> g (impl->m); impl->buf.clear(); impl->why.clear(); impl->count.store (0); impl->buf.reserve ((size_t) (rate * 40)); }
    impl->rate = rate > 0 ? rate : 44100;
#if defined (_WIN32)
    impl->quit.store (false);
    impl->th = std::thread ([this] { impl->loop(); });
    for (int i = 0; i < 100 && ! impl->run.load(); ++i)   // up to a second for the device to open
    {
        { std::lock_guard<std::mutex> g (impl->m); if (! impl->why.empty()) break; }
        std::this_thread::sleep_for (std::chrono::milliseconds (10));
    }
    return impl->run.load();
#else
    impl->why = "listening to the computer's sound needs Windows: route a track into KNOKKIN's side-chain";
    return false;
#endif
}

void Loopback::stop()
{
    if (! impl) return;
    impl->quit.store (true);
    if (impl->th.joinable()) impl->th.join();
}

bool Loopback::running() const { return impl->run.load(); }
int Loopback::size() const { return impl->count.load(); }
std::vector<float> Loopback::copy (int from) const
{
    std::lock_guard<std::mutex> g (impl->m);
    from = std::clamp (from, 0, (int) impl->buf.size());
    return std::vector<float> (impl->buf.begin() + from, impl->buf.end());
}
std::string Loopback::problem() const { std::lock_guard<std::mutex> g (impl->m); return impl->why; }
} // namespace knokk
