# OpenTTD Rush Hour

**[Download ZIP (Windows x64)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.0/OpenTTD-Rush-Hour-Windows-x64.zip)**

Extract the entire ZIP and double-click `openttd.exe`. OpenGFX 7.1 is included, so you can start playing without a separate build or base graphics download.

### Showcase · 소개 영상

[![Watch the OpenTTD Rush Hour showcase with English and Korean captions](docs/rush-hour/showcase.jpg)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.0/OpenTTD-Rush-Hour-Showcase-EN-KO.mp4)

[Watch the video · 영상 보기 (EN / 한국어)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.0/OpenTTD-Rush-Hour-Showcase-EN-KO.mp4)

OpenTTD Rush Hour is based on [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) (JGRPP) 0.73.5. Huge thanks to JGR and everyone who has contributed to JGRPP and OpenTTD. I have a great deal of respect for the years of work that went into both projects and made this one possible.

For a long time, I wanted more ways to build and run transport networks in dense OpenTTD cities, especially where there is little room at street level for new rail lines. Rush Hour adds the tools I had been wishing for, starting with curved railway tunnels, curved railway bridges, and underground stations.

## Features

- **Curved railway tunnels.** Select the railway tunnel tool, Ctrl-click the entrance slope, then click the exit slope.
- **Curved railway bridges.** Select the railway bridge tool, Ctrl-click one bridge head, then click the other and choose a bridge type.
- **Underground stations.** Build beneath developed areas and connect the platforms to your railway using underground track.

  **Train orders.** For the train to find a route to an underground station, the destination station must also include at least one above-ground rail station tile.

  **열차 행선지 설정.** 지하역만으로는 열차가 경로를 찾을 수 없습니다. 지하 승강장과 같은 역에 지상 철도역 타일을 최소 1칸 포함한 뒤, 그 역을 행선지로 지정하세요.

## Build from source

Clone this repository and follow [the build instructions](COMPILING.md) for your platform. The source tree includes the curved bridge graphics and their generation tools.

This is a development version. Back up existing saves before testing, and use the same Rush Hour build for multiplayer.

## Credits and license

Rush Hour builds on [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) and [OpenTTD](https://github.com/OpenTTD/OpenTTD). The curved bridge graphics use artwork derived from OpenGFX 7.1. See [COPYING.md](COPYING.md) for the project's GNU General Public License terms and [CREDITS.md](CREDITS.md) for upstream credits.
