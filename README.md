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
- 벡터의 곱셈·나눗셈은 성분별 연산이며 `distance`, `distance_squared`, `lerp`, `min`, `max`, `clamp`, `abs`는 `vec2`, `vec3`, `vec4`에 제공한다. `reflect`, `project`는 `vec2`, `vec3`에 제공한다.
- `determinant(m)`, `inverse(m)`: 일반 4×4 행렬 연산. 유한한 행렬을 입력받으며 중간 연산과 결과는 `float` 표현 범위여야 한다. 역행렬은 단정밀도에서 수치적으로 가역인 행렬을 입력받는다.
- `translation_matrix`, `scale_matrix`, `look_at`, `look_to`: 변환·뷰 행렬 생성
- `perspective_fov`, `perspective`, `perspective_off_center`, `orthographic`, `orthographic_off_center`: 투영 행렬 생성
- `transform_point`, `transform_direction`, `project_point`, `transform_normal`: 위치, 방향, 원근 나눗셈, 법선 변환
- `lerp(a, b, t)`: TRS의 위치·스케일 선형 보간 및 회전 SLERP (`t`는 [0, 1])
- `to_transform(m)`: TRS 분해, 실패 시 `std::nullopt`
- `quat{axis, radians}`, `quat{euler_angles}`, `quat{from, to}`: 회전 생성
- `rotate(q, v)`, `inverse(q)`, `nlerp(a, b, t)`, `slerp(a, b, t)`: 쿼터니언 연산
- `to_mat4(q)`, `to_quat(m)`, `to_euler(q)`, `to_mat4(pose)`: 표현 변환
- `mat4::identity`, `quat::identity`, `transform::identity`: 단위값

행렬은 row-major 및 row-vector 규칙을 유지한다. 쿼터니언은 x, y, z, w 순서이며 Hamilton product는 우측 회전을 먼저 적용한다. Euler 각도는 radian 단위의 고정축 X → Y → Z 회전이다. 회전 연산은 단위 쿼터니언을 입력받는다.

뷰·투영 행렬은 left-handed, NDC 깊이 [0, 1] 규약을 사용한다. `near_z`는 깊이 0, `far_z`는 깊이 1로 매핑한다. 두 값을 반대로 전달하면 Reverse-Z를 구성할 수 있다. 폭·높이 또는 off-center 경계는 원근 투영의 경우 인자로 전달한 `near_z` 평면 기준이며, Reverse-Z에서도 동일하다.

`transform_point`와 `transform_direction`은 affine 행렬 또는 TRS를 입력받으며 원근 나눗셈은 `project_point`에서만 수행한다. `transform_normal`은 가역 affine 행렬의 선형 성분에 역전치를 적용하며 결과를 정규화하지 않는다.

`to_transform`은 유한한 affine 행렬만 지원하며 영 스케일, `float` 범위를 벗어나는 스케일, 전단 및 원근 성분을 거절한다. 정규화한 회전 기저의 축 간 내적 절댓값 및 재구성한 회전 기저와의 성분별 절대 오차 허용치는 1e-5이다. 음의 determinant는 X축 스케일에 부호를 배정하므로 원본 TRS가 유일하게 복원되는 것은 아니다.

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
