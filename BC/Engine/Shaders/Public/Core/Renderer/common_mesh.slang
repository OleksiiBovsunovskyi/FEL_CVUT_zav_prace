module common_mesh;

import GPUFrame;
import GPUDraw;
import Meshlet;
import AtomicAdd;
import SphereVisibilityTest;
import HiZOCTest;
import GPURendererConstants;

/// Threads per mesh-shader workgroup; one workgroup draws one meshlet.
public static const uint MESH_GROUP_SIZE = 64;

/**
 * Visible meshlets of the task workgroup.
 * Mesh workgroup i of the task workgroup draws meshletIndices[i].
 */
public struct MeshletTaskPayload {
    /// SV_DrawIndex of the task workgroup; index into drawData.
    public uint drawId;
    /// Meshlet within the draw's mesh.
    public uint meshletIndices[TASK_GROUP_SIZE];
};

/**
 * Tests a meshlet against the frustum and, when frame->useHiZOC is set, the depth pyramid.
 * @param frame frame the meshlet is drawn in
 * @param depthPyramid depth pyramid built with frame->hiZViewProj
 * @param meshletSphere xyz = centre in world space, w = radius.
 * @return true when the meshlet is visible.
 */
public bool isMeshletVisible(GPUFrameData* frame, Sampler2D depthPyramid, float4 meshletSphere) {
    if (!sphereVisibleWorld(frame->camera.viewProj, meshletSphere)) return false;
    if (!frame->useHiZOC) return true;
    return !isOcludedByHiZ(depthPyramid, frame->hiZViewProj, meshletSphere);
}

/**
 * Adds one meshlet to frame->drawCounters as drawn or culled.
 * @param frame frame the meshlet is drawn in
 * @param meshlet meshlet that was tested
 * @param visible result of isMeshletVisible()
 * @note Called by one lane per workgroup.
 */
public void incrementMetricCounters(GPUFrameData* frame, Meshlet meshlet, bool visible) {
    GPUDrawCounters* counters = frame->drawCounters;
    if (visible) {
        atomicAdd(&counters->meshletsDrawn, 1);
        atomicAdd(&counters->trianglesDrawn, meshlet.triangleCount);
    } else {
        atomicAdd(&counters->meshletsCulled, 1);
    }
}

/**
 * Adds the meshlets frame->drawCounters.
 * @param frame frame the meshlets are drawn in
 * @param meshletsDrawn meshlets that passed isMeshletVisible()
 * @param meshletsCulled meshlets that failed isMeshletVisible()
 * @param trianglesDrawn triangles of the meshlets that passed
 * @note Called by one lane per workgroup.
 */
public void addMetricCounters(GPUFrameData* frame, uint meshletsDrawn, uint meshletsCulled, uint trianglesDrawn) {
    GPUDrawCounters* counters = frame->drawCounters;
    atomicAdd(&counters->meshletsDrawn, meshletsDrawn);
    atomicAdd(&counters->meshletsCulled, meshletsCulled);
    atomicAdd(&counters->trianglesDrawn, trianglesDrawn);
}
