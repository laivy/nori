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

애플리케이션 실행 루프, 윈도우 및 입력 관리는 제공하지 않는다. 실행 흐름과 플랫폼 기능은 사용자가 관리한다.

## 빌드 및 사용

지원 플랫폼의 모든 모듈을 하나의 정적 라이브러리 `nori.lib` (Windows) 또는 `libnori.a` (Linux)로 빌드한다. 모듈별 네임스페이스 및 공개 헤더는 유지한다. `graphics`는 Windows에서만 포함된다.

```cmake
find_package(nori REQUIRED)
target_link_libraries(game PRIVATE nori::nori)
```

Windows에서 `NORI_ENABLE_IMGUI=ON`이면 Dear ImGui 및 연동 기능을 별도 정적 라이브러리 `nori_imgui.lib`로 빌드한다. 본체에는 ImGui 의존성이 없다.

```cmake
find_package(nori REQUIRED COMPONENTS imgui)
target_link_libraries(game PRIVATE nori::graphics::imgui)
```

`NORI_BUILD_CLI`, `NORI_BUILD_TESTS`, `NORI_INSTALL` 옵션으로 도구, 테스트 및 설치를 구성한다. DirectXTex 및 DirectX-Headers 등 외부 정적 라이브러리는 CMake 타깃을 통해 연결한다.

### 셰이더 cooking

graphics 내부 셰이더는 빌드 시 DXC로 컴파일한다. `nori::asset::cook_shader()`는 호출 시 DXCompiler를 동적으로 로드한다. FBX·이미지 cooking 및 이미 변환된 셰이더를 사용하는 프로그램에는 DXC 동적 라이브러리가 필요하지 않다.

Windows에서는 실행 파일 디렉터리 및 시스템 디렉터리에서 `dxcompiler.dll`을 찾고, Linux에서는 동적 로더의 라이브러리 검색 경로에서 `libdxcompiler.so`를 찾는다. `NORI_DXC_PATH` 환경 변수에 DXCompiler 파일의 절대 경로를 지정하면 해당 파일만 시도한다. 고정된 DXC 버전은 내부 validator를 사용하므로 별도의 `dxil.dll` 또는 `libdxil.so`는 배포하지 않는다. 로드 실패 시 `error_code::unsupported_platform` 및 진단 문자열을 반환한다.

설치 패키지는 `dxcompiler.dll`을 Windows의 `bin`, `libdxcompiler.so`를 Linux의 `lib`에 제공한다. 일반 게임 배포 시 DXC 파일을 제외할 수 있다. 설치된 CLI는 패키지 내 라이브러리를 사용할 수 있도록 구성한다.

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

배포 패키지의 `THIRD_PARTY_NOTICES.txt`에는 포함된 외부 의존성의 라이선스 및 고지가 수록된다. 공식 배포 패키지는 `README.md`, `LICENSE`, `THIRD_PARTY_NOTICES.txt`를 최상위에 제공한다.
