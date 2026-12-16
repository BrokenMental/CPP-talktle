# Talktle · 알려줘, 거북목!

시간이 지나면 톡틀이가 등껍질 오른쪽에서 고개를 내민다. 목을 쭉 뻗고 말을 걸면 잠깐 자세를 돌아보고 톡틀이를 클릭한다. 웹캠 없이 경과 시간만 사용한다.

| 시작 | 25% | 50% | 75% | 알림 |
| --- | --- | --- | --- | --- |
| ![등껍질](docs/stage-0.png) | ![얼굴을 살짝 내민 모습](docs/stage-1.png) | ![얼굴](docs/stage-2.png) | ![고개](docs/stage-3.png) | ![목과 말풍선](docs/stage-4.png) |

## 네이티브 실행

C++17 공통 타이머와 Windows Win32/GDI+, macOS AppKit 창을 사용한다. 실행에 Node.js나 Electron이 필요하지 않다. [81단계 PNG](assets/talktle.png)를 9×9로 나누어 프레임이 바뀔 때만 다시 그린다. 기본 20분 주기에서는 15초 간격이며, 클릭할 때 약 280ms 동안 역순으로 빠르게 접힌다. 정지 상태의 눈 깜빡임과 등껍질 흔들림은 생략했다.

### Windows x64

[LLVM-MinGW 20261202](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202)의 llvm-mingw-20261202-ucrt-x86_64.zip을 .build 아래에 풀거나 LLVM-MinGW의 bin을 PATH에 둔다. 프로젝트 루트에서 PowerShell 7로 실행한다.

```powershell
.\build.ps1
.\.build\Talktle\Talktle.exe
```

이미 빌드했다면 .build\Talktle 안의 Talktle.exe를 열면 된다. 같은 폴더의 talktle.png를 함께 유지한다. 기존 Electron 앱을 열었다면 먼저 트레이에서 종료한다.

### macOS

Xcode Command Line Tools가 있는 Mac에서 다음 명령을 사용한다. macOS용 코드는 아직 Mac에서 검증하지 않았다.

```sh
sh build-mac.sh
open .build/Talktle.app
```

## 사용법

- 실행하면 거북이는 화면에 보이고 앱 아이콘은 Windows 알림 영역이나 macOS 메뉴 막대에만 표시된다. 작업 표시줄과 Dock에는 Talktle 아이콘을 띄우지 않는다. 종료하려면 등껍질 메뉴에서 **Talktle 종료**를 선택한다.
- 처음에는 화면 오른쪽 아래에 별 무늬 등껍질만 보인다. 주기의 첫 5%가 지나면 안에 숨은 톡틀이가 조금씩 오른쪽으로 움직여 얼굴을 내밀고 목을 뻗는다. 드래그하면 위치가 바뀌고 클릭하면 목이 들어가면서 주기가 처음부터 시작된다.
- 거북이를 우클릭하거나 Windows 알림 영역 또는 Mac 메뉴 막대의 등껍질 메뉴를 연다. **알림 주기 → 20초 체험**으로 먼저 확인한 뒤 원하는 분 단위로 되돌린다. 기본은 20분이며 주기를 바꾸면 타이머가 초기화된다.
- 기본은 항상 위, 불투명도 100%, 클릭 가능이다. 주기와 표시 설정은 Windows의 `%APPDATA%\talktle\talktle.json` 또는 macOS의 `~/Library/Application Support/talktle/talktle.json`에 저장된다. 위치와 경과 시간은 종료 시 초기화된다.
- 클릭 통과를 켜면 알림 7초 후 자동으로 다시 시작한다. 해제할 때는 트레이 메뉴를 사용한다. 일반 모드는 클릭까지 기다린다.
- 창 크기는 120×135이다. 클릭 가능 모드에서는 투명한 여백도 마우스 입력을 받을 수 있다. 화면 자동 이동은 아직 지원하지 않는다.

## 검사와 개발 도구

- 두 빌드 스크립트는 native/test.cpp의 주기별 경계, 클릭, 자동 복귀와 설정 저장 검사를 먼저 수행한다.
- Windows에서 `.\.build\Talktle\Talktle.exe --smoke`는 별도 설정으로 창과 트레이 생성, 표시 옵션과 클릭을 검사한다. `--realtime`은 20초 체험과 7초 후 자동 초기화까지 검사한 뒤 종료한다. 두 검사는 성공 시 종료 코드 0을 반환한다.
- 두 Windows 검사에서는 등껍질 뒤에 테스트 버튼을 잠시 띄운다. 클릭 통과를 켰다 끌 때 같은 좌표에서 선택되는 창이 톡틀이 → 버튼 → 톡틀이 순으로 바뀌는지 확인한다. 다른 창이 이 지점을 가리면 검사에 실패할 수 있다(종료 코드 13).

### Windows 수동 확인

1. 기존 설정을 기록하고 메모장 위로 톡틀이를 옮긴다. 작업 표시줄에 앱 버튼이 없는지 확인한다.
2. 트레이에서 클릭 통과를 켜고 등껍질 위를 클릭해 메모장의 입력 위치가 바뀌는지 확인한다. 트레이에서 종료하고 다시 실행해 클릭 통과와 표시 설정이 유지되는지 확인한다.
3. 트레이에서 클릭 통과를 끄고 거북이 클릭으로 타이머가 초기화되는지 확인한다. 항상 위를 껐다 켜며 메모장과의 표시 순서를 확인한다.
4. 20초 체험 중 메모장에 계속 입력해 알림 시점에도 입력이 유지되는지 확인한다. 검사가 끝나면 기존 설정을 복원한다.

### Electron 개발 도구와 성능 비교

- 기존 SVG 편집과 성능 비교에만 Electron을 사용한다. Node.js 22.12 이상에서 `npm ci` 후 `npm run electron`으로 비교 버전을 연다. `npm run sprites`는 현재 SVG로 assets/talktle.png를 다시 만든다. PNG 변경 후에는 네이티브 앱을 다시 빌드한다.
- `npm start`는 빌드된 네이티브 앱을 연다. `npm run check`, `npm test`, `npm run smoke`는 기존 Electron 도구의 검사다.
- Windows의 `.\tools\compare.ps1`은 두 버전을 순차 실행해 앱별 5초 예열 후 약 15초 동안 전용 메모리, 작업 집합과 CPU를 비교한다. [측정 결과와 한계](todo_logs/todo_log_2026-12-15.md#네이티브-전환과-유휴-측정)를 참고한다.

[프로젝트 지침](AGENTS.md) · [검증 상태 및 후속 작업](TODO.md)
