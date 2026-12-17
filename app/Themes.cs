using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// A colour scheme for the whole face. The original has one (charcoal and red); this rebuild adds a bank of
/// 104 themes in families (holidays, cartoon, sport, nature, space, retro, city, food, elements, studio),
/// each with its own palette and a quiet backdrop motif drawn from simple shapes.
/// </summary>
public sealed class Theme
{
    public string Name = "", Family = "";
    public Color Bg, Ink, Panel, Panel2, Edge, Track, Outline, Text, Dim, Accent, Accent2, Pale, Deep, KnobHi, KnobLo, DieTop, DieSide;
    public int Motif;
    public bool Light;
    /// <summary>The car this skin drives (an index into Stage.Bodies), or -1: Stage.ForTheme picks one by colour.</summary>
    public int Car = -1;
}

public static class ThemeBank
{
    public const int MNone = 0, MSnow = 1, MHeart = 2, MEgg = 3, MFirework = 4, MPumpkin = 5, MTree = 6,
        MStar = 7, MBall = 8, MWave = 9, MBolt = 10, MLeaf = 11, MFlower = 12, MSun = 13, MVinyl = 14,
        MSpray = 15, MBubble = 16, MGrid = 17, MConfetti = 18, MMoon = 19, MFlame = 20, MClover = 21,
        MSkull = 22, MStripe = 23, MNote = 24, MDiamond = 25, MCloud = 26, MRing = 27, MPixel = 28,
        MRain = 29, MAurora = 30, MIce = 31, MDot = 32, MFlag = 33, MCandle = 34, MController = 35, MHeadphones = 36, MBars = 37;

    public static readonly List<Theme> All = new();
    public static readonly string[] Families = { "All", "Holidays", "Cartoon", "Sports", "Nature", "Space", "Retro", "Urban", "Food", "Elements", "Studio", "Music", "Gaming", "Hood Cars", "Police", "SUVs", "Donks", "Classics" };
    public const string Signature = "8FA Signature";
    public const string Default = "Redline";   // the first-run skin: charcoal, red and brass

    static Color H(string h) => ColorTranslator.FromHtml(h);
    static Color Mix(Color a, Color b, double t) => Color.FromArgb(
        (int)(a.A + (b.A - a.A) * t), (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
    static Color Lift(Color c, double t) => Mix(c, Color.White, t);
    static Color Sink(Color c, double t) => Mix(c, Color.Black, t);
    static double Lum(Color c) => (0.2126 * c.R + 0.7152 * c.G + 0.0722 * c.B) / 255.0;
    static int Hash(int x) { unchecked { x = (x ^ 61) ^ (x >> 16); x *= 9; x ^= x >> 4; x *= 0x27d4eb2d; x ^= x >> 15; return x & 0x7fffffff; } }

    static void T(string name, string family, string bg, string accent, string accent2, int motif, int car = -1)
    {
        var b = H(bg); var a = H(accent); var a2 = H(accent2); bool light = Lum(b) > .55;
        var text = light ? Mix(H("#15161a"), a, .10) : Mix(H("#f4f5f7"), a, .08);
        var dim = light ? Mix(H("#565a63"), a, .12) : Mix(H("#9a9ca6"), a, .12);
        var panel = light ? Mix(b, Color.White, .55) : Mix(b, Color.White, .035);
        var p2 = light ? Mix(b, Color.White, .28) : Mix(b, Color.Black, .05);
        All.Add(new Theme
        {
            Name = name, Family = family, Bg = b, Ink = panel, Panel = panel, Panel2 = p2,
            Edge = light ? Mix(b, text, .22) : Mix(b, text, .13),
            Track = light ? Mix(b, text, .14) : Mix(b, text, .18),
            Outline = light ? Mix(b, text, .38) : Mix(b, text, .30),
            Text = text, Dim = dim, Accent = a, Accent2 = a2, Pale = Lift(a, .55), Deep = Sink(a, .45),
            KnobHi = light ? Mix(panel, a2, .10) : Mix(panel, text, .08),
            KnobLo = light ? Mix(panel, text, .12) : Mix(panel, Color.Black, .42),
            DieTop = light ? Mix(panel, a2, .16) : Mix(panel, text, .18),
            DieSide = light ? Mix(panel, text, .08) : Mix(panel, Color.Black, .25),
            Motif = motif, Light = light, Car = car
        });
    }

    static ThemeBank()
    {
        // Holidays (20)
        T("New Year", "Holidays", "#0b0b1a", "#ffd166", "#ff4f6d", MFirework);
        T("Lunar New Year", "Holidays", "#2a0a0a", "#ff3b30", "#ffcf3f", MCandle);
        T("Valentine", "Holidays", "#2a0713", "#ff3f6e", "#ffb3c7", MHeart);
        T("St Patrick", "Holidays", "#06170f", "#3ddc84", "#ffd166", MClover);
        T("Easter", "Holidays", "#f7eef2", "#e26a9a", "#8bd3c7", MEgg);
        T("April Fools", "Holidays", "#16121f", "#b388ff", "#ffd166", MConfetti);
        T("Mother's Day", "Holidays", "#2b1420", "#ff8fab", "#ffd6e0", MFlower);
        T("Father's Day", "Holidays", "#101b2a", "#4a90e2", "#ffb347", MStripe);
        T("Independence", "Holidays", "#0b1224", "#ff3b30", "#f5f7ff", MStar);
        T("Halloween", "Holidays", "#140b06", "#ff7a18", "#9b5de5", MPumpkin);
        T("Thanksgiving", "Holidays", "#1c1108", "#d9822b", "#f2c14e", MLeaf);
        T("Christmas", "Holidays", "#07130d", "#e63946", "#2ec4b6", MTree);
        T("Hanukkah", "Holidays", "#0a1430", "#4d8bff", "#ffd166", MCandle);
        T("Kwanzaa", "Holidays", "#120d08", "#e63946", "#2a9d8f", MFlag);
        T("Diwali", "Holidays", "#170b1e", "#ffb703", "#ff4d6d", MCandle);
        T("Day of the Dead", "Holidays", "#120b1a", "#ff5d8f", "#ffca3a", MSkull);
        T("Boxing Day", "Holidays", "#0d1a12", "#e63946", "#f1faee", MSnow);
        T("New Year's Eve", "Holidays", "#080810", "#ffd166", "#7f5af0", MStar);
        T("Groundhog", "Holidays", "#101a1a", "#8ecae6", "#ffb703", MCloud);
        T("Mardi Gras", "Holidays", "#10081a", "#9b5de5", "#ffd166", MConfetti);

        // Cartoon (10)
        T("Saturday Morning", "Cartoon", "#1a1030", "#ff6b35", "#4ecdc4", MConfetti);
        T("Comic Book", "Cartoon", "#f4ecd8", "#e63946", "#1d3557", MDot);
        T("Rubber Hose", "Cartoon", "#101010", "#f4f1de", "#e07a5f", MWave);
        T("Anime", "Cartoon", "#1b1035", "#ff4fa3", "#5ce1e6", MStar);
        T("Pixel Quest", "Cartoon", "#0b1026", "#57cc99", "#ffd166", MPixel);
        T("Toon Splash", "Cartoon", "#10202a", "#00c2ff", "#ffde59", MBubble);
        T("Bubblegum", "Cartoon", "#2a0f1e", "#ff5d8f", "#7ae7c7", MBubble);
        T("Cel Shade", "Cartoon", "#15151c", "#ff8c42", "#6a4c93", MStripe);
        T("Sketch", "Cartoon", "#f7f5ef", "#2b2d42", "#ef476f", MGrid);
        T("Saturday Villain", "Cartoon", "#0d0b12", "#b5179e", "#f72585", MStripe);

        // Sports (10)
        T("Basketball", "Sports", "#1a0f08", "#ff7a18", "#f2c14e", MBall);
        T("Gridiron", "Sports", "#0a140c", "#4caf50", "#f5f7ff", MStripe);
        T("Baseball", "Sports", "#0f1016", "#e63946", "#f1faee", MDiamond);
        T("Soccer", "Sports", "#08130b", "#2ecc71", "#f5f7ff", MBall);
        T("Hockey", "Sports", "#0a1220", "#4cc9f0", "#f5f7ff", MIce);
        T("Boxing", "Sports", "#170a0a", "#ff3b30", "#ffd166", MRing);
        T("Skate", "Sports", "#111014", "#ff5d8f", "#ffd166", MStripe);
        T("Surf", "Sports", "#061a24", "#00b4d8", "#ffd166", MWave);
        T("Tennis", "Sports", "#eef2e6", "#c7f464", "#1b4332", MBall);
        T("Motorsport", "Sports", "#0b0b0d", "#ff3b30", "#f5f7ff", MStripe);

        // Nature (10)
        T("Forest", "Nature", "#08130b", "#2d6a4f", "#95d5b2", MLeaf);
        T("Ocean", "Nature", "#04121c", "#0077b6", "#90e0ef", MWave);
        T("Desert", "Nature", "#1c1208", "#e09f3e", "#fff3b0", MSun);
        T("Arctic", "Nature", "#e8f4f8", "#0077b6", "#caf0f8", MSnow);
        T("Volcano", "Nature", "#150707", "#ff4d00", "#ffd166", MFlame);
        T("Meadow", "Nature", "#0b1508", "#80b918", "#ffd166", MFlower);
        T("Rain", "Nature", "#0a1118", "#5bc0eb", "#9bc53d", MRain);
        T("Aurora", "Nature", "#06101a", "#2ec4b6", "#b388ff", MAurora);
        T("Canyon", "Nature", "#1a0f0a", "#c1121f", "#fdf0d5", MStripe);
        T("Tropical", "Nature", "#051a16", "#06d6a0", "#ffd166", MLeaf);

        // Space (10)
        T("Nebula", "Space", "#0b0618", "#b388ff", "#ff5d8f", MStar);
        T("Lunar", "Space", "#101014", "#c9d1d9", "#8b949e", MMoon);
        T("Mars", "Space", "#190b06", "#e85d04", "#ffba08", MDot);
        T("Saturn", "Space", "#120d1a", "#ffd166", "#b388ff", MRing);
        T("Eclipse", "Space", "#0a0a0f", "#ffcc33", "#6c5ce7", MMoon);
        T("Comet", "Space", "#050b18", "#4cc9f0", "#f5f7ff", MStar);
        T("Black Hole", "Space", "#050507", "#7f5af0", "#2cb67d", MRing);
        T("Starburst", "Space", "#100818", "#ff4fa3", "#ffd166", MStar);
        T("Observatory", "Space", "#071018", "#90e0ef", "#f5f7ff", MStar);
        T("Solar Flare", "Space", "#1a0a05", "#ff7a18", "#ffd166", MFlame);

        // Retro (10)
        T("70s Sunburst", "Retro", "#1a0d05", "#e07a1f", "#ffd166", MSun);
        T("80s Neon", "Retro", "#0a0618", "#ff2fb3", "#00e5ff", MGrid);
        T("90s VHS", "Retro", "#0b0b14", "#7f5af0", "#ff5d8f", MStripe);
        T("Y2K Chrome", "Retro", "#0c1118", "#9fb3c8", "#4cc9f0", MDiamond);
        T("Arcade", "Retro", "#08080f", "#39ff14", "#ff2fb3", MPixel);
        T("Cassette", "Retro", "#171008", "#e07a1f", "#f2c14e", MStripe);
        T("Disco", "Retro", "#12081c", "#ffd166", "#ff2fb3", MBall);
        T("Polaroid", "Retro", "#f2ede4", "#8d6e63", "#e76f51", MGrid);
        T("Boombox", "Retro", "#101014", "#ff7a18", "#4cc9f0", MDot);
        T("Pinball", "Retro", "#0d0812", "#ff2fb3", "#ffd166", MStar);

        // Urban (10)
        T("Concrete", "Urban", "#141414", "#b0b0b0", "#ff7a18", MGrid);
        T("Graffiti", "Urban", "#101018", "#ff2fb3", "#39ff14", MSpray);
        T("Nightclub", "Urban", "#08060f", "#b388ff", "#00e5ff", MStar);
        T("Subway", "Urban", "#0a0c10", "#ffd166", "#4cc9f0", MStripe);
        T("Rooftop", "Urban", "#0c1018", "#ffb703", "#4cc9f0", MStar);
        T("Vinyl", "Urban", "#121010", "#e07a1f", "#f5f7ff", MVinyl);
        T("Boom Bap", "Urban", "#151008", "#ffd166", "#e63946", MDot);
        T("Streetlight", "Urban", "#0a0f14", "#ffcc33", "#4cc9f0", MDot);
        T("Block Party", "Urban", "#180a14", "#ff5d8f", "#ffd166", MConfetti);
        T("Skyline", "Urban", "#06090f", "#4cc9f0", "#ffd166", MGrid);

        // Food (8)
        T("Cherry", "Food", "#22060d", "#ff3b5c", "#ffd166", MBubble);
        T("Lime", "Food", "#0a1806", "#a7e22e", "#f5f7ff", MBubble);
        T("Orange", "Food", "#1a0d05", "#ff8c00", "#ffd166", MBubble);
        T("Blueberry", "Food", "#0a0b1a", "#5b6cff", "#b388ff", MBubble);
        T("Chocolate", "Food", "#140d08", "#c08552", "#f2c14e", MDot);
        T("Vanilla", "Food", "#f3ead8", "#d4a373", "#6b4f3a", MDot);
        T("Watermelon", "Food", "#1a0710", "#ff4d6d", "#80ed99", MBubble);
        T("Bubble Tea", "Food", "#17100d", "#d4a373", "#ffb3c7", MBubble);

        // Elements (8)
        T("Fire", "Elements", "#170705", "#ff4d00", "#ffd166", MFlame);
        T("Water", "Elements", "#04121c", "#00b4d8", "#90e0ef", MWave);
        T("Earth", "Elements", "#120e08", "#9c6644", "#95d5b2", MGrid);
        T("Air", "Elements", "#eaf6ff", "#48cae4", "#f5f7ff", MCloud);
        T("Lightning", "Elements", "#0a0a14", "#ffe066", "#7f5af0", MBolt);
        T("Ice", "Elements", "#e8f7ff", "#0096c7", "#caf0f8", MSnow);
        T("Magma", "Elements", "#140505", "#ff3b30", "#ff9f1c", MFlame);
        T("Storm", "Elements", "#0a0f16", "#4cc9f0", "#ffd166", MRain);

        // Studio (9)
        T(Signature, "Studio", "#08090b", "#f5b53d", "#ff4a3d", MDiamond);
        T("Gold Foil", "Studio", "#14100a", "#d4af37", "#fff3b0", MDiamond);
        T("Platinum", "Studio", "#101216", "#c0c6d0", "#f5f7ff", MDiamond);
        T("Noir", "Studio", "#08080a", "#f5f7ff", "#e63946", MStripe);
        T("Zen", "Studio", "#10150f", "#95d5b2", "#ffd166", MFlower);
        T("Dream", "Studio", "#150f22", "#b388ff", "#ffb3c7", MCloud);
        T("Festival", "Studio", "#150a1e", "#ff8fab", "#ffd166", MConfetti);
        T("Minimal", "Studio", "#f5f5f5", "#111111", "#ff3b30", MNone);
        T("Candy", "Studio", "#1a0f1a", "#ff8fab", "#7ae7c7", MDot);

        // ---- 44 more (round 7) ----
        // Holidays (+4)
        T("Juneteenth", "Holidays", "#140a06", "#e63946", "#2a9d8f", MFlag);
        T("Earth Day", "Holidays", "#06140c", "#52b788", "#4cc9f0", MLeaf);
        T("Cinco de Mayo", "Holidays", "#120a08", "#2a9d8f", "#e63946", MConfetti);
        T("Lantern Festival", "Holidays", "#1a0805", "#ff7a18", "#ffd166", MCandle);
        // Cartoon (+4)
        T("Claymation", "Cartoon", "#1a120c", "#e07a5f", "#81b29a", MBubble);
        T("Sunday Funnies", "Cartoon", "#f6f1e1", "#1d3557", "#e63946", MDot);
        T("Spooky Toon", "Cartoon", "#0e0b14", "#7bf1a8", "#b388ff", MSkull);
        T("Space Cadet", "Cartoon", "#0a0f24", "#ffde59", "#ff5d8f", MStar);
        // Sports (+4)
        T("Golf", "Sports", "#0b170e", "#95d5b2", "#f5f7ff", MFlag);
        T("Track & Field", "Sports", "#1a0a08", "#ff5f1f", "#f5f7ff", MStripe);
        T("Volleyball", "Sports", "#0e1626", "#ffd166", "#4cc9f0", MBall);
        T("Snowboard", "Sports", "#e9f3fa", "#3a86ff", "#ff006e", MSnow);
        // Nature, Space, Retro, Urban, Food, Elements, Studio (+2 each)
        T("Sakura", "Nature", "#1c0f15", "#ffb7c5", "#f5f7ff", MFlower);
        T("Swamp", "Nature", "#0b120a", "#8ac926", "#6a994e", MBubble);
        T("Andromeda", "Space", "#070b1c", "#4361ee", "#f72585", MStar);
        T("Supernova", "Space", "#140608", "#ff4d6d", "#ffd166", MFirework);
        T("Synthwave", "Retro", "#120624", "#f72585", "#4cc9f0", MGrid);
        T("Jukebox", "Retro", "#170a08", "#ff3b30", "#4cc9f0", MVinyl);
        T("Neon Alley", "Urban", "#07070d", "#00f5d4", "#f15bb5", MSpray);
        T("Trap House", "Urban", "#0c0c0c", "#ff2a2a", "#b0b0b0", MDot);
        T("Mango", "Food", "#1a1005", "#ffb703", "#fb8500", MBubble);
        T("Mint Chip", "Food", "#0b1612", "#98f5e1", "#c08552", MDot);
        T("Crystal", "Elements", "#0b0f1a", "#a0e7ff", "#e0aaff", MDiamond);
        T("Smoke", "Elements", "#121214", "#adb5bd", "#ff7a18", MCloud);
        T("8FA Gold", "Studio", "#0a0806", "#ffcc4d", "#ff3d3d", MDiamond);
        T("Midnight Mix", "Studio", "#05070f", "#5e60ce", "#64dfdf", MBars);
        // Music (10, new family)
        T("Trap", "Music", "#0a0a0c", "#ff3b30", "#ffd166", MBars);
        T("Drill", "Music", "#06080d", "#4cc9f0", "#adb5bd", MStripe);
        T("Lo-Fi", "Music", "#16120f", "#e9c46a", "#a3b18a", MVinyl);
        T("Phonk", "Music", "#0d0712", "#9d4edd", "#ff006e", MSkull);
        T("R&B", "Music", "#14070f", "#c77dff", "#ffb3c7", MNote);
        T("Gospel", "Music", "#0f0d07", "#ffd166", "#f5f7ff", MCandle);
        T("Afrobeats", "Music", "#0b1308", "#ffb703", "#06d6a0", MBars);
        T("Reggaeton", "Music", "#120a08", "#ff6d00", "#00b4d8", MWave);
        T("Jazz", "Music", "#0a0d14", "#e0a458", "#4ea8de", MNote);
        T("Rage", "Music", "#0d0306", "#ff0054", "#ffbd00", MBolt);
        // Gaming (8, new family)
        T("Retro Console", "Gaming", "#0f0f17", "#ff3b3b", "#4c9fff", MController);
        T("Speedrun", "Gaming", "#07120a", "#39ff14", "#f5f7ff", MPixel);
        T("Boss Fight", "Gaming", "#140508", "#ff2e2e", "#ff9f1c", MFlame);
        T("Dungeon", "Gaming", "#0d0b0a", "#c08552", "#8ecae6", MGrid);
        T("Esports", "Gaming", "#060a14", "#00e5ff", "#ff2fb3", MController);
        T("Headset", "Gaming", "#0d0d12", "#7b2cbf", "#4cc9f0", MHeadphones);
        T("Power Up", "Gaming", "#100c1c", "#ffd60a", "#ff5d8f", MStar);
        T("Respawn", "Gaming", "#081014", "#4cc9f0", "#ff7a18", MController);
        // Hood Cars (10, round 9): candy paint and chrome, named after the street styles the trunk car comes from
        T("Candy Red", "Hood Cars", "#120406", "#e3101e", "#f5f7ff", MRing);
        T("Box on 28s", "Hood Cars", "#0a0b10", "#2f6bff", "#d9dde6", MRing);
        T("Bubble", "Hood Cars", "#0b1210", "#18c48f", "#e6f2ee", MBubble);
        T("Donk", "Hood Cars", "#140b03", "#ff8a00", "#ffe0a3", MRing);
        T("Glasshouse", "Hood Cars", "#0c0a14", "#9b5de5", "#e9e1ff", MDiamond);
        T("Slab", "Hood Cars", "#08080c", "#c2185b", "#ffd166", MStripe);
        T("Swangas", "Hood Cars", "#0a0a0a", "#c0c6d0", "#ff3b30", MStar);
        T("Pop Trunk", "Hood Cars", "#0a0612", "#ff2fb3", "#00e5ff", MVinyl);
        T("Hi-Riser", "Hood Cars", "#06110a", "#7ed957", "#f5f7ff", MRing);
        T("Chrome Lips", "Hood Cars", "#101114", "#e8eaef", "#e3101e", MRing);
        // The house skin: charcoal and red like the original's own face, warmed with a brass highlight.
        T(Default, "Hood Cars", "#050506", "#ff3030", "#e8c48a", MRing);
        // round 57: 44 new skins with the 6 new cars (CROWN VIC, INTERCEPTOR, SHARK CAMO, PURPLE SLAB, BLACK SUV, SUBURBAN),
        // the same rows as the plug-in's stage (themes.txt rows 161-204): name, family, background, accent, accent 2, car
        T("Blue Vic", "Hood Cars", "#0a1226", "#2f6bff", "#d9dde6", MRing, car: 8);
        T("Electric", "Hood Cars", "#06121f", "#20b6ff", "#ffffff", MRing, car: 8);
        T("Crown Blue", "Hood Cars", "#0b0f1a", "#3d7bff", "#c9d4e6", MRing, car: 8);
        T("Shark Teeth", "Hood Cars", "#0f120a", "#9ecb3b", "#efe9d2", MRing, car: 10);
        T("Olive Camo", "Hood Cars", "#101308", "#8fae4a", "#e8e4cf", MRing, car: 10);
        T("Open Doors", "Hood Cars", "#140d08", "#ff8a00", "#ffe0a3", MRing, car: 0);
        T("Candy Wrap", "Hood Cars", "#160408", "#ff2b46", "#ffd1d8", MRing, car: 3);
        T("Boat Tail", "Hood Cars", "#081018", "#31c6c9", "#d8fbfd", MRing, car: 1);
        T("Fastback", "Hood Cars", "#100a14", "#b06bff", "#e9e1ff", MRing, car: 2);
        T("Wagon Roll", "Hood Cars", "#0a0f0c", "#4ed08a", "#e6f2ee", MRing, car: 6);
        T("Interceptor", "Police", "#0a0c10", "#3b6fff", "#e8ecf5", MStripe, car: 9);
        T("Pursuit", "Police", "#05080f", "#ff2b3d", "#ffd8dc", MStripe, car: 9);
        T("Night Shift", "Police", "#060a10", "#2f8fff", "#dbe9ff", MStripe, car: 9);
        T("K9 Unit", "Police", "#0c0a06", "#ffb020", "#f0e2c8", MStripe, car: 9);
        T("Undercover", "Police", "#08090b", "#b8bfcc", "#e8eaef", MStripe, car: 9);
        T("Block Party Patrol", "Police", "#0b0610", "#ff2fb3", "#00e5ff", MStripe, car: 9);
        T("Siren Chase", "Police", "#0a0506", "#ff3b30", "#4d8bff", MStripe, car: 9);
        T("Black Tahoe", "SUVs", "#08090b", "#c0c6d0", "#ff3b30", MRing, car: 12);
        T("Eight Subs", "SUVs", "#0a0a0c", "#ff3b30", "#ffe0a3", MRing, car: 12);
        T("Trunk Bang", "SUVs", "#0b0712", "#ff2fb3", "#00e5ff", MRing, car: 12);
        T("Suburban", "SUVs", "#12080a", "#e3101e", "#f5f7ff", MRing, car: 13);
        T("Two Tone", "SUVs", "#0c0d10", "#e8eaef", "#e3101e", MRing, car: 13);
        T("Red Rock", "SUVs", "#170a06", "#ff6a2b", "#ffd9a8", MRing, car: 13);
        T("Cargo Slam", "SUVs", "#0a0f12", "#37d0c8", "#e6fbf9", MRing, car: 12);
        T("Family Truck", "SUVs", "#10110c", "#b7c94a", "#eef2d9", MRing, car: 13);
        T("Purple Reign", "Donks", "#12061a", "#b13bff", "#ffe0ff", MDiamond, car: 11);
        T("Grape Slab", "Donks", "#0f0716", "#9b5de5", "#e9e1ff", MDiamond, car: 11);
        T("Violet Haze", "Donks", "#0b0610", "#7a3bff", "#f0e6ff", MDiamond, car: 11);
        T("Donk Blue", "Donks", "#06121a", "#00c2ff", "#d8f6ff", MDiamond, car: 5);
        T("Bubble Mint", "Donks", "#06170f", "#18c48f", "#e6f2ee", MDiamond, car: 5);
        T("Wide Body", "Donks", "#08080c", "#c2185b", "#ffd166", MDiamond, car: 4);
        T("Glasshouse Slab", "Donks", "#0c0a14", "#9b5de5", "#e9e1ff", MDiamond, car: 3);
        T("Chrome Lips Donk", "Donks", "#101114", "#e8eaef", "#e3101e", MDiamond, car: 5);
        T("Night Coach", "Classics", "#0a0a0c", "#e8c48a", "#fff4e2", MVinyl, car: 3);
        T("Town Car", "Classics", "#0b0d10", "#d9dde6", "#ff3b30", MVinyl, car: 0);
        T("Coach Light", "Classics", "#101114", "#f5f7ff", "#c2185b", MVinyl, car: 4);
        T("Box Sedan", "Classics", "#0d0f14", "#8fa9c9", "#eaf0f7", MVinyl, car: 3);
        T("Land Yacht", "Classics", "#0a0e14", "#4d8bff", "#ffd166", MVinyl, car: 1);
        T("Silver Slab", "Classics", "#0f1114", "#c8ced8", "#ffd166", MVinyl, car: 3);
        T("Grand Marquis", "Classics", "#0a0f0a", "#7ed957", "#f5f7ff", MVinyl, car: 0);
        T("Low Rider", "Classics", "#13070d", "#ff2f6e", "#ffd1dc", MVinyl, car: 2);
        T("Chrome Ride", "Classics", "#0b0b0d", "#d0d5de", "#31c6c9", MVinyl, car: 4);
        T("Paint Shop", "Classics", "#0e0a12", "#ff8a00", "#31c6c9", MVinyl, car: 3);
        T("Night Cruise", "Classics", "#06080e", "#4d8bff", "#ffd166", MVinyl, car: 8);
    }

    public static int IndexOf(string name) => All.FindIndex(t => string.Equals(t.Name, name, StringComparison.OrdinalIgnoreCase));

    static string ThemeFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "theme.txt");

    public static void Save(int index)
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(ThemeFile));
            File.WriteAllText(ThemeFile, All[Math.Clamp(index, 0, All.Count - 1)].Name);
        }
        catch { }
    }

    static string LookFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "look.txt");

    public static int Load()
    {
        // A one-time look refresh for the rebuilt face. Choosing a skin afterwards is remembered as usual.
        try
        {
            if (!File.Exists(LookFile))
            {
                int house = IndexOf(Default);
                Directory.CreateDirectory(Path.GetDirectoryName(LookFile));
                File.WriteAllText(LookFile, "redline-1");
                if (house >= 0) { Save(house); return house; }
            }
        }
        catch { }
        try
        {
            if (File.Exists(ThemeFile))
            {
                string saved = File.ReadAllText(ThemeFile).Trim();
                if (saved == "OCHO Signature") saved = Signature;   // the skin's name before the rename
                int i = IndexOf(saved);
                if (i >= 0) return i;
            }
        }
        catch { }
        int houseSkin = IndexOf(Default);
        if (houseSkin >= 0) return houseSkin;
        int signature = IndexOf(Signature);
        return signature >= 0 ? signature : 0;
    }

    // ---------------------------------------------------------------- backdrop motifs

    /// <summary>Quiet shapes behind the line: snow, hearts, balls, waves and so on, all simple and in the theme's accent.</summary>
    public static void Motif(Graphics g, Theme t, RectangleF area, double strength = 1)
    {
        if (t.Motif == MNone) return;
        var st = g.Save();
        using var clip = new GraphicsPath(); clip.AddRectangle(area); g.SetClip(clip, CombineMode.Intersect);
        var a = Color.FromArgb((int)Math.Clamp(26 * strength, 0, 255), t.Accent);
        var b = Color.FromArgb((int)Math.Clamp(18 * strength, 0, 255), t.Accent2);
        using var pen = new Pen(a, 1f);
        using var thin = new Pen(Color.FromArgb((int)Math.Clamp(13 * strength, 0, 255), t.Accent), .8f);
        using var fill = new SolidBrush(a);
        using var fill2 = new SolidBrush(b);
        int seed = t.Name.Aggregate(17, (h, c) => unchecked(h * 31 + c));
        for (int i = 0; i < 26; ++i)
        {
            int h1 = Hash(seed + i * 97), h2 = Hash(seed + i * 131);
            float x = area.X + (h1 % 10000) / 10000f * area.Width;
            float y = area.Y + (h2 % 10000) / 10000f * area.Height;
            float s = 3 + (h1 >> 8) % 7;
            switch (t.Motif)
            {
                case MSnow:
                    for (int k = 0; k < 3; ++k) { double ang = k * Math.PI / 3; g.DrawLine(thin, x - (float)Math.Cos(ang) * s, y - (float)Math.Sin(ang) * s, x + (float)Math.Cos(ang) * s, y + (float)Math.Sin(ang) * s); }
                    break;
                case MHeart:
                    using (var p = new GraphicsPath())
                    {
                        p.AddBezier(x, y + s, x - s * 1.7f, y - s * .3f, x - s * .2f, y - s * 1.5f, x, y - s * .5f);
                        p.AddBezier(x, y - s * .5f, x + s * .2f, y - s * 1.5f, x + s * 1.7f, y - s * .3f, x, y + s);
                        g.DrawPath(thin, p);
                    }
                    break;
                case MEgg:
                    g.DrawEllipse(thin, x - s * .7f, y - s, s * 1.4f, s * 2);
                    break;
                case MFirework:
                    for (int k = 0; k < 6; ++k) { double ang = k * Math.PI / 3 + i; g.DrawLine(thin, x, y, x + (float)Math.Cos(ang) * s * 1.4f, y + (float)Math.Sin(ang) * s * 1.4f); }
                    g.DrawEllipse(thin, x - 1, y - 1, 2, 2);
                    break;
                case MPumpkin:
                    g.DrawEllipse(thin, x - s, y - s * .8f, s * 2, s * 1.6f);
                    g.DrawLine(thin, x, y - s * .8f, x, y - s * 1.3f);
                    break;
                case MTree:
                    g.DrawLine(thin, x, y + s, x, y - s * .2f);
                    g.DrawLines(thin, new[] { new PointF(x - s, y + s * .3f), new PointF(x, y - s * 1.2f), new PointF(x + s, y + s * .3f), new PointF(x - s, y + s * .3f) });
                    break;
                case MStar:
                    var pts = new PointF[10];
                    for (int k = 0; k < 10; ++k) { double ang = -Math.PI / 2 + k * Math.PI / 5; float rr = k % 2 == 0 ? s : s * .42f; pts[k] = new PointF(x + (float)Math.Cos(ang) * rr, y + (float)Math.Sin(ang) * rr); }
                    g.DrawPolygon(thin, pts);
                    break;
                case MBall:
                    g.DrawEllipse(thin, x - s, y - s, s * 2, s * 2);
                    g.DrawArc(thin, x - s, y - s, s * 2, s * 2, 20, 140);
                    g.DrawLine(thin, x - s, y, x + s, y);
                    break;
                case MWave:
                    using (var p = new GraphicsPath())
                    {
                        p.AddBezier(x - s * 2, y, x - s, y - s, x, y + s, x + s * 2, y);
                        g.DrawPath(thin, p);
                    }
                    break;
                case MBolt:
                    g.DrawLines(thin, new[] { new PointF(x - s * .4f, y - s), new PointF(x + s * .45f, y - s * .1f), new PointF(x + .1f, y - s * .1f), new PointF(x + s * .5f, y + s), new PointF(x - s * .5f, y), new PointF(x, y) });
                    break;
                case MLeaf:
                    using (var p = new GraphicsPath())
                    {
                        p.AddBezier(x, y + s, x - s, y, x - s, y - s, x, y - s);
                        p.AddBezier(x, y - s, x + s, y - s, x + s, y, x, y + s);
                        g.DrawPath(thin, p); g.DrawLine(thin, x, y + s, x, y - s);
                    }
                    break;
                case MFlower:
                    for (int k = 0; k < 5; ++k) { double ang = k * Math.PI * 2 / 5; g.DrawEllipse(thin, x + (float)Math.Cos(ang) * s * .7f - s * .35f, y + (float)Math.Sin(ang) * s * .7f - s * .35f, s * .7f, s * .7f); }
                    break;
                case MSun:
                    g.DrawEllipse(thin, x - s * .6f, y - s * .6f, s * 1.2f, s * 1.2f);
                    for (int k = 0; k < 8; ++k) { double ang = k * Math.PI / 4; g.DrawLine(thin, x + (float)Math.Cos(ang) * s, y + (float)Math.Sin(ang) * s, x + (float)Math.Cos(ang) * s * 1.5f, y + (float)Math.Sin(ang) * s * 1.5f); }
                    break;
                case MVinyl:
                    g.DrawEllipse(thin, x - s, y - s, s * 2, s * 2);
                    g.DrawEllipse(thin, x - s * .4f, y - s * .4f, s * .8f, s * .8f);
                    break;
                case MSpray:
                    for (int k = 0; k < 5; ++k) g.FillEllipse(k % 2 == 0 ? fill : fill2, x + (h1 >> (k + 3)) % 14 - 7, y + (h2 >> (k + 2)) % 14 - 7, 2, 2);
                    break;
                case MBubble:
                    g.DrawEllipse(thin, x - s * .6f, y - s * .6f, s * 1.2f, s * 1.2f);
                    break;
                case MGrid:
                    g.DrawLine(thin, x - s, y, x + s, y); g.DrawLine(thin, x, y - s, x, y + s);
                    break;
                case MConfetti:
                    g.DrawLine(pen, x, y, x + s * .6f, y + s * .6f); g.DrawLine(thin, x + s, y, x + s * .4f, y - s * .5f);
                    break;
                case MMoon:
                    g.DrawArc(thin, x - s, y - s, s * 2, s * 2, 40, 280);
                    break;
                case MFlame:
                    using (var p = new GraphicsPath())
                    {
                        p.AddBezier(x - s * .7f, y + s, x - s * .3f, y, x - s * .1f, y - s * .4f, x, y - s);
                        p.AddBezier(x, y - s, x + s * .5f, y - s * .2f, x + s * .7f, y + s * .4f, x + s * .5f, y + s);
                        g.DrawPath(thin, p);
                    }
                    break;
                case MClover:
                    for (int k = 0; k < 3; ++k) { double ang = k * Math.PI * 2 / 3 - Math.PI / 2; g.DrawEllipse(thin, x + (float)Math.Cos(ang) * s * .5f - s * .45f, y + (float)Math.Sin(ang) * s * .5f - s * .45f, s * .9f, s * .9f); }
                    break;
                case MSkull:
                    g.DrawEllipse(thin, x - s * .7f, y - s * .8f, s * 1.4f, s * 1.4f);
                    g.FillEllipse(fill, x - s * .35f, y - s * .25f, s * .25f, s * .25f);
                    g.FillEllipse(fill, x + s * .12f, y - s * .25f, s * .25f, s * .25f);
                    break;
                case MStripe:
                    g.DrawLine(pen, x - s * 1.4f, y + s * .6f, x + s * 1.4f, y - s * .6f);
                    break;
                case MNote:
                    g.DrawEllipse(thin, x - s * .5f, y, s * .8f, s * .6f); g.DrawLine(thin, x + s * .3f, y + s * .2f, x + s * .3f, y - s);
                    break;
                case MDiamond:
                    g.DrawPolygon(thin, new[] { new PointF(x, y - s), new PointF(x + s * .7f, y), new PointF(x, y + s), new PointF(x - s * .7f, y) });
                    break;
                case MCloud:
                    g.DrawArc(thin, x - s, y - s * .2f, s, s, 150, 210); g.DrawArc(thin, x - s * .2f, y - s * .9f, s * 1.2f, s * 1.2f, 170, 200); g.DrawArc(thin, x + s * .3f, y - s * .2f, s, s, 200, 200);
                    break;
                case MRing:
                    g.DrawEllipse(thin, x - s * 1.3f, y - s * .45f, s * 2.6f, s * .9f);
                    g.DrawEllipse(thin, x - s * .45f, y - s * .45f, s * .9f, s * .9f);
                    break;
                case MPixel:
                    g.FillRectangle(i % 3 == 0 ? fill2 : fill, x, y, s * .6f, s * .6f);
                    break;
                case MRain:
                    g.DrawLine(thin, x, y, x - s * .3f, y + s * 1.4f);
                    break;
                case MAurora:
                    g.DrawArc(pen, x - s * 2.4f, y - s * .7f, s * 4.8f, s * 1.4f, 200, 140);
                    break;
                case MIce:
                    g.DrawPolygon(thin, new[] { new PointF(x, y - s), new PointF(x + s * .55f, y - s * .2f), new PointF(x + s * .3f, y + s), new PointF(x - s * .3f, y + s), new PointF(x - s * .55f, y - s * .2f) });
                    break;
                case MCandle:
                    g.DrawLine(thin, x, y - s, x, y + s * .5f);
                    g.DrawEllipse(thin, x - s * .2f, y - s * 1.3f, s * .4f, s * .6f);
                    break;
                case MFlag:
                    g.DrawLine(thin, x - s * .5f, y - s, x - s * .5f, y + s);
                    g.DrawPolygon(thin, new[] { new PointF(x - s * .5f, y - s), new PointF(x + s * .8f, y - s * .7f), new PointF(x - s * .5f, y - s * .3f) });
                    break;
                case MController:
                    using (var p = new GraphicsPath())
                    {
                        p.AddArc(x - s * 1.3f, y - s * .6f, s * 1.1f, s * 1.2f, 90, 180);
                        p.AddLine(x - s * .75f, y - s * .6f, x + s * .75f, y - s * .6f);
                        p.AddArc(x + s * .2f, y - s * .6f, s * 1.1f, s * 1.2f, 270, 180);
                        p.CloseFigure(); g.DrawPath(thin, p);
                    }
                    g.DrawLine(thin, x - s * .85f, y, x - s * .45f, y); g.DrawLine(thin, x - s * .65f, y - s * .2f, x - s * .65f, y + s * .2f);
                    g.FillEllipse(fill2, x + s * .5f, y - s * .15f, s * .25f, s * .25f);
                    break;
                case MHeadphones:
                    g.DrawArc(thin, x - s, y - s, s * 2, s * 2, 180, 180);
                    g.DrawRectangle(thin, x - s * 1.1f, y - s * .1f, s * .4f, s * .7f);
                    g.DrawRectangle(thin, x + s * .7f, y - s * .1f, s * .4f, s * .7f);
                    break;
                case MBars:
                    for (int k = 0; k < 5; ++k) { float hh = s * (.4f + ((h1 >> (k * 3)) % 7) / 6f); g.DrawLine(k % 2 == 0 ? pen : thin, x + k * 3 - 6, y + s * .7f, x + k * 3 - 6, y + s * .7f - hh); }
                    break;
                default:
                    g.FillEllipse(fill, x - 1.2f, y - 1.2f, 2.4f, 2.4f);
                    break;
            }
        }
        g.Restore(st);
    }
}
