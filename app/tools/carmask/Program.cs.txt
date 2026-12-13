using System; using System.Drawing; using System.Drawing.Imaging; using System.Linq;
using Microsoft.ML.OnnxRuntime; using Microsoft.ML.OnnxRuntime.Tensors;
// args: model.onnx size out-dir image...
var sess = new InferenceSession(args[0]);
int S = int.Parse(args[1]); string outDir = args[2];
var inName = sess.InputMetadata.Keys.First();
Console.WriteLine("input " + inName + " " + string.Join("x", sess.InputMetadata[inName].Dimensions));
bool imagenet = args.Length > 3 && args[3] == "imagenet";
foreach (var path in args.Skip(imagenet ? 4 : 3))
{
    using var src = new Bitmap(path);
    using var small = new Bitmap(S, S, PixelFormat.Format24bppRgb);
    using (var g = Graphics.FromImage(small)) { g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic; g.DrawImage(src, 0, 0, S, S); }
    var t = new DenseTensor<float>(new[] { 1, 3, S, S });
    float[] mean = imagenet ? new[] { .485f, .456f, .406f } : new[] { .5f, .5f, .5f }, std = imagenet ? new[] { .229f, .224f, .225f } : new[] { 1f, 1f, 1f };
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { var c = small.GetPixel(x, y); t[0,0,y,x] = (c.R/255f - mean[0]) / std[0]; t[0,1,y,x] = (c.G/255f - mean[1]) / std[1]; t[0,2,y,x] = (c.B/255f - mean[2]) / std[2]; }
    using var res = sess.Run(new[] { NamedOnnxValue.CreateFromTensor(inName, t) });
    var o = res.First().AsTensor<float>().ToArray();
    bool sig = imagenet; // BiRefNet gives logits
    float mn = o.Min(), mx = o.Max();
    using var m = new Bitmap(S, S, PixelFormat.Format24bppRgb);
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float v = o[y * S + x]; v = sig ? 1f / (1f + MathF.Exp(-v)) : (v - mn) / (mx - mn + 1e-6f); int b = (int)Math.Clamp(v * 255, 0, 255); m.SetPixel(x, y, Color.FromArgb(b, b, b)); }
    using var big = new Bitmap(src.Width, src.Height, PixelFormat.Format24bppRgb);
    using (var g = Graphics.FromImage(big)) { g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half; g.DrawImage(m, 0, 0, src.Width, src.Height); }
    var name = System.IO.Path.GetFileNameWithoutExtension(path);
    big.Save(System.IO.Path.Combine(outDir, name + "-mask.png"), ImageFormat.Png);
    Console.WriteLine("mask " + name);
}
