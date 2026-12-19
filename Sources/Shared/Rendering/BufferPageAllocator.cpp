#include <Rendering/BufferPageAllocator.hpp>
#include <Rendering/RhiThread.hpp>

namespace Ti::Rendering
{
    BufferPageAllocator::BufferPageAllocator(RhiThread& thread)
        : m_buffer(thread.getDevice())
    {
        m_freePages.emplace_back(BufferPage{.offset = 0, .size = m_maxAllocatedSizeBytes});
    }

    TiRHI::Buffer& BufferPageAllocator::getRhiBuffer()
    {
        return m_buffer;
    }

    BufferPageAllocator& BufferPageAllocator::setMaxAllocatedSizeBytes(uint64_t maxAllocatedSizeBytes)
    {
        m_maxAllocatedSizeBytes = maxAllocatedSizeBytes;
        return *this;
    }

    std::optional<BufferPage> BufferPageAllocator::allocPage(uint64_t sizeInBytes)
    {
        if (sizeInBytes == 0 || m_freePages.empty())
            return std::nullopt;

        for (size_t i = 0; i < m_freePages.size(); ++i)
        {
            auto& freePage = m_freePages[i];

            if (freePage.size < sizeInBytes)
                continue;

            const BufferPage allocatedPage{.offset = freePage.offset, .size = sizeInBytes};

            if (freePage.size == sizeInBytes)
            {
                // Entire free page consumed.
                m_freePages.erase(m_freePages.begin() + i);
            }
            else
            {
                // Shrink the existing free page.
                freePage.offset += sizeInBytes;
                freePage.size -= sizeInBytes;
            }

            return allocatedPage;
        }

        return std::nullopt;
    }

    void BufferPageAllocator::freePage(uint64_t recordedFrame, BufferPage bufferPage)
    {
        assert(m_pendingFree.empty() || m_pendingFree.back().frameValue <= recordedFrame);

        // since each frame the recorderdFrame is higher that means m_pendingFree is sorted by definition
        m_pendingFree.emplace_back(bufferPage, recordedFrame);
    }

    void BufferPageAllocator::collectGarbage(RhiThread& thread)
    {
        // should always be true
        // should be check one per frame
        assert(std::ranges::is_sorted(m_freePages, std::ranges::less{}, &BufferPage::offset));

        const uint64_t completedFrame = thread.getDevice().getCompletedFrame();

        // while i'm not hitting an not completed frame
        while (!m_pendingFree.empty() && m_pendingFree.front().frameValue <= completedFrame)
        {
            freePageInternal(m_pendingFree.front().page);
            m_pendingFree.pop_front();
        }
    }

    bool BufferPageAllocator::build()
    {
        const bool succes = m_maxAllocatedSizeBytes != 0 && m_buffer.build();
        m_buffer.setSize(m_maxAllocatedSizeBytes); // TODO may avoid using an var

        if (succes)
        {
            m_freePages.emplace_back(BufferPage{.offset = 0ull, .size = m_maxAllocatedSizeBytes});
        }

        return succes;
    }

    void BufferPageAllocator::freePageInternal(BufferPage bufferPage)
    {
        assert(bufferPage.size > 0);

        // binary search
        // since and heap or memory range is sorted
        // we can find where to "merge/insert" the page
        auto it = std::ranges::lower_bound(m_freePages, bufferPage.offset, std::ranges::less{}, &BufferPage::offset);

        // Merge with the previous page.
        if (it != m_freePages.begin())
        {
            auto prev = std::prev(it);

            assert(prev->offset + prev->size <= bufferPage.offset);

            if (prev->offset + prev->size == bufferPage.offset)
            {
                bufferPage.offset = prev->offset;
                bufferPage.size += prev->size;

                it = m_freePages.erase(prev);
            }
        }

        // Merge with the next page.
        if (it != m_freePages.end())
        {
            assert(bufferPage.offset + bufferPage.size <= it->offset);

            if (bufferPage.offset + bufferPage.size == it->offset)
            {
                bufferPage.size += it->size;

                it = m_freePages.erase(it);
            }
        }

        m_freePages.insert(it, bufferPage);
    }

} // namespace Ti::Rendering
