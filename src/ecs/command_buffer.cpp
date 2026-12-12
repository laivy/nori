#include <algorithm>
#include <memory>
#include <utility>

#include <nori/ecs/command_buffer.hpp>

namespace nori::ecs
{
command_buffer::command_buffer() :
    pending_create_count_{0}
{
}

command_buffer::~command_buffer()
{
    clear();
}

command_buffer::command_buffer(command_buffer&& other) noexcept :
    chunks_{std::move(other.chunks_)},
    entries_{std::move(other.entries_)},
    pending_create_count_{std::exchange(other.pending_create_count_, 0)}
{
}

command_buffer& command_buffer::operator=(command_buffer&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }

    clear();
    chunks_ = std::move(other.chunks_);
    entries_ = std::move(other.entries_);
    pending_create_count_ = std::exchange(other.pending_create_count_, 0);
    return *this;
}

command_buffer::entity_builder command_buffer::create()
{
    const std::size_t slot{pending_create_count_++};
    entries_.push_back(command_entry{
        .payload = nullptr,
        .execute = &execute_create,
        .destroy = nullptr,
        .target = {.slot = slot}
    });
    return entity_builder{this, slot};
}

void command_buffer::destroy(entity handle)
{
    entries_.push_back(command_entry{
        .payload = nullptr,
        .execute = &execute_destroy,
        .destroy = nullptr,
        .target = {.handle = handle}
    });
}

void command_buffer::flush(world& target)
{
    while (!entries_.empty())
    {
        std::vector<chunk> batch_chunks{std::move(chunks_)};
        std::vector<command_entry> batch_entries{std::move(entries_)};
        const std::size_t create_count{std::exchange(pending_create_count_, 0)};
        chunks_.clear();
        entries_.clear();

        execution_context context{.target = target};
        context.created_entities.reserve(create_count);

        for (const command_entry& entry : batch_entries)
        {
            entry.execute(entry.payload, entry.target, context);
            if (entry.destroy != nullptr)
            {
                entry.destroy(entry.payload);
            }
        }

        if (chunks_.empty() && !batch_chunks.empty())
        {
            batch_chunks.resize(1);
            batch_chunks[0].used = 0;
            chunks_ = std::move(batch_chunks);
        }

        if (entries_.empty() && entries_.capacity() < batch_entries.capacity())
        {
            batch_entries.clear();
            entries_ = std::move(batch_entries);
        }
    }
}

void command_buffer::clear() noexcept
{
    for (std::size_t i{entries_.size()}; i > 0; --i)
    {
        const command_entry& entry{entries_[i - 1]};
        if (entry.destroy != nullptr)
        {
            entry.destroy(entry.payload);
        }
    }

    entries_.clear();
    if (!chunks_.empty())
    {
        chunks_.resize(1);
        chunks_[0].used = 0;
    }
    pending_create_count_ = 0;
}

bool command_buffer::empty() const noexcept
{
    return entries_.empty();
}

void* command_buffer::allocate(std::size_t size, std::size_t alignment)
{
    if (!chunks_.empty())
    {
        chunk& current{chunks_.back()};
        void* ptr{current.data.get() + current.used};
        std::size_t space{current.capacity - current.used};
        if (std::align(alignment, size, ptr, space) != nullptr)
        {
            current.used = current.capacity - space + size;
            return ptr;
        }
    }

    const std::size_t capacity{std::max(default_chunk_size, size + alignment)};
    chunk next{
        .data = std::make_unique_for_overwrite<std::byte[]>(capacity),
        .capacity = capacity,
        .used = 0
    };
    void* ptr{next.data.get()};
    std::size_t space{next.capacity};
    void* const aligned{std::align(alignment, size, ptr, space)};
    next.used = next.capacity - space + size;
    chunks_.push_back(std::move(next));
    return aligned;
}

void command_buffer::execute_create([[maybe_unused]] void* payload, [[maybe_unused]] target_ref target, execution_context& context)
{
    context.created_entities.push_back(context.target.create());
}

void command_buffer::execute_destroy([[maybe_unused]] void* payload, target_ref target, execution_context& context)
{
    context.target.destroy(target.handle);
}
} // namespace nori::ecs
