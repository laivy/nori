#pragma once
#include <nori/core/handle.hpp>

namespace nori::graphics::resource
{
class swap_chain_manager;
} // namespace nori::graphics::resource

namespace nori::graphics::detail
{
struct swap_chain_tag;

struct swap_chain_deleter
{
    void operator()(core::basic_handle<swap_chain_tag> handle) const;

    resource::swap_chain_manager* owner;
};
} // namespace nori::graphics::detail

namespace nori::graphics
{
using swap_chain_handle = core::basic_handle<detail::swap_chain_tag>;
using unique_swap_chain_handle = core::unique_handle<swap_chain_handle, detail::swap_chain_deleter>;
} // namespace nori::graphics
