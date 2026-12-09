using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Numerics;

namespace Subline;

/// <summary>
/// A small 3D renderer for the trunk car: the car is built from rounded solids (distance fields), lit like a studio
/// photo (a big soft light above, a strip light at the side, a cyclorama backdrop) and shaded with materials:
/// candy clear-coat paint, mirror chrome, tinted glass, rubber, carpet. It renders once per body style, colour and
/// rim size into a bitmap on a background thread; the moving parts (sub cones, neon, tail lights) are drawn on top
/// each frame through the same camera, so they sit on the car's surfaces.
/// </summary>
public sealed class CarScene
{
    // body geometry per style, in metres: half length, edge rounding, body height, cabin centre / half roof length /
    // height, windshield and rear-window run, bumper size, candy-coloured rim lips, full-width tail light
    sealed record Geo(float L, float Rb, float BodyH, float CabX, float CabL, float CabH, float Ws, float Rw, float Bump, bool CandyLip, bool LightBar, int Rim);
    static Geo GeoFor(string name) => name switch
    {
        "BUBBLE" => new(2.70f, .17f, .58f, -.05f, .70f, .46f, .86f, .80f, .08f, false, false, 1),
        "DONK" => new(2.88f, .07f, .62f, -.24f, .80f, .47f, .60f, .52f, .12f, true, false, 2),
        "GLASSHOUSE" => new(2.82f, .07f, .60f, -.12f, .80f, .58f, .58f, .45f, .11f, false, false, 3),
        "SLAB" => new(2.76f, .09f, .60f, -.10f, .78f, .48f, .66f, .56f, .09f, true, false, 4),
        "VIC" => new(2.70f, .14f, .60f, -.04f, .72f, .47f, .80f, .70f, .07f, false, true, 5),
        _ => new(2.72f, .06f, .60f, -.10f, .78f, .48f, .62f, .50f, .09f, false, false, 0),   // BOX
    };

    public readonly int W, H;
    readonly Geo geo; readonly Vector3 paint, lip, backTint;
    readonly float L, Wd, rb, bodyBot, belt, roof, cabX, cabL, cabH, ws, rw, tireR, rimR, zWheel, wheelX, hingeX, lidLen, lidAng;
    readonly Vector3 lidDir, lidNrm, hinge;
    readonly int rimType; readonly bool lightBar;
    // the open driver's door: hinged at its front edge, swung out
    readonly float doorX0, doorX1, doorAng, doorLen;
    readonly Vector3 doorHinge, doorDir, doorOut;
    public int Samples = 2;
    public bool Reflections = true;
    public float FitY = .5f;
    // camera
    Vector3 cam, fwd, right, up; float tanY, aspect, offX, offY;
    public Bitmap Image;
    public bool Ready => Image != null;

    public CarScene(string style, int rimInches, Color paintColor, Color backColor, int w, int h, float fitY = .5f)
    {
        W = Math.Max(64, w); H = Math.Max(32, h); FitY = fitY;
        geo = GeoFor(style);
        paint = Lin(paintColor); backTint = Lin(backColor);
        lip = geo.CandyLip ? paint : new Vector3(.9f, .9f, .92f);
        rimType = geo.Rim; lightBar = geo.LightBar;
        L = geo.L; Wd = .98f; rb = geo.Rb;
        rimR = rimInches * .0254f / 2f;
        tireR = rimR + .075f;
        bodyBot = tireR * 2 - .16f;
        belt = bodyBot + geo.BodyH; cabH = geo.CabH; roof = belt + cabH;
        cabX = geo.CabX; cabL = geo.CabL; ws = geo.Ws; rw = geo.Rw;
        zWheel = .86f; wheelX = 1.62f * L / 2.72f;
        hingeX = cabX - cabL - rw + .04f;
        lidLen = hingeX + L - .02f;
        lidAng = 68 * MathF.PI / 180;
        hinge = new Vector3(hingeX, belt + .01f, 0);
        lidDir = new Vector3(-MathF.Cos(lidAng), MathF.Sin(lidAng), 0);
        lidNrm = new Vector3(MathF.Sin(lidAng), MathF.Cos(lidAng), 0);
        doorX0 = cabX + .03f;
        doorX1 = Math.Min(cabX + cabL + ws * .72f, wheelX - tireR - .14f);
        doorLen = doorX1 - doorX0;
        doorAng = 66 * MathF.PI / 180;
        doorHinge = new Vector3(doorX1, 0, -Wd + .01f);
        doorDir = new Vector3(-MathF.Cos(doorAng), 0, -MathF.Sin(doorAng));
        doorOut = new Vector3(MathF.Sin(doorAng), 0, -MathF.Cos(doorAng));
        SetupCamera();
    }

    // ------------------------------------------------------------------ places on the car (for the controls drawn on it)

    public Vector3 SubsAnchor => (SubCenter(0) + SubCenter(1)) / 2;
    public Vector3 LidAnchor => hinge + lidDir * (lidLen * .5f);
    public Vector3 DoorPanelCenter => doorHinge + doorDir * (doorLen * .5f) - doorOut * .105f + new Vector3(0, bodyBot + .3f, 0);
    public Vector3 DoorInnerNormal => -doorOut;
    public Vector3 DoorAlong => doorDir;
    public float DoorLength => doorLen;
    public float DoorPanelHeight => belt - bodyBot - .12f;
    public Vector3 RearWheel => new(-wheelX, tireR, -zWheel - .16f);
    public Vector3 FrontWheel => new(wheelX, tireR, -zWheel - .16f);
    public Vector3 SideAnchor => new(cabX - cabL - .25f, bodyBot + .32f, -Wd);
    public Vector3 HoodAnchor => new(cabX + cabL + ws + .5f, belt + .02f, -.3f);
    public PointF Screen(Vector3 p, RectangleF r) { var q = ProjectN(p); return new PointF(r.X + q.X * r.Width, r.Y + q.Y * r.Height); }

    static Vector3 Lin(Color c) => new(MathF.Pow(c.R / 255f, 2.2f), MathF.Pow(c.G / 255f, 2.2f), MathF.Pow(c.B / 255f, 2.2f));

    // ------------------------------------------------------------------ camera

    void SetupCamera()
    {
        aspect = W / (float)H;
        tanY = MathF.Tan(15f * MathF.PI / 180);
        var target = new Vector3(-.25f, belt * .55f, 0);
        var back = Vector3.Normalize(new Vector3(-.70f, .19f, -.69f));   // from the target toward the camera: rear-left, a little above
        float dist = 12;
        // fit the car's outline (with the open lid) into the frame, then centre it
        var pts = new List<Vector3>();
        foreach (float sx in new[] { -1f, 1f })
            foreach (float sz in new[] { -1f, 1f })
            {
                pts.Add(new Vector3(sx * wheelX, 0, sz * (zWheel + .15f)));
                pts.Add(new Vector3(sx * (L + .08f), bodyBot, sz * Wd));
                pts.Add(new Vector3(sx * (L + .08f), belt, sz * Wd));
                pts.Add(new Vector3(cabX + sx * cabL, roof, sz * (Wd - .25f)));
            }
        var lidTip = hinge + lidDir * lidLen;
        pts.Add(lidTip + new Vector3(0, 0, -Wd)); pts.Add(lidTip + new Vector3(0, 0, Wd));
        var doorTip = doorHinge + doorDir * doorLen;
        pts.Add(doorTip + new Vector3(0, roof, 0)); pts.Add(doorTip + new Vector3(0, bodyBot, 0));
        fwd = Vector3.Normalize(-back);
        right = Vector3.Normalize(Vector3.Cross(fwd, Vector3.UnitY));
        up = Vector3.Cross(right, fwd);
        (float x0, float x1, float y0, float y1) Box()
        {
            float a0 = 9, a1 = -9, b0 = 9, b1 = -9;
            foreach (var p in pts) { var s = ProjectN(p); a0 = Math.Min(a0, s.X); a1 = Math.Max(a1, s.X); b0 = Math.Min(b0, s.Y); b1 = Math.Max(b1, s.Y); }
            return (a0, a1, b0, b1);
        }
        offX = offY = 0;
        for (int it = 0; it < 6; ++it)
        {
            cam = target + back * dist;
            var (x0, x1, y0, y1) = Box();
            dist *= Math.Max((x1 - x0) / .90f, (y1 - y0) / .84f);
        }
        cam = target + back * dist;
        var bx = Box();
        offX = .5f - (bx.x0 + bx.x1) / 2; offY = FitY - (bx.y0 + bx.y1) / 2;
    }

    /// <summary>A world point to 0..1 image coordinates (x right, y down).</summary>
    public PointF ProjectN(Vector3 p)
    {
        var v = p - cam;
        float z = Vector3.Dot(v, fwd), x = Vector3.Dot(v, right), y = Vector3.Dot(v, up);
        float nx = x / (z * tanY * aspect), ny = y / (z * tanY);
        return new PointF(nx * .5f + .5f + offX, .5f - ny * .5f + offY);
    }

    Vector3 RayDir(float px, float py)
    {
        float nx = (px / W - .5f - offX) * 2, ny = (.5f + offY - py / H) * 2;
        return Vector3.Normalize(fwd + right * (nx * tanY * aspect) + up * (ny * tanY));
    }

    // ------------------------------------------------------------------ the shapes

    const int MNone = 0, MPaint = 1, MChrome = 3, MTire = 4, MMetal = 5, MCarpet = 6, MLiner = 7, MFloor = 8, MLip = 9, MBarrel = 10,
        MLeather = 11, MDash = 12, MDoor = 13;

    static float RoundBox(Vector3 p, Vector3 b, float r)
    {
        var q = Vector3.Abs(p) - b + new Vector3(r);
        return Vector3.Max(q, Vector3.Zero).Length() + MathF.Min(MathF.Max(q.X, MathF.Max(q.Y, q.Z)), 0) - r;
    }
    static float SMin(float a, float b, float k) { float h = Math.Clamp(.5f + .5f * (b - a) / k, 0, 1); return b + (a - b) * h - k * h * (1 - h); }
    static float SMax(float a, float b, float k) => -SMin(-a, -b, k);

    float Union(Vector3 p)
    {
        // lower body with a slightly lower hood and a softly rounded plan
        float hb = (belt - bodyBot) / 2;
        var c = new Vector3(0, bodyBot + hb, 0);
        // the sides bow out at the middle and tuck in at the top and bottom, so the paint catches a horizon line
        float s = (p.Y - c.Y) / hb, bow = 1 - .07f * s * s;
        // and the ends round off in plan
        float e = Math.Max(0, Math.Abs(p.X) - (L - .5f)) / .5f, plan = 1 - .05f * e * e;
        var pb = new Vector3(p.X, p.Y, p.Z / (bow * plan));
        float d = RoundBox(pb - c - new Vector3(0, .03f, 0), new Vector3(L, hb + .03f, Wd), rb) * .95f;
        // a gentle crown on the hood and trunk lid
        d = SMax(d, p.Y - (belt + .025f * (1 - (p.Z / Wd) * (p.Z / Wd))), .02f);
        float hood = belt - .035f * Smooth(cabX + cabL + ws * .2f, cabX + cabL + ws + .3f, p.X);
        d = SMax(d, p.Y - hood, .04f);
        // wheel arches
        foreach (float wx in new[] { wheelX, -wheelX })
        {
            float a = new Vector2(p.X - wx, p.Y - tireR).Length() - (tireR + .085f);
            d = SMax(d, -a, .03f);
        }
        // the trunk well
        var tc = new Vector3((-L + .07f + hingeX - .03f) / 2, belt + .2f, 0);
        float trunk = RoundBox(p - tc, new Vector3((hingeX - .03f - (-L + .07f)) / 2, .5f, Wd - .07f), .02f);
        d = Math.Max(d, -trunk);
        // cabin: roof box cut by the windshield and rear-window planes, narrowing toward the top
        float taper = 1 + Math.Max(0, p.Y - belt) * .32f;
        var pc = new Vector3(p.X - cabX, p.Y - (belt + cabH / 2 - .02f), p.Z * taper);
        bool roundStyle = rb > .12f;
        float cab = RoundBox(pc, new Vector3(cabL + Math.Max(ws, rw) + .2f, cabH / 2 + .02f, Wd - .06f), roundStyle ? .17f : .07f);
        var nW = Vector3.Normalize(new Vector3(cabH, ws, 0));
        float dW = Vector3.Dot(p - new Vector3(cabX + cabL + ws, belt, 0), nW);
        var nR = Vector3.Normalize(new Vector3(-cabH, rw, 0));
        float dR = Vector3.Dot(p - new Vector3(cabX - cabL - rw, belt, 0), nR);
        float k = roundStyle ? .14f : .05f;
        cab = SMax(SMax(cab, dW, k), dR, k);
        cab = Math.Max(cab, bodyBot + .2f - p.Y);
        return SMin(d, cab, .03f);
    }

    float Body(Vector3 p)
    {
        float shell = Union(p);
        // hollow inside: a 6 cm shell, so the open door shows the cabin
        float hollow = Hollow(p, shell);
        shell = Math.Max(shell, -hollow);
        // the driver's door opening
        var dc = new Vector3((doorX0 + doorX1) / 2, (bodyBot + .06f + roof - .05f) / 2, -Wd);
        float opening = RoundBox(p - dc, new Vector3((doorX1 - doorX0) / 2, (roof - .05f - bodyBot - .06f) / 2, .2f), .03f);
        return Math.Max(shell, -opening);
    }

    float HollowBox(Vector3 p)
    {
        float x0 = hingeX + .08f, x1 = cabX + cabL + ws * .55f, y0 = bodyBot + .16f, y1 = roof - .06f;
        return RoundBox(p - new Vector3((x0 + x1) / 2, (y0 + y1) / 2, 0), new Vector3((x1 - x0) / 2, (y1 - y0) / 2, Wd - .07f), .05f);
    }
    float Hollow(Vector3 p, float shell) => Math.Max(HollowBox(p), shell + .06f);

    /// <summary>The open driver's door: the lower panel and the window frame, swung out on its front hinge.</summary>
    float Door(Vector3 p)
    {
        var q = p - doorHinge;
        float a = Vector3.Dot(q, doorDir), o = Vector3.Dot(q, doorOut);
        float lowH = (belt - bodyBot - .06f) / 2, lowY = bodyBot + .06f + lowH;
        float lower = RoundBox(new Vector3(a - doorLen / 2, p.Y - lowY, o + .05f), new Vector3(doorLen / 2 - .01f, lowH, .05f), .025f);
        float fh = (roof - .05f - belt) / 2, fy = belt + fh;
        float frameOut = RoundBox(new Vector3(a - doorLen / 2, p.Y - fy, o + .03f), new Vector3(doorLen / 2 - .01f, fh, .018f), .012f);
        float frameIn = RoundBox(new Vector3(a - doorLen / 2, p.Y - fy - .01f, o + .03f), new Vector3(doorLen / 2 - .05f, fh - .035f, .05f), .01f);
        return Math.Min(lower, Math.Max(frameOut, -frameIn));
    }

    /// <summary>Seats, dash and steering wheel, seen through the open door.</summary>
    float Interior(Vector3 p, out bool leather)
    {
        leather = true;
        float sx = doorX0 + doorLen * .45f;
        float d = 9;
        foreach (float sz in new[] { -.45f, .45f })
        {
            d = Math.Min(d, RoundBox(p - new Vector3(sx, bodyBot + .36f, sz), new Vector3(.26f, .07f, .24f), .05f));
            d = Math.Min(d, RoundBox(p - new Vector3(sx - .27f + (p.Y - bodyBot - .4f) * -.18f, bodyBot + .66f, sz), new Vector3(.06f, .28f, .24f), .05f));
            d = Math.Min(d, RoundBox(p - new Vector3(sx - .31f, bodyBot + 1.0f, sz), new Vector3(.05f, .08f, .13f), .04f));
        }
        float rx = cabX - cabL + .05f;
        d = Math.Min(d, RoundBox(p - new Vector3(rx, bodyBot + .34f, 0), new Vector3(.27f, .07f, Wd - .14f), .05f));
        d = Math.Min(d, RoundBox(p - new Vector3(rx - .3f, bodyBot + .62f, 0), new Vector3(.06f, .27f, Wd - .14f), .05f));
        float dash = RoundBox(p - new Vector3(doorX1 + .22f, belt - .04f, 0), new Vector3(.24f, .12f, Wd - .1f), .05f);
        var w = p - new Vector3(doorX1 - .02f, belt + .02f, -.45f);
        float wheel = new Vector2(new Vector2(w.Y, w.Z).Length() - .17f, w.X).Length() - .022f;
        float dk = Math.Min(dash, wheel);
        if (dk < d) { leather = false; return dk; }
        return d;
    }

    static float Smooth(float a, float b, float x) { float t = Math.Clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

    float Lid(Vector3 p)
    {
        var q = p - hinge;
        float lx = Vector3.Dot(q, lidDir) - lidLen / 2, ly = Vector3.Dot(q, lidNrm), lz = q.Z;
        return RoundBox(new Vector3(lx, ly + .02f, lz), new Vector3(lidLen / 2, .022f, Wd - .04f), .02f);
    }

    float SubBox(Vector3 p) => RoundBox(p - new Vector3(hingeX - .13f, belt + .02f, 0), new Vector3(.09f, .33f, Wd - .13f), .02f);

    /// <summary>Where the sub faces sit (the front wall of the trunk, facing the back of the car).</summary>
    public Vector3 SubCenter(int i) => new(hingeX - .225f, belt + .06f, (i == 0 ? -1 : 1) * (Wd - .13f) * .5f);
    public float SubRadius => Math.Min(.19f, (Wd - .13f) * .46f);
    public Vector3 SubNormal => new(-1, 0, 0);
    public (Vector3 o, Vector3 n) LidUnderside => (hinge + lidDir * (lidLen / 2) - lidNrm * .043f, -lidNrm);
    public float LidLen => lidLen;
    public float HalfWidth => Wd;
    public Vector3 TailCenter => new(-L - .005f, belt - .17f, 0);

    float Wheel(Vector3 p, Vector3 c, float side, bool detail, out int mat)
    {
        mat = MTire;
        var q = p - c;
        float bound = q.Length() - (tireR + .25f);
        if (bound > .45f) return bound;
        float qz = q.Z * side;                    // positive toward the outside face
        float r = new Vector2(q.X, q.Y).Length();
        const float hw = .15f;
        // tyre: a rounded ring
        float mid = (tireR + rimR) / 2, hr = (tireR - rimR) / 2 + .01f;
        float tx = Math.Abs(r - mid) - hr + .045f, tz = Math.Abs(qz) - hw + .045f;
        float tire = new Vector2(Math.Max(tx, 0), Math.Max(tz, 0)).Length() + Math.Min(Math.Max(tx, tz), 0) - .045f;
        float d = tire;
        // the barrel, set back inside the rim
        float barrel = Math.Max(r - rimR * .9f, Math.Abs(qz + .02f) - .1f);
        if (barrel < d) { d = barrel; mat = MBarrel; }
        if (!detail) return d;
        // the lip: a ring at the outer face
        float lp = Math.Max(Math.Max(r - rimR * 1.02f, rimR * .86f - r), Math.Abs(qz - .125f) - .03f);
        if (lp < d) { d = lp; mat = MLip; }
        // spokes on a dish (deeper toward the centre), by design
        float ang = MathF.Atan2(q.Y, q.X);
        int n = rimType switch { 0 => 6, 1 => 7, 2 => 5, 3 => 10, 4 => 32, _ => 10 };
        float twist = rimType == 1 ? 2.6f : rimType == 5 ? 3.4f : 0;
        float a = ang + twist * (r / rimR) * .35f;
        float sector = 2 * MathF.PI / n;
        a = (a % sector + sector) % sector - sector / 2;
        float sx = r * MathF.Cos(a), sy = r * MathF.Sin(a);
        float sw = rimType switch { 0 => .022f, 1 => .02f, 2 => .05f, 3 => .011f, 4 => .0035f, _ => .014f } * (1 + r / rimR * .5f);
        float poke = rimType == 4 ? .1f * (1 - r / rimR) : 0;
        float dishZ = .075f + .045f * (r / rimR) + poke;
        float spoke = Math.Max(Math.Max(Math.Abs(sy) - sw, Math.Abs(sx - rimR * .52f) - rimR * .42f), Math.Abs(qz - dishZ) - .017f);
        if (spoke < d) { d = spoke; mat = MChrome; }
        if (rimType == 2) { float ring = Math.Max(Math.Abs(r - rimR * .55f) - .015f, Math.Abs(qz - .1f) - .02f); if (ring < d) { d = ring; mat = MChrome; } }
        // the cap (a cone that pokes out for the wire elbows)
        float capR = rimR * (rimType == 4 ? .16f : .2f);
        float cap = rimType == 4
            ? Math.Max(r - capR * Math.Clamp(1 - (qz - .1f) / .2f, 0, 1), Math.Max(.1f - qz, qz - .32f))
            : Math.Max(r - capR, Math.Abs(qz - .12f) - .03f);
        if (cap < d) { d = cap; mat = MChrome; }
        return d;
    }

    float Map(Vector3 p, out int mat)
    {
        mat = MNone;
        float d = 1e9f;
        // a quick bound around the whole car
        var bq = Vector3.Abs(p - new Vector3(0, 1.3f, -.55f)) - new Vector3(L + .5f, 1.5f, Wd + 1.05f);
        float bnd = Vector3.Max(bq, Vector3.Zero).Length();
        if (bnd > .8f) return bnd;

        float b = Body(p);
        if (b < d) { d = b; mat = MPaint; }
        float door = Door(p);
        if (door < d) { d = door; mat = MDoor; }
        if (HollowBox(p) < .05f)
        {
            float inside = Interior(p, out bool leather);
            if (inside < d) { d = inside; mat = leather ? MLeather : MDash; }
        }
        float lid = Lid(p);
        if (lid < d) { d = lid; mat = MPaint; }
        float sb = SubBox(p);
        if (sb < d) { d = sb; mat = MCarpet; }
        // chrome bumpers
        float bh = geo.Bump;
        float rearB = RoundBox(p - new Vector3(-L - .03f, bodyBot + bh + .02f, 0), new Vector3(.07f, bh, Wd + .02f), .045f);
        float frontB = RoundBox(p - new Vector3(L + .03f, bodyBot + bh + .02f, 0), new Vector3(.07f, bh, Wd + .02f), .045f);
        float bumps = Math.Min(rearB, frontB);
        if (bumps < d) { d = bumps; mat = lightBar ? MPaint : MChrome; }
        // frame, axles and exhaust
        float frame = RoundBox(p - new Vector3(0, bodyBot - .1f, 0), new Vector3(L - .7f, .09f, .55f), .03f);
        foreach (float wx in new[] { wheelX, -wheelX })
        {
            var a = new Vector2(p.X - wx, p.Y - tireR);
            frame = Math.Min(frame, Math.Max(a.Length() - .055f, Math.Abs(p.Z) - zWheel));
            frame = Math.Min(frame, Math.Max(new Vector2(p.X - wx, p.Z).Length() - .04f, Math.Max(p.Y - bodyBot, tireR - p.Y)));
        }
        if (frame < d) { d = frame; mat = MMetal; }
        foreach (float ez in new[] { -.55f, .55f })
        {
            float ex = Math.Max(new Vector2(p.Y - (bodyBot - .02f), p.Z - ez).Length() - .045f, Math.Abs(p.X + L - .3f) - .32f);
            if (ex < d) { d = ex; mat = MChrome; }
        }
        // wheels
        foreach (float wx in new[] { wheelX, -wheelX })
            foreach (float sz in new[] { -1f, 1f })
            {
                float w = Wheel(p, new Vector3(wx, tireR, sz * zWheel), sz, sz < 0, out int wm);
                if (w < d) { d = w; mat = wm; }
            }
        return d;
    }

    float Dist(Vector3 p) => Map(p, out _);

    Vector3 Normal(Vector3 p)
    {
        const float e = .0012f;
        var k1 = new Vector3(1, -1, -1); var k2 = new Vector3(-1, -1, 1); var k3 = new Vector3(-1, 1, -1); var k4 = new Vector3(1, 1, 1);
        return Vector3.Normalize(k1 * Dist(p + k1 * e) + k2 * Dist(p + k2 * e) + k3 * Dist(p + k3 * e) + k4 * Dist(p + k4 * e));
    }

    float Shadow(Vector3 ro, Vector3 rd)
    {
        float res = 1, t = .02f;
        for (int i = 0; i < 30 && t < 5; ++i)
        {
            float h = Dist(ro + rd * t);
            res = Math.Min(res, 7 * h / t);
            if (res < .002f) return 0;
            t += Math.Clamp(h, .03f, .35f);
        }
        return Math.Clamp(res, 0, 1);
    }

    float Occlusion(Vector3 p, Vector3 n)
    {
        float o = 0, s = 1;
        for (int i = 1; i <= 4; ++i)
        {
            float h = .03f * i * i;
            o += (h - Dist(p + n * h)) * s; s *= .6f;
        }
        return Math.Clamp(1 - 1.6f * o, 0, 1);
    }

    // ------------------------------------------------------------------ light and materials

    static readonly Vector3 KeyDir = Vector3.Normalize(new Vector3(-.35f, 1f, -.45f));

    /// <summary>The studio as a reflection: a big soft box above, a strip light at the camera's side, a dark horizon, the floor.</summary>
    Vector3 Env(Vector3 r)
    {
        float y = r.Y;
        float sky = .10f + .30f * Math.Max(0, y);
        float box = Smooth(.5f, .75f, y) * 3.2f;
        var flat = Vector2.Normalize(new Vector2(r.X, r.Z) + new Vector2(1e-5f, 0));
        float strip = Smooth(.93f, .985f, Vector2.Dot(flat, Vector2.Normalize(new Vector2(-.85f, -.55f)))) * Smooth(-.05f, .25f, y) * (1 - Smooth(.5f, .7f, y)) * 1.8f;
        float rim = Smooth(.95f, .99f, Vector2.Dot(flat, Vector2.Normalize(new Vector2(.7f, .7f)))) * Smooth(0f, .3f, y) * 1.2f;
        // tall softboxes around the car, placed where its side, rear and top mirror them toward the camera
        float sideBox = Smooth(.90f, .97f, Vector2.Dot(flat, Vector2.Normalize(new Vector2(.72f, -.69f)))) * Smooth(-.02f, .08f, y) * (1 - Smooth(.45f, .6f, y)) * 2.2f;
        float rearBox = Smooth(.90f, .97f, Vector2.Dot(flat, Vector2.Normalize(new Vector2(-.7f, -.7f)))) * Smooth(-.02f, .08f, y) * (1 - Smooth(.45f, .6f, y)) * 1.6f;
        float backWall = Smooth(.80f, .93f, Vector2.Dot(flat, Vector2.Normalize(new Vector2(.72f, .69f)))) * Smooth(.06f, .16f, y) * (1 - Smooth(.55f, .7f, y)) * 1.5f;
        rim += sideBox + rearBox + backWall;
        float horizon = 1 - .82f * (1 - Smooth(0f, .14f, Math.Abs(y - .04f)));
        float v = y > -.02f ? (sky + box + strip + rim) * horizon : .05f + .05f * (1 + y);
        var tint = Vector3.Lerp(new Vector3(.92f, .96f, 1f), backTint * 2.2f + new Vector3(.25f), .25f);
        return tint * v;
    }

    Vector3 Backdrop(float px, float py, Vector3 rd)
    {
        float u = px / W - .5f, v = py / H;
        float glow = MathF.Exp(-(u * u) * 3.2f) * (1 - Smooth(.1f, 1f, Math.Abs(v - .45f) * 1.4f));
        var baseC = Vector3.Lerp(new Vector3(.006f, .0065f, .008f), backTint * .30f + new Vector3(.015f, .018f, .022f), glow);
        return baseC;
    }

    Vector3 Shade(Vector3 p, Vector3 rd, int mat, float px, float py)
    {
        var n = Normal(p);
        var r = Vector3.Reflect(rd, n);
        float nd = Math.Max(0, Vector3.Dot(n, KeyDir));
        float sh = nd > 0 ? Shadow(p + n * .004f, KeyDir) : 0;
        float ao = Occlusion(p, n);
        float fres = .04f + .96f * MathF.Pow(1 - Math.Clamp(Vector3.Dot(n, -rd), 0, 1), 5);
        float spec = MathF.Pow(Math.Max(0, Vector3.Dot(r, KeyDir)), 90) * sh;
        float amb = .22f + .18f * n.Y;

        // the open door: paint outside, a dark door card inside (its speakers are drawn on top later)
        if (mat == MDoor) mat = Vector3.Dot(n, doorOut) < -.3f ? MDash : MPaint;
        // the cabin's inside walls and floor
        if (mat == MPaint && Union(p) < -.03f)
            return new Vector3(.05f, .04f, .033f) * (amb + nd * sh * .4f) * ao;
        // which part of the paint this is: glass, pillars, the trunk's insides, the lid's liner, tail lights, plate, trim
        if (mat == MPaint)
        {
            bool inCabin = p.Y > belt + .035f && p.Y < roof - .035f;
            bool trunkInside = p.X < hingeX - .02f && p.X > -L + .06f && p.Y < belt - .004f && Math.Abs(p.Z) < Wd - .06f && p.Y > bodyBot + .1f;
            bool onLid = Lid(p) < .006f;
            if (onLid && Vector3.Dot(n, lidNrm) < -.2f) mat = MLiner;
            else if (trunkInside) mat = MCarpet;
            else if (inCabin && !onLid)
            {
                bool sideGlass = Math.Abs(n.Z) > .55f && Math.Abs(p.X - (cabX + .05f)) > .045f
                                 && p.X < cabX + cabL + ws * ((p.Y - belt) < 0 ? 1 : 1 - (p.Y - belt) / cabH) - .09f
                                 && p.X > cabX - cabL - rw * (1 - (p.Y - belt) / cabH) + .07f;
                bool endGlass = Math.Abs(n.Z) < .5f && Math.Abs(p.Z) < Wd - .2f - (p.Y - belt) * .3f;
                if (sideGlass || endGlass)
                {
                    var g = Env(r) * (.035f + .55f * fres) + new Vector3(.004f, .005f, .007f);
                    return g * (.4f + .6f * ao) + new Vector3(spec * .9f);
                }
            }
            // the rear panel: tail lights and the plate
            if (n.X < -.7f && p.X < -L + .02f)
            {
                float ty = belt - .17f;
                bool tail = Math.Abs(p.Y - ty) < .07f && (lightBar ? Math.Abs(p.Z) < Wd - .12f : Math.Abs(p.Z) > .45f && Math.Abs(p.Z) < Wd - .1f);
                if (tail)
                {
                    var red = new Vector3(.55f, .02f, .02f);
                    return red * (.5f + .5f * nd) + Env(r) * (.06f + .4f * fres) + new Vector3(spec) + new Vector3(.18f, .0f, .0f);
                }
                if (Math.Abs(p.Y - (belt - .36f)) < .075f && Math.Abs(p.Z) < .17f)
                    return new Vector3(.55f, .56f, .55f) * (amb + nd * sh * .8f) * ao;
            }
            // chrome trim: the rocker strip and the window surrounds
            if (Math.Abs(n.Z) > .6f && (Math.Abs(p.Y - (bodyBot + .1f)) < .014f || Math.Abs(p.Y - (belt + .02f)) < .01f) && !geo.LightBar) mat = MChrome;
            else
            {
                // door seams on the side
                if (Math.Abs(n.Z) > .6f && p.Y < belt + .03f && p.Y > bodyBot + .03f)
                    foreach (float sx in new[] { cabX + .05f, cabX + cabL + ws * .9f, cabX - cabL - .05f })
                        if (Math.Abs(p.X - sx) < .006f) return paint * .02f * ao;
            }
        }

        Vector3 col;
        switch (mat)
        {
            case MPaint:
            {
                var diffuse = paint * (amb * .8f * ao + nd * sh * .75f);
                var coat = Env(r) * (.06f + .9f * fres) * (.45f + .55f * ao);
                col = diffuse + coat + new Vector3(spec * 1.4f);
                break;
            }
            case MChrome:
                col = Env(r) * new Vector3(1.1f, 1.13f, 1.18f) * (.4f + .6f * ao) + new Vector3(spec * 2.5f);
                break;
            case MLip:
                col = (geo.CandyLip ? lip * .5f + Env(r) * (.25f + .6f * fres) : Env(r) * .85f) * (.4f + .6f * ao) + new Vector3(spec * 1.6f);
                break;
            case MTire:
                col = new Vector3(.018f) * (amb + nd * sh) * ao + Env(r) * .03f * fres + new Vector3(spec * .05f);
                break;
            case MBarrel:
                col = new Vector3(.03f) * (amb + nd * sh) * ao + Env(r) * .08f;
                break;
            case MCarpet:
                col = new Vector3(.028f, .028f, .03f) * (amb + nd * sh * .6f) * ao;
                break;
            case MLiner:
                col = new Vector3(.03f, .03f, .034f) * (amb + nd * .5f) * ao + Env(r) * .02f;
                break;
            case MLeather:
                col = new Vector3(.30f, .17f, .085f) * (amb * .8f + nd * sh * .9f) * ao + Env(r) * (.02f + .2f * fres) * ao + new Vector3(spec * .25f);
                break;
            case MDash:
                col = new Vector3(.028f, .028f, .031f) * (amb + nd * sh * .7f) * ao + Env(r) * .03f * ao;
                break;
            default:
                col = new Vector3(.04f) * (amb + nd * sh) * ao;
                break;
        }
        return col;
    }

    Vector3 Floor(Vector3 p, Vector3 rd, float px, float py)
    {
        var bg = Backdrop(px, py, rd);
        float dc = new Vector2(p.X * .55f, p.Z).Length();
        float near = 1 - Smooth(2.5f, 9f, dc);
        float sh = 1, ao = 1;
        if (dc < 4.5f)
        {
            sh = Shadow(p + new Vector3(0, .004f, 0), KeyDir);
            // soft contact shadows under the car and under each tyre
            var q = Vector3.Abs(p - new Vector3(0, 0, 0)) - new Vector3(L - .1f, 0, Wd - .1f);
            float under = Vector2.Max(new Vector2(q.X, q.Z), Vector2.Zero).Length();
            ao *= .35f + .65f * Smooth(0f, .9f, under);
            foreach (float wx in new[] { wheelX, -wheelX })
                foreach (float wz in new[] { -zWheel, zWheel })
                    ao *= .25f + .75f * Smooth(.05f, .5f, new Vector2(p.X - wx, (p.Z - wz) * 1.6f).Length());
        }
        var lit = backTint * .32f + new Vector3(.03f, .033f, .038f);
        var f = lit * (.35f + .65f * sh) * ao;
        return Vector3.Lerp(bg, f, near * .95f);
    }

    // ------------------------------------------------------------------ the picture

    public Bitmap Render()
    {
        var px = new int[W * H];
        Parallel.For(0, H, j =>
        {
            for (int i = 0; i < W; ++i)
            {
                var acc = Vector3.Zero;
                // two samples per pixel, offset diagonally, for smoother edges
                int ns = Math.Clamp(Samples, 1, 2);
                for (int s = 0; s < ns; ++s)
                {
                    float sx = i + (ns == 1 ? .5f : s == 0 ? .25f : .75f), sy = j + (ns == 1 ? .5f : s == 0 ? .25f : .75f);
                    acc += Trace(sx, sy);
                }
                var c = acc / ns;
                // filmic curve and gamma
                c = new Vector3(1) - new Vector3(MathF.Exp(-c.X * 1.9f), MathF.Exp(-c.Y * 1.9f), MathF.Exp(-c.Z * 1.9f));
                int R = (int)Math.Clamp(MathF.Pow(c.X, 1 / 2.2f) * 255, 0, 255), G = (int)Math.Clamp(MathF.Pow(c.Y, 1 / 2.2f) * 255, 0, 255), B = (int)Math.Clamp(MathF.Pow(c.Z, 1 / 2.2f) * 255, 0, 255);
                px[j * W + i] = unchecked((int)0xFF000000) | (R << 16) | (G << 8) | B;
            }
        });
        var bmp = new Bitmap(W, H, PixelFormat.Format32bppArgb);
        var data = bmp.LockBits(new Rectangle(0, 0, W, H), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        System.Runtime.InteropServices.Marshal.Copy(px, 0, data.Scan0, px.Length);
        bmp.UnlockBits(data);
        Image = bmp;
        return bmp;
    }

    Vector3 Trace(float sx, float sy)
    {
        var rd = RayDir(sx, sy);
        var ro = cam;
        // jump to the car's neighbourhood
        float tFloor = rd.Y < 0 ? -ro.Y / rd.Y : 1e9f;
        float t = 0, tMax = Math.Min(tFloor, 60);
        int mat = MNone;
        bool hit = false;
        for (int k = 0; k < 160 && t < tMax; ++k)
        {
            var p = ro + rd * t;
            float d = Map(p, out mat);
            if (d < .0008f * t) { hit = true; break; }
            t += d * .85f;
        }
        if (hit) return Shade(ro + rd * t, rd, mat, sx, sy);
        if (tFloor < 1e8f)
        {
            var fp = ro + rd * tFloor;
            var f = Floor(fp, rd, sx, sy);
            // a polished studio floor: the car shows in it, fading with distance from the car
            float dc = new Vector2(fp.X * .5f, fp.Z * .8f).Length();
            if (Reflections && dc < 3.2f)
            {
                var rr = new Vector3(rd.X, -rd.Y, rd.Z);
                var o = fp + new Vector3(0, .002f, 0);
                float tr = .01f; bool rh = false; int rm = MNone;
                for (int k = 0; k < 70 && tr < 3; ++k)
                {
                    float d = Map(o + rr * tr, out rm);
                    if (d < .002f) { rh = true; break; }
                    tr += d * .9f;
                }
                if (rh)
                {
                    float fade = (1 - Smooth(.0f, 1.4f, tr)) * (1 - Smooth(1.6f, 3.2f, dc));
                    var rc = ShadeQuick(o + rr * tr, rr, rm);
                    f = Vector3.Lerp(f, f + rc * .55f, fade);
                }
            }
            return f;
        }
        return Backdrop(sx, sy, rd);
    }

    /// <summary>A cheaper shading for reflections in the floor: no shadows or occlusion.</summary>
    Vector3 ShadeQuick(Vector3 p, Vector3 rd, int mat)
    {
        var n = Normal(p);
        var r = Vector3.Reflect(rd, n);
        float nd = Math.Max(0, Vector3.Dot(n, KeyDir)), amb = .22f + .18f * n.Y;
        return mat switch
        {
            MPaint or MDoor => paint * (amb + nd * .8f) + Env(r) * .12f,
            MChrome or MLip => Env(r) * .8f,
            MLeather => new Vector3(.3f, .17f, .085f) * (amb + nd * .5f),
            _ => new Vector3(.03f) * (amb + nd),
        };
    }

    /// <summary>A matrix that draws in centimetres on a flat surface of the car (origin o, facing n), through the camera,
    /// into a rectangle of the screen that shows this picture. x runs to the picture's right, y downward.</summary>
    public System.Drawing.Drawing2D.Matrix PlaneMatrix(Vector3 o, Vector3 n, RectangleF screen) => PlaneMatrix(o, n, Vector3.UnitZ, screen);

    public System.Drawing.Drawing2D.Matrix PlaneMatrix(Vector3 o, Vector3 n, Vector3 along, RectangleF screen)
    {
        // the surface's own edges: across the car (z, or the given direction) and along its slope
        var u = Vector3.Normalize(along);
        var v = Vector3.Normalize(Vector3.Cross(n, u));
        if (Vector3.Dot(u, right) < 0) u = -u;
        if (Vector3.Dot(v, up) > 0) v = -v;
        PointF S(Vector3 p) { var q = ProjectN(p); return new PointF(screen.X + q.X * screen.Width, screen.Y + q.Y * screen.Height); }
        var p0 = S(o); var pu = S(o + u * .01f); var pv = S(o + v * .01f);
        return new System.Drawing.Drawing2D.Matrix(pu.X - p0.X, pu.Y - p0.Y, pv.X - p0.X, pv.Y - p0.Y, p0.X, p0.Y);
    }
}
