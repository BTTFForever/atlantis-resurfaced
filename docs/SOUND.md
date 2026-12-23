# Sound, music, speech and movies

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

How the original does it, and a design for playing it all natively. Written 2026-12-22 from the decompiled USA program, the function
table and both discs. Section 8 says what is built.

Marks: **[C]** certain (read in code or measured on the disc), **[L]** likely, **[G]** guess. Addresses are USA / Europe.
Not checked: nothing was listened to, and nothing was measured in the running game.

## Summary
- Effects and music are ordinary Sony sound banks (VAB) and sequences (SEQ), played by Sony's libsnd. All 35 banks are in GFXFILE.BIN.
- There are 53 sequenced songs. XADATA.STR holds 512 streamed clips, almost all speech, and 16 movies. No level music is streamed.
- The CD audio track (track 2, 182 s) looks empty: silent at all ten places sampled. The game code never plays it. [L]
- The best cut is at the game's own functions, not at Sony's library: 61 sound functions (13.6 KB) and 20 movie functions (5.2 KB).
- The only game logic tied to streamed sound is one question: "is a stream playing?" (bit 0 of one state word).

## 1. Sound effects
### Banks
Each bank is a resource in GFXFILE.BIN with the usual `XFSA` header. [C]

| Offset | Content |
|---|---|
| +0x04 | kind: 4 music, 5 level effects, 0 or 6 small character banks |
| +0x08 | resource id, 0x011xxxxx; the low part names the level file it belongs to |
| +0x0C | size |
| +0x14 | self-relative offset to the sound block |

Sound block: +0x00 offset to the sample data (negative: samples come first), +0x04 ten self-relative song offsets (0 = none),
+0x2C offset to the VAB header (`pBAV`, version 7). Offsets are relative to their own field; +0x00 is the block's own start. [C]

| Kind | Banks | Sample bytes each | Use |
|---|---:|---|---|
| 4 | 14 | 142,000 to 150,000; front end 328,864 | instruments and SEQ songs of a level |
| 5 | 15 | 91,000 to 300,000 | effects of a level (0x68 = front end) |
| 0 | 5 | about 52,000 | one per playable character [L] |
| 6 | 1 | 31,088 | a character or vehicle set [G] |

Both regions hold byte for byte the same 35 banks, at other places in the file. [C]
Samples are PS1 ADPCM. In kinds 0, 5 and 6 most are one-shot; 96 of 1,041 end with a repeat flag, so they loop.
- `file_load` 0x80042A74 / 0x80042C34 also asks for its banks: `request_level_banks` 0x80064A94 / 0x80064D6C.
- `request_sound_bank` 0x800649E4 / 0x80064CBC uses the load queue, or loads at once. `finish_sound_bank_load` 0x80064724 / 0x800649FC
  sends the samples to sound memory, keeps only the header and songs in main memory, and fills the lookup table. [C]
- Kinds 0 to 3 get reserved sound memory (sizes in the GFXFILE directory); the others use libsnd's allocator. [C]
- The directory pointer is at 0x80095F00 / 0x8009626C. Bank rows are 20 bytes: sector, memory, id, state and size, VAB number.

### Lookup by sound id
Game code uses sound ids from 0 to 2500, not VAB numbers. The table has 2 bytes per id: VAB number (0xFF = not loaded), and
program (high 4 bits) with tone (low 4 bits). Its pointer is at 0x80096958 / 0x800965C8. [C]
**Surprise:** the id is stored in the tone's note range fields (min + 256 x max). A standard VAB player would misread them. [C]
Only effect banks should be read this way. The original also scans music banks, whose ids mostly fall outside the table, and stops
at the first id above 2500. If two loaded banks share an id, the last one loaded wins.

### Starting a sound
- `sfx_play_on_entity` 0x80028564 / 0x80028688: id, entity, volume, near distance, far distance.
- `sfx_play` 0x8002869C / 0x800287C0: id, position (or none = no position, plain volume), volume, near, far.
- The last two parameters are distances, not pitch. Common values: 0xFF, 0x2000, 0x8000. [C]
- No pitch is passed. The slot has a pitch field (+0x12) and code that applies it, but no code found writes anything but 0. [L]
  The pitch is the tone's own: note 60 against its centre and fine tune.
- Both return a slot number or -1. They do nothing when the effects volume is 0.

There are 16 game slots of 40 bytes at 0x80096F78 / 0x800972F8. [C]

| Offset | Meaning |
|---|---|
| +0x00 | 1 once a hardware voice is playing |
| +0x03 | 0 free, 1 follows an entity, 2 fixed place, 3 fading out, 4 no position |
| +0x04, +0x05 | volume 0 to 255, fade step |
| +0x07 | paused (volume 0; the voice keeps running) |
| +0x08 | hardware voice |
| +0x0A, +0x0C | near and far distance, divided by 8 |
| +0x0E, +0x10 | map section, placed-sound number |
| +0x14 | sound id |
| +0x18 | position, 3 words |
| +0x24 | entity; its byte +0xAA counts its sounds |

`update_sound` 0x800650CC / 0x800653A4 runs once per game step. It starts queued sounds, updates voices, frees finished ones, then
updates music. So a sound starts on the step after the call, unless the call came earlier in the same step.

### Volume and pan [C]
`update_voice` 0x80064CC4 / 0x80064F9C:
1. Distance to the listener from an approximate square root. Full volume inside "near", falling in a straight line to 0 at "far".
2. Pan from the horizontal angle between camera and sound. Only the far side gets quieter. Under 256 units it moves to the centre.
3. Mono: both sides become the average.
4. Times the effects setting (0 to 7) / 7. Result 0 to 127 for each side, set directly on the voice.

A sound beyond "far" is stopped. The exception is a looping sound that follows an entity: it stays silent and comes back. [C]
The check reads the voice's loop address, so a native version needs a "this sample loops" flag.

### Voices and priority
- 16 slots for effects, on top of 24 hardware voices shared with music. A 17th effect is simply not played. [C]
- libsnd picks the voice: a free one, else one of lower or equal priority, quietest and oldest first. The priority byte is in the VAB
  tone (0 to 25 in effect banks, mostly 10 in music). [C]
- Voices used by effects are locked, so new effects and music notes cannot take them (0x80091E54 USA). [C]
  Effects can therefore cut music notes, never the reverse.

### Reverb [C, except where marked]
Set once in `init_sound` 0x80064128 / 0x80064400: type 4 (Studio C), depth 32 of 127 left and right.
A tone uses it when its mode byte is 4. Map sections with flag 4 take their effects out of the reverb. [L]

### Ambience
`update_ambience` 0x80065ACC / 0x80065DA4 looks through connected map sections, three deep. It keeps up to 8 looping ambience sounds,
placed at the listener or at the doorway they come through, and fades them by 16 a step.
`update_section_sounds` 0x80065750 / 0x80065A28 does the same for placed sounds, and can also change the song.

## 2. Sequenced music [C]
- 53 SEQ files (384 ticks a beat, one start tempo each), 1 to 7 in each music bank. Eight banks have 4 or more.
- `request_music` 0x80066744 / 0x80066A1C: bank, song 0 to 9 (8 = silence), volume, fade. The old song fades out first, then the
  new one starts. Songs repeat for ever. Asking for the playing song only changes its volume.
- `play_music_from_bank` 0x80066664 / 0x8006693C finds the bank by id. The front end uses bank 0x01000068, songs 0, 2 and 3.
- The song wanted after a bank load is a byte at 0x80096244 (USA). Level start and checkpoints set songs
  (`music_play_for_checkpoint` 0x8002B5DC / 0x8002B7D0). Script opcode 0x13 and placed sounds can too.
- `update_music` 0x8006643C / 0x80066714: fade step is 512 / (fade + 1) a game step. Final level = volume x music setting / 14 (0 to 127).
- Lowered to 3/4 while a stream plays (if effects are on and the target is above 220). Halved in pause and in one camera view.
  So pausing does not silence the music.
- Ticks: libsnd runs from the screen refresh (mode 5), 60 or 50 a second. Whether the tempo is the same on both regions was not checked.

## 3. XA streams
### Layout of XADATA.STR [C]
Raw 2352-byte sectors are needed: sound sectors are Mode 2 Form 2 (2,324 data bytes). The "extracted" 2,048-byte file is useless here.
Sectors below are absolute disc sectors. USA file: 16313, 128,522 sectors. Europe: 16483, 128,858 sectors.

A table of 16 rows {first sector, length} is at 0x8008C65C / 0x8008C9CC. Clip number = row x 32 + channel, so 0 to 511.
In rows 0 to 14, sector n of a row belongs to channel n mod 32. All sectors carry file number 1. Drive speed is double (150 sectors/s).

| Rows | Clips | Format | One sector of a clip every |
|---|---|---|---|
| 0 to 14 | 0 to 479 | 4-bit, 18,900 Hz, mono | 32 sectors (0.2133 s) |
| 15 | 480 to 495 | 4-bit, 18,900 Hz, stereo | 16 sectors (0.1067 s) |

- Row 15 has only 16 channels, each appearing twice in 32 sectors. Clips 496 to 511 therefore do not exist.
- A clip starts at its first sound sector and ends with a data sector that starts with 0x0160 and names the channel in bits 10 to 14
  of the next half word. The rest of the channel is empty. Rows overlap by 2 sectors; stop at the end mark, not at the length.
- Clip 0 decodes with ffmpeg to 16.2 s, clip 492 to 5.2 s, both without errors.
- Speech (rows 0 to 14) is byte for byte the same on both discs. **Row 15 differs:** Europe's is longer (2,145 against 1,809).
- 381 clips are named by the level text tables, highest 479. Others are called directly by code (guards 54 to 61, truck 96 to 139
  and more). Row 15 is used by the front end: 492 with the splash picture. What the other 15 say was not checked.

### Control
The state word is at 0x80096948 / 0x80096CC8. Bit 0 = playing. Values: 1 playing, 2 paused, 4 stopped, 9 fading to pause, 0x11 fading to stop.
`stream_command` 0x80066044 / 0x8006631C (command, clip or step, volume, step): [C]

| Command | Effect |
|---|---|
| 1 | ask for a clip; ignored if one is already waiting. +0x80 = finish all loading first. +0x40 = a later load may fade it out and pause it; without it, loading waits |
| 2, 4 | pause (remember the sector) or stop, at once |
| 9, 0x11 | fade out, then pause or stop |
| 0x20 | set as paused |

- `stream_update` 0x800661F0 / 0x800664C8 is called from the load queue, not from the sound update. It starts a waiting clip,
  fades in (32 of 255 a step) once the drive has arrived, and resumes a paused clip when the pause menu is closed.
- The end mark is seen in `stream_sector_callback` 0x80065D30 / 0x80066008, which calls stop.
- Volume = level x setting / 14. Clips up to 490 use the **effects** setting; 491 and up use the music setting.
- Distance for guards: `speech_volume_by_distance` 0x80022D44 / 0x80022E5C, worked out once at the start, with no pan.

### Game logic that waits
- `message_start` 0x80029800 / 0x80029924 and `message_update` 0x8002992C / 0x80029A50: the text table gives each message a clip and a
  length, with other clips for four of the playable characters. Text is typed so that it ends after "length" game steps; it does
  not follow the real sound position. After the last letter, a 20-step hold counts down **only while nothing is playing**. Skip stops the clip.
- Table row, 36 bytes: text id, speaker, text pointer (+4), clip (+8), length (+0xA), then four more clip and length pairs.
- The length is about 6.2 steps a sector, close to 30 steps a second. Europe has the same numbers but runs 25 steps a second, so its
  text should lag behind the voice by about a fifth. [L]
- The guard scene (0x80022DC8 / 0x80022EE0) waits for silence before the restart. Front-end helper lines wait for silence.
- The load queue waited for a stream to end or pause before reading. Our `src/native/file.cpp` has already removed that wait.
- The splash screen counts 150 steps, not the clip.

## 4. Movies [C]
- Standard Sony STR, version 2: 320 x 240, 15 frames a second, 37,800 Hz stereo XA. Seven picture sectors, then one sound sector.
  A frame has 8 or 9 picture chunks. ffmpeg reads it as `psxstr`; one frame of "Intro Trailer" came out right, with black bars in the picture.
- Decoded in **24 bit**: the flag is 1 for all 16 movies. A 15-bit path exists but is unused.
- Table of 16-byte rows at 0x8008C55C / 0x8008C8CC: first sector, colour flag (+4), width (+6), height (+8), frame count (+0xC).
  Playback ends when the frame number reaches the count, 2 to 5 frames before the last one on the disc.
- The pictures and sound are the same on both discs, but **the numbers differ**. Any native code must use the region's own table.

| USA | Europe | Name in the movie menu | Seconds | USA | Europe | Name | Seconds |
|---:|---:|---|---:|---:|---:|---|---:|
| 15 | 0 | (none; first movie, cannot be skipped) | 22.1 | 7 | 8 | Truck Escape | 29.2 |
| 0 | 1 | Intro Trailer | 73.2 | 8 | 9 | Outer Atlantis | 34.0 |
| 1 | 3 | Whitmore's Mansion | 40.5 | 9 | 10 | Inner Atlantis | 56.1 |
| 2 | 4 | Ulysses | 42.2 | 10 | 11 | Secret Swim | 16.9 |
| 3 | 5 | Leviathan Attack | 7.9 | 11 | 12 | Treachery | 49.9 |
| 4 | 6 | Cove | 44.2 | 12 | 13 | Aktirak Flight | 88.4 |
| 5 | 7 | Ice Trial | 8.9 | 13 | 14 | Save Kida | 21.1 |
| 6 | 2 | Fire Trial | 29.3 | 14 | 15 | Game Completed | 97.7 |

The names are from the USA menu; Europe's column comes from matching the contents.
- `play_movie_and_restore` 0x80063B18 / 0x80063DC8 (number, frames before skipping is allowed). It stops all sound and loading, frees
  memory, plays, sets up drawing again and fades in. A negative number means "the one chosen earlier" (0x800956AC USA), once.
- All five direct calls found are in the front-end block. The "chosen earlier" way seems to serve movies before a level; its caller was not found. [L]
- `play_movie` 0x800675E8 / 0x800678C0 is one blocking loop: read, unpack, decode, wait, upload, flip. Cross or Start skips after 30
  frames (2 s). The first movie passes -1, which never runs out. The movie's pace comes from the drive.
- Movie sound plays at full level: no volume setting applies to it.
- 0x800668CC / 0x80066BA4 is called when a strip of picture is decoded, not from the screen refresh.

## 5. Where to cut
Below the game sit libsnd (150 functions, 43 KB), libspu (23), libcd (48) and libpress (10). The game calls 32, 5, 20 and 4 of them.
Rewriting those would mean copying a sound chip and a drive. Cut one level higher, at the game's functions. Everything below then has no callers,
apart from libcd calls in file loading and start-up, which stage A has mostly taken over.

| Order | Replace | Functions, bytes | Then unused | Risk |
|---|---|---|---|---|
| 1 | Movies: `play_movie` as a whole, 0x800675E8 / 0x800678C0 | 18, 4.9 KB | libpress, streaming half of libcd | Low. Self-contained and blocking. Must keep window, pause and quit alive |
| 2 | Streams: `stream_command`, `stream_update`, `set_stream_volume`, 0x80065CE8 to 0x800663E8 | 10, 1.9 KB | rest of libcd's sound | Low to medium. State word and end time must behave |
| 3 | Banks: 0x80064128, 0x800644A8 to 0x80064C24 | 13, 2.4 KB | libspu transfers | Medium. Lookup by id, unloading, memory freed at the right time |
| 4 | Effects: `update_voice`, `update_sound`, `stop_voice`, resets | 5, 2.2 KB | voice half of libsnd | Medium. Stealing, loops, exact distances |
| 5 | Music: 0x8006643C to 0x800668A8 and `sound_tick_callback` | 8, 1.2 KB | sequencer half of libsnd, all of libspu | High. Needs a sequencer, envelopes and reverb |

- Steps 3 to 5 share voices, so they should be switched on together, even if built one after the other.
- Leave slot bookkeeping (0x800284D8 to 0x80028C9C) and ambience (0x8006530C to 0x80065CB0) as game code at first. They only fill the
  slot table; our mixer reads it each step. Rewrite them later with game logic.
- Keep the state word, slot table and song bytes in game memory until every reader is native. Save states would also need them.
- A stop command also clears the refresh callback through Sony's library. Check why before dropping it.

## 6. Design for the native version (nothing copied)
**Parts**
1. Disc reader: raw sectors from the player's own image (user data in 2,352-byte sectors), beside the reader in `file.cpp`.
2. Two ADPCM decoders: PS1 sample blocks (16 bytes to 28 samples) and XA sound groups. Decode a whole bank or clip to memory at load.
   The longest clip is about 19 s; banks are at most 330 KB packed. All 16 movies' sound can be read ahead.
3. Movie decoder: chunk joiner, version 2 bit reader, inverse DCT, colour change. Output 24-bit pictures to the Vulkan presenter as a
   4:3 texture. Follow the sound clock, not the refresh, so 60, 120 or 240 Hz all work. A better colour upscale is possible.
4. Sequencer: reads SEQ events, controls, tempo and the VAB envelopes and tones. It runs on the mixer's sample clock.
5. Mixer: 48,000 Hz stereo float, filled by SDL3's audio callback in small blocks (5 to 10 ms), with a lock-free command queue from the game thread.
   The mixer never reads game memory. Finished voices and stream position go back through small atomic values.

**Better sound than the console, each with its own switch**
- Interpolation: a long windowed-sinc filter in place of the chip's 4-point one. Offer "Original" for comparison; clean samples will
  sound brighter, so the user should judge. The same filter lifts 18,900 and 37,800 Hz to 48,000.
- Volume and pan glide over a few ms in place of steps at 25 or 30 a second. This removes zipper noise.
- More voices (64), so effects need not cut music. Keep the 16-slot limit, or raise it later: that changes what is heard.
- Reverb: our own Studio C style effect at 48,000 Hz, at the original depth.
- Clips can overlap a pause with sample-exact resume, with no drive delay.

**Volume sliders:** Music, Effects, Speech, Movies, plus Master. Speech needs its own, taken out of the effects setting. The game's settings are
bytes at 0x80098EC0 (effects) and 0x80098EC1 (music) / 0x80099240 and 0x80099241; stereo is the word at 0x80098EBC / 0x8009923C.
Defaults 7, 5 and stereo. Zero has meaning in game code: it blocks effects and new songs. Feed those bytes from the sliders, rounded up,
and apply the exact values in the mixer. For the default mix keep the original's balance.

**Timing that must hold**
- Bit 0 of the state word goes to 1 when a clip starts and to 0 when it ends. Work it out from the clip's length in game time, not from the
  sound device. Otherwise a missing device, turbo or a test run would hang the message box or the guard scene.
- Starting is immediate; the original needed a seek of some tenths of a second. Text typing then fits better, not worse.
- Pause freezes a clip; slow-motion or skipped steps must not. Fades count game steps, so scale them if the step rate changes.
- Movies must return at the end or on skip, with the screen dark and all sound off, as today.

**Checks against the original**
1. Decoders: our samples and ffmpeg's for all 496 clips and all movies. XA should match within rounding.
2. Pictures: our frames and ffmpeg's; report the largest colour difference.
3. Events: log starts, stops, volumes, pitches and state words from both paths in the same recorded run. These should match exactly.
4. Sequencer: note on and off times with program, tone and volume, for every song. Compare with the libsnd path.
5. Whole mix: record the emulated chip and ours, with original interpolation, and compare loudness by band. Not sample for sample.
6. Listening by the user, for every song, before the old path is removed.

**Licences.** psxrecomp is PolyForm Noncommercial, so no GPL code may be added. That rules out ffmpeg builds with GPL parts, most emulator sound cores and
RC Revenge Pro's code (its audio design may be read). ffmpeg stays a test tool only. psxrecomp's audio submodule says its core is MIT but
has an optional GPL back end: do not switch that on. Write the decoders from public format descriptions.

## 7. Decided by the user (23 December 2026)
1. Sound is the cleaner one by default, with an "Original" choice.
2. Speech has its own slider; until it is moved, speech is as loud as the effects.
3. Every movie, the first too, can be skipped at any time.
4. Europe's text speed follows the voice.
5. Music plays at half volume in pause, as in the original.
6. More than 16 effects at once: later, after the native mixer matches.

## 8. Built
**Movies, 23 December 2026** (step 1 of section 5). `ATLANTIS_ORIGINAL=movie` goes back to the original player.

| Part | Where |
|---|---|
| Unpacking pictures and XA sound; knows nothing of the game | `src/media/movie.cpp` |
| Our own sound output (SDL), beside the engine's | `src/native/sound.cpp` |
| The player: reads raw sectors on its own thread, pictures follow the sound | `src/native/movie.cpp` |

- **Against ffmpeg** (`src/media/movie_check.cpp`), all 16 movies of both discs: sound identical, pictures within rounding (55 dB or better), none missing or damaged.
- **Better than the console:** colours are blended between their samples, no wait for the drive, pictures stay with the sound. Europe's picture is in the middle of its 256 lines.
- **Evenness** with a real sound device: USA 65 to 68 ms a picture. Europe 60 and 80 in turn: 50 refreshes do not divide by 15.
- When the game is held up (window dragged), the sound waits too. If the disc image can't be read, the original player is used. No save states during a movie.
- Cross or Start skips from the first picture on. Movies follow the program's volume, not the two sliders, as in the original.
- Tests: `ATLANTIS_MOVIE`, `ATLANTIS_MOVIE_LOG`, `ATLANTIS_SOUND_FILE`, `ATLANTIS_SILENT`; `hold:SECONDS` in `tools/gamerun.py`.

**Speech and jingles, 23 December 2026** (`src/native/speech.cpp`). `ATLANTIS_ORIGINAL=speech` goes back to the original player.
- Replaces `stream_command` and `stream_update`. The state words stay in game memory, so all game code that waits for speech works unchanged.
- The game's clock decides when a clip is over, not the sound card. Clips started side by side with the original ended within 28 refreshes of it,
  most within 4; pausing and saved states tested.
- All 496 clips of both discs unpack and have an end mark (`src/media/clip_check.cpp`).
- **Better than the console:** a clip starts at once and at full level, without a seek or fade that swallows the first syllable. Only resuming fades in.
- **Text speed measured** over 1,782 lines: 28.6 steps a second of voice, in both regions. The USA runs 30 steps a second, Europe 25, so Europe's text
  ended about 14% after the voice. Its lengths are now cut by a sixth, which gives the pace of the USA.
- Still the original's: music is lowered under speech when the *effects* volume is not 0. To follow the speech volume with the native music.
- Tests: `ATLANTIS_SPEECH_LOG`.

**Effects and music, 23 December 2026** (`src/native/audio.cpp`). `ATLANTIS_ORIGINAL=audio` goes back to Sony's library and the emulated chip.
- `src/media/bank.cpp` reads banks and songs, `src/media/synth.cpp` plays them, `src/media/synth_check.cpp` tests both without the game.
- The cut is at Sony's library: its 19 calls that the game makes for banks, voices and songs are answered by us. The game's own sound code runs unchanged.
- Banks come from the disc file by the sector in the game's directory, so a saved state finds them again. Its song starts from the beginning, lasting effects go on.
- **Sound Quality** on the Sound page: "Clean" (default) or "Original" (the chip's filter, music in steps of a refresh, 24 shared voices).
- **Beside the emulated chip in the running game:** five songs, six frequency bands. Original: within 0.1 dB. Clean: within 0.7 dB up to 1,200 Hz, up to
  1.3 dB brighter above. Pausing sounds the same as in the original.
- Facts found: 52 of 53 songs set their own reverb depth (25 to 50); 52 have an intro and a loop, so they do not restart from the top; the tempo is rounded to
  tenths of a tick a refresh (at most 0.39%).
- **Open:** whether 4 effects (909 to 912 of bank 0x19) should be half as loud; the documentation is unclear, we follow the emulator.
- Still running for nothing: Sony's library start-up and its tick. They go with the emulated chip.
- Tests: `ATLANTIS_SOUND`, `ATLANTIS_MIX_FILE` (32-bit samples), `wav:NAME,SECONDS` in `tools/gamerun.py`.

## 9. The output: delay, devices, breaks (version 0.2.0)
`src/native/sound.cpp` mixes everything (effects and music, speech, movies) into one stream for one device, asked for by the device itself.

**How long a sound takes**, measured in the running game on Windows 11 with a USB sound device (48 kHz, blocks of 10 ms, the only size it offers), 1,100 effects each (`ATLANTIS_DELAY_LOG`):

| Part | Normal | Low |
|---|---|---|
| The game asks -> its sound step, when the picture of that moment is shown | 33 ms (USA) | 33 ms |
| -> mixed: the device asks for a block every 10 ms | 5 ms (0 to 11) | 5 ms |
| -> its turn in the device's queue | 10 ms | 3.5 ms |
| **From the picture to the end of Windows' queue** | **15 ms (at most 20)** | **9 ms (at most 14)** |

- What follows (Windows' mixer, about one more block, and the device or a wireless link) is the same for both and was not measured. Speech was first mixed 1 to 6 ms after the game began it; it and movies share the queue.
- The first 33 ms stay: the picture of the same moment waits just as long, so without them sounds would come before what makes them.
- **Audio Delay** on the Sound page, Normal (as before) or Low, applies at once; music goes on where it was, after about 0.1 s of silence. Low asks for blocks of 256; where the device keeps
  to larger ones, a block is mixed only 4 ms before it is needed, so what it holds is newer. Blocks under 10 ms could not be tried on this device.
- Normal had no more delay to take away: 10 ms are the blocks Windows gives.

**Breaks.** The line `[sound]` in the log at exit counts them. With 6 busy test processes there were 15 (Normal) to 23 (Low) in 30 s with a lock between game and sound thread: Windows put
the game aside while it held it. Now they share none (orders in a ring, answers in atomic values), and there were none in 3 games at once, three rounds of 32 s, busy and not. One turned up in a round that wrote the delay log.

**Another device.** SDL 3.4 moves the stream when Windows' default changes, whatever its rate and channels, and plays into nothing (at the right pace) while there is no device. Not covered by SDL, now done in
`each_refresh()`: no device at the start and one later; a device that breaks down but stays the default, as after sleep (the sound system is started again); Windows without sound at all. While nobody asks for sound, the
game's thread takes it by the clock, so speech and movies go on and effects end.
- `tools/sound_check.cpp` plays 6 seconds through SDL's dummy devices that come, go and change (48 kHz with 8 channels, 96 kHz): never back, never more than 0.3 s still. In the game: `ATLANTIS_SOUND_TEST`, `--sound wasapi` in `tools/gamerun.py` (the real device, silent).
- With the three movie runs (device lost, gone for 4 s, missing for the first 6 s) every picture was shown and the longest stop was 0.15 s.

**After sleep or a long halt** the refresh count leapt by all the time that had passed; now anything over a second never was (`shell.cpp`).

**Is the sound the same?** Speech and movies: the same bytes, old and new program. Music: 0.00 dB in six bands, Clean and Original; where the blocks fell alike, sample for sample. With effects both programs differ from
themselves from run to run by up to about 0.1 dB, and by no more from each other. All 13 levels play the same steps in Europe, 12 in the USA (level 6 there also differs from itself).

**For your ears** (none of this could be tested without a person)
1. Play a level with Audio Delay at Low for ten minutes, also while something heavy runs. Any crackle? Then switch between Normal and Low in the pause menu: the music goes on where it was.
2. During music, plug in headphones, pull them out, switch the output in Windows' sound settings, and switch an HDMI screen off. Sound should follow within a second or so.
3. The same during speech and during a movie: lips and voice still together afterwards?
4. Start the game with no output device, then plug one in.
5. Let the computer sleep in the middle of a level and wake it: sound back, nothing leaps.
6. Wireless headphones: how late are jumps and menu sounds?
