using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// Round 58: the six new car cut-outs (CROWN VIC ... SUBURBAN) came with flaws the person saw on the street: grey floor
/// streaks under the tyres, scraps of exhaust and diffuser floating below the INTERCEPTOR, see-through specks in
/// windows and a gap along the BLACK SUV's bumper strip, and the INTERCEPTOR's lower rear torn away. `--repaircars`
/// fixes each picture once (the originals are kept in assets/cars/orig):
///  1. small closed holes (up to 3000 pixels, never touching the outside) are filled from their edges inwards;
///  2. in the lower third, thin floor streaks go: a pixel whose 11 x 11 neighbourhood is under 30% solid car;
///  3. only the car itself stays (the largest solid piece and what touches it);
///  4. the INTERCEPTOR gets its lower rear back: the gap between the bumper and the rear wheel is filled down to a
///     smooth skirt line in the bumper's own colour, shaded darker towards the ground.
/// </summary>
public static class CarRepair
{
    public static void Run(string stageDir, string carsDir)
    {
        // round 62: only the SUBURBAN is left of the new cars (the plug-in's car8); the others were taken out
        string[] names = { "suburban" };
        string orig = Path.Combine(carsDir, "orig");
        Directory.CreateDirectory(orig);
        for (int k = 0; k < names.Length; ++k)
        {
            string stagePng = Path.Combine(stageDir, $"car{k + 8}.png"), keep = Path.Combine(orig, names[k] + ".png");
            if (!File.Exists(keep)) File.Copy(stagePng, keep);
            using var src = new Bitmap(keep);
            using var fixedPic = Repair(src, names[k]);
            fixedPic.Save(stagePng, ImageFormat.Png);
            fixedPic.Save(Path.Combine(carsDir, names[k] + ".png"), ImageFormat.Png);
            Console.WriteLine($"{names[k]}: repaired");
        }
    }

    static Bitmap Repair(Bitmap src, string name)
    {
        int w = src.Width, h = src.Height, n = w * h;
        var px = new int[n];
        using (var b = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(b)) g.DrawImage(src, 0, 0, w, h);
            var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(d.Scan0, px, 0, n); b.UnlockBits(d);
        }
        static int A(int c) => (c >>> 24) & 0xFF;
        static int R(int c) => (c >> 16) & 0xFF;
        static int G(int c) => (c >> 8) & 0xFF;
        static int B(int c) => c & 0xFF;
        static int Argb(int a, int r, int g, int b) => (a << 24) | (r << 16) | (g << 8) | b;
        var q = new int[n];

        // 4 (first, so the cleaning below keeps it): the INTERCEPTOR's lower rear
        if (name == "police")
        {
            // skirt line in this picture's pixels: from under the rear bumper's end to the front of the rear wheel
            (int x, int y)[] skirt = { (116, 338), (150, 362), (240, 386), (330, 392), (402, 392) };
            int SkirtAt(int x) { for (int i = 0; i + 1 < skirt.Length; ++i) if (x >= skirt[i].x && x <= skirt[i + 1].x) { double t = (x - skirt[i].x) / (double)(skirt[i + 1].x - skirt[i].x); return (int)(skirt[i].y + t * (skirt[i + 1].y - skirt[i].y)); } return -1; }
            for (int x = 116; x <= 402; ++x)
            {
                int bottom = SkirtAt(x); if (bottom < 0) continue;
                // the bumper's lowest solid run in this column, and its colour a little above the torn edge
                int edge = -1;
                for (int y = 300; y < bottom; ++y) if (A(px[y * w + x]) >= 200) edge = y; else if (edge >= 0 && y - edge > 2) break;
                if (edge < 0) continue;
                int sr = 0, sg = 0, sb = 0, cnt = 0;
                for (int y = Math.Max(0, edge - 14); y <= edge - 4; ++y) { int c = px[y * w + x]; if (A(c) >= 200) { sr += R(c); sg += G(c); sb += B(c); ++cnt; } }
                if (cnt == 0) continue;
                sr /= cnt; sg /= cnt; sb /= cnt;
                for (int y = edge + 1; y <= bottom; ++y)
                {
                    int i = y * w + x; if (A(px[i]) >= 200) continue;   // the exhaust tips stay as they are
                    double dark = .82 - .45 * (y - edge) / Math.Max(1.0, bottom - edge);
                    int a = y >= bottom - 1 ? 150 : 255;
                    px[i] = Argb(a, (int)(sr * dark), (int)(sg * dark), (int)(sb * dark));
                }
            }
            // below the skirt and in front of the rear wheel: the floating scraps go
            for (int x = 0; x < 400; ++x) { int bottom = x < 116 ? 330 : SkirtAt(x); if (bottom < 0) bottom = 392; for (int y = bottom + 2; y < h; ++y) px[y * w + x] = 0; }
        }

        // ---- round 59: the person's notes on each car (picture-151..155)
        static bool Inside((int x, int y)[] poly, int x, int y)
        {
            bool inside = false;
            for (int i = 0, j = poly.Length - 1; i < poly.Length; j = i++)
                if ((poly[i].y > y) != (poly[j].y > y) && x < (poly[j].x - poly[i].x) * (double)(y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x) inside = !inside;
            return inside;
        }
        int Lum(int c) => (R(c) * 3 + G(c) * 6 + B(c)) / 10;
        // tinted glass: light at the top, dark at the waist line, one soft diagonal reflection
        int Glass(int x, int y, int top, int belt)
        {
            double t = Math.Clamp((y - top) / Math.Max(1.0, belt - top), 0, 1);
            double r = 74 - 44 * t, g = 84 - 48 * t, b = 102 - 56 * t;
            // a soft sky reflection band running down and back across the glass, and a faint second one
            double d = (x % 97) + (y - top) * .9;
            foreach (var (at, width, lift) in new[] { (46.0, 14.0, .45), (80.0, 6.0, .25) })
            { double s = Math.Abs(d - at); if (s < width) { double k = 1 + lift * (1 - s / width) * (1 - .6 * t); r *= k; g *= k; b *= k; } }
            return Argb(255, (int)Math.Min(255, r), (int)Math.Min(255, g), (int)Math.Min(255, b));
        }
        // a closed door painted into an open doorway: below the waist line each row takes the paint of the panel
        // just behind the door (so the reflections run on along the car), above it tinted glass; then the seams,
        // the window seal and a handle
        void CloseDoor((int x, int y)[] poly, int belt, int sx0, int sx1, Func<int, bool> paint, (int x, int y) handle, int fx0 = -1, int fx1 = -1)
        {
            int y0 = poly.Min(p => p.y), y1 = poly.Max(p => p.y), x0 = poly.Min(p => p.x), x1 = poly.Max(p => p.x);
            int last = Argb(255, 60, 60, 66); bool have = false;
            for (int y = y0; y <= y1; ++y)
            {
                int sr = 0, sg = 0, sb = 0, cnt = 0;
                for (int x = sx0; x <= sx1; ++x) { int c = px[y * w + x]; if (A(c) >= 230 && paint(c)) { sr += R(c); sg += G(c); sb += B(c); ++cnt; } }
                // past the wheel arch the panel behind is tyre: the paint just in front of the door (the B-pillar side) instead
                if (cnt < 3 && fx0 >= 0) { sr = sg = sb = cnt = 0; for (int x = fx0; x <= fx1; ++x) { int c = px[y * w + x]; if (A(c) >= 230 && paint(c)) { sr += R(c); sg += G(c); sb += B(c); ++cnt; } } }
                int row;
                if (cnt >= 3) { row = Argb(255, sr / cnt, sg / cnt, sb / cnt); last = row; have = true; }
                else { double k = have ? .985 : 1; last = Argb(255, (int)(R(last) * k), (int)(G(last) * k), (int)(B(last) * k)); row = last; }
                int top = y0;
                for (int x = x0; x <= x1; ++x)
                {
                    if (!Inside(poly, x, y)) continue;
                    if (y < belt && A(px[y * w + x]) < 40) continue;   // glass only where the car already is: the roofline stays
                    // round 60: tinted glass you can see the cabin through (the doorway's own pixels behind a dark tint)
                    // round 61: glass reads light in these studio photos (the car's own windows are pale grey with the
                    // cabin behind): a pale reflection over the doorway's own pixels, lighter at the top
                    int o0 = px[y * w + x]; double tt = Math.Clamp((y - top) / Math.Max(1.0, belt - top), 0, 1);
                    double lr = 214 - 70 * tt, lg = 218 - 70 * tt, lb = 224 - 66 * tt;
                    int c = y < belt ? Argb(255, (int)(R(o0) * .38 + lr * .62), (int)(G(o0) * .38 + lg * .62), (int)(B(o0) * .38 + lb * .62)) : row;
                    if (y >= belt) { double k = 1 - .05 * (x - x0) / Math.Max(1.0, x1 - x0); c = Argb(255, (int)(R(c) * k), (int)(G(c) * k), (int)(B(c) * k)); }
                    px[y * w + x] = c;
                }
            }
            // the seams: the door's outline and the window seal
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    if (!Inside(poly, x, y)) continue;
                    bool edge = !Inside(poly, x - 2, y) || !Inside(poly, x + 2, y) || !Inside(poly, x, y + 2);
                    int i = y * w + x;
                    if (A(px[i]) < 40) continue;
                    // the window frame: a dark rubber seal round the glass (wider at the front edge, the B-pillar)
                    bool frame = y < belt && (!Inside(poly, x - 4, y) || !Inside(poly, x + 7, y) || !Inside(poly, x, y - 4) || !Inside(poly, x - 8, y - 8) || A(px[Math.Max(0, y - 4) * w + x]) < 40);
                    if (frame)
                    {
                        // black rubber seal with a bright chrome edge on its outside, as Crown Vic window trim
                        bool outer = !Inside(poly, x - 2, y) || !Inside(poly, x, y - 2) || A(px[Math.Max(0, y - 2) * w + x]) < 40;
                        px[i] = outer ? Argb(255, 196, 200, 206) : Argb(255, 22, 23, 26); continue;
                    }
                    if (edge) px[i] = Argb(255, R(px[i]) / 3, G(px[i]) / 3, B(px[i]) / 3);
                    else if (y >= belt - 2 && y <= belt + 1) px[i] = Argb(255, 18, 18, 20);
                    else if (y == belt + 2) px[i] = Argb(255, Math.Min(255, R(px[i]) + 40), Math.Min(255, G(px[i]) + 40), Math.Min(255, B(px[i]) + 40));
                }
            // the handle: a dark recess with a light lip
            for (int y = handle.y - 3; y <= handle.y + 3; ++y)
                for (int x = handle.x - 11; x <= handle.x + 11; ++x)
                {
                    if (!Inside(poly, x, y)) continue;
                    int i = y * w + x;
                    // a chrome pull: rounded ends, bright on top, darker underneath, a shadow below it
                    int dx = Math.Abs(x - handle.x), dy = y - handle.y;
                    if (dx == 11 && Math.Abs(dy) >= 2) continue;
                    if (dy == 3) { px[i] = Argb(255, R(px[i]) / 2, G(px[i]) / 2, B(px[i]) / 2); continue; }
                    int v = dy <= -2 ? 228 : dy <= 0 ? 176 - dx * 2 : 112 - dx * 2;
                    px[i] = Argb(255, v, v, v + 4);
                }
        }

        if (name == "vic")
            CloseDoor(new[] { (668, 96), (742, 88), (746, 280), (752, 345), (724, 345), (712, 300), (697, 262), (672, 236) }, 205, 640, 662,
                      c => B(c) > R(c) + 25 && B(c) > G(c) + 10, (700, 224));
        if (name == "purple")
            CloseDoor(new[] { (637, 96), (718, 88), (752, 215), (757, 338), (688, 342), (668, 318), (655, 285), (640, 255) }, 205, 612, 632,
                      c => R(c) > G(c) + 25 && B(c) > G(c) + 25, (672, 224), 758, 772);
        if (name == "shark")
        {
            // the far side's open door: its glass stuck up over the hood
            for (int y = 130; y < 214; ++y) for (int x = 355; x <= 412; ++x) if (y < 214 - (x - 380) * .6) px[y * w + x] = 0;
            // the open rear door closed: the window shows the cabin like the front one (cloned from it), the door below
            // the waist line takes the camo of the rear quarter (cloned, moved up past the wheel)
            (int x, int y)[] door = { (742, 150), (838, 158), (860, 250), (874, 300), (874, 366), (742, 372) };
            (int x, int y)[] win = { (747, 161), (826, 163), (845, 257), (747, 258) };
            var copy = (int[])px.Clone();
            // camo of the car's own colours: the front door's paint (not the teeth) sorted into four tones, laid out in
            // soft blobs from smooth noise, and shaded row by row like the front door so the reflections carry on
            var tones = new List<(int r, int g, int b)>(); var rowLum = new double[h]; double meanLum = 0; int lumN = 0;
            for (int y = 262; y <= 372; ++y)
            {
                double s = 0; int k2 = 0;
                for (int x = 600; x <= 730; ++x)
                {
                    int c = copy[y * w + x]; if (A(c) < 230) continue;
                    int l = Lum(c); bool teeth = l > 170 || l < 38 || R(c) > G(c) + 30;   // round 60: no seams or shadows in the palette
                    if (teeth) continue;
                    tones.Add((R(c), G(c), B(c))); s += l; ++k2;
                }
                rowLum[y] = k2 > 0 ? s / k2 : 0; if (k2 > 0) { meanLum += rowLum[y]; ++lumN; }
            }
            meanLum /= Math.Max(1, lumN);
            { var sm = new double[h]; for (int y = 262; y <= 372; ++y) { double s = 0; int k2 = 0; for (int d = -8; d <= 8; ++d) { int yy = y + d; if (yy >= 262 && yy <= 372 && rowLum[yy] > 0) { s += rowLum[yy]; ++k2; } } sm[y] = k2 > 0 ? s / k2 : 0; } rowLum = sm; }   // smooth: the reflections, not the handle
            tones.Sort((p, q2) => (p.r * 3 + p.g * 6 + p.b).CompareTo(q2.r * 3 + q2.g * 6 + q2.b));
            (int r, int g, int b)[] pal = new (int, int, int)[4];
            for (int k2 = 0; k2 < 4; ++k2)
            {
                int a0 = tones.Count * k2 / 4, a1 = Math.Max(a0 + 1, tones.Count * (k2 + 1) / 4); long rr = 0, gg = 0, bb = 0;
                for (int k3 = a0; k3 < a1 && k3 < tones.Count; ++k3) { rr += tones[k3].r; gg += tones[k3].g; bb += tones[k3].b; }
                int nn = Math.Max(1, Math.Min(a1, tones.Count) - a0); pal[k2] = ((int)(rr / nn), (int)(gg / nn), (int)(bb / nn));
            }
            static double Hash(int x, int y) { unchecked { uint hsh = (uint)(x * 374761393 + y * 668265263); hsh = (hsh ^ (hsh >> 13)) * 1274126177u; return (hsh ^ (hsh >> 16)) / (double)uint.MaxValue; } }
            static double Noise(double x, double y)
            {
                int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y); double fx = x - xi, fy = y - yi;
                fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
                double a = Hash(xi, yi), b2 = Hash(xi + 1, yi), c2 = Hash(xi, yi + 1), d2 = Hash(xi + 1, yi + 1);
                return a + (b2 - a) * fx + (c2 - a) * fy + (a - b2 - c2 + d2) * fx * fy;
            }
            int Camo(int x, int y)
            {
                double v = .76 * Noise(x / 52.0, y / 44.0) + .24 * Noise(x / 17.0 + 40, y / 15.0 + 9);   // round 60: big blobs, crisp edges
                var p = v < .36 ? pal[0] : v < .5 ? pal[1] : v < .63 ? pal[2] : pal[3];
                double shade = rowLum[Math.Clamp(y, 262, 372)] > 0 ? rowLum[Math.Clamp(y, 262, 372)] / meanLum : 1;
                shade = Math.Clamp(shade, .7, 1.3);
                return Argb(255, Math.Clamp((int)(p.r * shade), 0, 255), Math.Clamp((int)(p.g * shade), 0, 255), Math.Clamp((int)(p.b * shade), 0, 255));
            }
            for (int y = 140; y <= 372; ++y)
                for (int x = 735; x <= 880; ++x)
                {
                    if (!Inside(door, x, y)) continue;
                    int c;
                    if (y < 262)
                    {
                        // round 60: a real window shape; the glass shows the cabin like the front window (mapped across its
                        // width, so no edge of it is smeared), the rest above the waist is the black door frame
                        if (Inside(win, x, y)) { int sx = 652 + (x - 747) * 76 / 98; c = copy[y * w + Math.Clamp(sx, 650, 728)]; if (A(c) < 230) c = Glass(x, y, 160, 258); c = Argb(255, R(c) * 9 / 10, G(c) * 9 / 10, B(c) * 9 / 10); }
                        else
                        {
                            // past the window's rear edge it is the C-pillar (camo); round the glass a thin black frame
                            int rear = 826 + (y - 163) * 19 / 94;
                            c = x > rear + 4 ? Camo(x, y) : Argb(255, 22, 22, 24);
                        }
                    }
                    else c = Camo(x, y);
                    px[y * w + x] = Argb(255, R(c), G(c), B(c));
                }
            for (int y = 150; y <= 372; ++y)
                for (int x = 735; x <= 880; ++x)
                {
                    if (!Inside(door, x, y)) continue;
                    bool edge = !Inside(door, x - 2, y) || !Inside(door, x + 2, y) || !Inside(door, x, y + 2) || !Inside(door, x, y - 2);
                    int i = y * w + x;
                    if (edge) px[i] = Argb(255, R(px[i]) / 3, G(px[i]) / 3, B(px[i]) / 3);
                    else if (y >= 260 && y <= 263) px[i] = Argb(255, 22, 22, 18);
                }
            // the handle: the front door's own handle, copied 62 px back (only its chrome and recess, not the camo round it)
            for (int y = 260; y <= 282; ++y)
                for (int x = 686; x <= 728; ++x)
                {
                    int c = copy[y * w + x]; if (A(c) < 230) continue;
                    int mx = Math.Max(R(c), Math.Max(G(c), B(c))), mn = Math.Min(R(c), Math.Min(G(c), B(c)));
                    if (mx - mn < 24 && (Lum(c) > 125 || Lum(c) < 42) && Inside(door, x + 62, y)) px[y * w + x + 62] = c;
                }
            // what was left of the open door beside the closed one (its trim over the rear quarter) goes
            // the C-pillar between the closed door and the trunk: sheet metal, so camo (the open door's frame stood here)
            (int x, int y)[] cpillar = { (838, 158), (852, 150), (894, 270), (882, 300), (874, 300), (860, 250) };
            for (int y = 148; y <= 302; ++y) for (int x = 836; x <= 896; ++x) if (Inside(cpillar, x, y) && !Inside(door, x, y) && A(px[y * w + x]) >= 120) px[y * w + x] = Camo(x, y);
            for (int y = 150; y < 372; ++y)
                for (int x = 830; x <= 892; ++x)
                {
                    if (Inside(door, x, y)) continue;
                    int c = px[y * w + x]; if (A(c) < 200) continue;
                    int mx = Math.Max(R(c), Math.Max(G(c), B(c))), mn = Math.Min(R(c), Math.Min(G(c), B(c)));
                    if (Lum(c) > 80 && mx - mn < 22) px[y * w + x] = Camo(x, y);   // the grey trim of the open door: camo C-pillar
                }
        }
        if (name == "police")
        {
            // the rear door carries the first half of the word (POL), white like the open front door (its own white,
            // row by row); the black handle stays on it
            (int x, int y)[] panel = { (556, 230), (726, 228), (726, 340), (566, 340) };
            for (int y = 228; y <= 340; ++y)
            {
                int c = px[y * w + 748];
                for (int x = 556; x <= 726; ++x)
                {
                    if (!Inside(panel, x, y)) continue;
                    int i = y * w + x;
                    bool handleHere = x >= 560 && x <= 594 && y >= 235 && y <= 249 && Lum(px[i]) < 70 && Lum(px[i]) >= 0 && (y - 235) % 1 == 0 && x <= 592;
                    if (handleHere) continue;
                    double k = 1 - .06 * (x - 556) / 170.0;
                    px[i] = Argb(255, (int)(R(c) * k), (int)(G(c) * k), (int)(B(c) * k));
                }
            }
            for (int y = 228; y <= 340; ++y) { int l = 556 + (int)((y - 230) * 10 / 110.0); for (int x = l; x <= l + 1; ++x) { int i = y * w + x; px[i] = Argb(255, 20, 20, 22); } }
// round 61: the side rebuilt as two closed doors (the trunk stays open): one white band from the rear door
            // to the front fender with its door seams and two handles, one side window from the B-pillar to the
            // A-pillar (the rear window's own glass, carried across), the black rocker under it - nothing of the
            // swung-out front door shows any more
            var src0 = (int[])px.Clone();
            (int x, int y)[] fwin = { (706, 146), (862, 146), (900, 223), (706, 224) };
            (int x, int y)[] band = { (706, 227), (904, 229), (900, 343), (706, 343) };
            for (int y = 136; y <= 364; ++y)
            {
                int white = src0[Math.Clamp(y, 230, 338) * w + 748];
                for (int x = 686; x <= 912; ++x)
                {
                    int i = y * w + x; if (A(px[i]) < 60) continue;
                    if (x >= 689 && x <= 705 && y >= 140 && y <= 226) { px[i] = Argb(255, 14, 14, 16); continue; }   // the B-pillar
                    if (Inside(fwin, x, y))
                    {
                        int sx = 566 + (x - 706) * 120 / 194, sy = 150 + (y - 146) * 74 / 78;
                        int c = src0[sy * w + sx]; double k = 1 - .1 * (y - 146) / 78.0;
                        px[i] = Argb(255, (int)(R(c) * k), (int)(G(c) * k), (int)(B(c) * k)); continue;
                    }
                    if (Inside(band, x, y)) { double k = 1 - .05 * (x - 706) / 198.0; px[i] = Argb(255, (int)(R(white) * k), (int)(G(white) * k), (int)(B(white) * k)); continue; }
                    if (x >= 706 && x <= 902 && y > 343 && y <= 362) px[i] = Argb(255, 13, 13, 15);   // the lower door, black
                    else if (x >= 706 && x <= 904 && y > 224 && y < 227) px[i] = Argb(255, 10, 10, 12);   // the waist seal
                }
            }
            // door seams: the front door's rear edge (x 707) and its front edge, and the window's dark surround
            for (int y = 140; y <= 362; ++y) { px[y * w + 707] = Argb(255, 12, 12, 14); int fe = 903 - (y - 229) * 4 / 114; if (y >= 229) px[y * w + fe] = Argb(255, 30, 30, 32); }
            for (int x = 706; x <= 862; ++x) { px[145 * w + x] = Argb(255, 12, 12, 14); px[146 * w + x] = Argb(255, 20, 20, 22); }
            // the front door's handle: the rear door's own black handle, 160 px forward
            for (int y = 232; y <= 251; ++y) for (int x = 556; x <= 598; ++x) { int c = src0[y * w + x]; if (A(c) >= 200 && Lum(c) < 80) px[y * w + x + 160] = c; }
        }
        if (name == "suv")
        {
            // round 61: the far side's rear door stood open past the tailgate, in the way: everything left of the car's
            // own edge (the D-pillar down to the taillight) goes, with a one-pixel soft edge
            (int y, int x)[] edge = { (96, 296), (140, 262), (175, 246), (205, 236), (300, 231), (330, 231) };
            int EdgeAt(int y) { for (int k = 0; k + 1 < edge.Length; ++k) if (y >= edge[k].y && y <= edge[k + 1].y) return edge[k].x + (edge[k + 1].x - edge[k].x) * (y - edge[k].y) / (edge[k + 1].y - edge[k].y); return -1; }
            for (int y = 96; y <= 330; ++y)
            {
                int ex = EdgeAt(y); if (ex < 0) continue;
                for (int x = 0; x < ex; ++x) px[y * w + x] = 0;
                int i = y * w + ex; px[i] = Argb(A(px[i]) / 2, R(px[i]), G(px[i]), B(px[i]));
            }
        }
        if (name == "suburban")
        {
            // the rear bumper's chrome face from the rear corner (x 128) to where it survived (x 228), shaded like
            // the surviving chrome (column 292), with the dark strip under it and a rounded end
            var keep = (int[])px.Clone();
            for (int x = 126; x <= 240; ++x)
            {
                double f = (x - 128) / 100.0, topD = 334 + 8 * f, botD = 362 + 8 * f;
                int top = (int)Math.Floor(topD), bottom = (int)Math.Ceiling(botD + 6);
                for (int y = 328; y < top; ++y) { int i = y * w + x; if (A(px[i]) < 230) px[i] = Argb(255, 38, 38, 40); }
                for (int y = top; y <= bottom; ++y)
                {
                    int i = y * w + x;
                    double t = Math.Clamp((y + .5 - topD) / (botD - topD), 0, 1);
                    double sy = 343 + t * 27; int s0 = (int)Math.Floor(sy); double fr = sy - s0;
                    int ca = keep[s0 * w + 292], cb = keep[Math.Min(h - 1, s0 + 1) * w + 292];
                    double cr = R(ca) * (1 - fr) + R(cb) * fr, cg = G(ca) * (1 - fr) + G(cb) * fr, cbb = B(ca) * (1 - fr) + B(cb) * fr;
                    if (y + .5 > botD) { cr = 26; cg = 26; cbb = 28; }
                    double end = x < 132 ? .6 + .1 * (x - 126) : 1;
                    // the top and bottom rows only cover part of the pixel: blend them with what is there
                    double cover = y == top ? 1 - (topD - top) : y == bottom ? Math.Clamp(botD + 6 - (bottom - 1), 0, 1) : 1;
                    int old = px[i]; double oa = A(old) / 255.0;
                    double nr = cr * end * cover + R(old) * oa * (1 - cover), ng = cg * end * cover + G(old) * oa * (1 - cover), nb = cbb * end * cover + B(old) * oa * (1 - cover);
                    int na = (int)Math.Round(255 * (cover + oa * (1 - cover)));
                    double k = na > 0 ? 255.0 / na : 0;
                    px[i] = Argb(na, Math.Clamp((int)(nr * k), 0, 255), Math.Clamp((int)(ng * k), 0, 255), Math.Clamp((int)(nb * k), 0, 255));
                }
            }
        }

        // 1. small closed holes
        var outside = new bool[n];
        int qh = 0, qt = 0;
        void O(int i) { if (!outside[i] && A(px[i]) < 200) { outside[i] = true; q[qt++] = i; } }
        for (int x = 0; x < w; ++x) { O(x); O((h - 1) * w + x); }
        for (int y = 0; y < h; ++y) { O(y * w); O(y * w + w - 1); }
        while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; if (x > 0) O(i - 1); if (x < w - 1) O(i + 1); if (y > 0) O(i - w); if (y < h - 1) O(i + w); }
        var seen = new bool[n];
        for (int s0 = 0; s0 < n; ++s0)
        {
            if (seen[s0] || outside[s0] || A(px[s0]) >= 200) continue;
            int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!seen[j] && !outside[j] && A(px[j]) < 200) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            if (tail > 3000)
            {
                // round 59: no see-through parts at all - a big closed gap (a window seen through the car) is tinted glass
                int gy0 = int.MaxValue, gy1 = 0; for (int k2 = 0; k2 < tail; ++k2) { int yy = q[k2] / w; gy0 = Math.Min(gy0, yy); gy1 = Math.Max(gy1, yy); }
                for (int k2 = 0; k2 < tail; ++k2) { int i = q[k2]; px[i] = Glass(i % w, i / w, gy0, gy1 + 1); }
                continue;
            }
            var hole = new HashSet<int>(); for (int k2 = 0; k2 < tail; ++k2) hole.Add(q[k2]);
            // fill from the rim inwards, each pixel the mean of its solid neighbours
            for (int pass = 0; pass < 200 && hole.Count > 0; ++pass)
            {
                var done = new List<(int i, int c)>();
                foreach (int i in hole)
                {
                    int x = i % w, y = i / w, rr = 0, gg = 0, bb = 0, c = 0;
                    foreach (int j in new[] { i - 1, i + 1, i - w, i + w })
                    {
                        if (j < 0 || j >= n || (j == i - 1 && x == 0) || (j == i + 1 && x == w - 1) || hole.Contains(j)) continue;
                        int v = px[j]; if (A(v) < 120) continue;
                        rr += R(v); gg += G(v); bb += B(v); ++c;
                    }
                    if (c > 0) done.Add((i, Argb(255, rr / c, gg / c, bb / c)));
                }
                if (done.Count == 0) break;
                foreach (var (i, c) in done) { px[i] = c; hole.Remove(i); }
            }
        }

        // round 59: inside the car nothing is half see-through: a pixel with the car on every side is made solid (its
        // colour laid over dark glass); only the outline keeps its soft edge
        {
            var outer = new bool[n]; int oh = 0, ot = 0;
            void OO(int i) { if (!outer[i] && A(px[i]) < 200) { outer[i] = true; q[ot++] = i; } }
            for (int x = 0; x < w; ++x) { OO(x); OO((h - 1) * w + x); }
            for (int y = 0; y < h; ++y) { OO(y * w); OO(y * w + w - 1); }
            while (oh < ot) { int i = q[oh++], x = i % w, y = i / w; if (x > 0) OO(i - 1); if (x < w - 1) OO(i + 1); if (y > 0) OO(i - w); if (y < h - 1) OO(i + w); }
            for (int y = 2; y < h - 2; ++y)
                for (int x = 2; x < w - 2; ++x)
                {
                    int i = y * w + x; int a = A(px[i]); if (a == 255 || outer[i]) continue;
                    bool interior = true;
                    for (int dy = -2; dy <= 2 && interior; ++dy) for (int dx = -2; dx <= 2; ++dx) if (outer[(y + dy) * w + x + dx]) { interior = false; break; }
                    if (!interior) continue;
                    double k = a / 255.0;
                    px[i] = Argb(255, (int)(R(px[i]) * k + 34 * (1 - k)), (int)(G(px[i]) * k + 38 * (1 - k)), (int)(B(px[i]) * k + 46 * (1 - k)));
                }
        }

        // 2. thin floor streaks in the lower third
        var solid = new int[(w + 1) * (h + 1)];   // summed-area table of solid pixels
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) solid[(y + 1) * (w + 1) + x + 1] = (A(px[y * w + x]) >= 200 ? 1 : 0) + solid[y * (w + 1) + x + 1] + solid[(y + 1) * (w + 1) + x] - solid[y * (w + 1) + x];
        int Box(int x0, int y0, int x1, int y1) { x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(w, x1); y1 = Math.Min(h, y1); return solid[y1 * (w + 1) + x1] - solid[y0 * (w + 1) + x1] - solid[y1 * (w + 1) + x0] + solid[y0 * (w + 1) + x0]; }
        var clean = (int[])px.Clone();
        for (int y = (int)(h * .62); y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int i = y * w + x; if (A(px[i]) == 0) continue;
                int area = (Math.Min(w, x + 6) - Math.Max(0, x - 5)) * (Math.Min(h, y + 6) - Math.Max(0, y - 5));
                if (Box(x - 5, y - 5, x + 6, y + 6) < area * .30) clean[i] = 0;
            }
        px = clean;

        // 3. only the car: the largest piece and anything within two pixels of it
        Array.Clear(seen);
        int best = -1, bestN = 0;
        for (int s0 = 0; s0 < n; ++s0)
        {
            if (seen[s0] || A(px[s0]) < 24) continue;
            int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!seen[j] && A(px[j]) >= 24) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            if (tail > bestN) { bestN = tail; best = s0; }
        }
        if (best >= 0)
        {
            var main = new bool[n]; int head = 0, tail = 0; q[tail++] = best; main[best] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!main[j] && A(px[j]) >= 24) { main[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            var near = new bool[n];
            for (int i = 0; i < n; ++i) if (main[i]) { int x = i % w, y = i / w; for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) { int xx = x + dx, yy = y + dy; if (xx >= 0 && yy >= 0 && xx < w && yy < h) near[yy * w + xx] = true; } }
            for (int i = 0; i < n; ++i) if (!near[i]) px[i] = 0;
        }

        // 5. the INTERCEPTOR's door said "POCIE": the white panel is painted back row by row (its own shading taken
        //    from left of the lettering) and "POLICE" lettered in, condensed bold, filling the same box
        if (name == "police")
        {
            const int x0 = 752, x1 = 903, y0 = 250, y1 = 323;
            for (int y = y0; y <= y1; ++y)
            {
                int c = px[y * w + 744];
                for (int x = x0; x <= x1; ++x) { int i = y * w + x; if (A(px[i]) >= 200) px[i] = Argb(255, R(c), G(c), B(c)); }
            }
        }

        var outBmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var od = outBmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(px, 0, od.Scan0, n); outBmp.UnlockBits(od);
        if (name == "police")
        {
            using var g = Graphics.FromImage(outBmp);
            g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            using var ff = new FontFamily("Impact");
            using var ink = new SolidBrush(Color.FromArgb(255, 18, 18, 20));
            // round 59: the word runs across both doors - POL on the rear door, ICE on the open front door - the way
            // a police car reads with its front door open
            void Letter(string word, RectangleF box)
            {
                using var path = new System.Drawing.Drawing2D.GraphicsPath();
                path.AddString(word, ff, (int)FontStyle.Regular, 100, new PointF(0, 0), StringFormat.GenericTypographic);
                var bb = path.GetBounds();
                using var m = new System.Drawing.Drawing2D.Matrix();
                m.Translate(box.X, box.Y); m.Scale(box.Width / bb.Width, box.Height / bb.Height); m.Translate(-bb.X, -bb.Y);
                path.Transform(m);
                g.FillPath(ink, path);
            }
            // round 60: both doors shut, so the word sits centred on the door seam (x 728), as on a real patrol car
            Letter("POL", new RectangleF(592, 258, 106, 58));
            Letter("ICE", new RectangleF(718, 258, 106, 58));
        }
        return outBmp;
    }
}
