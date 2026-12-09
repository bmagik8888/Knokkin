namespace Subline;

/// <summary>
/// The piano roll's scales: the scale-highlighting set a DAW piano roll offers (the church modes, harmonic and
/// melodic minor, the pentatonics, blues, bebop, whole tone, diminished and the exotic ones), plus chromatic.
/// Intervals are semitones above the root. The list is our own, written from common music theory.
/// </summary>
public static class Scales
{
    public sealed record Scale(string Name, string Short, int[] Iv);

    public static readonly Scale[] All =
    {
        new("Chromatic", "CHROMATIC", new[] { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }),
        new("Major (Ionian)", "MAJOR", new[] { 0, 2, 4, 5, 7, 9, 11 }),
        new("Minor (Aeolian)", "MINOR", new[] { 0, 2, 3, 5, 7, 8, 10 }),
        new("Harmonic minor", "HARM MIN", new[] { 0, 2, 3, 5, 7, 8, 11 }),
        new("Melodic minor", "MEL MIN", new[] { 0, 2, 3, 5, 7, 9, 11 }),
        new("Major pentatonic", "MAJ PENT", new[] { 0, 2, 4, 7, 9 }),
        new("Minor pentatonic", "MIN PENT", new[] { 0, 3, 5, 7, 10 }),
        new("Blues", "BLUES", new[] { 0, 3, 5, 6, 7, 10 }),
        new("Major blues", "MAJ BLUES", new[] { 0, 2, 3, 4, 7, 9 }),
        new("Dorian", "DORIAN", new[] { 0, 2, 3, 5, 7, 9, 10 }),
        new("Phrygian", "PHRYGIAN", new[] { 0, 1, 3, 5, 7, 8, 10 }),
        new("Lydian", "LYDIAN", new[] { 0, 2, 4, 6, 7, 9, 11 }),
        new("Mixolydian", "MIXOLYD", new[] { 0, 2, 4, 5, 7, 9, 10 }),
        new("Locrian", "LOCRIAN", new[] { 0, 1, 3, 5, 6, 8, 10 }),
        new("Phrygian dominant", "PHRYG DOM", new[] { 0, 1, 4, 5, 7, 8, 10 }),
        new("Whole tone", "WHOLE TONE", new[] { 0, 2, 4, 6, 8, 10 }),
        new("Diminished (whole-half)", "DIM W-H", new[] { 0, 2, 3, 5, 6, 8, 9, 11 }),
        new("Diminished (half-whole)", "DIM H-W", new[] { 0, 1, 3, 4, 6, 7, 9, 10 }),
        new("Major bebop", "MAJ BEBOP", new[] { 0, 2, 4, 5, 7, 8, 9, 11 }),
        new("Dominant bebop", "DOM BEBOP", new[] { 0, 2, 4, 5, 7, 9, 10, 11 }),
        new("Arabic (double harmonic)", "ARABIC", new[] { 0, 1, 4, 5, 7, 8, 11 }),
        new("Hungarian minor", "HUNG MIN", new[] { 0, 2, 3, 6, 7, 8, 11 }),
        new("Neapolitan major", "NEAP MAJ", new[] { 0, 1, 3, 5, 7, 9, 11 }),
        new("Neapolitan minor", "NEAP MIN", new[] { 0, 1, 3, 5, 7, 8, 11 }),
        new("Enigmatic", "ENIGMATIC", new[] { 0, 1, 4, 6, 8, 10, 11 }),
        new("Persian", "PERSIAN", new[] { 0, 1, 4, 5, 6, 8, 11 }),
        new("Japanese (In Sen)", "IN SEN", new[] { 0, 1, 5, 7, 10 }),
        new("Hirajoshi", "HIRAJOSHI", new[] { 0, 2, 3, 7, 8 }),
        new("Egyptian", "EGYPTIAN", new[] { 0, 2, 5, 7, 10 }),
        new("Spanish 8-tone", "SPANISH 8", new[] { 0, 1, 3, 4, 5, 6, 8, 10 }),
    };

    public static int IndexOf(string name) => Array.FindIndex(All, s => s.Name == name);

    public static bool In(int pitch, int root, int[] iv) => iv.Contains(((pitch - root) % 12 + 12) % 12);

    /// <summary>The nearest note of the scale (ties go down, the way a bass line usually resolves).</summary>
    public static int Nearest(int pitch, int root, int[] iv)
    {
        for (int d = 0; d < 12; ++d)
        {
            if (In(pitch - d, root, iv)) return pitch - d;
            if (In(pitch + d, root, iv)) return pitch + d;
        }
        return pitch;
    }

    /// <summary>One scale step up (dir 1) or down (dir -1) from a note.</summary>
    public static int Step(int pitch, int root, int[] iv, int dir)
    {
        for (int d = 1; d <= 12; ++d) if (In(pitch + d * dir, root, iv)) return pitch + d * dir;
        return pitch + dir;
    }

    /// <summary>Whole and half steps between the notes, e.g. "W W H W W W H".</summary>
    public static string Steps(int[] iv)
    {
        var parts = new List<string>();
        for (int i = 0; i < iv.Length; ++i)
        {
            int gap = (i + 1 < iv.Length ? iv[i + 1] : 12) - iv[i];
            parts.Add(gap switch { 1 => "H", 2 => "W", 3 => "W+H", _ => gap.ToString() });
        }
        return string.Join(" ", parts);
    }
}
