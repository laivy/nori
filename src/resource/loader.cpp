#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <fstream>
#include <optional>
#include <utility>

#include <nori/resource/audio.hpp>

#include "codec/data_pool.hpp"
#include "codec/format.hpp"
#include "loader.hpp"

namespace
{
nori::resource::result<void> read_bytes(std::ifstream& file, std::span<std::byte> destination)
{
    while (!destination.empty())
    {
        const std::size_t count{std::min(destination.size(), 1024uz * 1024)};
        if (!file.read(reinterpret_cast<char*>(destination.data()), static_cast<std::streamsize>(count)))
        {
            return std::unexpected{nori::resource::error_code::io_failure};
        }
        destination = destination.subspan(count);
    }
    if (!file)
    {
        return std::unexpected{nori::resource::error_code::io_failure};
    }
    return {};
}

nori::resource::result<void> read_bytes_at(std::ifstream& file, std::uint64_t offset, std::span<std::byte> destination)
{
    file.seekg(static_cast<std::streamoff>(offset));
    return read_bytes(file, destination);
}

nori::resource::property::value_type decode_inline_value(nori::resource::property_type tag, std::span<const std::byte> bytes)
{
    switch (tag)
    {
    case nori::resource::property_type::empty:
    {
        return nori::resource::empty_t{};
    }
    case nori::resource::property_type::boolean:
    {
        const auto value{nori::resource::codec::decode_scalar<std::uint8_t>(bytes)};
        return value != 0;
    }
    case nori::resource::property_type::int32:
    {
        const auto bits{nori::resource::codec::decode_scalar<std::uint32_t>(bytes)};
        return std::bit_cast<std::int32_t>(bits);
    }
    case nori::resource::property_type::int64:
    {
        const auto bits{nori::resource::codec::decode_scalar<std::uint64_t>(bytes)};
        return std::bit_cast<std::int64_t>(bits);
    }
    case nori::resource::property_type::float32:
    {
        const auto bits{nori::resource::codec::decode_scalar<std::uint32_t>(bytes)};
        return std::bit_cast<float>(bits);
    }
    default:
        std::unreachable();
    }
}

struct decoded_image_pool_header
{
    nori::resource::codec::image_header header;
    std::size_t expected_size;
};

struct decoded_audio_pool_header
{
    nori::resource::codec::audio_header header;
    std::optional<std::size_t> expected_size;
};

nori::resource::result<decoded_image_pool_header> read_image_pool_header(std::ifstream& file, nori::resource::codec::compression_type compression, std::uint64_t& size)
{
    std::array<std::byte, nori::resource::codec::image_header_size> header_bytes{};
    if (size < header_bytes.size())
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    if (const auto res{read_bytes(file, header_bytes)}; !res)
    {
        return std::unexpected{res.error()};
    }

    size -= header_bytes.size();
    const nori::resource::codec::image_header img_header{nori::resource::codec::decode_image_header(header_bytes)};
    const std::optional<std::uint64_t> pixel_size{nori::resource::codec::image_data_size(img_header.format, img_header.width, img_header.height, img_header.mip_levels)};
    if (!pixel_size || !std::in_range<std::size_t>(*pixel_size) || (compression == nori::resource::codec::compression_type::none && size != *pixel_size))
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    return decoded_image_pool_header{img_header, static_cast<std::size_t>(*pixel_size)};
}

nori::resource::result<decoded_audio_pool_header> read_audio_pool_header(std::ifstream& file, nori::resource::codec::compression_type compression, std::uint64_t& size)
{
    std::array<std::byte, nori::resource::codec::audio_header_size> header_bytes{};
    if (size < header_bytes.size())
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    if (const auto res{read_bytes(file, header_bytes)}; !res)
    {
        return std::unexpected{res.error()};
    }

    size -= header_bytes.size();
    const nori::resource::codec::audio_header aud_header{nori::resource::codec::decode_audio_header(header_bytes)};
    if (!nori::resource::codec::is_valid_audio_header(aud_header))
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    if (nori::resource::codec::is_pcm_audio_format(aud_header.format))
    {
        const std::optional<std::uint64_t> pcm_size{nori::resource::codec::audio_pcm_data_size(aud_header.format, aud_header.channels, aud_header.frame_count)};
        if (!pcm_size || !std::in_range<std::size_t>(*pcm_size) || (compression == nori::resource::codec::compression_type::none && size != *pcm_size))
        {
            return std::unexpected{nori::resource::error_code::invalid_format};
        }
        return decoded_audio_pool_header{aud_header, static_cast<std::size_t>(*pcm_size)};
    }
    if (size == 0 || size > nori::resource::max_audio_payload_bytes)
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    return decoded_audio_pool_header{aud_header, std::nullopt};
}

nori::resource::result<nori::resource::property::value_type> build_pool_value(nori::resource::property_type tag, const nori::resource::codec::image_header& img_header, const nori::resource::codec::audio_header& aud_header, std::vector<std::byte> bytes)
{
    switch (tag)
    {
    case nori::resource::property_type::image:
    {
        return nori::resource::image{
            .format = img_header.format,
            .width = img_header.width,
            .height = img_header.height,
            .mip_levels = img_header.mip_levels,
            .data = std::move(bytes),
        };
    }
    case nori::resource::property_type::string:
    {
        return std::string{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }
    case nori::resource::property_type::binary:
    {
        return nori::resource::binary{std::move(bytes)};
    }
    case nori::resource::property_type::audio:
    {
        if (bytes.empty() || bytes.size() > nori::resource::max_audio_payload_bytes)
        {
            return std::unexpected{nori::resource::error_code::invalid_format};
        }
        return nori::resource::audio{
            .format = aud_header.format,
            .sample_rate = aud_header.sample_rate,
            .channels = aud_header.channels,
            .frame_count = aud_header.frame_count,
            .data = std::move(bytes),
        };
    }
    default:
        std::unreachable();
    }
}

nori::resource::result<nori::resource::property::value_type> read_pool_value(std::ifstream& file, nori::resource::codec::decompressor& decompressor, nori::resource::property_type tag, nori::resource::codec::compression_type compression, std::uint64_t offset, std::uint64_t size)
{
    switch (compression)
    {
    case nori::resource::codec::compression_type::none:
    case nori::resource::codec::compression_type::zstd:
    {
        break;
    }
    default:
        return std::unexpected{nori::resource::error_code::invalid_format};
    }

    if (!std::in_range<std::size_t>(size))
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }

    file.seekg(static_cast<std::streamoff>(offset));
    nori::resource::codec::image_header img_header{};
    nori::resource::codec::audio_header aud_header{};
    std::optional<std::size_t> expected_size;
    if (tag == nori::resource::property_type::image)
    {
        const auto res{read_image_pool_header(file, compression, size)};
        if (!res)
        {
            return std::unexpected{res.error()};
        }
        img_header = res->header;
        expected_size = res->expected_size;
    }
    else if (tag == nori::resource::property_type::audio)
    {
        const auto res{read_audio_pool_header(file, compression, size)};
        if (!res)
        {
            return std::unexpected{res.error()};
        }
        aud_header = res->header;
        expected_size = res->expected_size;
    }

    std::vector<std::byte> bytes{static_cast<std::size_t>(size)};
    if (const auto res{read_bytes(file, bytes)}; !res)
    {
        return std::unexpected{res.error()};
    }
    if (compression == nori::resource::codec::compression_type::zstd)
    {
        auto decoded{decompressor.decompress(bytes, expected_size)};
        if (!decoded)
        {
            return std::unexpected{decoded.error()};
        }
        bytes = std::move(*decoded);
    }

    return build_pool_value(tag, img_header, aud_header, std::move(bytes));
}
} // namespace

namespace nori::resource
{
loader::loader(std::filesystem::path file_path) :
    file_path_{std::move(file_path)}
{
}

result<loader::reader> loader::open()
{
    std::lock_guard lock{mutex_};
    if (cache_)
    {
        return reader{this};
    }

    auto res{read_metadata(file_path_)};
    if (!res)
    {
        return std::unexpected{res.error()};
    }

    cache loaded{
        .info = std::move(*res),
    };
    loaded.relations.reserve(loaded.info.properties.size());
    std::vector<index_type> parents;
    for (index_type index{0}; index < loaded.info.properties.size(); ++index)
    {
        while (!parents.empty() && index > loaded.info.properties[parents.back()].subtree_end)
        {
            parents.pop_back();
        }
        loaded.relations.push_back({.parent = parents.empty() ? std::nullopt : std::optional{parents.back()}, .child = index});
        if (loaded.info.properties[index].subtree_end > index)
        {
            parents.push_back(index);
        }
    }

    const child_less less{&loaded.info.properties, &loaded.info.names};
    std::ranges::sort(loaded.relations, less);
    cache_.emplace(std::move(loaded));
    return reader{this};
}

loader::child_less::child_less(const codec::property_table* properties, const codec::name_table* names) :
    properties_{properties},
    names_{names}
{
}

bool loader::child_less::operator()(const relation& left, const relation& right) const
{
    return (*this)(left, child_key{right.parent, (*names_)[(*properties_)[right.child].name_id]});
}

bool loader::child_less::operator()(const relation& left, const child_key& right) const
{
    return child_key{left.parent, (*names_)[(*properties_)[left.child].name_id]} < right;
}

bool loader::child_less::operator()(const child_key& left, const relation& right) const
{
    return left < child_key{right.parent, (*names_)[(*properties_)[right.child].name_id]};
}

result<loader::metadata> loader::read_metadata(const std::filesystem::path& file_path)
{
    std::error_code ec;
    if (!std::filesystem::exists(file_path, ec))
    {
        return std::unexpected{ec ? error_code::io_failure : error_code::not_found};
    }
    if (std::filesystem::is_directory(file_path, ec) || ec)
    {
        return std::unexpected{error_code::io_failure};
    }

    std::ifstream file{file_path, std::ios::binary};
    if (!file)
    {
        return std::unexpected{error_code::io_failure};
    }

    std::array<std::byte, codec::file_header_size> header_bytes{};
    if (const auto res{read_bytes_at(file, 0, header_bytes)}; !res)
    {
        return std::unexpected{res.error()};
    }

    const codec::file_header header{codec::decode_file_header(header_bytes)};
    std::vector<std::byte> metadata_bytes{static_cast<std::size_t>(header.data_pool_offset - header.property_table_offset)};
    if (const auto res{read_bytes_at(file, header.property_table_offset, metadata_bytes)}; !res)
    {
        return std::unexpected{res.error()};
    }
    const std::span<const std::byte> metadata_view{metadata_bytes};
    const std::size_t property_table_size{static_cast<std::size_t>(header.name_table_offset - header.property_table_offset)};
    return metadata{
        .data_pool_offset = header.data_pool_offset,
        .names = codec::name_table::decode(metadata_view.subspan(property_table_size)),
        .properties = codec::property_table::decode(metadata_view.first(property_table_size)),
    };
}

loader::reader::cursor loader::reader::root()
{
    return cursor{this, std::nullopt};
}

loader::reader::reader(const loader* source) :
    source_{source}
{
}

const loader::metadata& loader::reader::info() const
{
    return source_->cache_->info;
}

result<property::value_type> loader::reader::value(index_type index)
{
    const codec::property_table::entry& entry{info().properties[index]};
    if (!codec::is_data_pool_type(entry.type))
    {
        return decode_inline_value(entry.type, entry.value);
    }

    if (!file_.is_open())
    {
        file_.open(source_->file_path_, std::ios::binary);
        if (!file_)
        {
            return std::unexpected{error_code::io_failure};
        }
    }

    const codec::data_pool::location location{codec::decode_location(entry.value)};
    const std::uint64_t offset{info().data_pool_offset + location.offset};
    auto res{read_pool_value(file_, decompressor_, entry.type, entry.compression, offset, location.size)};
    if (!res)
    {
        file_.close();
    }
    return res;
}

std::optional<loader::index_type> loader::reader::find_child(std::optional<index_type> parent, std::string_view child_name) const
{
    const child_key key{parent, child_name};
    const child_less less{&info().properties, &info().names};
    const auto it{std::lower_bound(source_->cache_->relations.begin(), source_->cache_->relations.end(), key, less)};
    if (it == source_->cache_->relations.end() || less(key, *it))
    {
        return std::nullopt;
    }
    return it->child;
}

loader::index_type loader::reader::subtree_end(index_type index) const
{
    return info().properties[index].subtree_end;
}

std::string_view loader::reader::cursor::name() const
{
    const metadata& data{reader_->info()};
    return index_ ? data.names[data.properties[*index_].name_id] : std::string_view{};
}

property_type loader::reader::cursor::type() const
{
    assert(index_);
    return reader_->info().properties[*index_].type;
}

result<property::value_type> loader::reader::cursor::value() const
{
    assert(index_);
    return reader_->value(*index_);
}

std::optional<loader::reader::cursor> loader::reader::cursor::find_child(std::string_view name) const
{
    if (const std::optional<index_type> child{reader_->find_child(index_, name)})
    {
        return cursor{reader_, *child};
    }
    return std::nullopt;
}

std::vector<loader::reader::cursor> loader::reader::cursor::children() const
{
    const index_type end{index_ ? reader_->subtree_end(*index_) + 1 : static_cast<index_type>(reader_->info().properties.size())};
    std::vector<cursor> cursors;
    for (index_type index{index_ ? *index_ + 1 : 0}; index < end; index = reader_->subtree_end(index) + 1)
    {
        cursors.push_back(cursor{reader_, index});
    }
    return cursors;
}

loader::reader::cursor::cursor(reader* source, std::optional<index_type> index) :
    reader_{source},
    index_{index}
{
}
} // namespace nori::resource
