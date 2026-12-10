#ifndef TITANIUM_SAMPLE_RENDERING_STATIC_MESH_H
#define TITANIUM_SAMPLE_RENDERING_STATIC_MESH_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <Titanium/TitaniumHeader.hpp>
#include <Rendering/Mesh.hpp>
#include <Rendering/GpuResource.hpp>
#include <Vector3.hpp>
#include <Vector2.hpp>
#include <Matrix4x4.hpp>

namespace Ti::Rendering
{
    class RhiThread;

    class StaticMesh : public GpuResource
    {
    public:
        struct Vertex
        {
            MathLib::Vector3f position;
            MathLib::Vector3f normal;
            MathLib::Vector2f uv;
        };

        struct StaticMeshResource // ~Rhi handles
        {
            TiRHI::Buffer vertexBuffer;
            TiRHI::Buffer indexBuffer;
            TiRHI::Buffer meshSectionStructuredBuffer;
            TiRHI::Buffer meshNodeStructuredBuffer;
            TiRHI::Buffer indirectBuffer;
            TiRHI::DescriptorSet meshSet;

            explicit StaticMeshResource(TiRHI::Device& device, uint32_t newIndexCount, TiRHI::IndexType newType)
                : vertexBuffer(device)
                , indexBuffer(device)
                , meshSectionStructuredBuffer(device)
                , meshNodeStructuredBuffer(device)
                , indirectBuffer(device)
                , meshSet(device)
            {
            }
        };

        StaticMesh() = delete;
        explicit StaticMesh(RhiThread& rhiThread, std::string_view staticMeshName, std::vector<Vertex> verticies,
                            std::vector<uint32_t> indicies, std::vector<MeshSection> meshSection,
                            std::vector<Rendering::MeshNode> meshNode);
        ~StaticMesh() override = default;

        bool isValid() const;

        TiRHI::Buffer* getVertexBuffer() noexcept
        {
            return m_staticMeshResource ? &m_staticMeshResource->vertexBuffer : nullptr;
        }

        TiRHI::Buffer* getIndexBuffer() noexcept
        {
            return m_staticMeshResource ? &m_staticMeshResource->indexBuffer : nullptr;
        }

        uint32_t getIndexCount() const noexcept
        {
            return m_indexCount;
        }

        TiRHI::IndexType getIndexType() const noexcept
        {
            return m_indexType;
        }

        static std::array<TiRHI::VertexBindingDescription, 1> getVertexBindingDescription()
        {
            return std::array<TiRHI::VertexBindingDescription, 1>{TiRHI::VertexBindingDescription{
                .binding = 0, .stride = sizeof(Vertex), .vertexInputRate = TiRHI::VertexInputRate::Vertex}};
        }

        static std::array<TiRHI::VertexInputAttributeDescription, 3> getVertexInputAttributeDescription()
        {
            return {{
                {0, 0, TiRHI::Format::R32G32B32Float, static_cast<uint32_t>(offsetof(Vertex, position))},
                {0, 1, TiRHI::Format::R32G32B32Float, static_cast<uint32_t>(offsetof(Vertex, normal))},
                {0, 2, TiRHI::Format::R32G32Float, static_cast<uint32_t>(offsetof(Vertex, uv))},
            }};
        }

        std::optional<StaticMeshResource>& getStaticMeshResource()
        {
            return m_staticMeshResource; // maybe mutable
        }

        std::span<const MeshNode> getMeshNodes() const
        {
            return m_meshNodes;
        }

        std::span<const MeshSection> getMeshSection() const
        {
            return m_meshSection;
        }

    private:
        std::optional<StaticMeshResource> m_staticMeshResource;
        // Can be used my the host to record commands
        std::vector<MeshSection> m_meshSection;
        std::vector<MeshNode> m_meshNodes;
        uint32_t m_indexCount = 0;
        TiRHI::IndexType m_indexType{};
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_STATIC_MESH_H
