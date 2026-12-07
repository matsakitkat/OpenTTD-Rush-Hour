# OpenTTD Rush Hour

**[Download v1.0.1 (Windows x64 ZIP)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-v1.0.1-Windows-x64.zip)**

Extract the entire ZIP and double-click `openttd.exe`. OpenGFX 7.1 is included, so you can start playing without a separate build or base graphics download.

### Showcase · 소개 영상

https://github.com/user-attachments/assets/cdfa9825-7139-4286-98ca-67789de4e51d

[Download MP4 · 영상 다운로드](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-Showcase-Updated-EN-KO.mp4)

OpenTTD Rush Hour is based on [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) (JGRPP) 0.73.5. Huge thanks to JGR and everyone who has contributed to JGRPP and OpenTTD. I have a great deal of respect for the years of work that went into both projects and made this one possible.

For a long time, I wanted more ways to build and run transport networks in dense OpenTTD cities, especially where there is little room at street level for new rail lines. Rush Hour adds the tools I had been wishing for, starting with curved railway tunnels, curved railway bridges, and underground stations.

## Features

### New in 1.0.1 · 추가 기능

- **Diagonal platforms.** In the railway station tool, drag over existing diagonal track on flat land to add platforms on both sides. The roof option adds a glass canopy. Connect diagonal pieces to conventional platforms of the same station to form a continuous platform for stopping, loading, and signal reservations.
- **Smoother curved tunnel and bridge movement.** Trains stay aligned as they pass through consecutive corner pieces.
- **대각선 승강장.** 철도역 도구로 평지의 기존 대각선 선로를 드래그하면 양쪽에 승강장이 생깁니다. 지붕을 선택할 수 있으며, 같은 역의 일반 승강장에 이어 붙이면 정차·승하차·신호 예약에 연속 승강장으로 반영됩니다.
- **곡선 터널·교량 주행 개선.** 열차가 연속된 코너를 지날 때 차량이 같은 주행선을 따라갑니다.

### Core features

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
