using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// Records what is playing on the computer (the default speakers, through Windows' WASAPI loopback), so a beat
/// playing in a browser or a DAW can be heard and an 808 line written under it. Runs on its own thread.
/// </summary>
public sealed class SoundCapture
{
    const int MaxSeconds = 30;
    Thread thread; volatile bool stopping;
    readonly List<float> mono = new(); int rate = 48000;
    readonly object gate = new();
    public string Error { get; private set; }
    public bool Running => thread != null && thread.IsAlive;
    public double Seconds { get { lock (gate) return mono.Count / (double)rate; } }
    public double Level;   // a rough meter, 0..1
    public event Action Finished;

    public void Start()
    {
        stopping = false; Error = null;
        lock (gate) mono.Clear();
        thread = new Thread(Run) { IsBackground = true, Name = "capture" };
        thread.SetApartmentState(ApartmentState.MTA);
        thread.Start();
    }

    public void Stop() => stopping = true;

    /// <summary>The recording as mono at the engine's rate.</summary>
    public float[] Take()
    {
        float[] src; int sr;
        lock (gate) { src = mono.ToArray(); sr = rate; }
        if (sr == Engine.SampleRate || src.Length == 0) return src;
        int n = (int)((long)src.Length * Engine.SampleRate / sr);
        var o = new float[n]; double step = sr / (double)Engine.SampleRate;
        for (int i = 0; i < n; ++i) { double x = i * step; int j = (int)x; double fr = x - j; float a = src[Math.Min(j, src.Length - 1)], c = src[Math.Min(j + 1, src.Length - 1)]; o[i] = (float)(a + (c - a) * fr); }
        return o;
    }

    void Run()
    {
        object enumObj = null, clientObj = null, captureObj = null;
        IntPtr fmt = IntPtr.Zero;
        try
        {
            enumObj = Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")));
            var en = (IMMDeviceEnumerator)enumObj;
            Check(en.GetDefaultAudioEndpoint(0 /* render */, 0 /* console */, out var dev), "No speakers or headphones were found to listen to.");
            var iid = typeof(IAudioClient).GUID;
            Check(dev.Activate(ref iid, 23 /* CLSCTX_ALL */, IntPtr.Zero, out clientObj), "Couldn't open the sound output.");
            var client = (IAudioClient)clientObj;
            Check(client.GetMixFormat(out fmt), "Couldn't read the sound format.");
            int tag = Marshal.ReadInt16(fmt, 0), ch = Marshal.ReadInt16(fmt, 2), bits = Marshal.ReadInt16(fmt, 14);
            int sr = Marshal.ReadInt32(fmt, 4), block = Marshal.ReadInt16(fmt, 12);
            bool isFloat = tag == 3 || (tag == unchecked((short)0xFFFE) && Marshal.ReadInt16(fmt, 24) == 3);
            lock (gate) rate = sr;
            Check(client.Initialize(0 /* shared */, 0x00020000 /* loopback */, 10_000_000, 0, fmt, IntPtr.Zero), "Couldn't start listening to the computer's sound.");
            var ciid = typeof(IAudioCaptureClient).GUID;
            Check(client.GetService(ref ciid, out captureObj), "Couldn't start listening to the computer's sound.");
            var cap = (IAudioCaptureClient)captureObj;
            Check(client.Start(), "Couldn't start listening to the computer's sound.");
            var sw = System.Diagnostics.Stopwatch.StartNew();
            long writtenFrames = 0;
            while (!stopping && sw.Elapsed.TotalSeconds < MaxSeconds)
            {
                Thread.Sleep(10);
                while (cap.GetNextPacketSize(out uint packet) == 0 && packet > 0)
                {
                    if (cap.GetBuffer(out IntPtr data, out uint frames, out uint flags, out _, out _) != 0) break;
                    double peak = 0;
                    lock (gate)
                    {
                        for (int f = 0; f < frames; ++f)
                        {
                            double s = 0;
                            if ((flags & 2) == 0)   // not marked silent
                                for (int c = 0; c < ch; ++c)
                                {
                                    int o = f * block + c * (bits / 8);
                                    s += isFloat && bits == 32 ? BitConverter.Int32BitsToSingle(Marshal.ReadInt32(data, o))
                                       : bits == 16 ? Marshal.ReadInt16(data, o) / 32768.0
                                       : bits == 32 ? Marshal.ReadInt32(data, o) / 2147483648.0 : 0;
                                }
                            s /= ch; peak = Math.Max(peak, Math.Abs(s));
                            mono.Add((float)s);
                        }
                    }
                    writtenFrames += frames;
                    Level = Math.Max(peak, Level * 0.85);
                    cap.ReleaseBuffer(frames);
                }
                // while nothing plays Windows sends no packets: keep time with silence, once something has been heard
                long due = (long)(sw.Elapsed.TotalSeconds * sr);
                if (writtenFrames > 0 && due - writtenFrames > sr / 5)
                {
                    lock (gate) for (long k = writtenFrames; k < due - sr / 10; ++k) mono.Add(0);
                    writtenFrames = due - sr / 10;
                }
            }
            client.Stop();
        }
        catch (Exception ex) { Error = ex is CaptureError ? ex.Message : "Couldn't listen to the computer's sound: " + ex.Message; }
        finally
        {
            if (fmt != IntPtr.Zero) Marshal.FreeCoTaskMem(fmt);
            foreach (var o in new[] { captureObj, clientObj, enumObj }) if (o != null && Marshal.IsComObject(o)) Marshal.ReleaseComObject(o);
            Finished?.Invoke();
        }
    }

    sealed class CaptureError : Exception { public CaptureError(string m) : base(m) { } }
    static void Check(int hr, string message) { if (hr != 0) throw new CaptureError(message); }

    [ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDeviceEnumerator
    {
        [PreserveSig] int EnumAudioEndpoints(int dataFlow, int stateMask, out IntPtr devices);
        [PreserveSig] int GetDefaultAudioEndpoint(int dataFlow, int role, out IMMDevice endpoint);
    }

    [ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDevice
    {
        [PreserveSig] int Activate(ref Guid iid, int clsCtx, IntPtr activationParams, [MarshalAs(UnmanagedType.IUnknown)] out object iface);
    }

    [ComImport, Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioClient
    {
        [PreserveSig] int Initialize(int shareMode, int streamFlags, long bufferDuration, long periodicity, IntPtr format, IntPtr sessionGuid);
        [PreserveSig] int GetBufferSize(out uint frames);
        [PreserveSig] int GetStreamLatency(out long latency);
        [PreserveSig] int GetCurrentPadding(out uint padding);
        [PreserveSig] int IsFormatSupported(int shareMode, IntPtr format, out IntPtr closest);
        [PreserveSig] int GetMixFormat(out IntPtr format);
        [PreserveSig] int GetDevicePeriod(out long defaultPeriod, out long minimumPeriod);
        [PreserveSig] int Start();
        [PreserveSig] int Stop();
        [PreserveSig] int Reset();
        [PreserveSig] int SetEventHandle(IntPtr handle);
        [PreserveSig] int GetService(ref Guid iid, [MarshalAs(UnmanagedType.IUnknown)] out object service);
    }

    [ComImport, Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioCaptureClient
    {
        [PreserveSig] int GetBuffer(out IntPtr data, out uint frames, out uint flags, out ulong devicePosition, out ulong qpcPosition);
        [PreserveSig] int ReleaseBuffer(uint frames);
        [PreserveSig] int GetNextPacketSize(out uint frames);
    }
}
