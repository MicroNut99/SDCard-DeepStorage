# Making music tracks for the sound core (WAV -> MUSnn.BIN)

The sound core does not play WAV, MP3 or FLAC. It plays its own small file, `MUSnn.BIN`. A `.BIN` is not something
Windows or a media player can open: you make it from a WAV with the tool here, and if you want to hear it on your
computer you turn it back into a WAV with the second tool.

In short: **WAV in, `.BIN` out, copy the `.BIN` to the game's folder on the SD card.**

## What you need

- **Your track as a WAV file**: 16-bit, stereo or mono, **44,100 Hz** (the normal "CD quality" WAV).
- **Python 3** - free, from [python.org](https://www.python.org/downloads/). On Windows tick "Add python.exe to PATH"
  in the installer. Nothing else to install.
- The two tools from this folder: [`tools/wav_to_mus.py`](tools/wav_to_mus.py) and
  [`tools/mus_to_wav.py`](tools/mus_to_wav.py). Keep them together in one folder.

**If your music is an MP3, a FLAC, 48,000 Hz or 24-bit:** open it in [Audacity](https://www.audacityteam.org/) (free),
set *Project Sample Rate* (bottom left, or *Edit > Preferences > Audio Settings*) to **44100**, then
*File > Export Audio*, format **WAV (Microsoft)**, encoding **Signed 16-bit PCM**.

## Make one track

Open a Command Prompt (Windows: press Start, type `cmd`, Enter) in the folder with the tools, then:

```
python wav_to_mus.py "C:\Music\my song.wav" MUS02.BIN
```

That makes an **8-bit** file, for the newest core (kit 7). For the kit 6 core add `--4bit`:

```
python wav_to_mus.py --4bit "C:\Music\my song.wav" MUS02.BIN
```

It prints what it made:

```
my song.wav -> MUS02.BIN: 3:12, stereo, 44100 Hz, 8-bit (kit 7), 16.2 MB
```

(On macOS and Linux the command is `python3` instead of `python`.)

## Make a whole folder at once

```
python wav_to_mus.py C:\Music\wavs C:\Music\bins
```

Every `.wav` in the first folder becomes a `.BIN` with the same name in the second. So name the WAVs the way the game
wants the tracks named (next section) before you convert: `MUS02.wav` becomes `MUS02.BIN`.

## What to name the files

The game asks for a track by number, and the number is in the file's name: `MUS02.BIN`, `MUS03.BIN`, ... always two
digits. Which number is which song depends on the game:

| Game | The numbers |
|---|---|
| **DOOM32X_SDFX** | the track numbers of DOOM CD32X's music disc: `MUS02.BIN` to `MUS26.BIN`, in the disc's order (track 1 of that disc is data, so the music starts at 02). The game counts the files from 02 up and stops at the first number that is missing, so leave no gap |
| **OpenLara32X_SDFX** | the game's own track numbers, as its `music_map.txt` lists them (2 the title theme, 5 the caves' ambience, and so on) |

Put the files in the game's folder on the SD card, beside the `.32x` and `mega-pro.rbf`.

## Hear a .BIN on your computer

```
python mus_to_wav.py MUS02.BIN check.wav
```

`check.wav` plays in any player: it is the sound the core decodes from that file, so what you hear is what the console
plays.

## How it sounds, and how big it is

- **Stereo, 44,100 Hz**: the full frequency range of the WAV.
- **8 bits a sample** (kit 7) where a WAV has 16: half of the WAV's size. A faint noise is left under the music, 46
  to 57 dB below it on the tracks measured: you should not hear it.
- **4 bits a sample** (`--4bit`, kit 6): a quarter of the WAV's size. Its noise is about ten times kit 7's: hard to
  hear in loud passages, it can show in very quiet ones and long fades. It takes half the game time of the 8-bit files.
- **Size**: 8-bit about **5.3 MB a minute** in stereo, 4-bit about 2.6 MB; half that in mono.
- **Length**: any. The track is streamed from the card while the game plays.
- **Loops**: the game says whether a track loops. A loop goes from the file's end straight back to its start, so cut the
  WAV where it should loop before you convert it.
- A WAV whose left and right sides are the same is written as mono, at half the size.
- A 22,050 Hz WAV is accepted too and gives a file half the size again, with nothing above 10 kHz.

## For the older core (kit 3)

Kit 3 plays only **mono, 22,050 Hz, 4-bit** tracks of at most 4 MB (6 minutes 20 seconds). In Audacity: *Tracks > Mix > Mix
Stereo Down to Mono*, set the project rate to **22050**, export as 16-bit WAV, and convert it with `--4bit`.
The tool must print `mono, 22050 Hz, 4-bit`. Kit 6 and kit 7 play these files too.

| Core | WAV to give the tool | The command | The .BIN's bit rate |
|---|---|---|---|
| **kit 7** (newest) | stereo, 44,100 Hz, 16-bit | `wav_to_mus.py` | 706 kbit/s |
| kit 6 | stereo, 44,100 Hz, 16-bit | `wav_to_mus.py --4bit` | 353 kbit/s |
| kit 3 (old) | mono, 22,050 Hz, 16-bit | `wav_to_mus.py --4bit` | 88 kbit/s |

An 8-bit file needs the **kit 7** core ([`kit7/mega-pro.rbf`](kit7/mega-pro.rbf)): on an older core it is noise.
A 4-bit file made from a stereo or 44,100 Hz WAV needs the kit 6 core ([`kit6/mega-pro.rbf`](kit6/mega-pro.rbf)) or kit 7. The older kit 3 core plays only mono
22,050 Hz files that fit in 4 MB.

## If it says no

| It says | Do this |
|---|---|
| `not a plain PCM WAV file` | the file is compressed or a format in a WAV's clothes: export it from Audacity as above |
| `24-bit` / `32-bit` | export as **Signed 16-bit PCM** |
| `48000 Hz` (or another rate) | set the project rate to **44100** in Audacity and export again |
| `python is not recognized` | install Python 3 from python.org with "Add python.exe to PATH" ticked, and open a new Command Prompt |

The tool that makes a whole DOOM music set straight from a disc image's `.cue` is
[`../doom32xsd/fpga/tools/make_music.py`](../doom32xsd/fpga/tools/make_music.py) (it needs numpy and a C compiler); it
writes the same bytes as `wav_to_mus.py`.

No music is in this repository: the tracks are yours.
