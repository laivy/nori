#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <Windows.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <nori/core/win32.hpp>

#include "resource/buffer_manager.hpp"
#include "text/font_registry.hpp"
#include "text/glyph_atlas.hpp"
#include "text/layout.hpp"
#include "text/layout_objects.hpp"
#include "text/manager.hpp"

namespace
{
constexpr float unconstrained_extent{16'777'216.0f};

constexpr DWRITE_TEXT_ALIGNMENT to_text_alignment(nori::graphics::text::alignment value)
{
    switch (value)
    {
    case nori::graphics::text::alignment::left:
    {
        return DWRITE_TEXT_ALIGNMENT_LEADING;
    }
    case nori::graphics::text::alignment::center:
    {
        return DWRITE_TEXT_ALIGNMENT_CENTER;
    }
    case nori::graphics::text::alignment::right:
    {
        return DWRITE_TEXT_ALIGNMENT_TRAILING;
    }
    default:
        std::unreachable();
    }
}

constexpr DWRITE_WORD_WRAPPING to_text_wrapping(nori::graphics::text::wrapping value)
{
    switch (value)
    {
    case nori::graphics::text::wrapping::none:
    {
        return DWRITE_WORD_WRAPPING_NO_WRAP;
    }
    case nori::graphics::text::wrapping::wrap:
    {
        return DWRITE_WORD_WRAPPING_WRAP;
    }
    default:
        std::unreachable();
    }
}

struct prepared_text
{
    std::wstring utf16;
    std::vector<DWRITE_TEXT_RANGE> ranges;
};

nori::graphics::result<prepared_text> prepare_text(std::span<const nori::graphics::text::item> items)
{
    std::wstring utf16;
    std::vector<DWRITE_TEXT_RANGE> ranges;
    for (const auto& entry : items)
    {
        if (std::holds_alternative<nori::graphics::text::inline_image>(entry))
        {
            ranges.push_back({static_cast<UINT32>(utf16.size()), 1});
            utf16.push_back(L'\xFFFC');
            continue;
        }
        const auto& run{std::get<nori::graphics::text::span>(entry)};
        const std::wstring converted{nori::core::utf8_to_utf16(run.text)};
        if ((!run.text.empty() && converted.empty()) || utf16.size() + converted.size() > std::numeric_limits<UINT32>::max())
        {
            return std::unexpected{nori::graphics::error_code::invalid_argument};
        }
        ranges.push_back({static_cast<UINT32>(utf16.size()), static_cast<UINT32>(converted.size())});
        utf16 += converted;
    }
    return prepared_text{std::move(utf16), std::move(ranges)};
}

nori::graphics::result<Microsoft::WRL::ComPtr<IDWriteTextLayout4>> create_dwrite_layout(IDWriteFactory5* factory, nori::graphics::text::font_registry& fonts, nori::graphics::text::layout_desc desc, std::wstring_view utf16)
{
    const nori::graphics::result<const nori::graphics::text::font_selection*> default_selection{fonts.select(desc.font, desc.bold, desc.italic)};
    if (!default_selection)
    {
        return std::unexpected{default_selection.error()};
    }
    const nori::graphics::text::font_selection& font{**default_selection};
    const DWRITE_TEXT_ALIGNMENT native_alignment{to_text_alignment(desc.max_width ? desc.alignment_mode : nori::graphics::text::alignment::left)};
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> native_layout;
    if (FAILED(factory->CreateTextFormat(
            font.family.c_str(),
            font.collection.Get(),
            font.face->GetWeight(),
            font.face->GetStyle(),
            font.face->GetStretch(),
            desc.font_size,
            L"",
            &format
        )) ||
        FAILED(format->SetTextAlignment(native_alignment)) ||
        FAILED(format->SetWordWrapping(to_text_wrapping(desc.wrapping_mode))) ||
        FAILED(factory->CreateTextLayout(
            utf16.data(),
            static_cast<UINT32>(utf16.size()),
            format.Get(),
            desc.max_width.value_or(unconstrained_extent),
            unconstrained_extent,
            &native_layout
        )))
    {
        return std::unexpected{nori::graphics::error_code::resource_creation_failed};
    }

    Microsoft::WRL::ComPtr<IDWriteFontFallbackBuilder> fallback_builder;
    Microsoft::WRL::ComPtr<IDWriteFontFallback> no_fallback;
    Microsoft::WRL::ComPtr<IDWriteTextLayout4> layout4;
    if (FAILED(factory->CreateFontFallbackBuilder(&fallback_builder)) ||
        FAILED(fallback_builder->CreateFontFallback(&no_fallback)) ||
        FAILED(native_layout.As(&layout4)) ||
        FAILED(layout4->SetFontFallback(no_fallback.Get())) ||
        FAILED(layout4->SetAutomaticFontAxes(DWRITE_AUTOMATIC_FONT_AXES_NONE)))
    {
        return std::unexpected{nori::graphics::error_code::resource_creation_failed};
    }

    return layout4;
}

nori::graphics::result<void> apply_text_items(nori::graphics::text::font_registry& fonts, IDWriteTextLayout4* native_layout, nori::graphics::text::layout_desc desc, std::span<const nori::graphics::text::item> items, std::span<const DWRITE_TEXT_RANGE> ranges)
{
    for (std::size_t i{0}; i < items.size(); ++i)
    {
        if (const auto image{std::get_if<nori::graphics::text::inline_image>(&items[i])})
        {
            const auto object{Microsoft::WRL::Make<nori::graphics::text::image_object>(*image)};
            if (FAILED(native_layout->SetInlineObject(object.Get(), ranges[i])))
            {
                return std::unexpected{nori::graphics::error_code::resource_creation_failed};
            }
            continue;
        }
        const auto& run{std::get<nori::graphics::text::span>(items[i])};
        const nori::graphics::result<const nori::graphics::text::font_selection*> selection{fonts.select(run.style_override.font.value_or(desc.font), run.style_override.bold.value_or(desc.bold), run.style_override.italic.value_or(desc.italic))};
        if (!selection)
        {
            return std::unexpected{selection.error()};
        }
        const nori::graphics::text::font_selection& selected{**selection};
        if (FAILED(native_layout->SetFontCollection(selected.collection.Get(), ranges[i])) ||
            FAILED(native_layout->SetFontFamilyName(selected.family.c_str(), ranges[i])) ||
            FAILED(native_layout->SetFontWeight(selected.face->GetWeight(), ranges[i])) ||
            FAILED(native_layout->SetFontStyle(selected.face->GetStyle(), ranges[i])) ||
            FAILED(native_layout->SetFontStretch(selected.face->GetStretch(), ranges[i])) ||
            FAILED(native_layout->SetFontAxisValues(selected.axes.data(), static_cast<UINT32>(selected.axes.size()), ranges[i])) ||
            FAILED(native_layout->SetFontSize(run.style_override.font_size.value_or(desc.font_size), ranges[i])) ||
            FAILED(native_layout->SetUnderline(run.style_override.underline.value_or(desc.underline), ranges[i])) ||
            FAILED(native_layout->SetStrikethrough(run.style_override.strikethrough.value_or(desc.strikethrough), ranges[i])))
        {
            return std::unexpected{nori::graphics::error_code::resource_creation_failed};
        }
        const auto drawing_effect{Microsoft::WRL::Make<nori::graphics::text::color_effect>(run.style_override.color.value_or(desc.color), run.style_override.outline ? run.style_override.outline : desc.outline)};
        if (FAILED(native_layout->SetDrawingEffect(drawing_effect.Get(), ranges[i])))
        {
            return std::unexpected{nori::graphics::error_code::resource_creation_failed};
        }
    }

    return {};
}

nori::graphics::result<nori::graphics::text::layout_metrics> measure_layout(IDWriteTextLayout* native_layout)
{
    DWRITE_TEXT_METRICS native_metrics{};
    if (FAILED(native_layout->GetMetrics(&native_metrics)))
    {
        return std::unexpected{nori::graphics::error_code::resource_creation_failed};
    }

    std::vector<DWRITE_LINE_METRICS> lines(native_metrics.lineCount);
    UINT32 line_count{};
    if (!lines.empty() && FAILED(native_layout->GetLineMetrics(lines.data(), static_cast<UINT32>(lines.size()), &line_count)))
    {
        return std::unexpected{nori::graphics::error_code::resource_creation_failed};
    }

    return nori::graphics::text::layout_metrics{
        native_metrics.width,
        native_metrics.widthIncludingTrailingWhitespace,
        native_metrics.height,
        lines.empty() ? 0.0f : lines.front().baseline,
        native_metrics.lineCount
    };
}
} // namespace

namespace nori::graphics::text
{
manager::~manager()
{
    for (auto& [_, entry] : layouts_)
    {
        release_layout(entry);
    }
    layouts_.clear();
    atlas_.reset();
}

std::unique_ptr<manager> manager::create(params args)
{
    Microsoft::WRL::ComPtr<IDWriteFactory> base_factory;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory), &base_factory)))
    {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<IDWriteFactory5> factory;
    if (FAILED(base_factory.As(&factory)))
    {
        return nullptr;
    }

    std::unique_ptr<font_registry> fonts{font_registry::create(factory.Get())};
    if (!fonts)
    {
        return nullptr;
    }

    std::unique_ptr<pipeline_cache> cached_pipelines{pipeline_cache::create(args.pipelines, args.samplers)};
    if (!cached_pipelines)
    {
        return nullptr;
    }

    return std::unique_ptr<manager>{new manager{args, std::move(factory), std::move(fonts), std::move(cached_pipelines)}};
}

result<font_handle> manager::create_font(font_desc desc)
{
    return fonts_->create_font(desc);
}

void manager::destroy(font_handle handle)
{
    fonts_->destroy(handle);
}

result<layout_handle> manager::create_layout(layout_desc desc, std::span<const item> items)
{
    result<layout> entry{build(desc, items)};
    if (!entry)
    {
        return std::unexpected{entry.error()};
    }
    return layouts_.emplace(std::move(*entry));
}

void manager::destroy(layout_handle handle)
{
    layout& entry{layouts_.at(handle)};
    release_layout(entry);
    layouts_.erase(handle);
}

result<void> manager::update(layout_handle handle, std::span<const item> items)
{
    return update(handle, at(handle).desc, items);
}

result<void> manager::update(layout_handle handle, layout_desc desc, std::span<const item> items)
{
    result<layout> replacement{build(desc, items)};
    if (!replacement)
    {
        return std::unexpected{replacement.error()};
    }
    layout& current{layouts_.at(handle)};
    release_layout(current);
    current = std::move(*replacement);
    return {};
}

std::optional<render_state> manager::prepare_render_state(const resource::render_target_signature& target, shader_handle vertex_shader, shader_handle pixel_shader)
{
    return pipeline_cache_->prepare(target, vertex_shader, pixel_shader);
}

void manager::invalidate(shader_handle shader)
{
    pipeline_cache_->invalidate(shader);
}

const layout& manager::at(layout_handle handle) const
{
    return layouts_.at(handle);
}

layout_metrics manager::metrics(layout_handle handle) const
{
    return layouts_.at(handle).measured;
}

manager::manager(params args, Microsoft::WRL::ComPtr<IDWriteFactory5> factory, std::unique_ptr<font_registry> fonts, std::unique_ptr<pipeline_cache> cached_pipelines) :
    buffers_{args.buffers},
    factory_{std::move(factory)},
    fonts_{std::move(fonts)},
    atlas_{std::make_unique<glyph_atlas>(factory_.Get(), args.textures)},
    pipeline_cache_{std::move(cached_pipelines)}
{
}

result<layout> manager::build(layout_desc desc, std::span<const item> items)
{
    const result<prepared_text> text{prepare_text(items)};
    if (!text)
    {
        return std::unexpected{text.error()};
    }

    const result<Microsoft::WRL::ComPtr<IDWriteTextLayout4>> native_layout{create_dwrite_layout(factory_.Get(), *fonts_, desc, text->utf16)};
    if (!native_layout)
    {
        return std::unexpected{native_layout.error()};
    }

    if (const auto res{apply_text_items(*fonts_, native_layout->Get(), desc, items, text->ranges)}; !res)
    {
        return std::unexpected{res.error()};
    }

    const result<layout_metrics> measured{measure_layout(native_layout->Get())};
    if (!measured)
    {
        return std::unexpected{measured.error()};
    }

    layout entry{desc, *measured, {}, {}, {}, page_refs{atlas_.get()}};

    const result<std::vector<vertex>> vertices{build_layout(native_layout->Get(), atlas_.get(), entry)};
    if (!vertices)
    {
        return std::unexpected{vertices.error()};
    }

    const result<buffer_handle> buffer{create_vertex_buffer(*vertices)};
    if (!buffer)
    {
        return std::unexpected{buffer.error()};
    }
    entry.vertices = *buffer;

    atlas_->collect();
    return entry;
}

result<buffer_handle> manager::create_vertex_buffer(std::span<const vertex> vertices)
{
    if (vertices.empty())
    {
        return {};
    }

    return buffers_->create({vertices.size_bytes(), buffer_usage::vertex, buffer_access::gpu_only}, std::as_bytes(vertices));
}

void manager::release_layout(const layout& entry)
{
    if (entry.vertices)
    {
        buffers_->destroy(entry.vertices);
    }
}
} // namespace nori::graphics::text
