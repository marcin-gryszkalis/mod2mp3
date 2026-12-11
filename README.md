# mod2mp3

Small command-line tool that renders tracker music modules (MOD, S3M, XM, IT,
MTM, UMX, MO3) to MP3. Playback is done by the [BASS](https://www.un4seen.com/)
audio library, and the MP3 encoding is done by [LAME](https://lame.sourceforge.io/).

## Requirements

- [BASS](https://www.un4seen.com/) by un4seen: `bass.h` and `libbass.so`
  installed system-wide (e.g. `/usr/include` and `/usr/lib`)
- LAME (`libmp3lame`) with development headers
- a C compiler, `make`, and `pkg-config` (optional)

### Installing BASS

BASS is proprietary (free for non-commercial use), so most distributions
don't ship it in their official repositories.

- **Arch Linux**: available in the AUR as
  [`libbass`](https://aur.archlinux.org/packages/libbass), e.g.
  `yay -S libbass`
- **NixOS / Nix**: nixpkgs has a `libbass` package (it is unfree, so you
  need to set `allowUnfree`)
- **Other distributions** (Debian, Ubuntu, Fedora, ...): download the Linux
  version from [un4seen.com](https://www.un4seen.com/) and install it
  manually, for example on x86_64:

  ```sh
  unzip bass24-linux.zip -d bass
  sudo cp bass/bass.h /usr/local/include/
  sudo cp bass/libs/x86_64/libbass.so /usr/local/lib/
  sudo ldconfig
  ```

### Installing LAME

LAME is in the official repositories of all major distributions:

- Arch Linux: `pacman -S lame`
- Debian / Ubuntu: `apt install libmp3lame-dev`
- Fedora: `dnf install lame-devel`

## Building

```sh
make
```

This builds the `mod2mp3` binary. `make clean` removes it.

## Usage

```
mod2mp3 [-hqV] [-l num] [-t sec] [-f sec] [options] -o file.mp3 module
```

| Option      | Description                                                         |
|-------------|---------------------------------------------------------------------|
| `-o file`   | output file, `-` for standard output                                |
| `-l num`    | play the song `num` times in total, `inf` for endless (needs `-t`); default: once, no loop |
| `-t sec`    | convert only `sec` seconds of the song                              |
| `-f sec`    | fade out over `sec` seconds (after the last loop or at the `-t` limit) |
| `-a val`    | amplification, 0–100 (default 50)                                   |
| `-p val`    | panning separation, 0–100 (default 50, 100 = full separation)       |
| `-r mode`   | ramping: 0 none, 1 standard, 2 sensitive (default)                  |
| `-m mode`   | MOD mode: 0 ProTracker (default), 1 FastTracker                     |
| `-s mode`   | surround: 0 disabled (default), 1 standard, 2 extended              |
| `-L preset` | LAME preset: 0 standard (default), 1 extreme                        |
| `-q`        | quiet: print only errors                                            |
| `-V`        | print version and exit                                              |
| `-h`        | show help                                                           |

Progress and status messages go to stderr, so stdout carries only MP3 data
when you use `-o -`.

## Examples

Convert a whole module:

```sh
mod2mp3 -o song.mp3 song.xm
```

Use the higher-quality LAME preset:

```sh
mod2mp3 -L 1 -o song.mp3 song.it
```

Play the song twice, then fade out over 10 seconds:

```sh
mod2mp3 -l 2 -f 10 -o song.mp3 song.xm
```

Render the first 60 seconds with a 5-second fade-out:

```sh
mod2mp3 -t 60 -f 5 -o preview.mp3 song.mod
```

Loop forever, but stop after 5 minutes with a fade-out (handy for
background music):

```sh
mod2mp3 -l inf -t 300 -f 15 -o loop.mp3 song.s3m
```

Write to stdout quietly and pipe into a player:

```sh
mod2mp3 -q -o - song.xm | mpv -
```

When writing to stdout, the program can't fill in the MP3's VBR header
afterwards, so some players may show the wrong duration.
