# OpenTTD Rush Hour

[English](README.md) · **한국어**

**[v1.0.1 다운로드 (Windows 64비트 ZIP)](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-v1.0.1-Windows-x64.zip)**

ZIP을 통째로 풀고 `openttd.exe`를 더블클릭하세요. OpenGFX 7.1이 포함되어 있어 별도 빌드나 기본 그래픽 다운로드 없이 실행할 수 있습니다.

### 소개 영상

https://github.com/user-attachments/assets/cdfa9825-7139-4286-98ca-67789de4e51d

[MP4 다운로드](https://github.com/matsakitkat/OpenTTD-Rush-Hour/releases/download/v1.0.1/OpenTTD-Rush-Hour-Showcase-Updated-EN-KO.mp4)

OpenTTD Rush Hour는 [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches) (JGRPP) 0.73.5를 기반으로 합니다. 오랜 시간 두 프로젝트를 만들어 온 JGR과 JGRPP·OpenTTD의 모든 기여자에게 존경과 감사를 전합니다.

건물이 빽빽해 새 철도를 놓을 공간이 부족한 대도시에서 교통망을 건설하고 운영할 수 있는 기능을 오래전부터 원했습니다. Rush Hour는 곡선 철도 터널과 교량, 지하역부터 그 기능들을 추가합니다.

## 기능

### v1.0.1의 새 기능

- **대각선 승강장.** 철도역 건설 도구로 평지의 기존 대각선 선로를 드래그하면 선로 양쪽에 승강장이 생깁니다. 지붕 옵션을 켜면 유리 지붕이 추가됩니다. 같은 역의 일반 승강장에 이어 붙이면 열차 정차, 승하차, 신호 예약에 하나의 연속 승강장으로 반영됩니다.
- **곡선 터널·교량 주행 개선.** 열차가 연속된 코너를 지날 때 차량들이 같은 주행선을 따라갑니다.

### 기본 기능

- **곡선 철도 터널.** 철도 터널 도구를 선택하고 입구 사면을 Ctrl 키를 누른 채 클릭한 뒤 출구 사면을 클릭하세요.
- **곡선 철도 교량.** 철도 교량 도구를 선택하고 한쪽 교대 타일을 Ctrl 키를 누른 채 클릭한 뒤 반대쪽을 클릭하고 교량 종류를 고르세요.
- **지하역.** 건물과 도로 아래에 승강장을 짓고 지하 선로로 철도망에 연결할 수 있습니다.

## 소스에서 빌드

이 저장소를 복제한 뒤 운영체제별 [빌드 안내](COMPILING.md)를 따르세요. 소스에는 곡선 교량 그래픽과 생성 도구가 포함되어 있습니다.

개발 중인 버전입니다. 테스트 전에 기존 세이브를 백업하고, 멀티플레이에서는 참가자 모두 같은 Rush Hour 빌드를 사용하세요.

## 크레딧 및 라이선스

Rush Hour는 [JGR's Patch Pack](https://github.com/JGRennison/OpenTTD-patches)과 [OpenTTD](https://github.com/OpenTTD/OpenTTD)를 바탕으로 합니다. 곡선 교량 그래픽은 OpenGFX 7.1의 이미지를 바탕으로 제작했습니다. GNU 일반 공중 사용 허가서의 조건은 [COPYING.md](COPYING.md), 원본 프로젝트의 기여자 목록은 [CREDITS.md](CREDITS.md)에서 확인할 수 있습니다.
