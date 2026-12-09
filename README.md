# Evolune — tempo-synced atmosphere / pad VST3

ඕනෑම audio හෝ instrument channel එකකට **insert effect** එකක් විදිහට දාන්න. MIDI instrument එකක නම්, instrument එකට පස්සේ දාන්න.

## Build කරන්න (Windows 64-bit)
1. Visual Studio 2022 Community install කරන්න, **Desktop development with C++** workload එක tick කරන්න.
2. CMake ("Add to PATH") සහ Git install කරන්න.
3. zip එක extract කරලා `build.bat` double-click කරන්න. පළමු වතාවේ JUCE download වෙන නිසා internet ඕනේ.
4. `dist\Evolune.vst3` folder එක `C:\Program Files\Common Files\VST3\` වෙත copy කරන්න (administrator permission ඕනේ).
5. DAW එකේ plugins rescan කරන්න.

## macOS Universal VST3 build
macOS build එක Apple Silicon (arm64) සහ Intel (x86_64) දෙකටම universal binary එකක් ලෙස හදන්න:
1. Mac එකේ Xcode Command Line Tools, CMake සහ Git install කරන්න. JUCE download කරන්න internet අවශ්‍යයි.
2. project folder එකේ Terminal එකක් විවෘත කර `bash ./build-macos.sh` run කරන්න.
3. VST3 bundle එක `dist-macos/Evolune.vst3` තුළ ලැබේ. User-only install සඳහා එය `~/Library/Audio/Plug-Ins/VST3/` වෙත copy කර DAW එකේ plugins rescan කරන්න.

මෙය local testing සඳහා unsigned build එකක්. Public release කිරීමට පෙර Apple Developer ID certificate එකකින් code-sign කර notarize කළ යුතුයි. Mac එකක build කර DAW එකක test කරන තුරු Mac download එකක් ලෙස පළ කරන්න එපා.

VST3 installer එක build කරන්න NSIS install කර `powershell -ExecutionPolicy Bypass -File .\Installer\Build-Installer.ps1` run කරන්න. Version සහිත setup එක `dist` folder එකට හැදේ.

## Activation
Windows එකේ පළමු වතාවට plugin එක විවෘත කළාම activation popup එක පෙන්වයි. `COPY ID` ඔබලා Plugin Copy ID එකෙන් activation code එකක් ඉල්ලන්න. Code එක paste කර `ACTIVATE` කළාම plugin එක unlock වී code එක මේ PC එකේ සුරැකේ.

## Controls
| Control | කරන දේ |
|---|---|
| ATMOSPHERE | ලොකු knob එක. pad, reverb දිග, shimmer, brightness, width එකවර වෙනස් කරයි |
| PAD | මුල් සද්දය දිගට ඇදෙන pad එකක් කරන ප්‍රමාණය |
| SIZE | reverb එකේ ලොකුකම සහ දිග |
| SHIMMER | octave එකක් උඩින් එන දිලිසෙන සද්දය |
| TONE | අඳුරු ↔ දීප්තිමත් |
| MOTION | dry සහ wet sound එක ප්‍රතිවිරුද්ධ පැතිවලට සෙමින් වටා pan කර 8D-style movement එකක් ලබා දෙයි; වැඩි කළ විට orbit එක වේගවත් සහ පුළුල් වේ, 0 කළ විට center වෙයි |
| TEXTURE | දැනට ඇහෙන chord එකේ notes වලින් BPM-sync piano-like arpeggio එකක්; reverb සහ echo මඟින් tail ලැබේ |
| ECHO | BPM එකට sync වුණු ping-pong delay |
| PULSE | SYNC RATE එකට අනුව volume එක හුස්ම ගන්නවා වගේ pump වීම |
| ANGEL | input එකෙන් වෙනම octave-up shimmer voice එකක්, දීප්තිමත් high end, දිගු dreamy reverb සහ පළල් halo effect එකක් එක් කරයි |
| BUBBLES | BPM එකට sync වන, stereo එකේ පැතිරෙන expanding-delay bubble effect එකක් එක් කරයි. වේගය: Off, 1/2x, 1x, 2x, 3x |
| Presets | Heaven, Warm, Ocean, Space, Dark, Lo-Fi — නමට ගැලපෙන low/high EQ වෙනස පමණක් යොදයි; delay/reverb preset වෙනසක් නොකරයි |
| SYNC RATE | pulse එකේ වේගය (grain දිගටත් බලපායි) |
| GLITCH | Sync Rate අසල lightning button එකෙන් BPM-sync MIDI-note patterns පහක් තෝරන්න: Pulse, Alt, Stut, Trip, Glitch. එක් note එකක් ඇරඹෙන විට gate එක නැවත trigger වේ. නැවත click කළාම Sync Rate වෙත ආපසු යයි. |
| FREEZE | දැන් ඇහෙන සද්දය අල්ලාගෙන නොනවතින pad එකක් කරයි |
| WIDTH / MIX / OUTPUT | stereo පළල, dry/wet, අවසාන volume |

Knob එකක් double-click කළාම default අගයට යයි. Plugin window එක fixed size එකකින් විවෘත වෙන අතර resize කරන්න බැහැ.
Header එකේ `!` බොත්තමෙන් Evolune ගැන තොරතුරු බලන්න පුළුවන්.

**Tips:** send/return track එකක පාවිච්චි කරනවා නම් MIX 100% තියන්න. Freeze කරන්න කලින් තත්පර 2-3ක් audio play වෙන්න දෙන්න.

## License
JUCE framework එක පාවිච්චි වෙනවා. Plugin එක බෙදාහරිනවා හෝ විකුණනවා නම් JUCE license කොන්දේසි බලන්න.

# vst1
