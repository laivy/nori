#pragma once

#include <nori/graphics/compute_encoder.hpp>

#include "command_buffer.hpp"

namespace nori::graphics
{
class compute_encoder::impl
{
public:
    void begin_encode(compute_command_buffer* target);
    compute_command_buffer* end_encode();

    compute_command_buffer* buffer;
    compute_pipeline_handle pipeline;
    binding_recorder bindings;
};
} // namespace nori::graphics
