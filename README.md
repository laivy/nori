# nori

[![build](https://github.com/laivy/nori/actions/workflows/build.yml/badge.svg)](https://github.com/laivy/nori/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/laivy/nori?display_name=tag)](https://github.com/laivy/nori/releases)

게임 개발을 위한 C++23 라이브러리

## 모듈

| 모듈          | 기능                                                                                    |
|---------------|-----------------------------------------------------------------------------------------|
| `application` | Windows·Linux 실행 루프, 프레임 제한, 고정 업데이트                                     |
| `asset`       | 이미지, 오디오, 모델, 셰이더와 바이너리 에셋 cooking                                    |
| `audio`       | Windows·Linux 오디오 재생, 스트리밍, 계층형 믹싱 버스, 3D 공간 음향                     |
| `core`        | 핸들, 자료구조, 타입 시스템, 이벤트, 인코딩, 해시, 타이머, 프레임·고정 틱 시간           |
| `ecs`         | 엔티티, 컴포넌트, 시스템 스케줄링                                                       |
| `graphics`    | Windows 전용 DirectX 12 렌더링·컴퓨트, 2D 그리기, 좌표 변환, 선택적 Dear ImGui 연동     |
| `math`        | 정수·단정밀도·배정밀도 벡터, 행렬, 쿼터니언, TRS, 곡선, 난수, 이징, Perlin 노이즈, 교차·접촉·레이캐스트·스윕 |
| `platform`    | Windows·Linux 경로·콘솔·종료 이벤트, Windows 창·디스플레이·입력·커서·클립보드           |
| `resource`    | 리소스 트리, 경로, 핸들, 직렬화                                                         |

## 요구 사항

- CMake 4.5 이상
- C++23
- Ninja

| 플랫폼  | 운영체제             | 컴파일러            |
|---------|----------------------|---------------------|
| Windows | Windows 10 1803 이상 | MSVC 14.5 (VS 2026) |
| Linux   | Linux                | GCC 16              |

## 빌드

```sh
# Windows
cmake --workflow --preset windows-dev
cmake --workflow --preset windows-verify

# Linux
cmake --workflow --preset linux-dev
cmake --workflow --preset linux-verify
```

## 라이선스

[MIT License](LICENSE)
