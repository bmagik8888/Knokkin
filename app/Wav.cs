using System.Runtime.InteropServices;

namespace Subline;

/// <summary>Reads a WAV file (PCM 8/16/24/32 or float) as mono at the engine's rate.</summary>
public static class Wav
{
    public static float[] ReadMono(string path)
    {
        var b = File.ReadAllBytes(path);
        if (b.Length < 12 || b[0] != 'R' || b[1] != 'I' || b[2] != 'F' || b[3] != 'F') throw new InvalidDataException("This file isn't a WAV file.");
        int p = 12, fmt = 1, ch = 1, sr = 44100, bits = 16; int dataAt = -1, dataLen = 0;
        while (p + 8 <= b.Length)
        {
            string id = System.Text.Encoding.ASCII.GetString(b, p, 4); int len = BitConverter.ToInt32(b, p + 4);
            if (id == "fmt ") { fmt = BitConverter.ToUInt16(b, p + 8); ch = BitConverter.ToUInt16(b, p + 10); sr = BitConverter.ToInt32(b, p + 12); bits = BitConverter.ToUInt16(b, p + 22); if (fmt == 0xFFFE) fmt = BitConverter.ToUInt16(b, p + 32); }
            else if (id == "data") { dataAt = p + 8; dataLen = Math.Min(len, b.Length - dataAt); break; }
            p += 8 + len + (len & 1);
        }
        if (dataAt < 0) throw new InvalidDataException("The WAV file has no sound data.");
        int bps = bits / 8, frames = dataLen / (bps * ch);
        var mono = new float[frames];
        for (int i = 0; i < frames; ++i)
        {
            double s = 0;
            for (int c = 0; c < ch; ++c)
            {
                int o = dataAt + (i * ch + c) * bps;
                s += fmt == 3 && bits == 32 ? BitConverter.ToSingle(b, o)
                   : bits == 16 ? BitConverter.ToInt16(b, o) / 32768.0
                   : bits == 24 ? ((b[o] | (b[o + 1] << 8) | ((sbyte)b[o + 2] << 16))) / 8388608.0
                   : bits == 32 ? BitConverter.ToInt32(b, o) / 2147483648.0
                   : (b[o] - 128) / 128.0;
            }
            mono[i] = (float)(s / ch);
        }
        if (sr == Engine.SampleRate) return mono;
        int n = (int)((long)frames * Engine.SampleRate / sr);
        var o2 = new float[n]; double step = sr / (double)Engine.SampleRate;
        for (int i = 0; i < n; ++i) { double x = i * step; int j = (int)x; double fr = x - j; float a = mono[Math.Min(j, frames - 1)], c = mono[Math.Min(j + 1, frames - 1)]; o2[i] = (float)(a + (c - a) * fr); }
        return o2;
    }

    public static void WriteStereo16(string path, short[] interleaved)
    {
        using var w = new BinaryWriter(File.Create(path));
        int dataLen = interleaved.Length * 2;
        w.Write("RIFF"u8); w.Write(36 + dataLen); w.Write("WAVE"u8);
        w.Write("fmt "u8); w.Write(16); w.Write((short)1); w.Write((short)2); w.Write(Engine.SampleRate); w.Write(Engine.SampleRate * 4); w.Write((short)4); w.Write((short)16);
        w.Write("data"u8); w.Write(dataLen);
        foreach (var s in interleaved) w.Write(s);
    }
}

/// <summary>Sound out through the Windows waveOut API, four buffers on a background thread.</summary>
public sealed class AudioOut : IDisposable
{
    [StructLayout(LayoutKind.Sequential)] struct WaveFormat { public short Tag, Channels; public int Rate, Bytes; public short Align, Bits, Extra; }
    [StructLayout(LayoutKind.Sequential)] struct WaveHdr { public IntPtr Data; public int Length, Recorded; public IntPtr User; public int Flags, Loops; public IntPtr Next, Reserved; }
    [DllImport("winmm.dll")] static extern int waveOutOpen(out IntPtr h, int dev, ref WaveFormat f, IntPtr cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int waveOutPrepareHeader(IntPtr h, IntPtr hdr, int size);
    [DllImport("winmm.dll")] static extern int waveOutUnprepareHeader(IntPtr h, IntPtr hdr, int size);
    [DllImport("winmm.dll")] static extern int waveOutWrite(IntPtr h, IntPtr hdr, int size);
    [DllImport("winmm.dll")] static extern int waveOutReset(IntPtr h);
    [DllImport("winmm.dll")] static extern int waveOutClose(IntPtr h);

    const int Frames = 1024, Count = 4, WHDR_DONE = 1;
    readonly Engine engine; IntPtr dev; Thread thread; volatile bool running;
    readonly IntPtr[] hdrs = new IntPtr[Count]; readonly IntPtr[] datas = new IntPtr[Count];
    public bool Ok { get; private set; }

    public AudioOut(Engine e)
    {
        engine = e;
        var f = new WaveFormat { Tag = 1, Channels = 2, Rate = Engine.SampleRate, Bits = 16, Align = 4, Bytes = Engine.SampleRate * 4 };
        if (waveOutOpen(out dev, -1, ref f, IntPtr.Zero, IntPtr.Zero, 0) != 0) return;
        int hs = Marshal.SizeOf<WaveHdr>();
        for (int i = 0; i < Count; ++i)
        {
            datas[i] = Marshal.AllocHGlobal(Frames * 4);
            hdrs[i] = Marshal.AllocHGlobal(hs);
            Marshal.StructureToPtr(new WaveHdr { Data = datas[i], Length = Frames * 4 }, hdrs[i], false);
            waveOutPrepareHeader(dev, hdrs[i], hs);
        }
        Ok = true; running = true;
        thread = new Thread(Loop) { IsBackground = true, Priority = ThreadPriority.AboveNormal, Name = "audio" };
        thread.Start();
    }

    void Loop()
    {
        var buf = new short[Frames * 2]; int hs = Marshal.SizeOf<WaveHdr>();
        for (int i = 0; i < Count; ++i) Fill(i, buf, hs);
        while (running)
        {
            bool any = false;
            for (int i = 0; i < Count && running; ++i)
            {
                var h = Marshal.PtrToStructure<WaveHdr>(hdrs[i]);
                if ((h.Flags & WHDR_DONE) != 0) { Fill(i, buf, hs); any = true; }
            }
            if (!any) Thread.Sleep(3);
        }
    }

    void Fill(int i, short[] buf, int hs)
    {
        engine.Render(buf, Frames);
        Marshal.Copy(buf, 0, datas[i], buf.Length);
        waveOutWrite(dev, hdrs[i], hs);
    }

    public void Dispose()
    {
        if (!Ok) return;
        running = false; thread?.Join(500);
        waveOutReset(dev);
        int hs = Marshal.SizeOf<WaveHdr>();
        for (int i = 0; i < Count; ++i) { waveOutUnprepareHeader(dev, hdrs[i], hs); Marshal.FreeHGlobal(hdrs[i]); Marshal.FreeHGlobal(datas[i]); }
        waveOutClose(dev); Ok = false;
    }
}
