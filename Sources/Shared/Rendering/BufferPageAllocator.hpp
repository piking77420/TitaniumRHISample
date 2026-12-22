#ifndef TITANIUM_SAMPLE_RENDERING_BUFFER_PAGE_ALLOCATOR_H
#define TITANIUM_SAMPLE_RENDERING_BUFFER_PAGE_ALLOCATOR_H

#include <vector>
#include <deque>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class RhiThread;

    struct BufferPage
    {
        uint64_t offset = 0;
        uint64_t size = 0;

        bool isValid() const noexcept
        {
            return size != 0;
        }

        bool isInvalidValid() const noexcept
        {
            return !isValid();
        }

        explicit operator bool() const noexcept
        {
            return isValid();
        }
    };

    class BufferPageAllocator
    {
    public:
        BufferPageAllocator() = delete;
        ~BufferPageAllocator() = default;
        BufferPageAllocator(RhiThread& thread, uint64_t capacityBytes = uint64_t{1} << 29);

        TiRHI::Buffer& getRhiBuffer();

        std::optional<BufferPage> allocPage(uint64_t sizeInBytes);

        void freePage(uint64_t recordedFrame, BufferPage bufferPage);

        void collectGarbage(RhiThread& thread);

        bool build();

    private:
        TiRHI::Buffer m_buffer;

        std::vector<BufferPage> m_freePages;

        struct PendingFreePage
        {
            BufferPage page;
            uint64_t frameValue;
        };

        std::deque<PendingFreePage> m_pendingFree;

        void freePageInternal(BufferPage bufferPage);
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_BUFFER_PAGE_ALLOCATOR_H
