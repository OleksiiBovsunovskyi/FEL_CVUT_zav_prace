import GPUTypes;
import GPURendererConstants;
import instance_unpack;
import AtomicAdd;
import SphereVisibilityTest;
import HiZOCTest;

[[vk::push_constant]] ConstantBuffer<BuildDrawCommandsPush> pc;
[[vk::binding(0, 0)]] Sampler2D textures[];


// The C++ driver dispatches ceil(instanceCount / 64) workgroups.
[shader("compute")]
[numthreads(64, 1, 1)]
void main(uint3 threadId : SV_DispatchThreadID) {
    const uint instanceIndex = threadId.x;
    if (instanceIndex >= pc.instanceCount) return;  // tail of the last workgroup
    
    const Instance instance = pc.instances[instanceIndex];
    const Mesh mesh   = instance.mesh[0];

    if (mesh.meshletCount == 0) return;

    GPUDrawCounters* counters = pc.frame->drawCounters;
    atomicAdd(&counters->trianglesSubmitted, mesh.triangleCount);

    const float4x4 model = instance.unpackTransform();
    //Culling
    //FS, takes sphere in model space
    if (!sphereVisible(pc.frame->camera.viewProj, model, mesh.boundingSphere)) return;
    //OC, takes sphere in world space
    if(pc.frame.useHiZOC)
        if(isOcludedByHiZ(textures[pc.depthPyramidSlot], pc.frame->hiZViewProj, worldSphere(model, mesh.boundingSphere))) return;
    // Claims this draw's slot and counts it in one operation.
    const uint slot = atomicAdd(&pc.commandCount->commandCount, 1);
    atomicAdd(&counters->instancesDrawn, 1);

    pc.commands[slot].groupCountX = pc.frame->useTaskShaderCulling
                                        ? (mesh.meshletCount + TASK_GROUP_SIZE - 1) / TASK_GROUP_SIZE
                                        : mesh.meshletCount;
    pc.commands[slot].groupCountY = 1;
    pc.commands[slot].groupCountZ = 1;

    pc.drawData[slot].instanceIndex = instanceIndex;
    pc.drawData[slot].mesh        = instance.mesh;
    
}
