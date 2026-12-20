# KNOKKIN ORIGINALS (round 63): bass and 808 MIDI patterns written for every genre KNOKKIN knows, from each genre's
# own rhythm, chord movement and bass technique. Everything sits on the grid (96 ticks a bar: 16ths are 6, FL Studio's
# 1/3 beat is 8), four bars, at the genre's own tempo, one file a pattern, in a folder named after the genre.
#   python make_originals.py <output folder> [per genre]
import os, random, struct, sys

BAR, S, T3, Q = 96, 6, 8, 24          # a bar, a 16th, a 1/3 beat (triplet 8th), a beat
KEYS = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]

# chord qualities of each degree (semitones above the key's home note)
MINOR_Q = {0: "m", 1: "M", 2: "d", 3: "M", 5: "m", 6: "M", 7: "m", 8: "M", 10: "M", 11: "M", 4: "M", 9: "M"}
MAJOR_Q = {0: "M", 2: "m", 4: "m", 5: "M", 7: "M", 9: "m", 11: "d", 10: "M", 3: "M", 8: "M", 1: "M", 6: "M"}


def h(*hits):
    """A bar of hits: (tick, length, role)."""
    return list(hits)


# Roles: R root, O octave up, 5 fifth, L fifth below, 3 third, 7 flat seventh, 6 sixth, 2 second, A approach (a
# semitone under the next chord's root), U step up to the next root, X the next chord's root early (anticipation)
G = {}

G["Trap"] = dict(bpm=(130, 150), minor=True, type="808", glide=.22, swoop=.12, sw=[12, 7, -5, 5, 12], rolls=True,
    progs=[[0, 0, 8, 7], [0, 8, 3, 10], [0, 3, 8, 7], [0, 10, 8, 7], [0, 0, 1, 0], [0, 5, 8, 10]],
    rhythms=[h((0, 36, "R"), (42, 6, "R"), (60, 18, "R"), (84, 6, "O")),
             h((0, 18, "R"), (18, 6, "R"), (30, 18, "R"), (60, 12, "5"), (78, 12, "R")),
             h((0, 42, "R"), (42, 12, "O"), (66, 6, "R"), (72, 24, "R")),
             h((0, 24, "R"), (30, 6, "R"), (36, 24, "R"), (66, 12, "3"), (84, 12, "R")),
             h((0, 60, "R"), (66, 6, "O"), (72, 12, "R"), (90, 6, "R"))],
    words=["Cold Mansion", "Night Shift", "Trap House", "Pressure", "Smoke Signal", "Iced Out", "Money Talk", "Southside", "Bando", "Late Night", "Big Body", "Dark Money"])

G["Drill"] = dict(bpm=(138, 145), minor=True, type="808", glide=.45, swoop=.35, sw=[12, 7, 5, -12, 3, 15], trip=True,
    progs=[[0, 8, 3, 10], [0, 7, 8, 7], [0, 5, 8, 7], [0, 3, 1, 0], [0, 8, 7, 5], [0, 1, 8, 7]],
    rhythms=[h((0, 32, "R"), (32, 8, "R"), (40, 24, "O"), (64, 16, "R"), (80, 16, "3")),
             h((0, 24, "R"), (24, 16, "R"), (40, 8, "5"), (56, 24, "R"), (80, 16, "O")),
             h((0, 40, "R"), (40, 16, "3"), (64, 8, "R"), (72, 24, "5")),
             h((0, 16, "R"), (16, 16, "R"), (40, 32, "O"), (72, 8, "R"), (88, 8, "7")),
             h((0, 56, "R"), (56, 16, "5"), (80, 16, "R"))],
    words=["Opps Block", "Roadside", "Late Ride", "Hood Movie", "Zone Two", "Cold Estate", "Back Streets", "Ten Toes", "Night Patrol", "Gang Talk", "Splash", "Smoke Out"])

G["Detroit"] = dict(bpm=(170, 190), minor=True, type="808", glide=0, swoop=0, sw=[],
    progs=[[0, 0, 8, 8], [0, 10, 8, 7], [0, 8, 3, 7], [0, 0, 10, 8], [0, 5, 8, 7]],
    rhythms=[h((0, 34, "R"), (36, 34, "R"), (72, 22, "R")),
             h((0, 34, "R"), (36, 34, "R"), (72, 12, "R"), (84, 12, "R")),
             h((0, 34, "R"), (36, 22, "R"), (60, 10, "R"), (72, 22, "R")),
             h((0, 46, "R"), (48, 22, "R"), (72, 22, "O")),
             h((0, 34, "R"), (36, 34, "5"), (72, 22, "R"))],
    words=["Eastside Run", "Motor City", "Seven Mile", "Flint Talk", "Fast Lane", "Corner Store", "Wrist Work", "Grit", "Big Truck", "Six Point", "No Brakes", "Pull Up"])

G["Baton Rouge"] = dict(bpm=(140, 180), minor=True, type="808", glide=0, swoop=0, sw=[], call=True,
    progs=[[0, 0, 8, 7], [0, 8, 5, 7], [0, 10, 8, 10], [0, 3, 8, 7], [0, 0, 5, 7]],
    rhythms=[h((0, 46, "R"), (48, 22, "R"), (72, 22, "R")),
             h((0, 22, "R"), (24, 22, "R"), (60, 10, "5"), (72, 22, "R")),
             h((0, 70, "R"), (72, 22, "O")),
             h((0, 34, "R"), (36, 10, "R"), (48, 46, "R")),
             h((0, 22, "R"), (24, 46, "R"), (72, 22, "7"))],
    words=["Plank Road", "Red Stick", "Gutter Song", "Swamp Ride", "Southern Call", "Bayou Night", "Corner Talk", "Hustle Hard", "Big Bank", "Street Prayer", "Long Haul", "Front Porch"])

G["Memphis"] = dict(bpm=(125, 160), minor=True, type="808", glide=.08, swoop=0, sw=[], phryg=True,
    progs=[[0, 1, 0, 1], [0, 0, 1, 8], [0, 3, 1, 0], [0, 8, 7, 1], [0, 1, 3, 1]],
    rhythms=[h((0, 12, "R"), (18, 6, "R"), (36, 12, "R"), (48, 18, "R"), (72, 12, "R"), (84, 12, "O")),
             h((0, 18, "R"), (24, 6, "R"), (36, 18, "R"), (60, 6, "R"), (72, 18, "R")),
             h((0, 30, "R"), (36, 12, "R"), (54, 12, "R"), (72, 12, "5"), (90, 6, "R")),
             h((0, 12, "R"), (12, 12, "R"), (36, 12, "O"), (48, 12, "R"), (60, 12, "R"), (84, 12, "R")),
             h((0, 42, "R"), (48, 12, "R"), (66, 6, "R"), (72, 24, "R"))],
    words=["Ghost Cowbell", "Three Six", "Midnight Mask", "Dark Bluff", "Smoke Tape", "Orange Mound", "Tear Da Club", "Cassette Ghost", "Black Ice", "Hollow Hill", "Night Prowl", "Underground"])

G["Phonk"] = dict(bpm=(125, 145), minor=True, type="808", glide=.15, swoop=.08, sw=[12, 7],
    progs=[[0, 1, 0, 1], [0, 3, 5, 4], [0, 8, 1, 0], [0, 0, 3, 1]],
    rhythms=[h((0, 9, "R"), (12, 6, "R"), (24, 9, "R"), (36, 6, "R"), (48, 9, "R"), (60, 6, "O"), (72, 9, "R"), (84, 6, "R")),
             h((0, 18, "R"), (24, 12, "R"), (42, 6, "R"), (48, 18, "R"), (72, 12, "R"), (90, 6, "O")),
             h((0, 12, "R"), (18, 6, "R"), (30, 6, "R"), (48, 12, "R"), (66, 6, "R"), (78, 6, "R"), (84, 12, "5")),
             h((0, 36, "R"), (36, 12, "R"), (48, 24, "R"), (72, 12, "O"), (84, 12, "R"))],
    words=["Drift King", "Cowbell Rush", "Tokyo Drift", "Night Racer", "Smoke Burnout", "Phantom Grip", "Neon Skid", "Underpass", "Ghost Ride", "Brake Light", "Red Line", "Overdrive"])

G["Plugg"] = dict(bpm=(140, 160), minor=True, type="808", glide=.3, swoop=.05, sw=[12],
    progs=[[0, 8, 3, 10], [0, 5, 8, 10], [0, 3, 10, 8], [0, 10, 8, 3]],
    rhythms=[h((0, 36, "R"), (48, 42, "R")),
             h((0, 42, "R"), (48, 24, "R"), (78, 12, "O")),
             h((0, 66, "R"), (72, 24, "R")),
             h((0, 30, "R"), (36, 12, "R"), (60, 30, "5"))],
    words=["Cloud Plugg", "Bell Tower", "Soft Ice", "Pink Sky", "Daydream", "Candy Cane", "Lavender", "Space Walk", "Late Text", "Glass Heart", "Moon Bounce", "Sweet Talk"])

G["Rage"] = dict(bpm=(140, 165), minor=True, type="808", glide=.5, swoop=.35, sw=[12, 7, 24, -12, 5], rolls=True,
    progs=[[0, 8, 10, 3], [0, 0, 8, 7], [0, 3, 10, 8], [0, 1, 0, 10]],
    rhythms=[h((0, 12, "R"), (12, 12, "R"), (30, 6, "O"), (36, 24, "R"), (60, 12, "5"), (72, 24, "R")),
             h((0, 24, "R"), (24, 12, "O"), (42, 6, "R"), (48, 30, "R"), (84, 12, "O")),
             h((0, 6, "R"), (6, 6, "R"), (12, 24, "R"), (48, 12, "O"), (60, 12, "R"), (72, 12, "7"), (84, 12, "R")),
             h((0, 36, "R"), (36, 6, "R"), (42, 6, "O"), (48, 48, "R"))],
    words=["Mosh Pit", "Red Lights", "Vamp Mode", "Static", "Opium Den", "Chaos Theory", "Blackout", "Wild Child", "Riot", "Supersonic", "Glitch", "Turn Up"])

G["Jersey Club"] = dict(bpm=(130, 145), minor=True, type="808", glide=.05, swoop=.1, sw=[12], trip=True,
    progs=[[0, 5, 0, 3], [0, 8, 3, 10], [0, 0, 5, 3], [0, 10, 8, 7]],
    rhythms=[h((0, 8, "R"), (24, 8, "R"), (48, 8, "R"), (60, 6, "R"), (72, 8, "R")),
             h((0, 8, "R"), (24, 8, "R"), (40, 8, "R"), (48, 8, "R"), (64, 8, "O"), (72, 8, "R"), (80, 8, "R")),
             h((0, 6, "R"), (12, 6, "R"), (24, 8, "R"), (48, 6, "R"), (60, 6, "R"), (66, 6, "R"), (72, 8, "O")),
             h((0, 8, "R"), (16, 8, "R"), (24, 8, "R"), (48, 8, "R"), (64, 8, "R"), (72, 8, "R"), (88, 8, "O"))],
    words=["Bed Squeak", "Newark Bounce", "Club Run", "Brick City", "Kick Back", "Party Pack", "Bounce Back", "Shake It", "Jersey Move", "Run It Up", "Late Jam", "Dance Floor"])

G["Hip Hop"] = dict(bpm=(85, 100), minor=True, type="808", glide=.1, swoop=0, sw=[],
    progs=[[0, 5, 3, 4], [0, 0, 8, 7], [0, 10, 8, 7], [0, 3, 5, 7], [0, 8, 10, 7]],
    rhythms=[h((0, 18, "R"), (30, 6, "R"), (48, 18, "R"), (66, 6, "R"), (84, 12, "5")),
             h((0, 24, "R"), (36, 6, "R"), (42, 6, "R"), (48, 24, "R"), (78, 12, "O")),
             h((0, 30, "R"), (36, 12, "R"), (60, 6, "R"), (72, 24, "R")),
             h((0, 12, "R"), (18, 12, "R"), (48, 18, "R"), (72, 12, "R"), (90, 6, "A"))],
    words=["Head Nod", "Block Party", "Cypher", "Corner Sound", "Golden Era", "Rooftop", "Subway Ride", "Mic Check", "Concrete", "Boom Box", "Street Poet", "Night Session"])

G["Boom Bap"] = dict(bpm=(85, 95), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 5, 3, 7], [0, 0, 5, 7], [0, 8, 5, 7], [0, 3, 5, 3]],
    rhythms=[h((0, 12, "R"), (36, 6, "R"), (48, 24, "R"), (78, 6, "5")),
             h((0, 18, "R"), (30, 6, "R"), (48, 12, "R"), (66, 12, "R"), (84, 6, "A")),
             h((0, 24, "R"), (42, 6, "R"), (48, 18, "5"), (72, 18, "R")),
             h((0, 12, "R"), (12, 6, "O"), (48, 12, "R"), (60, 6, "R"), (72, 12, "R"))],
    words=["Dusty Crate", "Vinyl Dig", "Basement", "MPC Soul", "Brooklyn", "Chopped", "Sample Hunt", "Breakbeat", "Old School", "Wax Poetic", "Grimy", "Soul Clap"])

G["West Coast"] = dict(bpm=(88, 100), minor=True, type="808", glide=.35, swoop=.05, sw=[12],
    progs=[[0, 5, 10, 8], [0, 0, 5, 5], [0, 10, 8, 10], [0, 5, 3, 5]],
    rhythms=[h((0, 22, "R"), (24, 10, "O"), (36, 10, "R"), (48, 22, "R"), (72, 10, "5"), (84, 10, "R")),
             h((0, 34, "R"), (36, 12, "R"), (48, 30, "R"), (78, 6, "O"), (84, 12, "7")),
             h((0, 18, "R"), (18, 6, "R"), (30, 6, "R"), (36, 12, "O"), (48, 24, "R"), (78, 18, "U")),
             h((0, 42, "R"), (42, 6, "R"), (48, 18, "5"), (66, 6, "R"), (72, 24, "R"))],
    words=["Lowrider", "Sunset Blvd", "Six Fo", "Palm Trees", "Hydraulics", "G Ride", "Long Beach", "Cruise Night", "Bay Slap", "Chronic", "Westside", "Hundred Spokes"])

G["R&B"] = dict(bpm=(60, 90), minor=True, type="808", glide=.4, swoop=0, sw=[], seventh=True,
    progs=[[0, 5, 1, 4], [0, 8, 3, 10], [0, 3, 5, 7], [0, 10, 8, 5], [0, 5, 8, 7]],
    rhythms=[h((0, 42, "R"), (42, 6, "R"), (48, 36, "5"), (84, 12, "A")),
             h((0, 30, "R"), (36, 12, "7"), (48, 42, "R"), (90, 6, "U")),
             h((0, 66, "R"), (72, 12, "O"), (84, 12, "5")),
             h((0, 18, "R"), (24, 24, "R"), (54, 18, "3"), (72, 24, "R"))],
    words=["Slow Wine", "Velvet Room", "After Hours", "Candle Light", "Rose Petals", "Late Call", "Silk Sheets", "Drive Slow", "Pillow Talk", "Midnight Love", "Honey", "Body Language"])

G["Soul"] = dict(bpm=(70, 100), minor=False, type="Bass", glide=.1, swoop=0, sw=[], seventh=True,
    progs=[[0, 5, 2, 7], [0, 9, 5, 7], [0, 4, 5, 7], [0, 2, 5, 0]],
    rhythms=[h((0, 22, "R"), (24, 10, "5"), (36, 10, "R"), (48, 22, "3"), (72, 22, "A")),
             h((0, 18, "R"), (18, 6, "R"), (24, 22, "5"), (48, 22, "O"), (72, 18, "5"), (90, 6, "A")),
             h((0, 34, "R"), (36, 10, "3"), (48, 22, "5"), (72, 10, "6"), (84, 10, "U")),
             h((0, 22, "R"), (24, 22, "3"), (48, 22, "5"), (72, 22, "A"))],
    words=["Sunday Best", "Warm Vinyl", "Motown Walk", "Sweet Thing", "Heartbeat", "Church Steps", "Front Room", "Golden Hour", "Easy Love", "Fine Wine", "Slow Burn", "Soul Train"])

G["Gospel"] = dict(bpm=(70, 100), minor=False, type="Bass", glide=.1, swoop=0, sw=[], seventh=True, runs=True,
    progs=[[0, 4, 5, 7], [0, 9, 2, 7], [5, 4, 2, 0], [0, 5, 7, 0], [0, 2, 4, 5]],
    rhythms=[h((0, 22, "R"), (24, 22, "R"), (48, 22, "5"), (72, 6, "R"), (78, 6, "2"), (84, 6, "3"), (90, 6, "U")),
             h((0, 34, "R"), (36, 10, "5"), (48, 34, "R"), (84, 6, "A"), (90, 6, "U")),
             h((0, 46, "R"), (48, 10, "3"), (60, 10, "5"), (72, 22, "O")),
             h((0, 22, "R"), (24, 10, "O"), (36, 10, "5"), (48, 22, "R"), (72, 10, "6"), (84, 10, "A"))],
    words=["Praise Break", "Hallelujah", "Shout Music", "Choir Loft", "Sunday Morning", "Testimony", "Glory Road", "Organ Run", "Amazing Grace", "Pew Shaker", "Revival", "Upper Room"])

G["Jazz"] = dict(bpm=(80, 140), minor=False, type="Bass", glide=0, swoop=0, sw=[], walk=True,
    progs=[[2, 7, 0, 0], [0, 9, 2, 7], [4, 9, 2, 7], [0, 5, 2, 7], [2, 7, 0, 9]],
    rhythms=[h((0, 22, "R"), (24, 22, "3"), (48, 22, "5"), (72, 22, "A")),
             h((0, 22, "R"), (24, 22, "5"), (48, 22, "6"), (72, 22, "A")),
             h((0, 22, "R"), (24, 22, "2"), (48, 22, "3"), (72, 22, "U")),
             h((0, 22, "R"), (24, 14, "O"), (40, 6, "7"), (48, 22, "5"), (72, 22, "A"))],
    words=["Blue Room", "Walking Home", "Smoky Club", "Two Five One", "Late Set", "Brushes", "Uptown Swing", "Bebop Street", "Velvet Lounge", "Quiet Storm", "Back Alley", "Night Cap"])

G["Lo-Fi"] = dict(bpm=(70, 90), minor=True, type="Bass", glide=.12, swoop=0, sw=[], seventh=True,
    progs=[[0, 5, 3, 8], [0, 8, 3, 10], [0, 3, 5, 10], [0, 10, 8, 5]],
    rhythms=[h((0, 18, "R"), (30, 6, "R"), (48, 18, "5"), (72, 12, "R"), (90, 6, "A")),
             h((0, 30, "R"), (36, 12, "7"), (48, 24, "R"), (78, 12, "5")),
             h((0, 42, "R"), (48, 12, "3"), (66, 6, "R"), (72, 18, "5")),
             h((0, 24, "R"), (24, 12, "O"), (48, 30, "R"), (84, 12, "U"))],
    words=["Rainy Window", "Tape Hiss", "Study Break", "Coffee Steam", "Late Bus", "Dusty Keys", "Paper Lantern", "Slow Morning", "Cat Nap", "City Lights", "Old Photo", "Daydream"])

G["Pop"] = dict(bpm=(100, 130), minor=False, type="Bass", glide=.05, swoop=0, sw=[],
    progs=[[0, 7, 9, 5], [0, 5, 9, 7], [9, 5, 0, 7], [0, 9, 5, 7], [5, 7, 9, 0]],
    rhythms=[h((0, 10, "R"), (12, 10, "R"), (24, 10, "R"), (36, 10, "R"), (48, 10, "R"), (60, 10, "R"), (72, 10, "R"), (84, 10, "R")),
             h((0, 22, "R"), (24, 10, "R"), (36, 10, "R"), (48, 22, "R"), (72, 10, "5"), (84, 10, "R")),
             h((0, 18, "R"), (18, 6, "R"), (30, 12, "R"), (48, 18, "R"), (66, 6, "R"), (78, 12, "O")),
             h((0, 34, "R"), (36, 10, "R"), (48, 22, "R"), (72, 22, "R"))],
    words=["Summer Hit", "Radio Edit", "Bright Side", "Neon Heart", "Chorus Line", "Golden Ticket", "Dance Alone", "Starlight", "First Kiss", "Weekend", "Paper Planes", "Feel Good"])

G["House"] = dict(bpm=(118, 128), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 5, 3, 4], [0, 0, 8, 10], [0, 3, 5, 3], [0, 8, 10, 0]],
    rhythms=[h((12, 8, "R"), (36, 8, "R"), (60, 8, "R"), (84, 8, "R")),
             h((12, 8, "R"), (30, 4, "R"), (36, 8, "O"), (60, 8, "R"), (78, 4, "R"), (84, 8, "R")),
             h((12, 10, "R"), (36, 10, "R"), (54, 4, "5"), (60, 10, "R"), (84, 10, "O")),
             h((6, 4, "R"), (12, 8, "R"), (36, 8, "R"), (42, 4, "R"), (60, 8, "R"), (84, 8, "7"))],
    words=["Warehouse", "Deep Groove", "Strobe", "Basement Jack", "Sunrise Set", "Chicago Night", "Garage Door", "Velvet Floor", "Loft Party", "Mirror Ball", "Late Train", "Pressure Drop"])

G["Tech House"] = dict(bpm=(124, 128), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 0, 0, 0], [0, 0, 10, 0], [0, 3, 0, 5], [0, 0, 8, 7]],
    rhythms=[h((6, 4, "R"), (12, 4, "R"), (18, 4, "O"), (30, 4, "R"), (36, 4, "R"), (54, 4, "R"), (60, 4, "R"), (66, 4, "O"), (84, 4, "R"), (90, 4, "R")),
             h((12, 6, "R"), (18, 4, "R"), (36, 6, "R"), (42, 4, "R"), (60, 6, "R"), (66, 4, "R"), (84, 6, "R"), (90, 4, "O")),
             h((6, 4, "R"), (12, 8, "R"), (30, 4, "O"), (36, 8, "R"), (60, 8, "R"), (78, 4, "5"), (84, 8, "R")),
             h((12, 4, "R"), (18, 4, "R"), (30, 4, "R"), (42, 4, "R"), (60, 4, "R"), (66, 4, "R"), (78, 4, "R"), (90, 4, "R"))],
    words=["Rolling Deep", "Groove Box", "Afterparty", "Ibiza Run", "Low Rider", "Tool Shed", "Peak Time", "Sweat Room", "Shuffle", "Ritmo", "Bass Rooms", "Jack Stab"])

G["Techno"] = dict(bpm=(125, 140), minor=True, type="Bass", glide=0, swoop=0, sw=[], onenote=True,
    progs=[[0, 0, 0, 0], [0, 0, 0, 1], [0, 0, 10, 0], [0, 0, 0, 3]],
    rhythms=[h((6, 4, "R"), (12, 4, "R"), (18, 4, "R"), (30, 4, "R"), (36, 4, "R"), (42, 4, "R"), (54, 4, "R"), (60, 4, "R"), (66, 4, "R"), (78, 4, "R"), (84, 4, "R"), (90, 4, "R")),
             h((12, 8, "R"), (18, 4, "O"), (36, 8, "R"), (42, 4, "R"), (60, 8, "R"), (66, 4, "O"), (84, 8, "R"), (90, 4, "R")),
             h((6, 4, "R"), (18, 4, "R"), (30, 4, "R"), (42, 4, "R"), (54, 4, "R"), (66, 4, "R"), (78, 4, "R"), (90, 4, "R")),
             h((12, 10, "R"), (36, 10, "R"), (60, 10, "R"), (78, 4, "R"), (84, 10, "R"))],
    words=["Berlin Night", "Machine Room", "Concrete Hall", "Pulse Unit", "Iron Loop", "Strobe Tunnel", "Hypnotic", "Factory", "Dark Matter", "Circuit", "Steel Floor", "Drone Line"])

G["Trance"] = dict(bpm=(135, 142), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 8, 3, 10], [0, 10, 8, 10], [0, 5, 8, 7], [0, 3, 10, 8]],
    rhythms=[h((6, 5, "R"), (12, 5, "R"), (18, 5, "R"), (30, 5, "R"), (36, 5, "R"), (42, 5, "R"), (54, 5, "R"), (60, 5, "R"), (66, 5, "R"), (78, 5, "R"), (84, 5, "R"), (90, 5, "R")),
             h((12, 10, "R"), (36, 10, "R"), (60, 10, "R"), (84, 10, "R")),
             h((6, 5, "R"), (12, 5, "O"), (18, 5, "R"), (30, 5, "R"), (36, 5, "O"), (42, 5, "R"), (54, 5, "R"), (60, 5, "O"), (66, 5, "R"), (78, 5, "R"), (84, 5, "O"), (90, 5, "R"))],
    words=["Euphoria", "Skyline", "Lift Off", "Stargate", "Daybreak", "Horizon", "Ocean Drive", "Aurora", "Hands Up", "Eternal", "Silver Wings", "Breakdown"])

G["Drum & Bass"] = dict(bpm=(170, 176), minor=True, type="Reese Bass", glide=.35, swoop=0, sw=[],
    progs=[[0, 10, 8, 5], [0, 8, 3, 10], [0, 0, 8, 7], [0, 5, 10, 8]],
    rhythms=[h((0, 30, "R"), (30, 6, "R"), (36, 24, "R"), (60, 36, "5")),
             h((0, 48, "R"), (60, 12, "R"), (72, 24, "O")),
             h((0, 18, "R"), (30, 18, "R"), (48, 12, "R"), (66, 30, "R")),
             h((0, 66, "R"), (66, 6, "R"), (72, 24, "7"))],
    words=["Jungle Run", "Amen Ride", "Liquid Flow", "Neuro Gate", "Rollers", "Night Bus", "Bassline Pressure", "Concrete Jungle", "Dub Plate", "Rinse Out", "Sub Zero", "Tunnel Vision"])

G["Dubstep"] = dict(bpm=(138, 142), minor=True, type="Sub Bass", glide=.3, swoop=.15, sw=[12, 7, -12],
    progs=[[0, 3, 8, 10], [0, 0, 1, 0], [0, 8, 7, 0], [0, 10, 8, 7]],
    rhythms=[h((0, 24, "R"), (36, 12, "R"), (60, 36, "R")),
             h((0, 36, "R"), (42, 6, "O"), (48, 12, "R"), (72, 24, "R")),
             h((0, 12, "R"), (18, 6, "R"), (36, 24, "R"), (66, 6, "R"), (72, 24, "5")),
             h((0, 48, "R"), (66, 30, "R"))],
    words=["Half Time", "Wobble Room", "Sub Pressure", "Dark Riddim", "Bass Face", "Low Frequency", "Croydon", "Rumble", "Deep Dive", "Skank", "Warehouse Sub", "Shockwave"])

G["Future Bass"] = dict(bpm=(130, 160), minor=True, type="808", glide=.2, swoop=.1, sw=[12, 7],
    progs=[[0, 8, 5, 3], [0, 8, 3, 10], [0, 3, 8, 10], [8, 10, 0, 0]],
    rhythms=[h((0, 12, "R"), (30, 6, "R"), (36, 12, "R"), (60, 12, "R"), (72, 24, "O")),
             h((0, 24, "R"), (36, 12, "R"), (48, 24, "R"), (84, 12, "5")),
             h((0, 18, "R"), (24, 6, "R"), (36, 18, "R"), (66, 6, "R"), (72, 18, "R"), (90, 6, "O")),
             h((0, 42, "R"), (48, 12, "R"), (66, 30, "R"))],
    words=["Supersaw Sky", "Chord Wash", "Kawaii", "Pastel Drop", "Glow Up", "Sidechain", "Sky High", "Cotton Candy", "Big Room", "Feel It", "Shine On", "Pulse Wave"])

G["Garage"] = dict(bpm=(130, 136), minor=True, type="Bass", glide=.1, swoop=0, sw=[],
    progs=[[0, 5, 3, 8], [0, 8, 10, 3], [0, 3, 5, 10], [0, 10, 8, 5]],
    rhythms=[h((0, 9, "R"), (15, 3, "R"), (30, 6, "R"), (42, 6, "O"), (54, 12, "R"), (78, 6, "R"), (84, 6, "5")),
             h((0, 12, "R"), (18, 6, "R"), (42, 12, "R"), (60, 6, "O"), (66, 12, "R"), (90, 6, "R")),
             h((0, 6, "R"), (12, 6, "R"), (30, 12, "R"), (48, 6, "R"), (54, 6, "O"), (72, 12, "R"), (90, 6, "A")),
             h((0, 18, "R"), (30, 6, "5"), (42, 12, "R"), (66, 18, "R"), (84, 6, "O"))],
    words=["Two Step", "Speed Garage", "Pirate Radio", "Skippy", "Sunday Rave", "Shuffle Box", "Southside Garage", "Dubplate", "Bounce Line", "Night Bus", "Rewind", "Club Mix"])

G["Grime"] = dict(bpm=(138, 142), minor=True, type="808", glide=0, swoop=.1, sw=[12, -12], square=True,
    progs=[[0, 10, 5, 3], [0, 0, 1, 0], [0, 3, 0, 8], [0, 1, 3, 1]],
    rhythms=[h((0, 6, "R"), (18, 6, "R"), (36, 6, "R"), (48, 6, "R"), (66, 6, "R")),
             h((0, 6, "R"), (12, 6, "O"), (30, 6, "R"), (48, 6, "R"), (60, 6, "R"), (78, 6, "O")),
             h((0, 12, "R"), (24, 6, "R"), (36, 6, "R"), (54, 12, "R"), (84, 6, "R")),
             h((0, 6, "R"), (6, 6, "R"), (24, 6, "R"), (42, 6, "O"), (48, 6, "R"), (72, 6, "R"), (90, 6, "R"))],
    words=["Eskibeat", "Bow E3", "Pirate Set", "Square Wave", "Tower Block", "Clash Riddim", "Ice Rink", "Wiley Stab", "Lord Of", "Grim Reaper", "Pull Up Selector", "Sixteen Bars"])

G["Afrobeats"] = dict(bpm=(95, 115), minor=True, type="808", glide=.12, swoop=0, sw=[],
    progs=[[0, 5, 3, 4], [0, 8, 3, 10], [0, 10, 8, 10], [0, 3, 5, 3]],
    rhythms=[h((0, 12, "R"), (18, 6, "R"), (36, 12, "R"), (48, 12, "R"), (66, 6, "R"), (84, 12, "5")),
             h((0, 18, "R"), (36, 6, "O"), (42, 6, "R"), (60, 12, "R"), (78, 6, "R"), (84, 12, "R")),
             h((6, 6, "R"), (18, 12, "R"), (36, 12, "5"), (54, 6, "R"), (66, 12, "R"), (84, 6, "O")),
             h((0, 30, "R"), (36, 12, "R"), (54, 12, "R"), (72, 12, "5"), (90, 6, "R"))],
    words=["Lagos Night", "Island Wave", "Shaku", "Gbedu", "Palm Wine", "Owambe", "Sunny Side", "Azonto", "Gold Coast", "Wahala", "Love Nwantiti", "Jollof"])

G["Dancehall"] = dict(bpm=(90, 110), minor=True, type="808", glide=.1, swoop=0, sw=[],
    progs=[[0, 5, 3, 4], [0, 0, 8, 7], [0, 10, 8, 10], [0, 3, 10, 8]],
    rhythms=[h((0, 18, "R"), (36, 12, "R"), (48, 18, "R"), (84, 12, "R")),
             h((0, 12, "R"), (18, 6, "R"), (36, 12, "O"), (48, 12, "R"), (66, 6, "R"), (84, 12, "R")),
             h((0, 30, "R"), (36, 12, "R"), (48, 30, "R"), (84, 12, "5")),
             h((0, 18, "R"), (24, 6, "R"), (36, 12, "R"), (60, 18, "R"), (84, 12, "R"))],
    words=["Kingston Run", "Riddim Drive", "Yard Style", "Sound Clash", "Bashment", "Whine Up", "Island Heat", "Gully Side", "Dutty Wine", "Selector", "Sun Splash", "Rude Bwoy"])

G["Reggaeton"] = dict(bpm=(88, 100), minor=True, type="808", glide=.15, swoop=0, sw=[],
    progs=[[0, 5, 3, 4], [0, 8, 3, 10], [0, 3, 10, 8], [0, 10, 8, 7]],
    rhythms=[h((0, 18, "R"), (36, 12, "R"), (48, 18, "R"), (84, 12, "R")),
             h((0, 24, "R"), (36, 12, "R"), (48, 24, "R"), (84, 12, "O")),
             h((0, 12, "R"), (24, 12, "R"), (36, 6, "R"), (48, 18, "R"), (72, 12, "R"), (84, 6, "R")),
             h((0, 36, "R"), (36, 12, "5"), (48, 36, "R"), (84, 12, "R"))],
    words=["Dembow Calle", "Perreo", "Noche Loca", "Barrio Fino", "Fuego", "Gasolina Run", "Bellaqueo", "La Playa", "Calor", "Mami Ritmo", "Luna Llena", "Party Boricua"])

G["Latin"] = dict(bpm=(90, 120), minor=True, type="Bass", glide=.05, swoop=0, sw=[], tumbao=True,
    progs=[[0, 5, 7, 0], [0, 5, 1, 4], [0, 8, 10, 7], [0, 3, 5, 7]],
    rhythms=[h((0, 34, "R"), (36, 36, "5"), (72, 24, "X")),
             h((36, 34, "R"), (72, 24, "5")),
             h((0, 12, "R"), (12, 6, "5"), (36, 12, "R"), (48, 12, "O"), (72, 24, "X")),
             h((0, 22, "R"), (24, 10, "3"), (36, 34, "5"), (72, 24, "X"))],
    words=["Tumbao", "Salsa Brava", "Mambo Night", "Cumbia Roll", "Bachata Low", "Son Cubano", "Plaza", "Fiesta", "Bolero", "Rumba Calle", "Montuno", "Corazon"])

G["Funk"] = dict(bpm=(100, 120), minor=True, type="Bass", glide=.15, swoop=0, sw=[], seventh=True,
    progs=[[0, 0, 5, 5], [0, 3, 5, 4], [0, 0, 10, 0], [0, 5, 0, 7]],
    rhythms=[h((0, 6, "R"), (9, 3, "R"), (12, 6, "O"), (24, 6, "7"), (30, 6, "R"), (36, 6, "5"), (48, 6, "R"), (57, 3, "R"), (66, 6, "O"), (78, 6, "R"), (84, 6, "7")),
             h((0, 9, "R"), (12, 3, "O"), (18, 6, "R"), (36, 6, "R"), (42, 6, "5"), (48, 9, "R"), (60, 3, "R"), (66, 6, "O"), (84, 12, "A")),
             h((0, 6, "R"), (6, 6, "R"), (18, 6, "O"), (30, 6, "R"), (36, 6, "7"), (54, 6, "R"), (60, 6, "5"), (72, 6, "R"), (90, 6, "O")),
             h((0, 12, "R"), (18, 6, "O"), (24, 6, "R"), (42, 6, "R"), (48, 6, "3"), (54, 6, "5"), (72, 12, "R"), (90, 6, "A"))],
    words=["On The One", "Slap Happy", "Pocket Full", "Groove Thang", "Get Down", "Strut", "Bootsy Walk", "Sweat Band", "Disco Funk", "Mothership", "Clav Strut", "Hot Pants"])

G["Disco"] = dict(bpm=(110, 125), minor=False, type="Bass", glide=0, swoop=0, sw=[], octave=True,
    progs=[[0, 9, 5, 7], [9, 2, 7, 0], [0, 5, 0, 7], [2, 7, 0, 9]],
    rhythms=[h((0, 10, "R"), (12, 10, "O"), (24, 10, "R"), (36, 10, "O"), (48, 10, "R"), (60, 10, "O"), (72, 10, "R"), (84, 10, "O")),
             h((0, 10, "R"), (12, 10, "O"), (24, 10, "R"), (36, 10, "O"), (48, 10, "5"), (60, 10, "O"), (72, 10, "R"), (84, 4, "O"), (90, 4, "A")),
             h((0, 4, "R"), (6, 4, "R"), (12, 10, "O"), (24, 4, "R"), (30, 4, "R"), (36, 10, "O"), (48, 4, "R"), (54, 4, "R"), (60, 10, "O"), (72, 10, "R"), (84, 10, "O"))],
    words=["Studio 54", "Mirror Ball", "Boogie Wonder", "Roller Rink", "Glitter", "Saturday Night", "Funky Town", "Get Up", "Platform Shoes", "Le Freak", "Bell Bottom", "Night Fever"])

G["Ambient"] = dict(bpm=(60, 90), minor=True, type="Sub Bass", glide=.5, swoop=0, sw=[],
    progs=[[0, 8, 3, 10], [0, 5, 0, 8], [0, 0, 10, 10], [0, 3, 5, 3]],
    rhythms=[h((0, 96, "R")), h((0, 48, "R"), (48, 48, "5")), h((0, 72, "R"), (72, 24, "O")), h((0, 60, "R"), (60, 36, "R"))],
    words=["Still Water", "Drift", "Cloud Bank", "Low Tide", "Northern Glow", "Dust Motes", "Slow Breath", "Deep Field", "Horizon Line", "Fog", "Quiet Hours", "Weightless"])

G["Rock & Metal"] = dict(bpm=(100, 160), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 10, 8, 10], [0, 0, 3, 5], [0, 5, 3, 0], [0, 8, 10, 0]],
    rhythms=[h((0, 10, "R"), (12, 10, "R"), (24, 10, "R"), (36, 10, "R"), (48, 10, "R"), (60, 10, "R"), (72, 10, "R"), (84, 10, "R")),
             h((0, 4, "R"), (6, 4, "R"), (12, 10, "R"), (24, 4, "R"), (30, 4, "R"), (36, 10, "R"), (48, 4, "R"), (54, 4, "R"), (60, 10, "R"), (72, 4, "R"), (78, 4, "R"), (84, 10, "5")),
             h((0, 22, "R"), (24, 10, "R"), (36, 10, "R"), (48, 22, "5"), (72, 10, "R"), (84, 10, "O"))],
    words=["Power Chord", "Stage Dive", "Thunder Road", "Riff Raff", "Black Leather", "Gallop", "Amp Stack", "Mosh", "Highway Burn", "Headbang", "Iron Fist", "Encore"])

G["Country"] = dict(bpm=(85, 120), minor=False, type="Bass", glide=0, swoop=0, sw=[], country=True,
    progs=[[0, 0, 5, 7], [0, 5, 0, 7], [0, 7, 5, 0], [0, 9, 5, 7]],
    rhythms=[h((0, 22, "R"), (24, 10, "5"), (48, 22, "L"), (72, 10, "5")),
             h((0, 22, "R"), (24, 22, "5"), (48, 22, "R"), (72, 10, "2"), (84, 10, "U")),
             h((0, 22, "R"), (24, 22, "L"), (48, 22, "R"), (72, 22, "5"))],
    words=["Dirt Road", "Back Porch", "Honky Tonk", "Two Step", "Whiskey River", "Barn Dance", "Tailgate", "Cotton Field", "Pickup Truck", "Sunday Drive", "Red Clay", "Hometown"])

G["Synthwave"] = dict(bpm=(80, 118), minor=True, type="Bass", glide=0, swoop=0, sw=[],
    progs=[[0, 8, 3, 10], [0, 10, 8, 10], [0, 5, 8, 7], [8, 10, 0, 0]],
    rhythms=[h((0, 10, "R"), (12, 10, "R"), (24, 10, "R"), (36, 10, "R"), (48, 10, "R"), (60, 10, "R"), (72, 10, "R"), (84, 10, "R")),
             h((0, 4, "R"), (6, 4, "O"), (12, 4, "R"), (18, 4, "O"), (24, 4, "R"), (30, 4, "O"), (36, 4, "R"), (42, 4, "O"), (48, 4, "R"), (54, 4, "O"), (60, 4, "R"), (66, 4, "O"), (72, 4, "R"), (78, 4, "O"), (84, 4, "R"), (90, 4, "O")),
             h((0, 10, "R"), (12, 10, "R"), (24, 10, "O"), (36, 10, "R"), (48, 10, "R"), (60, 10, "R"), (72, 10, "O"), (84, 10, "R"))],
    words=["Neon Drive", "Outrun", "VHS Dream", "Chrome Sunset", "Night Arcade", "Laser Grid", "Miami 86", "Retro Heart", "Turbo", "Palm Glow", "Midnight Run", "Synth City"])

G["Fusion"] = dict(bpm=(80, 170), minor=True, type="808", glide=.25, swoop=.1, sw=[12, 7], mix=True,
    progs=[[0, 6, 1, 7], [0, 8, 3, 10], [0, 5, 1, 4], [0, 3, 8, 7]], rhythms=[], words=["Wild Card", "Crossfade", "Hybrid", "Mashup", "Genre Bend", "No Rules", "Collage", "Patchwork", "Shapeshift", "Melting Pot", "Remix Brain", "Odd One"])

# ---------------------------------------------------------------------------------------------------------------
# Round 64, the person's request: six genres studied again and made over (944 each).
#
# PLUGG / PLUGGNB (plugg&b: plugg's sparse, bouncy 808 under R&B chords - bright major 7ths and 9ths, lydian and
# dorian colour; written at 140-160, felt half-time). The 808 holds long under each chord, glides smoothly between
# chord tones (3rds, 5ths, 7ths), pops up an octave on a 16th before beat 3 or at the end of the bar, and leaves
# space for the bells. Major and minor keys both.
G["Plugg"] = dict(bpm=(140, 160), minor="mix", type="808", glide=.5, swoop=.12, sw=[12, 7, 5], seventh=True,
    progs=[[0, 9, 2, 7], [5, 4, 2, 0], [0, 4, 9, 5], [0, 5, 9, 7], [0, 8, 3, 10], [0, 10, 8, 3], [0, 3, 10, 5], [5, 7, 9, 0]],
    rhythms=[h((0, 36, "R"), (42, 6, "O"), (48, 30, "5"), (84, 12, "R")),
             h((0, 18, "R"), (18, 42, "R"), (60, 24, "3"), (84, 12, "O")),
             h((0, 60, "R"), (60, 24, "7"), (84, 12, "U")),
             h((0, 24, "R"), (36, 12, "O"), (48, 48, "5")),
             h((0, 42, "R"), (42, 6, "R"), (48, 18, "3"), (66, 30, "5")),
             h((0, 66, "R"), (66, 6, "O"), (72, 24, "R")),
             h((0, 30, "R"), (30, 6, "O"), (36, 36, "R"), (72, 12, "7"), (84, 12, "5"))],
    words=["Pink Clouds", "Lavender Haze", "Rose Quartz", "Candy Rain", "Late Night Text", "Soft Glow", "Angel Wings", "Velvet Sky", "Heartbeat", "Daydream", "Cotton Candy", "Moonlit"])

# MEMPHIS (the 90s Memphis underground: dark horror-core, 808 kicks as the bass with long booming tails, cowbells,
# triplet flows; first written at 65-80 BPM, here at double time). The 808 follows a busy syncopated kick, stays
# on the root, steps to the flat second (phrygian) and the minor third, drops an octave for weight; hardly slides.
G["Memphis"] = dict(bpm=(130, 160), minor=True, type="808", glide=.06, swoop=0, sw=[], phryg=True,
    progs=[[0, 1, 0, 1], [0, 0, 1, 0], [0, 3, 1, 0], [0, 1, 3, 1], [0, 0, 8, 7], [0, 8, 1, 0], [0, 0, 0, 1]],
    rhythms=[h((0, 18, "R"), (18, 18, "R"), (36, 24, "R"), (60, 36, "R")),
             h((0, 36, "R"), (36, 12, "R"), (48, 18, "R"), (66, 30, "2")),
             h((0, 24, "R"), (24, 24, "R"), (60, 12, "R"), (72, 24, "R")),
             h((0, 48, "R"), (48, 12, "R"), (66, 18, "R"), (84, 12, "L")),
             h((0, 12, "R"), (18, 18, "R"), (36, 12, "R"), (48, 24, "3"), (78, 18, "R")),
             h((0, 30, "R"), (30, 6, "R"), (36, 36, "R"), (72, 12, "R"), (84, 12, "2"))],
    words=["Ghost Cowbell", "Three Six", "Midnight Mask", "Dark Bluff", "Smoke Tape", "Orange Mound", "Underground Tape", "Cassette Ghost", "Black Ice", "Hollow Hill", "Night Prowl", "Southside Fog"])

# R&B (90s and 2000s R&B and today's trap-soul, 60-90 BPM): a warm bass under extended chords (ii-V-I, IVmaj7 -
# iii7 - vi7, minor 9ths): long tied notes, the next chord's root pushed in early on the "and" of 4, ghost 16ths,
# chromatic approach notes and walk-ups, smooth glides in trap-soul. 808 or electric bass, major and minor.
G["R&B"] = dict(bpm=(60, 90), minor="mix", types=["808", "Bass"], type="808", glide=.35, swoop=.04, sw=[12], seventh=True, walk=False,
    progs=[[2, 7, 0, 9], [5, 4, 9, 2], [0, 9, 2, 7], [0, 4, 5, 7], [0, 8, 3, 10], [0, 5, 10, 3], [0, 3, 5, 7], [5, 7, 3, 0]],
    rhythms=[h((0, 42, "R"), (42, 6, "A"), (48, 42, "R"), (90, 6, "U")),
             h((0, 66, "R"), (66, 6, "5"), (72, 18, "R"), (90, 6, "X")),
             h((0, 30, "R"), (36, 6, "3"), (42, 6, "5"), (48, 36, "R"), (84, 12, "7")),
             h((0, 48, "R"), (48, 12, "O"), (60, 36, "R")),
             h((0, 18, "R"), (18, 6, "R"), (24, 24, "5"), (54, 6, "R"), (60, 30, "3"), (90, 6, "A")),
             h((0, 36, "R"), (36, 12, "5"), (48, 24, "O"), (72, 18, "7"), (90, 6, "A"))],
    words=["Slow Wine", "Velvet Room", "After Hours", "Candle Light", "Rose Petals", "Late Call", "Silk Sheets", "Drive Slow", "Pillow Talk", "Midnight Love", "Honey", "Body Language"])

# JERSEY CLUB (Newark: the "bed squeak" five-kick pattern - boom, boom, boom-boom-boom - at 130-145 BPM, the last
# three often in triplets (FL's 1/3 beat), chopped vocals; today's drill-club too). The 808 hits short with the
# kicks, jumps the octave on the fast ones, and answers itself across two bars.
G["Jersey Club"] = dict(bpm=(130, 145), minor=True, type="808", glide=.06, swoop=.1, sw=[12], trip=True,
    progs=[[0, 5, 0, 3], [0, 8, 3, 10], [0, 0, 5, 3], [0, 10, 8, 7], [0, 3, 0, 10]],
    rhythms=[h((0, 8, "R"), (24, 8, "R"), (48, 8, "R"), (64, 8, "R"), (80, 8, "O")),
             h((0, 6, "R"), (24, 6, "R"), (48, 6, "R"), (66, 6, "R"), (78, 6, "O")),
             h((0, 8, "R"), (24, 8, "R"), (48, 8, "R"), (60, 6, "R"), (72, 8, "R")),
             h((0, 8, "R"), (16, 8, "R"), (24, 8, "R"), (48, 8, "R"), (56, 8, "O"), (64, 8, "R"), (72, 8, "R")),
             h((0, 8, "R"), (24, 8, "R"), (40, 8, "O"), (48, 8, "R"), (64, 8, "R"), (88, 8, "R")),
             h((0, 8, "R"), (8, 8, "R"), (16, 8, "O"), (48, 8, "R"), (64, 8, "R"), (80, 8, "R"))],
    words=["Bed Squeak", "Newark Bounce", "Club Run", "Brick City", "Kick Back", "Party Pack", "Bounce Back", "Shake It", "Jersey Move", "Run It Up", "Late Jam", "Dance Floor"])

# BOOM BAP (90s New York: Premier, Pete Rock, Large Professor; sampled and filtered jazz and soul basslines,
# 85-95 BPM). The bass locks with a dusty kick (on 1, the "a" of 2, the "and" of 3), short and round, on roots,
# fifths and flat sevenths, a chromatic walk into the next chord, whole beats left empty; jazzy minor 7ths.
G["Boom Bap"] = dict(bpm=(85, 95), minor=True, type="Bass", glide=0, swoop=0, sw=[], seventh=True,
    progs=[[0, 5, 3, 7], [0, 0, 5, 7], [0, 8, 5, 7], [0, 3, 5, 3], [0, 10, 8, 7], [0, 5, 0, 10]],
    rhythms=[h((0, 12, "R"), (42, 6, "R"), (60, 12, "5"), (84, 6, "A")),
             h((0, 18, "R"), (30, 6, "R"), (48, 12, "R"), (66, 12, "7"), (84, 6, "A")),
             h((0, 12, "R"), (24, 12, "5"), (48, 12, "O"), (72, 12, "7")),
             h((0, 24, "R"), (48, 6, "R"), (54, 12, "R"), (78, 6, "3")),
             h((0, 36, "R"), (60, 24, "5")),
             h((0, 12, "R"), (18, 6, "R"), (48, 12, "R"), (66, 6, "5"), (78, 12, "A"))],
    words=["Dusty Crate", "Vinyl Dig", "Basement", "MPC Soul", "Brooklyn", "Chopped", "Sample Hunt", "Breakbeat", "Old School", "Wax Poetic", "Grimy", "Soul Clap"])

# BATON ROUGE and NEW ORLEANS BOUNCE (Louisiana): two families. Baton Rouge street rap (140-180, half-time feel):
# long legato 808s in a two-bar call and answer, on the one. Bounce: the Triggerman ("Drag Rap") and Brown beats -
# a syncopated 3-3-2 kick with call-and-response, about 95-105 BPM - written here at double time (190-210) so the
# 808 follows that kick on the 8ths. Neither slides, glides or sits on the 1/3 beat (the person's own MIDI).
G["Baton Rouge"] = dict(bpm=(140, 180), minor=True, type="808", glide=0, swoop=0, sw=[], call=True,
    progs=[[0, 0, 8, 7], [0, 8, 5, 7], [0, 10, 8, 10], [0, 3, 8, 7], [0, 0, 5, 7], [0, 5, 3, 7]],
    rhythms=[h((0, 46, "R"), (48, 22, "R"), (72, 22, "R")),
             h((0, 22, "R"), (24, 22, "R"), (60, 10, "5"), (72, 22, "R")),
             h((0, 70, "R"), (72, 22, "O")),
             h((0, 34, "R"), (36, 10, "R"), (48, 46, "R")),
             h((0, 22, "R"), (24, 46, "R"), (72, 22, "7"))],
    families=[dict(share=.5, bpm=(190, 210), rhythms=[
             h((0, 34, "R"), (36, 34, "R"), (72, 22, "R")),
             h((0, 34, "R"), (36, 22, "R"), (60, 10, "R"), (72, 22, "O")),
             h((0, 22, "R"), (36, 10, "R"), (48, 22, "R"), (72, 10, "R"), (84, 10, "R")),
             h((0, 34, "R"), (36, 10, "5"), (48, 34, "R"), (84, 10, "R")),
             h((0, 22, "R"), (24, 10, "R"), (36, 34, "R"), (72, 22, "R"))])],
    words=["Plank Road", "Red Stick", "Triggerman", "Drag Rap", "Brown Beat", "Bayou Night", "Second Line", "Magnolia", "Calliope", "Third Ward", "Ninth Ward", "Front Porch"])

COUNT = {g: 944 for g in ("Plugg", "Memphis", "R&B", "Jersey Club", "Boom Bap", "Baton Rouge")}
GENRE_NAME = {"Fusion": "??? Fusion"}


def chord_root(key_pc, deg):
    return key_pc + deg


def fold(n, lo=36, hi=48):
    while n < lo: n += 12
    while n >= hi: n -= 12
    return n


def third(deg, minor):
    q = (MINOR_Q if minor else MAJOR_Q).get(deg % 12, "M")
    return 3 if q in ("m", "d") else 4


def pitch_for(role, root, nxt, deg, minor, phryg):
    if role == "R": return root
    if role == "O": return root + 12
    if role == "5": return root + 7
    if role == "L": return root - 5
    if role == "3": return root + third(deg, minor)
    if role == "7": return root + 10
    if role == "6": return root + 9
    if role == "2": return root + (1 if phryg else 2)
    if role == "A": return nxt - 1
    if role == "U": return nxt - 2 if nxt - 2 > root else nxt - 1
    if role == "X": return nxt
    return root


NO_SLIDE = {"Detroit", "Baton Rouge"}                       # never glide, never a slide note, never the 1/3 beat
OFFBEAT = {"House", "Tech House", "Techno", "Trance"}       # the bass stays off the kick's beats
WALKS = {"Jazz", "Soul", "Gospel", "Country", "Funk", "Lo-Fi", "R&B"}
TYPE_OF = {"808": "808", "Bass": "BASS", "Reese Bass": "REESE", "Sub Bass": "SUB"}


def bar_plan(rng, n_rhythms):
    """Which rhythm each of the four bars plays: phrase shapes producers use (AAAB, ABAB, ABAC, AABB...)."""
    a, b, c = rng.randrange(n_rhythms), rng.randrange(n_rhythms), rng.randrange(n_rhythms)
    return rng.choice([[a, a, a, b], [a, b, a, b], [a, b, a, c], [a, a, b, b], [a, a, a, a], [a, b, b, a], [a, a, b, c]])


def make_prog(g, rng):
    """The genre's own progressions, or a new one from the degrees its progressions use (always home first)."""
    if rng.random() < .45: return list(rng.choice(g["progs"]))
    pool = sorted({d for p in g["progs"] for d in p})
    p = [0] + [rng.choice(pool) for _ in range(3)]
    if rng.random() < .35: p[2] = 0                         # back home in bar 3: a two-bar call and answer
    return p


def mutate_bar(hits, genre, g, rng):
    """One bar's hits, varied the way that genre varies: a hit dropped, a pickup added on the genre's grid, a note
    moved by one grid step, or a different chord tone. The one stays where it is."""
    hits = [list(h) for h in hits]
    trip = g.get("trip")
    step = 8 if trip and rng.random() < .7 else 6
    for _ in range(rng.choice([0, 1, 1, 2, 3])):
        k = rng.random()
        taken = {h[0] for h in hits}
        if k < .28 and len(hits) > 2:                       # drop one (never the first hit of the bar)
            i = rng.randrange(1, len(hits)); hits.pop(i)
        elif k < .6:                                        # add a pickup or an answer
            slots = [t for t in range(step, BAR, step) if t not in taken]
            if genre in OFFBEAT: slots = [t for t in slots if t % Q != 0]
            if genre == "Jazz": slots = [t for t in slots if t % 12 == 0]
            if not slots: continue
            t = rng.choice(slots)
            hits.append([t, rng.choice([step, step * 2, 12]), rng.choice(["R", "R", "O", "5"] + (["3", "7", "A"] if genre in WALKS else []))])
        elif k < .8:                                        # move one by a grid step
            if len(hits) < 2: continue
            i = rng.randrange(1, len(hits)); nt = hits[i][0] + rng.choice([-step, step])
            if 0 < nt < BAR and nt not in taken and not (genre in OFFBEAT and nt % Q == 0): hits[i][0] = nt
        else:                                               # another chord tone
            if len(hits) < 2: continue
            i = rng.randrange(1, len(hits))
            hits[i][2] = rng.choice(["R", "O", "5"] + (["3", "7", "6", "A", "U"] if genre in WALKS else ["O", "R"]))
    hits.sort(key=lambda h: h[0])
    return hits


def make(genre, idx, rng):
    g = G[genre]
    if g.get("mix"):
        others = [k for k in G if k != "Fusion" and G[k]["rhythms"]]
        rhythms = [r for k in rng.sample(others, 2) for r in G[k]["rhythms"]]
    else:
        rhythms = g["rhythms"]
    bpm_range = g["bpm"]
    for fam in g.get("families", []):
        if rng.random() < fam["share"]: rhythms, bpm_range = fam["rhythms"], fam["bpm"]
    key_pc = rng.randrange(12)
    minor = g["minor"] if g["minor"] != "mix" else rng.random() < .55
    bpm = rng.randint(*bpm_range)
    prog = make_prog(g, rng)
    plan = bar_plan(rng, len(rhythms))
    if g.get("call"): plan = [plan[0], plan[1], plan[0], rng.randrange(len(rhythms))]   # Baton Rouge: call, answer, call, answer
    vary = rng.random() < .8
    bars_cache = {}
    notes = []   # [start, end, pitch, vel]
    for bar in range(4):
        deg = prog[bar]
        root = fold(key_pc + deg)
        nxt = fold(key_pc + prog[(bar + 1) % 4])
        r = plan[bar]
        # a repeated rhythm repeats exactly (as a phrase does), the last bar may vary on its own
        if r in bars_cache and bar != 3: rh = bars_cache[r]
        else:
            rh = mutate_bar(rhythms[r], genre, g, rng) if vary else [list(h) for h in rhythms[r]]
            bars_cache.setdefault(r, rh)
        for (t, ln, role) in rh:
            if g.get("onenote") and role not in ("R", "O"): role = "R"
            p = pitch_for(role, root, nxt, deg, minor, g.get("phryg"))
            if g.get("walk") and role == "A": p = nxt + (1 if rng.random() < .4 else -1)
            s = bar * BAR + t
            vel = 118 if t == 0 else 104 if t % Q == 0 else 90 + rng.randint(0, 10)
            notes.append([s, s + ln, p, vel])
        # trap and rage: an 808 roll on the last beat of bars 2 and 4 now and then
        if g.get("rolls") and bar in (1, 3) and rng.random() < .45:
            notes = [n for n in notes if not (bar * BAR + 72 <= n[0] < bar * BAR + 96)]
            stepr = rng.choice([3, 4, 6])
            for t in range(72, 96, stepr):
                notes.append([bar * BAR + t, bar * BAR + t + stepr, root + (12 if t >= 84 and rng.random() < .5 else 0), 96])
        # the walking genres: a walk up into the next chord on the last beat of bar 4, now and then
        if genre in WALKS and bar == 3 and rng.random() < .35:
            notes = [n for n in notes if not (bar * BAR + 72 <= n[0] < bar * BAR + 96)]
            first = fold(key_pc + prog[0])
            for k, t in enumerate((72, 78, 84, 90)):
                notes.append([bar * BAR + t, bar * BAR + t + 6, first - 4 + k + (1 if k == 3 else 0), 96])
    notes.sort(key=lambda n: n[0])
    dedup = []
    for n in notes:
        if dedup and dedup[-1][0] == n[0]: continue
        dedup.append(n)
    notes = dedup
    # monophonic: each note ends by the next one's start
    for i in range(len(notes) - 1):
        notes[i][1] = min(notes[i][1], notes[i + 1][0])
        if notes[i][1] <= notes[i][0]: notes[i][1] = notes[i][0] + 1
    notes[-1][1] = min(notes[-1][1], 4 * BAR)
    # Detroit and Baton Rouge: long, legato 808s (each rings until the next hit, a hair before it)
    if genre in NO_SLIDE:
        for i in range(len(notes) - 1):
            if rng.random() < .6: notes[i][1] = notes[i + 1][0]
    glide = 0 if genre in NO_SLIDE else g["glide"]
    if glide > 0:
        for i in range(len(notes) - 1):
            a, b = notes[i], notes[i + 1]
            if a[2] != b[2] and a[1] == b[0] and b[0] - a[0] >= 12 and b[1] - b[0] >= 9 and rng.random() < glide:
                a[1] = b[0] + 3
    out_slides = []
    if g["swoop"] > 0 and g["sw"] and genre not in NO_SLIDE:
        for n in notes:
            if n[1] - n[0] >= 18 and rng.random() < g["swoop"]:
                out_slides.append([n[0], n[0] + 2, n[2] + rng.choice(g["sw"]), n[3]])
    return key_pc, minor, bpm, notes, out_slides


def cache_notes(key_pc, notes, slides):
    """The pattern as KNOKKIN's kit reader turns it into a cache line (KitLibrary.h readFile): ticks, lengths to the
    next note, intervals above the home note at or below the lowest note, slides in and slide notes."""
    sw = {s[0]: s[2] for s in slides}
    mono = sorted(notes, key=lambda n: n[0])
    lowest = min(n[2] for n in mono)
    base = lowest - ((lowest - key_pc) % 12 + 12) % 12
    out = []
    for i, n in enumerate(mono):
        end = n[1]
        if i + 1 < len(mono): end = min(end, mono[i + 1][0])
        ln = max(1, min(255, end - n[0]))
        slide = i > 0 and mono[i - 1][1] > n[0] + .75 and mono[i - 1][2] != n[2]
        swoop = max(-24, min(36, sw[n[0]] - n[2])) if n[0] in sw else 0
        out.append("%d,%d,%d,%d,%d;" % (n[0], ln, n[2] - base, 1 if slide else 0, swoop))
    return "".join(out)


def midi_bytes(notes, bpm, name):
    Qn = 4   # 96 ticks a bar = 24 a beat; MIDI 96 PPQ = 4 MIDI ticks a grid tick
    ev = []
    for s, e, p, v in notes:
        p = max(0, min(127, p))
        ev.append((s * Qn, 1, 0x90, p, v))
        ev.append((e * Qn, 0, 0x80, p, 0))
    ev.sort(key=lambda x: (x[0], x[1]))
    tr = bytearray()
    def vlq(v):
        b = [v & 0x7F]; v >>= 7
        while v: b.append((v & 0x7F) | 0x80); v >>= 7
        tr.extend(reversed(b))
    nm = name.encode("ascii", "replace")[:120]
    vlq(0); tr += bytes([0xFF, 0x03, len(nm)]) + nm
    us = int(round(60000000 / bpm))
    vlq(0); tr += bytes([0xFF, 0x51, 3, (us >> 16) & 255, (us >> 8) & 255, us & 255])
    vlq(0); tr += bytes([0xFF, 0x58, 4, 4, 2, 24, 8])
    last = 0
    for t, _, st, p, v in ev:
        vlq(t - last); tr += bytes([st, p, v]); last = t
    vlq(0); tr += bytes([0xFF, 0x2F, 0])
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(tr)) + bytes(tr)


def main():
    out = sys.argv[1]
    per = int(sys.argv[2]) if len(sys.argv) > 2 else 888
    cache_path = sys.argv[3] if len(sys.argv) > 3 else None
    total, lines = 0, []
    for genre, g in G.items():
        rng = random.Random("knokkin-originals-v2-" + genre)
        folder = os.path.join(out, genre)
        os.makedirs(folder, exist_ok=True)
        label = GENRE_NAME.get(genre, genre)
        flabel = label.replace("?", "").strip()
        seen, made, tries = set(), 0, 0
        want = COUNT.get(genre, per)
        while made < want and tries < want * 200:
            tries += 1
            key_pc, minor, bpm, notes, slides = make(genre, made, rng)
            sig = cache_notes(0, [[n[0], n[1], n[2] - key_pc, n[3]] for n in notes], [[s[0], s[1], s[2] - key_pc, s[3]] for s in slides])
            if sig in seen: continue
            seen.add(sig)
            word = g["words"][made % len(g["words"])]
            typ = rng.choice(g["types"]) if "types" in g else g["type"]
            name = "KNOKKIN %s %04d - %s - %s%s %d BPM %s" % (flabel, made + 1, word, KEYS[key_pc], "min" if minor else "maj", bpm, typ)
            with open(os.path.join(folder, name + ".mid"), "wb") as f:
                f.write(midi_bytes(notes + slides, bpm, name))
            lines.append("%s|%s|%s|%d|4|%d|%d|%s" % (name, label, TYPE_OF[typ], bpm, key_pc, 1 if minor else 0, cache_notes(key_pc, notes, slides)))
            made += 1
        total += made
        print(genre, made, "unique of", tries, "tries")
    if cache_path:
        with open(cache_path, "w", encoding="utf-8", newline="\n") as f: f.write("\n".join(lines) + "\n")
    print("wrote", total, "patterns in", len(G), "genres")


if __name__ == "__main__":
    main()
