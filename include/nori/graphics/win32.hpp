#pragma once
#include <Windows.h>

#include <nori/graphics/error_code.hpp>
#include <nori/graphics/swap_chain.hpp>

namespace nori::graphics
{
struct swap_chain_desc
{
    HWND hwnd;
    bool vsync;
};

result<unique_swap_chain_handle> create_swap_chain(swap_chain_desc desc);
} // namespace nori::graphics
