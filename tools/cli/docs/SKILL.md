---
name: nori
description: "Inspect, edit, diff, reorganize, and cook `.nori` resource files using the bundled `nori` JSON CLI (`tree`, `get`, `exists`, `diff`, `set`, `import`, `copy`, `move`, `rename`, `reorder`, `del`, `batch`). Use when reading or modifying `.nori` documents, or cooking/importing PNG, JPEG, WAV, MP3, FLAC, GLB, glTF, HLSL, or binary assets into `.nori` format."
license: MIT
compatibility: "Windows x64 or Linux x86-64. Linux shader cooking requires glibc 2.38+ and libz.so.1."
---

# nori CLI

JSON-over-stdin/stdout CLI for inspecting, editing, diffing, and cooking `.nori` resource files.
Each invocation reads one UTF-8 JSON request object from stdin until EOF and writes one JSON response object to stdout (exit code `0` on success, non-zero on error).

## Workflow

1. **Inspect first**: Check document structure and values with `tree` (using `depth` for large files), `exists`, or `get` before editing.
2. **Batch related edits**: Combine multiple mutations into a single `batch` request instead of repeated invocations. If any operation fails, no files are modified.
3. **Verify results**: Re-check modified paths with `tree`, `get`, or `diff` after mutations.
4. **Handle failures**:
   - On `partial_failure`, do not retry or overwrite files automatically; report every `file` and `backup` path from `error.data.recovery` to the user.
   - If shader `import` fails to load DXC, verify the bundled `scripts/` library or set `NORI_DXC_PATH` to the absolute path of `dxcompiler.dll` / `libdxcompiler.so`.

## Invocation

Run the bundled binary relative to `<skill-dir>` (the directory containing this `SKILL.md`):

| Platform | Binary Path |
| --- | --- |
| Windows x64 | `scripts/nori.exe` |
| Linux x64 | `scripts/nori` |

- `dxcompiler.dll` / `libdxcompiler.so` in `scripts/` is loaded automatically during shader cooking.
- When no bundled binary is present (e.g., running from a source checkout), invoke `nori` from `PATH`.

PowerShell (`pwsh`):

```powershell
$OutputEncoding = [System.Text.UTF8Encoding]::new($false)
'{"method":"get","params":{"path":"sample.nori::player/name"}}' | & "<skill-dir>/scripts/nori.exe"
```

Bash:

```bash
"<skill-dir>/scripts/nori" <<'EOF'
{"method":"get","params":{"path":"sample.nori::player/name"}}
EOF
```

## Paths

- **Document root**: `<file>.nori` (e.g., `sample.nori`)
- **Resource path**: `<file>.nori::<subpath>` (e.g., `sample.nori::player/name`, `/` hierarchy separator)
- `set`, `import`, and `copy`/`move` `destination` automatically create missing `.nori` documents and intermediate `empty` nodes.
- Passing a document root (`sample.nori`) to `del` deletes the `.nori` file itself.

## Request and Response

A request object must have exactly two keys: `method` (string) and `params` (object). Unknown `params` fields return `invalid_argument`.

```json
{"method": "get", "params": {"path": "sample.nori::player/name"}}
```

- Success (with value): `{"result": {"type": "string", "value": "hero"}}`
- Success (no output): `{"result": null}`
- Error: `{"error": {"code": "not_found"}}`
- Error with diagnostics: `{"error": {"code": "invalid_format", "data": {"diagnostics": "model.glb: failed to parse mesh"}}}`

`error.data` is present only when additional diagnostics or failure context exist. `stderr` may contain non-protocol diagnostics from the runtime or external libraries.

## Methods

| method | params (`optional?`) | Notes |
| --- | --- | --- |
| `batch` | `operations` (array of request objects) | Atomic ordered execution; nested `batch` is invalid |
| `tree` | `path`, `depth?` (non-negative integer) | Inspect document or subtree; preserves sibling order |
| `get` | `path` | Read resource value or metadata (fails on document root with `type_mismatch`) |
| `exists` | `path` | Returns `true` or `false` for document root or resource path |
| `diff` | `before`, `after` | Compare two documents or subtrees (`replace`, `reorder`, etc.) |
| `set` | `path`, `type`, `value?` | Create or update primitive/`empty` node (cannot target document root) |
| `import` | `type`, `path`, `source`, `format?`, `quality?` | Cook and store external asset (cannot target document root) |
| `copy` | `source`, `destination` | Copy `source` under **parent path `destination`** (`source` cannot be document root) |
| `move` | `source`, `destination` | Move `source` under **parent path `destination`** (`source` cannot be document root) |
| `rename` | `path`, `name` | Rename resource to a **single-segment name** (no path separators) |
| `reorder` | `path`, `position` (0-based integer) | Move resource to index `position` among siblings |
| `del` | `path` | Delete resource subtree, or delete the `.nori` file when targeting document root |

## Method Details

### batch

```json
{
  "method": "batch",
  "params": {
    "operations": [
      {"method": "set", "params": {"path": "test.nori::example", "type": "string", "value": "hello"}},
      {"method": "del", "params": {"path": "test2.nori::abc"}}
    ]
  }
}
```

- Operations execute sequentially; later reads observe earlier mutations within the same batch.
- On success, `result` is an array of per-operation results (empty array returns `{"result":[]}`).
- On failure, execution stops immediately and no files are modified. `error.data.operation_index` (0-based) and relevant path fields are included.

### set and Data Types

- Supported `set` types: `empty`, `bool`, `int32`, `int64`, `float`, `string`.
- Omit `value` for `empty` (supplying `value` returns `invalid_argument`).
- `image`, `audio`, and `binary` resources can only be created via `import`.
- `get` returns metadata only for `image` (`format`, `width`, `height`, `mip_levels`), `audio` (`format`, `sample_rate`, `channels`, `frame_count`, `size`), and `binary` (`size`).

### tree

- `depth: 0` does not expand children; `depth: 1` expands direct children; omitting `depth` traverses the full subtree.
- Nodes with unexpanded children include `truncated: true`.
- Querying a document root returns `children` (or `truncated`) without node metadata; querying a resource returns `name`, resource fields (`type`, `value`/metadata), and `children` or `truncated`.

### diff

- Reports `reorder` only for children that break relative sibling order (a single moved item produces one `reorder` entry).

### import

Supported `type` values: `audio`, `binary`, `image`, `model`, `shader`.

- **`source` shape (important)**:
  - `audio`, `binary`, `image`, `shader`: file path string (e.g., `"source": "tex.png"`).
  - `model` takes `{"model": "character.glb"}` or `{"model": "character.gltf"}`. The importer extracts all embedded animation clips.
- **Supported inputs**:
  - Audio: WAV, MP3, FLAC (mono or stereo, 1000..200000 Hz) on both Windows and Linux.
  - Images: PNG, JPEG on both Windows and Linux (also applies to external/embedded glTF textures).
  - Shaders: HLSL compiled to DXIL via DXC v1.9.2609 (loaded dynamically only during shader cooking).
- **Options**:
  - `format`:
    - `image`: `rgba8` (default), `bc5`, `bc7`, `bc7-srgb`.
    - `audio` (optional): `pcm-s16`, `pcm-f32`, `mp3`, `flac`. Defaults to native PCM for WAV (`pcm-s16`/`pcm-f32`) and preserves compressed `mp3`/`flac`.
  - `quality` (`image` and `model` only): `quick` (default), `normal`.

## Persistence and Rollback

- Only modified documents are written, and only after the request succeeds. No-op operations (such as moving a node to its current parent) do not rewrite files.
- If committing fails mid-way (e.g., cross-document `move`), already-written files are rolled back in reverse order. Save failures include `error.data.file`; if rollback also fails, `partial_failure` is returned with `error.data.recovery` (`file`, `backup`).

## Error Codes

`invalid_request`, `unknown_method`, `invalid_argument`, `not_found`, `already_exists`, `type_mismatch`, `io_error`, `partial_failure`, `invalid_format`, `unsupported_format`, `unsupported_platform`, `internal_error`
