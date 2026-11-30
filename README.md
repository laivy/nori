# nori

[![build](https://github.com/laivy/nori/actions/workflows/build.yml/badge.svg)](https://github.com/laivy/nori/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/laivy/nori?display_name=tag)](https://github.com/laivy/nori/releases)

게임 개발에 필요한 정적 라이브러리 모음

## 모듈

| 모듈       | 기능                                                                         |
|------------|------------------------------------------------------------------------------|
| `core`     | 핸들, 자료구조, 타입 시스템, 이벤트, 인코딩, 해시, 타이머                     |
| `math`     | 벡터, 행렬, 쿼터니언, TRS 및 수학 연산                                       |
| `resource` | 리소스 트리, 경로, 핸들, 직렬화                                              |
| `asset`    | 이미지, 모델, 셰이더와 바이너리 에셋 cooking                                 |
| `graphics` | DirectX 12 렌더링, 선택적 Dear ImGui 연동                                    |

애플리케이션 실행 루프, 윈도우 및 입력 관리는 제공하지 않는다. 실행 흐름과 플랫폼 기능은 사용자가 관리한다.

`core`와 `math`는 서로 독립적이다. `resource`는 두 모듈에 의존하고 `asset`, `graphics`는 `core`, `math`, `resource`에 의존한다. `NORI_BUILD_MATH`로 수학 모듈을 선택하며, `resource`를 활성화하면 `math`도 활성화된다.

## 수학 API

`nori::math`의 수학 타입은 public 데이터 멤버를 가진 값 타입이며 수학 연산은 비멤버 함수로 제공한다. 산술·비교 연산자는 일반적인 C++ 관례를 따른다.

- `nori::math::length(v)`, `nori::math::length_squared(v)`, `nori::math::normalize(v)`, `nori::math::dot(a, b)`, `nori::math::cross(a, b)`
- `quat{axis, radians}`, `quat{euler_angles}`, `quat{from, to}`: 회전 생성
- `rotate(q, v)`, `inverse(q)`, `nlerp(a, b, t)`, `slerp(a, b, t)`: 쿼터니언 연산
- `to_mat4(q)`, `to_quat(m)`, `to_euler(q)`, `to_mat4(pose)`: 표현 변환
- `mat4::identity`, `quat::identity`, `transform::identity`: 단위값

행렬은 row-major 및 row-vector 규칙을 유지한다. 쿼터니언은 x, y, z, w 순서이며 Hamilton product는 우측 회전을 먼저 적용한다. Euler 각도는 radian 단위의 고정축 X → Y → Z 회전이다. 회전 연산은 단위 쿼터니언을 입력받는다.

## 요구 사항

- CMake 4.2 이상
- C++23

| 플랫폼  | 운영체제             | 컴파일러 |
|---------|----------------------|----------|
| Windows | Windows 10 1803 이상 | MSVC     |
| Linux   | Linux                | GCC      |

## 라이선스

[MIT License](LICENSE)
