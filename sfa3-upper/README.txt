SFA3 Upper recomp

build.bat   - builds sfa3u.exe with Visual Studio 2022 + clang-cl (first run downloads SDL3).
sfa3u.exe   - double-click to play (or make a shortcut to it). It finds your Anthology ISO by itself:
              iso.txt (remembered path), then an .iso in this folder or the folder above, otherwise it asks
              once with a file dialog and remembers the choice in iso.txt. Delete iso.txt to choose again.
run.bat     - still works (passes the ISO path explicitly).
sfa3u.log   - log of the last run (there is no console window).

Starts fullscreen, 4:3, integer scaling and V-sync on. Command-line options (in a shortcut or run.bat):
  --windowed, --no-vsync, --renderer=...
Keys: P pause (simple freeze), R soft reset, F1 aspect (4:3 / square pixels), F2 integer scaling, F3 V-sync on/off (saved),
  F4 arcade / PS2 sound, F5 / F6 frame delay, F7 refresh wait (lowest lag), F9 test tone, F11 fullscreen, Esc quit.
Player 1 keyboard: arrows move, A/S/D = Square/Triangle/R1, Z/X/C = Cross/Circle/R2, Q/W = L1/L2, Enter = Start, 5 = coin.
Controllers (first = P1, second = P2), PlayStation layout:
  Square/X, Triangle/Y, Cross/A, Circle/B, L1/LB, R1/RB, L2/LT, R2/RT = the PS2 buttons;
  which attack each one does is set in the game's Option > Controller Settings (or the pause menu).
  Start = Start / pause menu, Select/Back = taunt, D-pad or left stick = move, Start + Select = soft reset.
  R3 (right stick click) = controller 1 controls player 2 / back (e.g. pick the CPU's character in Versus).
Sound: effects and voices (Q-Sound), the arranged soundtrack (ADX streams from the disc) and the PS2-side
  effects (Cammy's voices, menu sounds), mixed at 48 kHz.

seed.bin    - start-up state of the Anthology, made from your own PCSX2 save state with tools\make_seed.py.
gen\         - the game code (and the parts of the Anthology program it uses) translated to C from your disc
              by tools\setup_game.py.
src\         - hand-written runtime: disc reader, PS2 kernel (threads), renderer, main program.
tools\       - translator, test tools, prototype renderer. See NOTES.md for the research notes.
No game data is included; everything is read from your ISO at run time.
ReShade: the game renders with Direct3D 11. In the ReShade installer pick sfa3u.exe and
"Microsoft DirectX 10/11/12". Another API: add --renderer=direct3d12 (or opengl / vulkan)
after the ISO path in run.bat, and pick the matching API in ReShade.

VOLUME
  volume.txt (next to sfa3u.exe): music, announcer, arcade (Q-Sound effects/voices), effects (PS2 samples, menus) as
  percent of the default balance, and arcade_sound=1/0. Edit and restart the game.

ARCADE SOUND
  The PS2 Upper plays its effects and voices from PS2 samples, but the disc also has Upper's arcade-style
  sound set (a Z80 sound program and 8 MB of Q-Sound samples). By default this build runs that program on
  an emulated Z80 and plays it through the arcade Q-Sound chip (with dl-1425.bin next to the exe: the
  chip's 3D filter and echo too). The arranged soundtrack is kept. F4 switches to the PS2 samples.
  The super-finish sound comes from the PS2 samples either way, like the menu sounds: the arcade sound
  program has no matching sound for it.
  sound_log=1 in volume.txt writes sound_log.txt (every sound the game asks for and where it went).


SETTINGS
  Options (game options, button setup, sound, hidden settings) are saved automatically to settings.sav
  next to sfa3u.exe and loaded at startup. Option > SAVE/LOAD also works (it uses the same file).
  Delete settings.sav to go back to the defaults.

INPUT LAG
  Direct3D is limited to 1 queued frame, and with V-sync on the game waits a few milliseconds after each
  refresh before reading the controller (frame delay), so input is as fresh as possible. Default is auto.
  F5 / F6 lower / raise it (shown on screen, saved in display.txt; F5 from 0 goes back to auto).
  Higher = less lag, but if the picture starts to stutter, lower it (heavy ReShade shaders need more room).
