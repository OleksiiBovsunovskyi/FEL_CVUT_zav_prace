module;

#include <functional>

export module RenderInputs;

import vulkan;
import Frame;
import GPUTypes;
import GpuPassTimings;
import MeshDrawResources;
import TextureManager;

/**
 * Per-recording inputs taken by renderers.
 */
export struct RenderInputs {
    /// Active Frame recording interface.
    Frame::Recording& recording;
    /// Prepared mesh-draw resources for this recording.
    const PreparedMeshDraw& preparedMeshDraw;
    /// Address of this recording's GPUFrameData.
    GpuPtr<GPUFrameData> frameData;
    /// Base address of the Materials mega-buffer.
    GpuPtr<GPUMaterial> materials;
    /// TextureManager's bindless set.
    vk::DescriptorSet textureSet;
    /// Callback recorded inside the colour rendering pass, may be empty.
    const std::function<void(vk::CommandBuffer, vk::Extent2D)>& drawCallback;
    /// Marked after each pass and after the callback.
    GpuPassTimings& timings;
    /// Sampled slot of the full depth pyramid chain.
    TextureSlot depthPyramidSlot;
    bool useTaskShaderCulling = false;
};
