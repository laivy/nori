# nori

[![build](https://github.com/laivy/nori/actions/workflows/build.yml/badge.svg)](https://github.com/laivy/nori/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/laivy/nori?display_name=tag)](https://github.com/laivy/nori/releases)

게임 개발에 필요한 정적 라이브러리

## 모듈

| 모듈       | 기능                                                                         |
|------------|------------------------------------------------------------------------------|
| `core`     | 핸들, 자료구조, 타입 시스템, 이벤트, 인코딩, 해시, 타이머                     |
| `math`     | 벡터, 행렬, 쿼터니언, TRS 및 수학 연산                                       |
| `resource` | 리소스 트리, 경로, 핸들, 직렬화                                              |
| `asset`    | 이미지, 모델, 셰이더와 바이너리 에셋 cooking                                 |
| `graphics` | DirectX 12 렌더링, 선택적 Dear ImGui 연동                                    |
| `ecs`      | 엔티티, 컴포넌트, 시스템 스케줄링                                            |

## 요구 사항

- CMake 4.5 이상
- C++23

| 플랫폼  | 운영체제             | 컴파일러 |
|---------|----------------------|----------|
| Windows | Windows 10 1803 이상 | MSVC     |
| Linux   | Linux                | GCC      |

## 라이선스

[MIT License](LICENSE)
