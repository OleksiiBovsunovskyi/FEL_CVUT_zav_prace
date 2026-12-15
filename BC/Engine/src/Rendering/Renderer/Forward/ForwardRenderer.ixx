module;
#include <filesystem>
#include <functional>

#include <glm/glm.hpp>


export module ForwardRenderer;

import vulkan;
import VulkanContext;
import Frame;
import GPUTypes;
import GpuPassTimings;
import DrawPass;
import MeshDrawResources;
import RenderInputs;
import ShadersLoader;
import TextureManager;

/**
 * Records the forward rendering pass.
 */
export class ForwardRenderer {
public:
    ForwardRenderer() = default;
    ~ForwardRenderer() { destroy(); }

    ForwardRenderer(const ForwardRenderer&)            = delete;
    ForwardRenderer& operator=(const ForwardRenderer&) = delete;

    /**
     * Creates the mesh-draw pipeline.
     * @param ctx Vulkan context supplying device and indirect-draw function.
     * @param shaderLoader loads the task, mesh and fragment shader modules.
     * @param shaders shader sources of the mesh draw.
     * @param colorFormat swapchain format.
     * @param extent rendering size in texels.
     * @param textureLayout TextureManager's bindless set layout, bound as set 0.
     * @return false on pipeline creation failure.
     */
    [[nodiscard]] bool init(VulkanContext& ctx, ShaderLoader& shaderLoader,
                            const DrawPassShaders& shaders,
                            vk::Format colorFormat, vk::Extent2D extent,
                            vk::DescriptorSetLayout textureLayout);

    /// Destroys the mesh-draw pipeline.
    void destroy();

    /**
     * Records dynamic rendering, the prepared mesh draw, and the draw callback.
     * @param inputs per-recording.
     * @param depthAttachment depth attachment prepared for this recording.
     */
    void render(const RenderInputs& inputs, const vk::RenderingAttachmentInfo& depthAttachment);

private:
    DrawPass<GPUForwardMeshDrawPush> meshDraw_;
};
