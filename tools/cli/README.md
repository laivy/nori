# nori CLI

AI가 `.nori` resource를 조회·편집·변환할 때 사용하는 전용 CLI 도구입니다.
한 번의 프로세스 실행에서 표준 입력의 UTF-8 JSON 객체 하나를 EOF까지 읽고, 표준 출력으로 JSON 응답 하나를 반환합니다.

## 요청

```json
{
  "method": "get",
  "params": {
    "path": "sample.nori::player/name"
  }
}
```

`params`는 object만 허용합니다. 각 method에 정의되지 않은 `params` 필드는 `invalid_argument`로 처리합니다.

## 응답

성공:

```json
{
  "result": {
    "type": "string",
    "value": "hero"
  }
}
```

출력이 없는 명령의 성공:

```json
{
  "result": null
}
```

실패:

```json
{
  "error": {
    "code": "not_found"
  }
}
```

추가 진단이 있는 실패:

```json
{
  "error": {
    "code": "invalid_format",
    "data": {
      "diagnostics": "model.fbx: failed to parse mesh"
    }
  }
}
```

오류 `code`는 문자열이며, 추가 진단이 있을 때만 `data`를 포함합니다. 진단 문자열의 잘못된 UTF-8 바이트는 대체 문자로 출력합니다.
CLI가 처리한 성공과 실패는 각각 JSON 응답 하나를 표준 출력에 기록합니다. 성공은 종료 코드 `0`, 실패는 non-zero를 사용합니다. 리소스 초기화 실패는 진단이 포함된 `internal_error`를 반환합니다. 표준 오류는 런타임이나 외부 라이브러리에서 발생하는 비프로토콜 진단에 사용될 수 있습니다.
응답 JSON object의 property 순서는 method별 schema에 고정합니다. resource 표현은 `type`을 먼저 출력하고 `value` 또는 metadata를 뒤에 출력하며, `tree` node는 `name`, resource 표현, `children` 또는 `truncated` 순서를 사용합니다. `children` 배열 자체는 resource의 sibling 순서를 유지합니다.
CLI는 JSON 구조와 필드 형식만 검증하고 resource의 경로·관계·충돌 유효성은 별도로 재검증하지 않습니다. resource 관련 실패는 Nori 모듈의 오류를 CLI 프로토콜 오류 코드로 변환합니다. `get`, `tree`, `diff`에서 리소스를 찾은 뒤 값을 읽는 데 실패한 경우에도 같은 방식으로 JSON 오류 응답을 반환합니다.

## Method

| method | params |
| --- | --- |
| `tree` | `path`, `depth?` |
| `get` | `path` |
| `exists` | `path` |
| `diff` | `before`, `after` |
| `set` | `path`, `type`, `value?` |
| `import` | `type`, `path`, `source`, `format?`, `quality?` |
| `copy` | `source`, `destination` |
| `move` | `source`, `destination` |
| `rename` | `path`, `name` |
| `reorder` | `path`, `position` |
| `del` | `path` |

## 데이터 타입

`set`은 `empty`, `bool`, `int32`, `int64`, `float`, `string`을 지원합니다. `empty`는 `value`를 사용하지 않습니다.
`image`, `binary`는 `import`로 생성합니다.

`get`에서 `image`는 `format`, `width`, `height`, `mip_levels`, `binary`는 `size` metadata만 반환합니다.

## tree

`depth: 0`은 target의 child를 확장하지 않고, `depth: 1`은 직접 child까지 확장합니다. `depth`를 생략하면 깊이 제한이 없습니다. 실제 child가 있지만 depth 제한으로 생략된 node에는 `truncated: true`가 포함됩니다. `.nori` document를 조회하면 document 자체 표현 없이 `children`을 반환하고, 특정 resource를 조회하면 해당 resource 자신의 `name`, resource 표현과 `children` 또는 `truncated`를 포함한 node 전체를 반환합니다. 출력되는 `children` 배열은 resource의 sibling 순서를 유지합니다.

## diff

두 resource의 상대 순서를 유지한 child는 제외하고 순서를 깨뜨린 child만 `reorder`로 보고합니다. 단일 이동은 항목 하나만 출력됩니다.

## import

`type`은 `binary`, `image`, `model`, `shader`를 지원합니다.

- Windows와 Linux 모두 PNG, DDS, TGA 이미지 입력을 지원합니다. FBX의 외부·내장 텍스처에도 같은 형식이 적용됩니다.
- Windows x64와 Linux x86-64에서 DXC v1.9.2609로 HLSL 셰이더를 DXIL로 컴파일합니다. 셰이더 cooking 시에만 DXC를 동적으로 로드합니다. 기본 검색 경로에 없으면 `NORI_DXC_PATH` 환경 변수에 DXCompiler 파일의 절대 경로를 지정합니다. Linux용 DXC는 glibc 2.38 이상과 시스템 `libz.so.1`이 필요합니다.
- `image.format`: `rgba8`, `bc5`, `bc7`, `bc7-srgb`, 기본값 `rgba8`
- `image/model.quality`: `quick`, `normal`, 기본값 `quick`
- `format`은 image에서만 사용
- `quality`는 image와 model에서만 사용

## move 오류

서로 다른 document 사이의 이동은 대상 document를 먼저 저장한 뒤 원본을 저장합니다. 대상 저장 후 원본 저장에 실패하면 `partial_failure`를 반환합니다. 이 경우 대상에는 이동 결과가 저장되었지만 원본에도 항목이 남아 있을 수 있으므로 두 document를 확인한 후 복구해야 합니다.

## 오류 코드

- `invalid_request`
- `unknown_method`
- `invalid_argument`
- `not_found`
- `already_exists`
- `type_mismatch`
- `io_error`
- `partial_failure`
- `invalid_format`
- `unsupported_format`
- `unsupported_platform`
- `internal_error`
