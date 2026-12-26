#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include <nori/resource/operations.hpp>

#include "context.hpp"

namespace
{
std::unique_ptr<nori::resource::context> instance;
} // namespace

namespace nori::resource
{
bool initialize(std::filesystem::path root_path)
{
    std::filesystem::path normalized{normalize_root_path(std::move(root_path))};
    if (normalized.empty())
    {
        return false;
    }
    instance = std::make_unique<context>(std::move(normalized));
    return true;
}

void shutdown()
{
    instance.reset();
}

handle create_root()
{
    return instance->create_root();
}

result<handle> create(handle parent, std::string_view name, empty_t value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = value});
}

result<handle> create(handle parent, std::string_view name, bool value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = value});
}

result<handle> create(handle parent, std::string_view name, std::int32_t value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = value});
}

result<handle> create(handle parent, std::string_view name, std::int64_t value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = value});
}

result<handle> create(handle parent, std::string_view name, float value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = value});
}

result<handle> create(handle parent, std::string_view name, const char* value)
{
    return create(parent, name, std::string_view{value});
}

result<handle> create(handle parent, std::string_view name, std::string_view value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = std::string{value}});
}

result<handle> create(handle parent, std::string_view name, image value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = std::move(value)});
}

result<handle> create(handle parent, std::string_view name, binary value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = std::move(value)});
}

result<handle> create(handle parent, std::string_view name, audio value)
{
    return instance->create(parent, property{.name = std::string{name}, .value = std::move(value)});
}

result<handle> copy(handle source, handle destination)
{
    return instance->copy(source, destination);
}

result<handle> move(handle source, handle destination)
{
    return instance->move(source, destination);
}

result<void> remove(handle target)
{
    return instance->remove(target);
}

result<void> reorder(handle target, std::size_t position)
{
    return instance->reorder(target, position);
}

result<void> rename(handle target, std::string_view name)
{
    return instance->rename(target, name);
}

result<void> set(handle target, empty_t value)
{
    return instance->set(target, value);
}

result<void> set(handle target, bool value)
{
    return instance->set(target, value);
}

result<void> set(handle target, std::int32_t value)
{
    return instance->set(target, value);
}

result<void> set(handle target, std::int64_t value)
{
    return instance->set(target, value);
}

result<void> set(handle target, float value)
{
    return instance->set(target, value);
}

result<void> set(handle target, const char* value)
{
    return set(target, std::string_view{value});
}

result<void> set(handle target, std::string_view value)
{
    return instance->set(target, std::string{value});
}

result<void> set(handle target, const image& value)
{
    return instance->set(target, value);
}

result<void> set(handle target, image&& value)
{
    return instance->set(target, std::move(value));
}

result<void> set(handle target, const binary& value)
{
    return instance->set(target, value);
}

result<void> set(handle target, binary&& value)
{
    return instance->set(target, std::move(value));
}

result<void> set(handle target, const audio& value)
{
    return instance->set(target, value);
}

result<void> set(handle target, audio&& value)
{
    return instance->set(target, std::move(value));
}

result<void> set(handle target, const model& value)
{
    return instance->set(target, value);
}

result<void> set(handle target, model&& value)
{
    return instance->set(target, std::move(value));
}

std::string name_of(handle target)
{
    return instance->name_of(target);
}

path path_of(handle target)
{
    return instance->path_of(target);
}

property_type type_of(handle target)
{
    return instance->type_of(target);
}

result<path> absolute_path_of(const path& target)
{
    return instance->absolute_path_of(target);
}

result<handle> find(const path& target)
{
    return instance->find(target);
}

result<handle> find(handle parent, const path& subpath)
{
    return instance->find(parent, subpath);
}

handle root_of(handle target)
{
    return instance->root_of(target);
}

handle parent_of(handle target)
{
    return instance->parent_of(target);
}

result<std::vector<handle>> children_of(handle target)
{
    return instance->children_of(target);
}

result<std::size_t> position_of(handle target)
{
    return instance->position_of(target);
}

template <gettable T>
result<T> get(handle target)
{
    return instance->get<T>(target);
}

template <gettable T>
result<T> get(const path& target)
{
    const auto found{find(target)};
    if (!found)
    {
        return std::unexpected{found.error()};
    }
    return get<T>(*found);
}

template <gettable T>
result<T> get(handle parent, const path& subpath)
{
    const auto found{find(parent, subpath)};
    if (!found)
    {
        return std::unexpected{found.error()};
    }
    return get<T>(*found);
}

#define NORI_INSTANTIATE_ACCESSORS(T) \
    template result<T> get<T>(handle); \
    template result<T> get<T>(const path&); \
    template result<T> get<T>(handle, const path&)

NORI_INSTANTIATE_ACCESSORS(bool);
NORI_INSTANTIATE_ACCESSORS(std::int32_t);
NORI_INSTANTIATE_ACCESSORS(std::int64_t);
NORI_INSTANTIATE_ACCESSORS(float);
NORI_INSTANTIATE_ACCESSORS(std::string);
NORI_INSTANTIATE_ACCESSORS(image);
NORI_INSTANTIATE_ACCESSORS(binary);
NORI_INSTANTIATE_ACCESSORS(audio);
NORI_INSTANTIATE_ACCESSORS(image_view);
NORI_INSTANTIATE_ACCESSORS(binary_view);
NORI_INSTANTIATE_ACCESSORS(audio_view);
NORI_INSTANTIATE_ACCESSORS(model);

#undef NORI_INSTANTIATE_ACCESSORS

result<void> save(handle target)
{
    return instance->save(target);
}

result<void> save_as(handle target, const std::filesystem::path& file_path)
{
    return instance->save_as(target, file_path);
}

result<void> load(handle target)
{
    return instance->load(target);
}

result<void> unload(handle target)
{
    return instance->unload(target);
}
} // namespace nori::resource
