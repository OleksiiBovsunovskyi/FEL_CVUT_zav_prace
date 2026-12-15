import GPUTypes;
import mesh_vertex;
import SphereVisibilityTest;
import GPURendererConstants;
import common_mesh;
import forward_meshlet;

[[vk_push_constant]] ConstantBuffer<GPUForwardMeshDrawPush> pc;
[[vk_binding(0, 0)]] Sampler2D textures[];

// One workgroup per meshlet; build_draw_commands.slang sets groupCountX.
[shader("mesh")]
[numthreads(MESH_GROUP_SIZE, 1, 1)]
[outputtopology("triangle")]
void meshMain(
    uint  groupId : SV_GroupID,
    uint  laneId  : SV_GroupIndex,
    uint  drawId  : SV_DrawIndex,
    out vertices MeshVertex verts[MAX_VERTICES],
    out indices  uint3      tris[MAX_TRIANGLES])
{
    // Slot handed out by the atomic in build_draw_commands.slang.
    const GPUDrawData draw   = pc.draw.drawData[drawId];

    const float4x4 modelToWorld = pc.draw.instances[draw.instanceIndex].unpackTransform();
    // Every section of the mesh is reached through its header.
    const Mesh mesh = draw.mesh[0];

    const Meshlet meshlet = mesh.meshlets[groupId];

    const float4 meshletSphere = worldSphere(modelToWorld, meshlet.unpackBoundingSphere(mesh.grid));
    const bool visible = isMeshletVisible(pc.draw.frame, textures[pc.draw.depthPyramidSlot], meshletSphere);

    SetMeshOutputCounts(visible ? meshlet.vertexCount  : 0,
                        visible ? meshlet.triangleCount : 0);

    if (laneId == 0) incrementMetricCounters(pc.draw.frame, meshlet, visible);
    if (!visible) return;

    const ForwardMeshlet forward = ForwardMeshlet(pc.draw.frame, mesh, groupId, draw.instanceIndex,
                                                  modelToWorld, meshletSphere);
    for (uint i = laneId; i < forward.vertexCount(); i += MESH_GROUP_SIZE)
        verts[i] = forward.vertex(i);
    for (uint i = laneId; i < forward.triangleCount(); i += MESH_GROUP_SIZE)
        tris[i] = forward.triangle(i);
}
