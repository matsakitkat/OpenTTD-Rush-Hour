# OpenTTD Rush Hour

**[Download v1.0.1 (Windows x64 ZIP)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-v1.0.1-Windows-x64.zip)**

Extract the entire ZIP and double-click `openttd.exe`. OpenGFX 7.1 is included, so you can start playing without a separate build or base graphics download.

### Showcase

https://github.com/user-attachments/assets/cdfa9825-7139-4286-98ca-67789de4e51d

[Download MP4](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-Showcase-Updated-EN-KO.mp4)

OpenTTD Rush Hour is based on [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) (JGRPP) 0.73.5. Huge thanks to JGR and everyone who has contributed to JGRPP and OpenTTD. I have a great deal of respect for the years of work that went into both projects and made this one possible.

For a long time, I wanted more ways to build and run transport networks in dense OpenTTD cities, especially where there is little room at street level for new rail lines. Rush Hour adds the tools I had been wishing for, starting with curved railway tunnels, curved railway bridges, and underground stations.

## Features

### New in 1.0.1

- **Diagonal platforms.** In the railway station tool, drag over existing diagonal track on flat land to add platforms on both sides. The roof option adds a glass canopy. Connect diagonal pieces to conventional platforms of the same station to form a continuous platform for stopping, loading, and signal reservations.
- **Smoother curved tunnel and bridge movement.** Trains stay aligned as they pass through consecutive corner pieces.

### Core features

- **Curved railway tunnels.** Select the railway tunnel tool, Ctrl-click the entrance slope, then click the exit slope.
- **Curved railway bridges.** Select the railway bridge tool, Ctrl-click one bridge head, then click the other and choose a bridge type.
- **Underground stations.** Build beneath developed areas and connect the platforms to your railway using underground track.

  **Train orders.** For the train to find a route to an underground station, the destination station must also include at least one above-ground rail station tile.

## Build from source

Clone this repository and follow [the build instructions](COMPILING.md) for your platform. The source tree includes the curved bridge graphics and their generation tools.

This is a development version. Back up existing saves before testing, and use the same Rush Hour build for multiplayer.

## Credits and license

Rush Hour builds on [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) and [OpenTTD](https://github.com/OpenTTD/OpenTTD). The curved bridge graphics use artwork derived from OpenGFX 7.1. See [COPYING.md](COPYING.md) for the project's GNU General Public License terms and [CREDITS.md](CREDITS.md) for upstream credits.
