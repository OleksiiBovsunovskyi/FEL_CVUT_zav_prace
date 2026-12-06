module;

#include <array>
#include <filesystem>
#include <functional>
#include <glm/glm.hpp>

module ForwardRenderer;

import vulkan;
import Metrics;
import VkUtil;
import RendererConfig;
import Logger;
import TextureManager;

bool ForwardRenderer::init(VulkanContext& ctx, ShaderLoader& shaderLoader,
                           const std::filesystem::path& meshShaderPath,
                           const std::filesystem::path& fragmentShaderPath,
                           vk::Format colorFormat, vk::Extent2D,
                           vk::DescriptorSetLayout textureLayout) {
    if (!meshDraw_.init(ctx.device(), shaderLoader, meshShaderPath, fragmentShaderPath,
                        colorFormat, DEPTH_FORMAT, ctx.cmdDrawMeshTasksIndirectCount(),
                        textureLayout)) {
        logError("ForwardRenderer::init: failed to initialize mesh draw");
        destroy();
        return false;
    }
    return true;
}

void ForwardRenderer::destroy() {
    meshDraw_.destroy();
}

// ReSharper disable once CppMemberFunctionMayBeConst
void ForwardRenderer::render(const RenderInputs& inputs,
                             const vk::RenderingAttachmentInfo& depthAttachment) {
    Frame::Recording& recording = inputs.recording;
    const PreparedMeshDraw& preparedMeshDraw = inputs.preparedMeshDraw;
    const vk::CommandBuffer cmd = recording.commandBuffer();

    const vk::RenderingAttachmentInfo colorAttachment =
        recording.getColorAttachment(vk::ClearColorValue{COLOR_CLEAR});
    vk::RenderingInfo rendering{};
    rendering.renderArea = vk::Rect2D{{0, 0}, recording.extent()};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &colorAttachment;
    rendering.pDepthAttachment = &depthAttachment;

    cmd.beginRendering(rendering);
    if (preparedMeshDraw) {
        GPUForwardMeshDrawPush push{};
        push.frame = inputs.frameData;
        push.drawData = preparedMeshDraw.drawData;
        push.instances = preparedMeshDraw.instances;
        push.materials = inputs.materials;
        push.depthPyramidSlot = inputs.depthPyramidSlot.value;
        meshDraw_.record(cmd, recording.extent(), push,
                         preparedMeshDraw.indirectCommands,
                         preparedMeshDraw.indirectCount,
                         preparedMeshDraw.instanceCount, inputs.textureSet);
        inputs.timings.mark(cmd, &FrameMetrics::meshDraw);
    }
    if (inputs.drawCallback) {
        inputs.drawCallback(cmd, recording.extent());
        inputs.timings.mark(cmd, &FrameMetrics::drawCallback);
    }
    cmd.endRendering();
}
