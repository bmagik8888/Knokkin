# KNOKKIN in Pro Tools (AAX)

Pro Tools only opens **AAX** plug-ins, and the release version of Pro Tools only opens AAX plug-ins that are
**signed through Avid's partner PACE**. KNOKKIN's project builds the AAX version by itself as soon as the two things
only you can get are in place. Both are free for developers.

## 1. The AAX SDK (needed to build)
1. Make a free Avid developer account at https://developer.avid.com and request AAX access (you agree to Avid's
   AAX SDK licence; approval can take a few days).
2. Download the **AAX SDK** (2.8 or later) and unzip it.
3. Either put the unzipped folder at `plugin/ThirdParty/aax-sdk` (so `plugin/ThirdParty/aax-sdk/Interfaces/AAX.h`
   exists), or run `build-aax.cmd "C:\path\to\the\sdk"` on Windows.
   The SDK may not be shared, so it never goes into GitHub (it is in `.gitignore`).

The build then makes `build/KNOKKIN_artefacts/Release/AAX/KNOKKIN.aaxplugin` (Windows) or the same on a Mac, with
Neural Note's engine inside it. Install it with `install-protools.cmd` (Windows) or `install-protools-mac.command`
(Mac).

## 2. Signing (needed for normal Pro Tools)
Unsigned, KNOKKIN opens only in **Pro Tools Developer** (free for AAX developers, from the same Avid portal) -
good for testing. For normal Pro Tools (Intro, Artist, Studio, Ultimate):
1. In the Avid developer portal, ask for **PACE Eden signing tools** (Avid connects you with PACE; free for AAX).
2. Install PACE's tools (they include `wraptool`) and sign in with your iLok account.
3. PACE gives you a **wrap configuration GUID** for KNOKKIN.
4. Set, before building: `PACE_ACCOUNT` (your iLok/PACE account), `PACE_WCGUID` (that GUID) and `PACE_SIGN_ID`
   (Windows: your code-signing certificate file; Mac: your "Developer ID Application: ..." name).
   The build then signs KNOKKIN.aaxplugin itself (you'll see "will be signed with PACE" when it configures).

## On GitHub
Add a repository secret `AAX_SDK_URL` pointing to a private download of the SDK zip (for example a release asset in
your private repo). The workflow then also builds the AAX on Windows and Mac and puts it in the downloads, unsigned
(sign it on your own computer with step 2, because signing needs your iLok login).

## What works in Pro Tools
Everything the VST3 does: the KNOKK BANK, KNOKK and the line in time with Pro Tools, the deck and effects, the piano
roll, Neural Note (capture through the side-chain key input, or drop a file), and drag MIDI / WAV / SOUND onto tracks.
