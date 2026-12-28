#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nori/resource/audio.hpp>
#include <nori/resource/binary.hpp>
#include <nori/resource/error_code.hpp>
#include <nori/resource/handle.hpp>
#include <nori/resource/image.hpp>
#include <nori/resource/model.hpp>
#include <nori/resource/path.hpp>
#include <nori/resource/value.hpp>

namespace nori::resource
{
bool initialize(std::filesystem::path root_path = {});
void shutdown();

// 편집과 저장은 파일에 연결된 리소스 계층을 먼저 전체 로드
handle create_root();
result<handle> create(handle parent, std::string_view name, empty_t value);
result<handle> create(handle parent, std::string_view name, bool value);
result<handle> create(handle parent, std::string_view name, std::int32_t value);
result<handle> create(handle parent, std::string_view name, std::int64_t value);
result<handle> create(handle parent, std::string_view name, float value);
result<handle> create(handle parent, std::string_view name, const char* value);
result<handle> create(handle parent, std::string_view name, std::string_view value);
result<handle> create(handle parent, std::string_view name, image value);
result<handle> create(handle parent, std::string_view name, binary value);
result<handle> create(handle parent, std::string_view name, audio value);
result<handle> copy(handle source, handle destination);
result<handle> move(handle source, handle destination);
result<void> remove(handle target);

// position이 형제 개수 이상이면 invalid_relationship 반환
result<void> reorder(handle target, std::size_t position);
result<void> rename(handle target, std::string_view name);

result<void> set(handle target, empty_t value);
result<void> set(handle target, bool value);
result<void> set(handle target, std::int32_t value);
result<void> set(handle target, std::int64_t value);
result<void> set(handle target, float value);
result<void> set(handle target, const char* value);
result<void> set(handle target, std::string_view value);
result<void> set(handle target, const image& value);
result<void> set(handle target, image&& value);
result<void> set(handle target, const binary& value);
result<void> set(handle target, binary&& value);
result<void> set(handle target, const audio& value);
result<void> set(handle target, audio&& value);
result<void> set(handle target, const model& value);
result<void> set(handle target, model&& value);

std::string name_of(handle target);
path path_of(handle target);
property_type type_of(handle target);

result<path> absolute_path_of(const path& target);
result<handle> find(const path& target);
result<handle> find(handle parent, const path& subpath);
handle root_of(handle target);
handle parent_of(handle target);
result<std::vector<handle>> children_of(handle target);
result<std::size_t> position_of(handle target);

template <gettable T>
result<T> get(handle target);

template <gettable T>
result<T> get(const path& target);

template <gettable T>
result<T> get(handle parent, const path& subpath);

result<void> save(handle target);
result<void> save_as(handle target, const std::filesystem::path& file_path);

result<void> load(handle target);
// 파일에 연결된 계층에 미저장 변경이 있으면 부분 unload는 unsaved_changes 반환
result<void> unload(handle target);
} // namespace nori::resource
