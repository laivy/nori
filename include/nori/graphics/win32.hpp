#pragma once
#include <Windows.h>

#include <nori/graphics/swap_chain.hpp>

namespace nori::graphics
{
struct swap_chain_desc
{
    HWND hwnd;
    bool vsync;
};

unique_swap_chain_handle create_swap_chain(swap_chain_desc desc);
} // namespace nori::graphics
